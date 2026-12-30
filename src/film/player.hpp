#pragma once
#include "cinema_data.hpp"
#include <cmath>
#include <filesystem>
#include <memory>
#include <string_view>

namespace film {
// Negative values distinguish playback events from the media clock.
// The caller handles a skip or a return to the game on error.
enum class Feature { opening, keys };
enum class Playback { playing, finished, unavailable };
// A browser waiting for a gesture reports -3. Time spent reading the prompt
// belongs to the player and does not count against the decoder timeout.
// The media clock can round to the nominal duration before the last
// picture is presented. Both decoders signal the actual end with -2.
struct PlaybackClock {
    double position{};
    float waiting{};
    Playback observe(double sample,float elapsed) {
        if(sample==-3) {waiting=0;return Playback::playing;}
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
    Feature feature{};
  public:
    Player();
    ~Player();
    bool start(void* host, const std::filesystem::path& folder, float volume, bool captionsOn,
               Feature selection=Feature::opening);
    std::string_view caption() const;
    Playback update(float seconds,float skip);
    void stop();
    double time() const { return timeline.position; }
    bool active() const { return bool(decoder); }
};
} // namespace film
