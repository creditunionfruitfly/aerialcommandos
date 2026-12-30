#include "stream.hpp"
#include "tile_lod.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#ifdef __EMSCRIPTEN__
#include <emscripten/fetch.h>
#include <cstring>
#else
#include <future>
#endif

namespace world {
namespace {
using storage::Spec, storage::Progress, storage::Ring;
using Clock = std::chrono::steady_clock;
namespace lod = tile_lod;
StreamStatus current;

void accepted(const Spec& tile) {
    current.resident = unsigned(atlas().size());
    ++current.tileRevision;
    current.acceptedTile = tile.id;
}

float distance(const Spec& tile, Projected p) {
    const double x = std::max(0., std::max(tile.west - p.east, p.east - tile.east()));
    const double y = std::max(0., std::max(tile.south() - p.north, p.north - tile.north));
    return float(std::sqrt(x*x + y*y));
}

struct Request {
    const Spec* spec = nullptr;
    const Spec* evict = nullptr;
};

Request select(Projected eye, std::span<const Clock::time_point> retry, Clock::time_point now) {
    Request best;
    float priority = std::numeric_limits<float>::max();
    const auto items = storage::catalog();
    // On an exact tie a chart arrival should request its 10 m streets
    // before the 40 m approach directly under the same aircraft.
    for (const auto ring : {Ring::theater, Ring::region}) {
        const auto budget = unsigned(ring == Ring::region ? lod::resident_regions : lod::resident_theaters);
        const auto lead = ring == Ring::region ? lod::region_lead_m : lod::theater_lead_m;
        float nearest = lead, farthest = -1.f;
        unsigned count = 0;
        const Spec *candidate = nullptr, *currentFar = nullptr;
        for (std::size_t i = 0; i < items.size(); ++i) {
            const auto& tile = items[i];
            if (tile.ring != ring) continue;
            const float d = distance(tile, eye);
            if (atlas().contains(tile)) {
                ++count;
                if (d > farthest) {
                    farthest = d;
                    currentFar = &tile;
                }
            } else if (d < nearest && retry[i] <= now) {
                candidate = &tile;
                nearest = d;
            }
        }
        if (!candidate || (count >= budget && farthest < nearest + lod::cache_margin_m)) continue;
        if (nearest/lead < priority) {
            priority = nearest/lead;
            best = {candidate, count >= budget ? currentFar : nullptr};
        }
    }
    return best;
}

// Recheck a proposed eviction after a chart jump. A pending survey can
// still be in range at the new site while the grid marked for eviction is under
// the aircraft. Keep the read if it still wins against a different grid.
bool retainRequest(Request& request, Projected eye, std::span<const Clock::time_point> retry, Clock::time_point now) {
    const auto lead = request.spec->ring == Ring::region ? lod::region_lead_m : lod::theater_lead_m;
    const auto range = distance(*request.spec, eye);
    if (range > lead + lod::cache_margin_m) return false;
    if (!request.evict || distance(*request.evict, eye) >= range + lod::cache_margin_m) return true;
    const auto next = select(eye, retry, now);
    if (next.spec != request.spec) return false;
    request = next;
    return true;
}
} // namespace

const StreamStatus& streaming() { return current; }

struct Stream::State {
    std::filesystem::path directory;
    storage::Reader reader;
    Report report;
    std::vector<Clock::time_point> retry;
    Request request;
    bool decoding = false, checking = false;

#ifdef __EMSCRIPTEN__
    emscripten_fetch_t* transfer = nullptr;
    bool reading = false;
    ~State() { close(); }

    void start(const Spec& spec) {
        emscripten_fetch_attr_t attributes{};
        emscripten_fetch_attr_init(&attributes);
        std::memcpy(attributes.requestMethod, "GET", 4);
        attributes.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY | EMSCRIPTEN_FETCH_REPLACE;
        attributes.timeoutMSecs = std::uint32_t(lod::retry_s * 1000.f);
        attributes.userData = this;
        attributes.onsuccess = attributes.onerror = [](emscripten_fetch_t* job) {
            static_cast<State*>(job->userData)->reading = false;
        };
        reading = true;
        transfer = emscripten_fetch(&attributes, spec.filename().c_str());
        if (!transfer) reading = false;
    }
    bool pending() const { return reading; }
    bool begin(const Spec& spec) {
        if (!transfer || transfer->status != 200 || !transfer->data || transfer->numBytes != spec.bytes)
            return false;
        return reader.begin(spec, {reinterpret_cast<const std::uint8_t*>(transfer->data), spec.bytes});
    }
    void close() {
        if (transfer) emscripten_fetch_close(std::exchange(transfer, nullptr));
    }
#else
    std::future<std::vector<std::uint8_t>> transfer;
    std::vector<std::uint8_t> payload;
    void start(const Spec& spec) {
        transfer = std::async(std::launch::async, [file = directory / spec.filename(), descriptor = &spec] {
            return storage::read(file, *descriptor);
        });
    }
    bool pending() const {
        return transfer.valid() && transfer.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
    }
    bool begin(const Spec& spec) {
        payload = transfer.get();
        return reader.begin(spec, payload);
    }
    void close() { payload.clear(); }
#endif

    void fail(std::string_view reason) {
        atlas().cancel();
        ++current.misses;
        current.lastMiss = request.spec->filename() + " " + std::string(reason);
        const auto index = std::size_t(request.spec - storage::catalog().data());
        retry[index] = Clock::now() + std::chrono::seconds(int(lod::retry_s));
        if (report) report(current.lastMiss);
    }

    void finish() {
        request = {};
        decoding = checking = false;
        current.pending = 0;
        current.activeTile = {};
    }

    void update(Projected eye) {
        const auto startTime = Clock::now();
        if (!request.spec) {
            request = select(eye, retry, startTime);
            if (request.spec) {
                if (atlas().request(*request.spec)) {
                    current.pending = 1;
                    current.activeTile = request.spec->id;
                    start(*request.spec);
                } else {
                    fail("terrain pool refused request");
                    finish();
                }
            }
            return;
        }
        if (pending()) return;
        if (!retainRequest(request, eye, retry, startTime)) {
            atlas().cancel();
            reader = {};
            close();
            finish();
            return;
        }
        const auto deadline = startTime + std::chrono::microseconds(int(lod::decode_budget_us));
        if (!checking) {
            if (!decoding) decoding = begin(*request.spec);
            if (!decoding) {
                fail("read or header check failed");
            } else {
                Progress result;
                do {
                    result = reader.step();
                } while (result == Progress::more && Clock::now() < deadline);
                if (result == Progress::more) return;
                if (result == Progress::invalid) {
                    fail("decompression or checksum failed");
                } else {
                    result = atlas().stage(reader.release());
                    checking = result == Progress::more;
                    if (result == Progress::invalid) fail("terrain pool rejected payload");
                }
            }
            close();
        }
        if (checking) {
            Progress result;
            do {
                result = atlas().advance();
            } while (result == Progress::more && Clock::now() < deadline);
            if (result == Progress::more) return;
            if (result == Progress::invalid) fail("terrain sample or shared border invalid");
        }
        if (atlas().contains(*request.spec)) {
            if (request.evict) atlas().evict(*request.evict);
            accepted(*request.spec);
        }
        finish();
    }
};

Stream::Stream() : state_(std::make_unique<State>()) {}
Stream::~Stream() = default;

void Stream::load(const std::filesystem::path& content) {
    const auto tiles = storage::catalog();
    const auto& base = tiles.front();
    const auto bytes = storage::read(content / base.filename(), base);
    storage::Reader reader;
    if (!reader.begin(base, bytes)) throw std::runtime_error("Missing or invalid statewide Florida terrain");
    while (reader.step() == Progress::more) {}
    if (reader.step() != Progress::complete) throw std::runtime_error("Florida terrain checksum mismatch");
    auto next = std::make_unique<State>();
    next->directory = content;
    next->report = std::move(state_->report);
    next->retry.resize(tiles.size());
    state_ = std::move(next);
    atlas().clear();
    atlas().insert(reader.release());
    current = {};
    accepted(base);
}

void Stream::reportTo(Report report) { state_->report = std::move(report); }

void Stream::update(Projected eye) {
    if (!state_->retry.empty()) state_->update(eye);
}

bool Stream::drain(Projected eye) {
    if (!state_->request.spec) return false;
    state_->update(eye);
    return true;
}
} // namespace world
