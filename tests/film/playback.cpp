#include "film/player.hpp"
#include <cstdlib>
#include <limits>

int main() {
    using enum film::Playback;
    using cinema_data::seconds;
    using cinema_data::timeout_s;
    const auto require=[](bool ok){if(!ok)std::abort();};
    film::PlaybackClock timeline;
    constexpr float interval=1.f/24; // docs/opening-film.md
    // The final timeupdate may precede ended, even by an entire display frame.
    for(float sample:{seconds-interval,seconds,seconds,seconds+interval})
        require(timeline.observe(sample,interval)==playing);
    require(timeline.observe(-2,interval)==finished);
    require(timeline.position>=seconds);
    timeline={};
    require(timeline.observe(seconds,interval)==playing);
    require(timeline.observe(-1,interval)==unavailable);
    require(timeline.observe(std::numeric_limits<double>::quiet_NaN(),interval)==unavailable);
    timeline={};
    require(timeline.observe(0,timeout_s-interval)==playing);
    require(timeline.observe(interval,interval)==playing);
    require(timeline.observe(interval,timeout_s)==unavailable);
    timeline={};
    require(timeline.observe(0,interval)==playing&&timeline.position==0);
    require(timeline.observe(-3,timeout_s*2)==playing&&timeline.position==0);
    require(timeline.observe(0,timeout_s-interval)==playing);
    require(timeline.observe(-3,timeout_s)==playing);
    require(timeline.observe(interval,interval)==playing);
    require(timeline.observe(interval,timeout_s)==unavailable);
}
