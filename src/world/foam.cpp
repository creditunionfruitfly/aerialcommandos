#include "foam.hpp"
#include "coasts.hpp"
#include "foam_settings.hpp"
#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace world::sea {
namespace {
namespace cfg = foam_settings;
constexpr int side = int(coasts::wake_pixels);
constexpr int block = int(cfg::patch_px);
constexpr int across = side / block;
constexpr float texels = coasts::wake_pixels / coasts::wake_width_m;
static_assert(side > 0 && side % block == 0 && int(texels * 2.f) >= 1);

float duration(const Splash& s) { return s.orange ? cfg::orange_life_s : cfg::white_life_s; }
glm::vec2 xz(glm::vec3 p) { return {p.x, p.z}; }
} // namespace

Foam::Source Foam::source(Update rect) const {
    // RaySynapse takes the starting address in bytes, but the distance to
    // the next row in texels. The host picture format here is RGBA8.
    const auto first = (std::size_t(rect.y) * side + rect.x) * 4;
    return {pixels().subspan(first), unsigned(side)};
}

void Foam::step(double clock) {
    if (clock < clock_) clear();
    clock_ = clock;
    std::erase_if(hits_, [&](const Hit& item) { return clock - item.birth >= duration(item.splash); });
    std::erase_if(trails_, [&](const Trail& item) { return clock - item.birth >= cfg::wake_life_s; });
}

void Foam::clear() {
    hits_.clear();
    trails_.clear();
    // Leave the previous dirty blocks for draw() to clear on both CPU and GPU.
}

void Foam::impact(Splash hit) {
    if (hits_.size() == std::size_t(cfg::max_hits)) {
        // A gun burst must not evict the longer-lived orange foam.
        const auto old = std::ranges::find_if(hits_, [](const auto& h) { return !h.splash.orange; });
        if (old == hits_.end() && !hit.orange) return;
        hits_.erase(old == hits_.end() ? hits_.begin() : old);
    }
    hits_.push_back({hit, clock_});
}

void Foam::wake(glm::vec3 at, glm::vec3 velocity, float beam) {
    const auto speed = glm::length(xz(velocity));
    if (!(speed > cfg::wake_min_mps && beam > 0) || !std::isfinite(speed) || !std::isfinite(beam) ||
        !std::isfinite(at.x) || !std::isfinite(at.z)) return;
    beam = std::clamp(beam, cfg::wake_min_beam_m, cfg::wake_max_beam_m);
    const Trail next{xz(at), xz(velocity) / speed, speed, beam, clock_};
    auto best = trails_.end();
    float nearest = cfg::wake_match_factor * beam;
    for (auto it = trails_.begin(); it != trails_.end(); ++it) {
        const auto age = float(clock_ - it->birth);
        if (age > cfg::wake_match_s) continue;
        const auto estimate = it->at + it->direction * (age * it->speed);
        const auto distance = glm::distance(estimate, next.at);
        if (distance < nearest) {
            best = it;
            nearest = distance;
        }
    }
    if (best != trails_.end()) *best = next;
    else if (trails_.size() < std::size_t(cfg::max_trails)) trails_.push_back(next);
    else *std::ranges::min_element(trails_, {}, &Trail::birth) = next;
}

void Foam::stamp(glm::vec2 p, float radius, float crest, glm::vec3 tint) {
    const auto pixel = (p - center_) * texels + (coasts::wake_pixels * .5f - .5f);
    const float spread = std::max(radius * texels, cfg::min_stamp_px);
    const float peak = crest * texels;
    const float extent = spread + peak;
    if (!(pixel.x >= -extent && pixel.x < coasts::wake_pixels + extent &&
          pixel.y >= -extent && pixel.y < coasts::wake_pixels + extent)) return;
    const int west = std::max(0, int(std::ceil(pixel.x - extent)));
    const int east = std::min(side - 1, int(std::floor(pixel.x + extent)));
    const int top = std::max(0, int(std::ceil(pixel.y - extent)));
    const int bottom = std::min(side - 1, int(std::floor(pixel.y + extent)));
    for (int z = top / block; z <= bottom / block; ++z)
        for (int x = west / block; x <= east / block; ++x)
            touched_[std::size_t(z * across + x)] = 1;
    const auto base = glm::clamp(tint, 0.f, 1.f) * 255.f;
    const float wave = std::max({base.r, base.g, base.b});
    const float inv = 1.f / (spread * spread);
    for (int z = top; z <= bottom; ++z) {
        const float y = float(z) - pixel.y;
        auto i = std::size_t((z * side + west) * 4);
        for (int x = west; x <= east; ++x, i += 4) {
            const float dx = float(x) - pixel.x;
            float d = dx * dx + y * y;
            if (peak > 0) {
                const float r = std::sqrt(d) - peak;
                d = r * r;
            }
            const float shape = 1 - d * inv;
            if (shape <= 0) continue;
            const float weight = shape * shape;
            pixels_[i] = std::max(pixels_[i], std::uint8_t(base.r * weight));
            pixels_[i+1] = std::max(pixels_[i+1], std::uint8_t(base.g * weight));
            pixels_[i+2] = std::max(pixels_[i+2], std::uint8_t(base.b * weight));
            pixels_[i+3] = std::max(pixels_[i+3], std::uint8_t(wave * shape));
        }
    }
}

void Foam::disturbance(const Hit& hit) {
    const auto& s = hit.splash;
    const float age = float(clock_ - hit.birth);
    const auto intensity = 1 - age / duration(s);
    const float gain = std::clamp(std::sqrt(s.speed / cfg::speed_mps), cfg::impulse_min, cfg::impulse_max);
    const float size = (s.orange ? cfg::orange_m : cfg::white_m) * gain;
    const float ring = size * std::sqrt(age) * cfg::spread;
    const glm::vec3 tint = (s.orange ? glm::vec3(0,0,1) : glm::vec3(0,1,0)) * intensity;
    stamp(xz(s.at), cfg::stripe_m + size * intensity, ring, tint);
    stamp(xz(s.at), size + ring * cfg::center_gain, 0, tint * cfg::center_gain);
}

void Foam::stream(const Trail& trail) {
    const float age = float(clock_ - trail.birth);
    const auto strength = std::min(1.f, trail.speed / cfg::wake_max_mps) * (1 - age / cfg::wake_life_s);
    const auto beam = trail.beam;
    const auto stern = trail.at - trail.direction * (beam * cfg::bow);
    const auto acrossShip = glm::vec2(-trail.direction.y, trail.direction.x);
    const float length = beam * cfg::wake_length;
    const float step = std::max(cfg::spacing_texels / texels, cfg::feather * beam);
    for (float d = 0; d < length; d += step) {
        const auto u = d / length;
        const auto p = stern - d * trail.direction;
        const auto half = acrossShip * (beam * cfg::bow + d * cfg::flare);
        const auto radius = beam * cfg::feather * (1 + u);
        const auto value = strength * (1 - u);
        const auto wash = glm::vec3(value, 0, 0);
        stamp(p + half, radius, 0, wash);
        stamp(p - half, radius, 0, wash);
        stamp(p, beam * cfg::churn, 0, wash * (cfg::froth * (1 - u)));
    }
}

std::span<const Foam::Update> Foam::draw(glm::vec2 center) {
    changes_.clear();
    if (active() == 0 && pixels_.empty()) return changes_;
    if (pixels_.empty()) {
        pixels_.resize(std::size_t(side * side * 4));
        touched_.resize(std::size_t(across * across));
    }
    center_ = center;
    // The old extent needs a final zero update even on the first empty frame.
    for (int i = 0; i < across * across; ++i) {
        auto& dirty = touched_[std::size_t(i)];
        if (dirty != 1) {
            dirty = 0;
            continue;
        }
        const int begin = (i / across * side + i % across) * block;
        for (int y = 0; y < block; ++y)
            std::fill_n(pixels_.begin() + (begin + y * side) * 4, block * 4, std::uint8_t(0));
        dirty = 2;
    }
    for (const auto& trail : trails_) stream(trail);
    for (const auto& hit : hits_) disturbance(hit);
    for (unsigned row = 0; row < across; ++row) {
        for (unsigned col = 0; col < across;) {
            if (!touched_[row * across + col]) {
                ++col;
                continue;
            }
            const auto start = col;
            while (col < across && touched_[row * across + col]) ++col;
            const auto x = start * block, width = (col - start) * block;
            if (!changes_.empty()) {
                auto& previous = changes_.back();
                if (previous.x == x && previous.width == width && previous.y + previous.height == row * block) {
                    previous.height += block;
                    continue;
                }
            }
            changes_.push_back({x, row * block, width, block});
        }
    }
    return changes_;
}
} // namespace world::sea
