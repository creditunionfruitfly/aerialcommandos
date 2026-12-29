#pragma once
#include "cinema_data.hpp"
#include <cmath>
#include <filesystem>
#include <memory>

namespace film {
// A negative clock signals an unavailable decoder or the end of the reel.
// The caller handles a skip or a return to the game on error.
enum class Playback { playing, finished, unavailable };
// The media clock can round to the nominal duration before the last
// picture is presented. Both decoders signal the actual end with -2.
struct PlaybackClock {
    double position{};
    float waiting{};
    Playback observe(double sample,float elapsed) {
        if(sample==-2)return Playback::finished;
        if(!std::isfinite(sample)||sample<0)return Playback::unavailable;
        waiting=sample>position?0.f:waiting+elapsed;
        position=sample;
        return waiting>=cinema_data::timeout_s?Playback::unavailable:Playback::playing;
    }
};
class Player {
    struct Decoder;
    std::unique_ptr<Decoder> decoder;
    PlaybackClock timeline;
  public:
    Player();
    ~Player();
    bool start(void* host, const std::filesystem::path& folder, float volume, bool captions);
    Playback update(float seconds,float skip);
    void stop();
    double time() const { return timeline.position; }
    bool active() const { return bool(decoder); }
};
} // namespace film
