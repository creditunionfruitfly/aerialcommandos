#include "packets.hpp"
#include <cmath>

namespace net::protocol {
namespace {
constexpr std::size_t sampleBytes = 6;
constexpr unsigned halfRange = 1u << 15;
constexpr unsigned step(int value) { return unsigned(value + 1); }
constexpr unsigned flag(bool yes, int bit) { return unsigned(yes) << bit; }
}

bool newer(std::uint16_t seq, std::uint16_t previous) {
    return previous != seq && std::uint16_t(seq - previous) < halfRange;
}

std::optional<std::vector<std::uint8_t>> encode(const Packet& p) {
    if (p.header.type != Type::input || !p.count || p.count > p.samples.size() ||
        p.header.tick < unsigned(p.count - 1)) return {};
    std::vector<std::uint8_t> bytes;
    bytes.reserve(headerBytes + 1 + sampleBytes*p.count);
    const auto put = [&](std::uint32_t word, int size) {
        for (int i = 0; i < size; ++i) bytes.push_back(std::uint8_t(word >> (i * 8)));
    };
    const auto& h = p.header;
    put(unsigned(wire::version), 1); put(unsigned(h.type), 1); put(h.epoch, 2);
    put(h.sequence, 2); put(h.tick, 4); put(h.ack, 2); put(h.ackMask, 4);
    put(p.count, 1);
    for (unsigned i = 0; i < p.count; ++i) {
        const auto& s = p.samples[i];
        const auto& a = s.axes;
        if (!valid(a) || a.land) return {}; // Landing assistance belongs to the host.
        for (float axis : {a.pitch, a.roll, a.yaw, a.throttle})
            put(std::uint8_t(std::lround(axis*wire::axis_scale)), 1);
        put(flag(a.brakes,0) | flag(a.gear,1) | flag(a.reset,2) | flag(s.fire,3) |
            flag(s.missile,4) | flag(s.orange,5) | flag(s.flares,6) | flag(s.target,7), 1);
        put(step(a.flaps) | (step(a.trim) << 2), 1);
    }
    return bytes;
}

std::optional<Packet> decode(std::span<const std::uint8_t> bytes, std::uint16_t epoch,
                             std::uint32_t hostTick, std::optional<std::uint16_t> previous) {
    if (bytes.size() < headerBytes + 1 || bytes.size() > limit) return {};
    std::size_t n = 0;
    const auto get = [&](int size) {
        std::uint32_t value = 0;
        for (int i = 0; i < size; ++i) value |= std::uint32_t(bytes[n++]) << (i*8);
        return value;
    };
    if (get(1) != unsigned(wire::version) || get(1) != unsigned(Type::input)) return {};
    Packet p;
    auto& h = p.header;
    h.epoch = std::uint16_t(get(2)); h.sequence = std::uint16_t(get(2)); h.tick = get(4);
    h.ack = std::uint16_t(get(2)); h.ackMask = get(4);
    p.count = std::uint8_t(get(1));
    if (h.epoch != epoch || (previous && !newer(h.sequence, *previous)) ||
        !p.count || p.count > p.samples.size() || h.tick < unsigned(p.count - 1) ||
        bytes.size() != headerBytes + 1 + p.count * sampleBytes) return {};
    if (h.tick > hostTick && h.tick-hostTick > unsigned(wire::future_ticks)) return {};
    const auto earliest = h.tick - (p.count - 1u);
    if (earliest < hostTick && hostTick-earliest > unsigned(wire::stale_ticks)) return {};
    for (unsigned i = 0; i < p.count; ++i) {
        auto& s = p.samples[i];
        auto& a = s.axes;
        for (auto* axis : {&a.pitch,&a.roll,&a.yaw,&a.throttle}) {
            const int value = int(get(1));
            *axis = float(value >= 128 ? value - 256 : value) / wire::axis_scale;
        }
        const auto flags = get(1), trims = get(1);
        a.brakes = (flags & 1u) != 0; a.gear = (flags & 2u) != 0; a.reset = (flags & 4u) != 0;
        s.fire = (flags & 8u) != 0; s.missile = (flags & 16u) != 0; s.orange = (flags & 32u) != 0;
        s.flares = (flags & 64u) != 0; s.target = (flags & 128u) != 0;
        a.flaps = int(trims & 3u) - 1; a.trim = int(trims >> 2) - 1;
        if (!valid(a)) return {};
    }
    return p;
}
} // namespace net::protocol
