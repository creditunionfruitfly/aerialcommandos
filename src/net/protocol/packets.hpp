#pragma once
#include "input.hpp"
#include "wire.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace net::protocol {
// All integers on the wire are little-endian. Never serialize in-memory simulation structs.
enum class Type : std::uint8_t { input = 1, snapshot, hello, baseline, roster, phase, event, end };
struct Header {
    Type type{Type::input};
    std::uint16_t epoch{}, sequence{};
    std::uint32_t tick{};
    std::uint16_t ack{};
    std::uint32_t ackMask{};
    bool operator==(const Header&) const = default;
};
inline constexpr std::size_t limit = std::size_t(wire::max_bytes);
inline constexpr std::size_t headerBytes = std::size_t(wire::header_bytes);
inline constexpr std::size_t aircraftBytes = std::size_t(wire::snapshot_plane_bytes);
static_assert(headerBytes + std::size_t(wire::slots) * aircraftBytes <= limit);
struct Pilot {
    sim::Input axes;
    bool fire{}, missile{}, orange{}, flares{}, target{};
};
struct Packet {
    Header header;
    // Tick of sample zero is header.tick. Following samples go back one tick each.
    std::array<Pilot, std::size_t(wire::input_window)> samples{};
    std::uint8_t count{};
};
[[nodiscard]] bool newer(std::uint16_t seq, std::uint16_t previous);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode(const Packet& packet);
[[nodiscard]] std::optional<Packet> decode(std::span<const std::uint8_t> bytes, std::uint16_t epoch,
                                           std::uint32_t hostTick, std::optional<std::uint16_t> previous);
} // namespace net::protocol
