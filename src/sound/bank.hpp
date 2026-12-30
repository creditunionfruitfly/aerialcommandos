#pragma once

#include "audio_bank.hpp"
#include <engine/sound/sound.hpp>
#include <array>
#include <iterator>

#ifdef __EMSCRIPTEN__
#include <emscripten/fetch.h>
#endif

namespace audio {
// Only a selected mission can start transfers. Cancelling a trip also releases
// its decoded samples. Adjacent missions keep the shared score in the mixer.
class Bank {
    using Mixer=engine::sound::Mixer;
    struct Entry {
        engine::sound::Sound clip;
#ifdef __EMSCRIPTEN__
        emscripten_fetch_t* request{};
        bool finished{};
        void close();
#endif
        bool failed{};
    };
    std::array<Entry,std::size(radio::bank)> entries{};
  public:
    Bank()=default;
    ~Bank();
    Bank(const Bank&)=delete;
    Bank& operator=(const Bank&)=delete;
    void select(Mixer& mixer,int mission);
    void update(Mixer& mixer);
    bool ready(Mixer& mixer,std::string_view name) const;
    int failed() const;
};
} // namespace audio
