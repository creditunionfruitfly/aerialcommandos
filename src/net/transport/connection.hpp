#pragma once
#include <cstdint>
#include <span>
#include <string_view>

namespace net {
// No adapter is constructed while the multiplayer gate is closed.
enum class Lane { reliable, realtime };
enum class Result { disabled, sent, backpressure, closed, invalid };
struct Metrics {
    std::uint32_t rttMs{}, jitterMs{}, queuedBytes{}, received{}, dropped{};
    bool relayed{};
};
struct Connection {
    virtual ~Connection() = default;
    virtual Result connect(std::string_view) = 0;
    virtual Result sendControl(std::span<const std::uint8_t>) = 0;
    virtual Result sendRealtime(std::span<const std::uint8_t>) = 0;
    virtual bool receive(Lane, std::span<const std::uint8_t>) = 0;
    virtual void close() = 0;
    virtual Metrics stats() const = 0;
};
struct Offline final : Connection {
    Result connect(std::string_view) override { return Result::disabled; }
    Result sendControl(std::span<const std::uint8_t>) override { return Result::disabled; }
    Result sendRealtime(std::span<const std::uint8_t>) override { return Result::disabled; }
    bool receive(Lane, std::span<const std::uint8_t>) override { return false; }
    void close() override {}
    Metrics stats() const override { return {}; }
};
} // namespace net
