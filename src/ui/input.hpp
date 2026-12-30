#pragma once
#include "actions.hpp"
#include "controls_data.hpp"
#include "host/game.hpp"
#include "ui/flight_keys.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace ui {
#ifdef _WIN32
inline constexpr bool fullscreenKey=true;
#else
inline constexpr bool fullscreenKey=false;
#endif

inline void loadFlightBindings(engine::input::Actions& pilot,std::string_view saved) {
    using namespace engine::input;
    const auto problems=pilot.load(saved);
    const auto defaults=::actions();
    auto loaded=std::vector(pilot.list().begin(),pilot.list().end());
    std::vector<FlightKey> savedKeys;
    std::vector<Control*> parts;
    const auto remember=[&](Control& part,Control original) {
        if(part.kind!=Kind::key)return;
        savedKeys.push_back({name(part),original.kind==Kind::key?name(original):""});
        parts.push_back(&part);
    };
    for(auto& action:loaded) {
        const auto& first=defaults[action.id.value].bindings;
        for(std::size_t i=0;i<action.bindings.size();++i) {
            auto& now=action.bindings[i];
            const auto before=i<first.size()?first[i]:Binding{};
            for(unsigned j=0;j<now.size();++j)remember(now.parts[j],before.parts[j]);
            for(unsigned j=0;j<now.held();++j)remember(now.with[j],before.with[j]);
        }
    }
    if(!repairFlightKeys(savedKeys,fullscreenKey))return;
    for(std::size_t i=0;i<parts.size();++i)
        if(const auto key=controlFromName(savedKeys[i].code))*parts[i]=*key;
    for(auto& action:loaded)if(action.bindings!=pilot.list()[action.id.value].bindings)
        pilot.bind(action.id,std::move(action.bindings));
    if(problems.empty())host::settings().set("controls",pilot.save());
}

// Nose up is positive in both the flight controls and the input history.
inline float pitchInput(const engine::input::State& state,bool inverted) {
    return (inverted?1.f:-1.f)*state.stick(Do::pitch).y;
}

enum class Key { up, down, left, right, accept, back, quick, pick, tap, scrollUp, scrollDown,
                 look, chart, photo, photoLight, photoFilter, hide, snap, viewUp, viewDown, zoomIn, zoomOut, rotateL, rotateR,
                 near, far, open, shut, faster, slower, fullscreen, reel, testView,
                 reel2,reel3,reel4,reel5,recordV,recordG,recordT,recordF };
inline std::vector<engine::input::Action> navigation() {
    using namespace engine::input;
    using K=engine::input::Key;
    return {
#ifdef _WIN32
        {Key::fullscreen,"fullscreen",Type::button,{K::f11}},
#endif
        {Key::up,"up",Type::button,{K::up,K::w,Pad::up,Pad::leftStickUp}},
        {Key::down,"down",Type::button,{K::down,K::s,Pad::down,Pad::leftStickDown}},
        {Key::left,"left",Type::button,{K::left,K::a,Pad::left,Pad::leftStickLeft}},
        {Key::right,"right",Type::button,{K::right,K::d,Pad::right,Pad::leftStickRight}},
        {Key::accept,"accept",Type::button,{K::enter,Pad::south}},
        {Key::back,"back",Type::button,{K::escape,K::backspace,Pad::east}},
        {Key::testView,"testView",Type::button,{K::digit5}},
        {Key::reel,"opening",Type::button,{K::digit6}},
        // Replay files can only send the starter keys. Read these aliases
        // exclusively in a quiet player, never in the live bindings.
        {Key::reel2,"reel2",Type::button,{K::digit1}},
        {Key::reel3,"reel3",Type::button,{K::digit2}},
        {Key::reel4,"reel4",Type::button,{K::digit3}},
        {Key::reel5,"reel5",Type::button,{K::digit4}},
        {Key::recordV,"recordV",Type::button,{K::up}},
        {Key::recordG,"recordG",Type::button,{K::down}},
        {Key::recordT,"recordT",Type::button,{K::right}},
        {Key::recordF,"recordF",Type::button,{K::left}},
        {Key::quick,"quick",Type::button,{K::space}},
        {Key::pick,"pick",Type::button,{Mouse::left}},
        {Key::tap,"tap",Type::button,{Touch::tap}},
        {Key::scrollUp,"scrollUp",Type::button,{Mouse::wheelUp}},
        {Key::scrollDown,"scrollDown",Type::button,{Mouse::wheelDown}},
        {Key::look,"look",Type::look,{Mouse::move,Pad::rightStick,Touch::look}},
        {Key::chart,"chart",Type::button,{K::m}},
        // The fixed-step recorder exposes only the starter keys. The two
        // digit bindings below run only while the simulation is paused.
        {Key::photo,"photo",Type::button,{host::quiet?K::backtick:K::p}},
        {Key::photoLight,"photoLight",Type::button,{host::quiet?K::digit1:K::t,Pad::west}},
        {Key::photoFilter,"photoFilter",Type::button,{host::quiet?K::digit2:K::n,Pad::select}},
        {Key::hide,"hide",Type::button,{K::h,Pad::north}},
        {Key::snap,"snap",Type::button,{K::enter,Pad::south}},
        {Key::viewUp,"viewUp",Type::button,{K::e,Pad::rightBumper}},
        {Key::viewDown,"viewDown",Type::button,{K::q,Pad::leftBumper}},
        {Key::zoomIn,"zoomIn",Type::button,{K::equal,Pad::rightTrigger}},
        {Key::zoomOut,"zoomOut",Type::button,{K::minus,Pad::leftTrigger}},
        {Key::rotateL,"rollLeft",Type::button,{K::leftBracket}},
        {Key::rotateR,"rollRight",Type::button,{K::rightBracket}},
        {Key::near,"focusNear",Type::button,{K::j}}, {Key::far,"focusFar",Type::button,{K::l}},
        {Key::open,"open",Type::button,{K::i}}, {Key::shut,"shut",Type::button,{K::k}},
        {Key::faster,"faster",Type::button,{K::u}}, {Key::slower,"slower",Type::button,{K::o}}
    };
}

struct ControlSlot {
    Do id;
    const char* name;
    unsigned part=0;
    unsigned slot=0;
    constexpr const char* label(bool inverted) const {
        // The stored binding stays on its physical stick direction.
        if(id==Do::pitch&&inverted)return part==0?"Nose up":"Nose down";
        return name;
    }
};
inline constexpr std::array controlSlots{
    ControlSlot{Do::pitch,"Nose down",0}, ControlSlot{Do::pitch,"Nose up",2},
    ControlSlot{Do::roll,"Bank left",1}, ControlSlot{Do::roll,"Bank right",3},
    ControlSlot{Do::yaw,"Yaw left",0}, ControlSlot{Do::yaw,"Yaw right",1},
    ControlSlot{Do::throttle,"Power up",1}, ControlSlot{Do::throttle,"Power down",0},
    ControlSlot{Do::throttle,"Alternate power down",0,1}, ControlSlot{Do::brakes,"Brakes"},
    ControlSlot{Do::gear,"Landing gear"}, ControlSlot{Do::flaps,"Flaps up",0},
    ControlSlot{Do::flaps,"Flaps down",1}, ControlSlot{Do::trim,"Nose trim down",0},
    ControlSlot{Do::trim,"Nose trim up",1}, ControlSlot{Do::guns,"Carrot gun"},
    ControlSlot{Do::missile,"Carrot missile"}, ControlSlot{Do::orange,"Drop orange"},
    ControlSlot{Do::flares,"Flares"}, ControlSlot{Do::lock,"Target lock"},
    ControlSlot{Do::camera,"Cycle camera"}, ControlSlot{Do::free_look,"Free look"},
    ControlSlot{Do::reset,"Reset"}, ControlSlot{Do::pause,"Pause"}, ControlSlot{Do::squad,"Squad board"}
};
struct BindingMenu {
    using Source=engine::input::Source;
    Source source=Source::keyboard;
    int pending=-1;
    std::array<float,unsigned(controls_data::max_axes)> axes{};
    std::array<bool,unsigned(controls_data::max_axes)> detected{};
    void sample() {
        using namespace engine::input;
        for(const auto& e:host::devices->events()) {
            if(e.type==Event::Type::lost||e.type==Event::Type::focusLost) {axes.fill(0);detected.fill(false);}
            if(e.type!=Event::Type::control||e.control.kind!=Kind::joystick)continue;
            const unsigned index=unsigned(e.control.code)-unsigned(joystickAxis(0).code);
            if(index>=axes.size())continue;
            axes[index]=std::clamp(e.value.x,-1.f,1.f);
            if(std::abs(e.value.x)>controls_data::noise_floor)detected[index]=true;
        }
    }
    std::string note;
    std::string value(int n,const engine::input::Actions& actions) const {
        if(n==pending) return "Press a control";
        const auto slot=controlSlots[std::size_t(n)];
        const auto& action=actions.list()[unsigned(slot.id)];
        unsigned left=slot.slot;
        for(const auto& binding:action.bindings) {
            using Kind=engine::input::Kind;
            const auto kind=binding.parts.front().kind;
            if((source==Source::keyboard&&(kind==Kind::key||kind==Kind::mouse)) ||
               (source==Source::pad&&kind==Kind::pad) || (source==Source::joystick&&kind==Kind::joystick)) {
                if(left>0) {--left;continue;}
                const auto control=binding.parts[slot.part<binding.size()?slot.part:0];
                return actions.text(engine::input::Binding(control));
            }
        }
        return "Unbound";
    }
    void begin(int n,engine::input::Actions& actions,bool inverted) {
        pending=n;
        const auto slot=controlSlots[std::size_t(n)];
        actions.listen(slot.id,source,slot.slot,slot.part);
        note=std::string("Rebind ")+slot.label(inverted)+". Press Esc to cancel.";
    }
    bool listening(engine::input::Actions& actions,bool inverted) {
        if(pending<0) return false;
        if(const auto change=actions.heard()) {
            const auto shortcut=flightShortcut(engine::input::name(change->to),fullscreenKey);
            if(!shortcut.empty()) {
                note=actions.text(engine::input::Binding(change->to))+" is reserved for "+
                     std::string(shortcut)+". Binding unchanged.";
                pending=-1;
                return true;
            }
            const bool bound=actions.bind(*change);
            if(bound) host::settings().set("controls",actions.save());
            note=std::string(controlSlots[std::size_t(pending)].label(inverted))+
                 (bound?" binding saved.":" cannot use that control.");
            pending=-1;
        } else if(actions.listening()==0) {
            pending=-1; note.clear();
        }
        return true;
    }
};
} // namespace ui
