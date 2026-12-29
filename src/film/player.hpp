#pragma once
#include <filesystem>
#include <memory>

namespace film {
// A negative clock signals an unavailable decoder or the end of the reel.
// The caller owns the scene transition and uses the last good time on error.
enum class Playback { playing, finished, fallback };
class Player {
    struct Decoder;
    std::unique_ptr<Decoder> decoder;
    double prior{};
    float waiting{};
  public:
    Player();
    ~Player();
    bool start(void* host, const std::filesystem::path& folder, float volume, bool captions);
    Playback update(float seconds,float skip);
    void stop();
    double time() const { return prior; }
    bool active() const { return bool(decoder); }
};
} // namespace film
