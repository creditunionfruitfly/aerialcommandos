#include "player.hpp"
#include "cinema_data.hpp"
#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#include "native.hpp"
#endif

namespace film {
#ifdef __EMSCRIPTEN__
struct Player::Decoder {
    ~Decoder() { EM_ASM({window.flightFilm?.stop();}); }
    bool play(void*, const std::filesystem::path&, float volume, bool captions) {
        return EM_ASM_INT({
            if(!window.flightFilm)return 0;
            try {window.flightFilm.play($0,!!$1);return 1;} catch {return 0;}
        },volume,captions)!=0;
    }
    double time(float amount) {
        return EM_ASM_DOUBLE({
            window.flightFilm.skip($0);
            return window.flightFilm.time();
        },amount);
    }
};
#else
struct Player::Decoder : Native {};
#endif

Player::Player()=default;
Player::~Player()=default;
void Player::stop() {decoder.reset();}
bool Player::start(void* host,const std::filesystem::path& folder,float volume,bool captions) {
    stop();
    prior=waiting=0;
    decoder=std::make_unique<Decoder>();
    if(decoder->play(host,folder,std::clamp(volume,0.f,1.f),captions))return true;
    stop();
    return false;
}

Playback Player::update(float seconds,float skip) {
    if(!decoder)return Playback::unavailable;
    if(skip>=1)return Playback::finished;
    const double t=decoder->time(skip);
    if(t==-2 || t>=cinema_data::seconds)return Playback::finished;
    if(!std::isfinite(t)||t<0)return Playback::unavailable;
    if(t>prior)waiting=0;
    else waiting+=seconds;
    prior=t;
    return waiting>=cinema_data::timeout_s?Playback::unavailable:Playback::playing;
}
} // namespace film
