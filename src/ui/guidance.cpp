#include "ui/guidance.hpp"
#include "flares_data.hpp"
#include "game/training.hpp"

namespace ui {
namespace {
using C=::game::Guidance::Cue;
namespace dims=guidance_data;
namespace route=sim::campaign;
using Controls=engine::input::Actions;
std::string key(const Controls& controls,Do action) {
    const auto prompt=controls.prompt(action);
    return prompt.text.empty()?"unbound":prompt.text;
}
std::string pitch(const Controls& controls,bool up,bool inverted) {
    const auto prompt=controls.prompt(Do::pitch);
    const bool forward=up==inverted;
    if(prompt.binding.size()>=3)
        return controls.text(engine::input::Binding(prompt.binding.parts[forward?0:2]));
    return forward?"stick forward":"stick back";
}
std::string height(float m,bool metric) {
    return metric?integer(m)+" m":integer(m/display::metres_per_ft)+" ft";
}
std::string distance(float m) {
    return m<display::dist_km?integer(m)+" m":decimal(m/display::dist_km)+" km";
}
std::string count(int n,int total) { return std::to_string(n)+" / "+std::to_string(total); }

std::string objective(const ::game::Guidance& g,const sim::Encounter& f) {
    if(g.supply)return "JUICE BOX";
    if(route::boss(f))return "CELL   "+count(g.current,g.total);
    const auto noun=f.mission==route::swans?"SWAN":f.mission==route::barges?"BARGE":
                    f.mission==route::precision?"GATE":route::survey(f)?"SONAR":"ESCORT";
    if(f.mission==route::submarine&&route::survey(f))return noun;
    return std::string(noun)+"   "+count(g.current,g.total);
}
} // namespace

std::string trainingAdvice(const sim::State& jet,const sim::Encounter& f,glm::vec3 origin,
                           bool inverted,const Controls& controls) {
    using L=::game::Lesson;
    const auto stick=[&](bool right) {
        const auto binding=controls.prompt(Do::roll).binding;
        if(binding.size()==4)return controls.text(engine::input::Binding(binding.parts[right?3:1]));
        return std::string(right?"stick right":"stick left");
    };
    const auto thrust=[&] {
        const auto binding=controls.prompt(Do::throttle).binding;
        if(binding.size()==2)return controls.text(engine::input::Binding(binding.parts[1]));
        return key(controls,Do::throttle);
    };
    if(jet.stall)return "Stall. Ease the nose down and add power.";
    const auto clue=::game::lesson(jet,f,origin);
    const auto turn=clue==L::right||clue==L::circleRight;
    switch(clue) {
        case L::power:return "Hold "+thrust()+" for take-off power.";
        case L::rotate:return "Keep power on. Hold "+pitch(controls,true,inverted)+" to climb.";
        case L::level:return "Release the controls. Close in on the duck.";
        case L::holdFire:return "Hold steady while the missile locks.";
        case L::fire:return "Hold "+key(controls,Do::guns)+" to fire carrots.";
        case L::missile:return "Locked. Tap "+key(controls,Do::missile)+" to launch.";
        case L::switchTarget:return "Tap "+key(controls,Do::lock)+" for the other duck.";
        case L::crossing:return "Missiles away. Keep the wings level.";
        case L::steam:return "Release the trigger to cool the guns.";
        case L::climb:return "Climb with "+pitch(controls,true,inverted)+" to get clear.";
        case L::descend:return "Descend with "+pitch(controls,false,inverted)+" toward the water.";
        case L::circleRight: case L::circleLeft:
            return "Hold "+stick(turn)+" to turn back to the ducks.";
        case L::extend:return "Fly straight to make room for a turn.";
        case L::right: case L::left:
            return "Hold "+stick(turn)+(f.returning?" to turn north to the runway.":" to turn south first. Land heading north.");
        case L::south:return "Level the wings. Fly south past the runway first.";
        case L::release:return "Release all controls for landing assist.";
        case L::final:return "Landing assist on. Keep the controls free.";
        case L::brakes:return "Wheels down. Let the jet roll to a stop.";
        case L::goAround:return "Missed the gate. Hold "+key(controls,Do::reset)+" to retry.";
        case L::rescue:return "Rescue boat on the way.";
    }
    return {};
}

std::string guidePrompt(const ::game::Guidance& g,const sim::Encounter& f,bool metric,const Controls& controls) {
    const auto& h=f.hud;
    switch(g.cue) {
        case C::blocked:return "NO CLEAR LINE";
        case C::align:return f.stock.lock>0?"LOCK  "+integer(f.stock.lock*100)+"%":"NO LOCK";
        case C::launch:return key(controls,Do::missile)+"   LAUNCH";
        case C::pair:return key(controls,Do::lock)+"   SWITCH";
        case C::travel:return "IN FLIGHT";
        case C::turn:return "TURN "+std::string(g.angle<0?"LEFT":"RIGHT");
        case C::drop:return key(controls,Do::orange)+"   DROP";
        case C::correct:return std::string(h.crossTrack<0?"LEFT  ":"RIGHT  ")+height(std::abs(h.crossTrack),metric);
        case C::wait:return h.dropSolution?"IN  "+decimal(std::max(0.f,h.releaseIn))+" s":"HOLD";
        case C::level:return "LEVEL WINGS";
        case C::gate: case C::service: case C::escort:return "ALT  "+height(g.altitude,metric);
        case C::stay:return "REARM  "+integer(100*f.stock.rearm)+"%";
        case C::gun:return key(controls,Do::guns)+"  GUNS";
        case C::close:return "CLOSE IN";
    }
    return {};
}

std::string direction(const ::game::Guidance& guide,const sim::State& jet,const sim::Encounter& f,
                      bool inverted,const Controls& controls) {
    if(f.hud.incoming) {
        float range=missile_data::range_m;
        for(const auto& shot:f.shots)
            if(shot.active&&shot.enemy&&shot.kind==sim::Shot::missile&&shot.decoy<0)
                range=std::min(range,glm::distance(shot.position,jet.position));
        if(!f.stock.flares)return "Incoming fruit    /    Out of flares. Break away.";
        if(range>flares_data::draw_radius_m+missile_data::incoming_speed_mps*flares_data::life_s)
            return "Incoming fruit    /    "+distance(range)+"    /    Ready flares";
        return "Incoming fruit    /    "+key(controls,Do::flares)+"   Drop flares now";
    }
    if(jet.stall)return "Stall    /    Ease the nose down and add power";
    if(jet.bailed)return "Rescue boat on the way";
    const auto& h=f.hud;
    switch(guide.cue) {
        case C::blocked:return "Climb or circle east for a clear line over the lake.";
        case C::turn:
            if(f.mission==route::barges&&h.releaseIn<0)return "Circle back. Align with the barge before the drop.";
            if(f.mission==route::submarine&&route::survey(f))
                return "Circle south of the green gate. Cross heading north.";
            return "Follow the arrow to line up another pass.";
        case C::service:return "Fly beside the blimp for "+integer(juice_data::rearm_s)+" seconds to rearm.";
        case C::stay:return "Stay alongside Juice Box. Hold your height.";
        case C::travel:
            if(f.mission==route::barges)return "Orange away. Watch for the splash.";
            if(f.mission==route::submarine&&route::boss(f))return "Chambers marked. Watch for incoming fruit.";
            return "Missile away. Wait for the pop.";
        case C::pair:return "Tap "+key(controls,Do::lock)+" for the other swan.";
        case C::align:
            if(!f.stock.lock)return "Point the nose at the marked target to lock.";
            break;
        case C::launch:
            if(route::boss(f))return "Send one missile per cell as each lock completes.";
            return "Full lock. Press "+key(controls,Do::missile)+" once to launch.";
        case C::gun:return "Out of missiles. Aim at the lead dot and fire short bursts.";
        case C::correct:return "Adjust your course. Keep the drop cross on the barge.";
        case C::drop:return "Press "+key(controls,Do::orange)+" now.";
        case C::gate:
            switch(guide.height) {
                using H=::game::Guidance::Height;
                case H::climb:return "Climb with "+pitch(controls,true,inverted)+". Watch the next gate.";
                case H::descend:return "Descend with "+pitch(controls,false,inverted)+". Watch the next gate.";
                case H::release:return jet.mode==sim::Mode::easy?"Release pitch. Let the nose settle.":
                                                               "Level the nose. Watch the height window.";
                case H::hold:return "Hold this height. Follow the lead jet.";
            }
            break;
        case C::level:return "Ease out of the bank. Keep the lead centered.";
        default:break;
    }
    std::string message(route::scene(f).instruction);
    // The sheet names actions. Resolve them against the active device and
    // its bindings, including a reversed stick, instead of teaching defaults.
    const auto replace=[&](std::string_view tag,auto describe) {
        const auto at=message.find(tag);
        if(at!=std::string::npos)message.replace(at,tag.size(),describe());
    };
    replace("{missile}",[&]{return key(controls,Do::missile);});
    replace("{orange}",[&]{return key(controls,Do::orange);});
    replace("{lock}",[&]{return key(controls,Do::lock);});
    replace("{flare}",[&]{return key(controls,Do::flares);});
    replace("{down}",[&]{return pitch(controls,false,inverted);});
    replace("{up}",[&]{return pitch(controls,true,inverted);});
    return message;
}

void routePanel(Canvas& c,const ::game::Guidance& g,const sim::State& jet,const sim::Encounter& f,
                bool metric,const Controls& controls) {
    const auto center=c.center();
    const float width=std::min(c.w-2*dims::margin,dims::panel_width);
    const float left=center.x-width/2,top=dims::panel_top;
    const bool ready=g.cue==C::drop||g.cue==C::launch;
    const auto fill=ready?amber:fade(ink,.83f);
    const auto text=ready?ink:white;
    c.rect(left,top,width,dims::panel_height,fill,dims::corner);
    c.label(objective(g,f),left+13,top+9,15,ready?ink:aqua,Canvas::Align::left,.8f);
    c.centerText(guidePrompt(g,f,metric,controls),center.x,top+7,17,text,.3f);
    c.right(distance(g.range),left+width-13,top+9,15,text);
    // The moving bar communicates direction without relying on a hue change.
    const float scale=width*.5f-12;
    const auto cursor=center.x+scale*std::clamp(g.angle/dims::turn_cue_deg,-1.f,1.f);
    c.rect(center.x-scale,top+35,scale*2,1,fade(text,.36f));
    c.rect(center.x-1,top+32,2,7,text);
    c.rect(cursor-4,top+32,8,6,ready?ink:amber,1);
    if(g.offCourse||g.cue==C::turn) {
        const float angle=glm::radians(g.angle);
        const V2 dir(std::sin(angle),-std::cos(angle)),wing(dir.y,-dir.x);
        const auto at=center+dir*dims::turn_arrow_radius;
        for(float side:{-1.f,1.f}) {
            const auto tail=at-dir*14.f+wing*side*10.f;
            c.line(tail,at,8,fade(ink,.82f)); c.line(tail,at,4,amber);
        }
        c.centerText(integer(std::abs(g.angle))+"°",at.x,at.y+18,14,white,.3f,true);
    }
    if(route::survey(f)) {
        const float x=24,y=c.h-175;
        c.rect(x,y,170,116,fade(ink,.82f),6);
        c.label("WEAPONS SAFE",x+13,y+12,14,aqua,Canvas::Align::left,.9f);
        if(!g.supply) {
            const auto& gate=route::gate(f);
            const bool inside=std::abs(g.altitude-jet.position.y)<=gate.halfHeight;
            c.label("HEIGHT WINDOW",x+13,y+43,12,fog,Canvas::Align::left,1);
            c.label(integer((g.altitude-gate.halfHeight)/(metric?1:display::metres_per_ft))+" – "+
                    height(g.altitude+gate.halfHeight,metric),x+13,y+68,18,inside?white:amber);
        } else {
            c.label("REARM",x+13,y+43,12,fog,Canvas::Align::left,1);
            c.label(height(g.altitude,metric),x+13,y+68,18,white);
        }
    }
}

void messageLine(Canvas& c,float bottom,std::string_view text,Color color) {
    if(text.empty())return;
    const float maximum=c.w-2*dims::margin;
    const bool wrap=maximum<float(text.size())*8.8f;
    const float width=std::min(maximum,std::max(200.f,float(text.size())*9.f+36));
    const float height=wrap?dims::cue_height:35;
    c.rect((c.w-width)/2,bottom-height,width,height,fade(ink,.87f),dims::corner);
    if(!wrap)c.centerText(text,c.w*.5f,bottom-height+6,16,color);
    else {
        const auto split=text.rfind(' ',text.size()/2+3);
        if(split!=std::string_view::npos) {
            c.centerText(text.substr(0,split),c.w*.5f,bottom-height+3,14.5f,color);
            c.centerText(text.substr(split+1),c.w*.5f,bottom-height+24,14.5f,color);
        } else c.centerText(text,c.w*.5f,bottom-height+10,14.5f,color);
    }
}
} // namespace ui
