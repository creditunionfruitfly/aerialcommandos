#include "film/first-pose.hpp"
#include "play_data.hpp"
#include <algorithm>
#include <cstdlib>

namespace {
void check(bool pass) {if(!pass)std::abort();}
constexpr float normal=1.f/60.f;

void ordinary() {
    film::FirstPose start;
    start.begin(false); // Native playback and scripted captures.
    check(start.advance(normal,true,false).scene==normal&&!start.preparing());
    start.begin(true);
    // Entry is the previous screen's last interval, even if exceptionally slow.
    check(start.advance(cinema_data::brief_frame_limit_s,true,true).scene==0);
    for(unsigned i=1;i<unsigned(cinema_data::brief_ready_frames);++i) {
        auto step=start.advance(normal,true,true);
        check(step.scene==0&&step.input==normal&&!start.delayed());
    }
    check(start.advance(normal,true,true).scene==normal&&!start.preparing());
    start.begin(true); // A second campaign uses the same warm renderer.
    check(!start.preparing()&&start.advance(normal,true,true).scene==normal);
    check(start.advance(normal,false,true).scene==0); // Existing profile switch.
}

void stalling() {
    film::FirstPose start;
    start.begin(true);
    // Cold Firefox B01 at 1214 x 759. The host limits the elapsed time
    // delivered to the game, including when the next RAF takes seconds.
    float input=0;
    for(const int ms:{2450,233,2584,2317,4117,33,3250,33,1733,16,1567,17,966,17,1267,17,66}) {
        const float dt=std::min(ms*.001f,cinema_data::brief_frame_limit_s);
        const auto step=start.advance(dt,true,true);
        check(step.input==dt&&step.scene==0&&start.preparing());
        input+=step.input;
    }
    check(input>=play_data::skip_hold_s&&start.delayed());
    check(start.advance(normal,true,true).scene==normal&&!start.delayed());
}

void bounded() {
    film::FirstPose start;
    start.begin(true);
    for(unsigned i=0;i<unsigned(cinema_data::brief_max_frames);++i) {
        const auto step=start.advance(cinema_data::brief_frame_limit_s,true,false);
        check(step.scene==0&&step.input>0);
    }
    check(start.advance(normal,true,false).scene>0&&!start.preparing());
}

void interrupted() {
    film::FirstPose start;
    start.begin(true);
    for(unsigned i=0;i<3;++i) {
        check(start.advance(normal,true,true).scene==0);
        check(start.advance(normal,true,true).scene==0);
        check(start.advance(i==0?0:normal,i!=1,i!=2).scene==0);
    }
    check(start.preparing());
    start.cancel(); // Skip works before the camera is ready.
    check(!start.preparing()&&!start.delayed());
    start.begin(true);
    check(start.preparing()&&start.advance(normal,true,true).scene==0);
}
}
int main() {
    ordinary();
    stalling();
    bounded();
    interrupted();
}
