#pragma once
#include "host/game.hpp"
#include "play_data.hpp"
#include <algorithm>
#include <array>

namespace film {
// A release or loss of focus resets that key immediately. Other buttons do
// not inherit its time, and a key that launched the scene must be released first.
class Skip {
    std::array<float,256> keys{};
    float button{};
  public:
    bool armed{};
    float amount{};
    void reset() { *this=Skip{}; }
    void update(float elapsed) {
        using namespace engine::input;
        if(!armed){armed=true;return;}
        for(const auto& event:host::devices->events()) {
            if(event.type==Event::Type::focusLost) {reset();return;}
            if(event.type==Event::Type::lost)button=0;
            if(event.type==Event::Type::control && event.control==Control(Pad::south))
                button=event.value.x>0?std::max(button,play_data::skip_hold_s):0;
            if(event.type==Event::Type::control && event.control.kind==Kind::key &&
               event.control.code<keys.size())
                keys[event.control.code]=event.value.x>0?std::max(keys[event.control.code],play_data::skip_hold_s):0;
        }
        if(button>0)button+=elapsed;
        float duration=std::max(0.f,button-play_data::skip_hold_s);
        for(auto& key:keys)if(key>0) {
            key+=elapsed;
            duration=std::max(duration,key-play_data::skip_hold_s);
        }
        amount=std::min(1.f,duration/play_data::skip_hold_s);
    }
};
} // namespace film
