#include "player.hpp"
#include "film_cut.hpp"
#include <algorithm>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#include "native.hpp"
#endif

namespace film {
#ifdef __EMSCRIPTEN__
struct Player::Decoder {
    ~Decoder() { EM_ASM({window.flightFilm?.stop();}); }
    bool play(void*, const std::filesystem::path&, float volume, bool captionsOn, Feature selection) {
        return EM_ASM_INT({
            if(!window.flightFilm)return 0;
            try {window.flightFilm.play($0,!!$1,!!$2);return 1;} catch {return 0;}
        },volume,captionsOn,int(selection==Feature::keys))!=0;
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
bool Player::start(void* host,const std::filesystem::path& folder,float volume,bool captionsOn,Feature selection) {
    stop();
    timeline={};
    feature=selection;
    decoder=std::make_unique<Decoder>();
    if(decoder->play(host,folder,std::clamp(volume,0.f,1.f),captionsOn,selection))return true;
    stop();
    return false;
}

std::string_view Player::caption() const {
    return feature==Feature::keys?keysMovie::subtitle(time()):subtitle(time());
}

Playback Player::update(float seconds,float skip) {
    if(!decoder)return Playback::unavailable;
    if(skip>=1)return Playback::finished;
    return timeline.observe(decoder->time(skip),seconds);
}
} // namespace film
