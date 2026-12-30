#pragma once
#include "sim/combat.hpp"
#include <engine/stage/stage.hpp>
#include <filesystem>
#ifdef __EMSCRIPTEN__
#include <emscripten/fetch.h>
#endif

namespace art {
// The browser fetches a whole rig during the briefing. The transfer owns its
// bytes until the main loop installs them, even if a cut changes the mission.
class Fleet {
    using Stage = engine::stage::Stage;
    using Model = engine::stage::Model;
    struct Pack {
        const char* name;
        Model model{}, proxy{};
        bool requested{}, ready{}, failed{};
#ifdef __EMSCRIPTEN__
        emscripten_fetch_t* transfer{};
        bool reading{};
        void close();
        ~Pack() { close(); }
#endif
        void poll(Stage&, const std::filesystem::path&);
    };
    Pack swan{"swan.pack"}, guide{"guide.pack"}, submarine{"big_peel.pack"};
    std::filesystem::path directory;
  public:
    explicit Fleet(const std::filesystem::path& content):directory(content) {}
    Fleet(const Fleet&)=delete;
    Fleet& operator=(const Fleet&)=delete;
    void prepare(Stage&, int mission);
    Model model(Stage&, sim::Kind kind);
    unsigned loaded() const;
    unsigned failed() const;
};
} // namespace art
