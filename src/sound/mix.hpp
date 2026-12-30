#pragma once
#include "sim/combat.hpp"
#include "ui/options.hpp"
#include <mix_levels.hpp>
#include "radio.hpp"
#include "bank.hpp"
#include <engine/sound/sound.hpp>
#include <filesystem>
#include <string>

namespace audio {
namespace s=engine::sound;
class Deck {
    Bank bank;
    s::Group engines,vitamins,weapons,surroundings;
    s::Voice title,voice,swallow,ignition,idle,flight,burner,inside,wind,buffet,shore,gun,warning,lock,seek;
    std::string spoken;
    float captionLeft{},gunTail{},lastPower{};
    int musicCue=-1,chapter{};
    bool calledLock{},inReveal{};
    std::string_view currentCall{},followUp{};
    const radio::Line* pendingVoice{};
    std::string_view coast{"shore"};
    bool primed{},airborne{},inSeat{},paused{},underwater{},important{};
    unsigned variant{};
    void prepare(int mission);
    void music(int index);
    void startVoice();
    s::Voice loop(std::string_view cue,s::Group group);
    void effect(std::string_view name,s::Group group=s::groups::effects);
  public:
    s::Mixer sounds;
    explicit Deck(const std::filesystem::path& root);
    void gains(const ui::Options& options);
    void playTitle();
    void brief(int mission);
    void reveal();
    void boss(float from,float to);
    void endBoss();
    int regionalFailures() const {return bank.failed();}
    void silence();
    void launch(const sim::Encounter& f);
    void menu(bool confirm);
    void say(std::string_view cue,bool order=false);
    void step(const sim::State& jet,const sim::State& previous,const sim::Input& command,const sim::Encounter& f);
    void render(const sim::State& jet,const sim::Encounter& f,bool cockpit,bool stopped);
    void vitamin(std::string_view name){effect(name,vitamins);}
    void splash(glm::vec3 point);
    void camera() {effect("camera");}
    void briefingGulp();
    void finishGulp(bool pencil);
    bool order() const {return important&&captionLeft>0;}
    std::string_view caption() const {return captionLeft>0?std::string_view(spoken):std::string_view{};}
    void time(float dt);
    std::array<float,15> mouth(){return sounds.mouth(voice);}
    bool blocked() const {return sounds.state().status==s::Status::blocked;}
};
} // namespace audio
