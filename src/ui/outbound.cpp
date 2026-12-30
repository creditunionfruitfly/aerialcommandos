#include "ui/outbound.hpp"

namespace ui {
namespace {
namespace leg=sim::outbound;
namespace v=swan_data;
namespace dims=guidance_data;
using Guide=::game::RouteGuide;
using Height=::game::Guidance::Height;
using Task=Guide::Task;
using Turn=Guide::Turn;
using Phase=leg::Phase;
using Controls=engine::input::Actions;

// The active device supplies both the glyph text and the physical axis.
// Keyboard crosses are up, left, down, right. A stick has a single name.
std::string key(const Controls& controls,Do action) {
    const auto text=controls.prompt(action).text;
    return text.empty()?"unbound":text;
}
std::string axis(const Controls& controls,Do action,bool positive) {
    const auto prompt=controls.prompt(action);
    const auto part=action==Do::throttle?unsigned(positive):
                    action==Do::roll?(positive?3u:1u):(positive?0u:2u);
    if(prompt.binding.size()>= (action==Do::throttle?2u:4u))
        return controls.text(engine::input::Binding(prompt.binding.parts[part]));
    if(prompt.text.empty())return "unbound";
    if(action==Do::throttle)return prompt.text;
    return prompt.text+(action==Do::roll?(positive?" right":" left"):(positive?" forward":" back"));
}
std::string height(float metres,bool metric) {
    return metric?integer(metres)+" m":integer(metres/display::metres_per_ft)+" ft";
}
std::string range(float metres,bool metric) {
    if(metres<display::dist_km)return height(metres,metric);
    return metric?decimal(metres/display::dist_km)+" km":decimal(metres/display::metres_per_nm)+" NM";
}
std::string heading(float bearing) {
    return std::to_string(1000+(int(std::lround(bearing))+360)%360).substr(1)+"°";
}
std::string section(const sim::Encounter& f,const Guide& g) {
    if(g.supply)return "JUICE BOX";
    const auto here=[&](std::string name) {
        return name+"  "+std::to_string(f.route.station+1)+"/"+std::to_string(leg::stations(f));
    };
    switch(f.route.phase) {
    case Phase::trail:return "CALLER";
    case Phase::tail:return here("TAIL");
    case Phase::flock:return "PATROL";
    case Phase::fork:return "CHOOSE";
    case Phase::lakes:return here("LAKES");
    case Phase::marsh:return here("MARSH");
    case Phase::city:return here("CITY");
    default:return {};
    }
}

std::string command(const Guide& g) {
    if(g.task==Task::launch)return "LAUNCH";
    if(g.power)return "ADD POWER";
    if(g.slow)return "SLOW DOWN";
    if(g.turn==Turn::left)return "BANK LEFT";
    if(g.turn==Turn::right)return "BANK RIGHT";
    if(g.turn==Turn::level)return "LEVEL WINGS";
    if(g.turn==Turn::bank)return "HOLD BANK";
    if(g.height==Height::climb)return "CLIMB";
    if(g.height==Height::descend)return "DESCEND";
    if(g.height==Height::release)return "LEVEL NOSE";
    switch(g.task) {
    case Task::wait:return "AWAY";
    case Task::lock:return "TRACK";
    case Task::gun:return "USE GUNS";
    case Task::regain:return "CLOSE IN";
    case Task::track:case Task::listen:return "LISTEN";
    case Task::stay:return "REARMING";
    default:return "HOLD "+heading(g.bearing);
    }
}

std::string advice(const Guide& g,const sim::State& jet,const sim::Encounter& f,
                   const Options& o,const Controls& controls) {
    if(f.hud.incoming||jet.stall||jet.bailed)return direction({},jet,f,o.invert,controls);
    const bool easy=jet.mode==sim::Mode::easy;
    if(g.task==Task::launch)return key(controls,Do::missile)+"    Full lock. Send one missile.";
    if(g.power)return axis(controls,Do::throttle,true)+"    Add power before the turn.";
    if(g.slow)return easy?"Release boost. Approach the blimp at cruise.":
                            axis(controls,Do::throttle,false)+"    Reduce power for the refuel.";
    if(g.turn==Turn::left||g.turn==Turn::right) {
        const bool right=g.turn==Turn::right;
        return axis(controls,Do::roll,right)+(right?"    Bank right.":"    Bank left.")+
               (easy?" Release to level.":" Pull gently as you turn.");
    }
    if(g.turn==Turn::level)return easy?"Release the turn. Let the wings level.":
        axis(controls,Do::roll,jet.bank<0)+"    Roll back to level.";
    if(g.turn==Turn::bank)return "Hold this bank. Ease the nose up to stay level.";
    if(g.height==Height::release)return easy?"Release pitch. Let the nose settle.":"Level the nose.";
    if(g.height!=Height::hold) {
        const bool climb=g.height==Height::climb;
        return axis(controls,Do::pitch,climb==o.invert)+(climb?"    Climb to ":"    Descend to ")+
               height(g.altitude,o.metric)+".";
    }
    switch(g.task) {
    case Task::regain:return axis(controls,Do::throttle,true)+"    Close the gap. The caller will circle.";
    case Task::track:return "Point at the caller until the signal fills.";
    case Task::follow:return "Stay on the caller’s tail and follow its turns.";
    case Task::lock:return "Center the aircraft for lock. "+key(controls,Do::lock)+" changes target.";
    case Task::wait:return "Missile away. Wait for the pop.";
    case Task::gun:return key(controls,Do::guns)+"    Aim at the lead dot. Fire short bursts.";
    case Task::rearm:return "Fly beside the blimp for "+integer(juice_data::rearm_s)+" seconds to rearm.";
    case Task::stay:return "Stay alongside Juice Box. Hold this height.";
    case Task::choose:return "Fly either route. "+key(controls,Do::lock)+" switches the compass.";
    case Task::listen:return "Hold steady. Let the signal fill.";
    default:
        if(g.preview)return "Keep the ring ahead. Turn after the signal fills.";
        if(f.route.phase==Phase::city)return "Follow the signal around the skyline to Lake Eola.";
        return f.route.high?"Fly high over the marsh. Keep the ring ahead.":
                            "Follow the lakes. Center the ring for extra points.";
    }
}

void compass(Canvas& c,const Guide& g,const sim::Encounter& f,bool metric) {
    const auto x=c.w*.5f;
    const float w=std::min(c.w-2*dims::margin,dims::panel_width),top=dims::panel_top;
    const bool ready=g.task==Task::launch;
    const auto text=ready?ink:white;
    c.rect(x-w/2,top,w,dims::panel_height,ready?amber:fade(ink,display::panel_alpha),dims::corner);
    c.label(section(f,g),x-w/2+13,top+9,14,ready?ink:aqua,Canvas::Align::left,.6f);
    c.centerText(command(g),x,top+7,17,text,.3f);
    c.right(range(g.distance,metric),x+w/2-13,top+9,15,text);
    const float span=w*.5f-12;
    const auto cursor=x+span*std::clamp(g.angle/dims::turn_cue_deg,-1.f,1.f);
    c.rect(x-span,top+35,span*2,1,fade(text,.36f));
    c.rect(x-1,top+32,2,7,text);
    c.rect(cursor-4,top+32,8,6,ready?ink:amber,1);
}

void marker(Canvas& c,const engine::render::Perspective& camera,const Guide& g,const sim::State& jet,
            glm::vec3 target,bool selected,std::string_view label) {
    const auto screen=camera.project(target);
    if(!screen||!screen->inside||screen->uv.y*c.h<v::route_clear_px||
       screen->uv.y*c.h>c.h-v::route_clear_px) {
        const auto delta=target-jet.position;
        const float angle=std::atan2(delta.x,-delta.z)-jet.heading;
        const V2 dir(std::sin(angle),-std::cos(angle)),wing(dir.y,-dir.x);
        const auto at=c.center()+dir*dims::turn_arrow_radius;
        for(float side:{-1.f,1.f}) {
            const auto tail=at-dir*14.f+wing*side*10.f;
            c.line(tail,at,8,fade(ink,.82f));
            c.line(tail,at,4,selected?amber:white);
        }
        if(!label.empty())c.centerText(label,at.x,at.y+16,14,white,.3f,true);
        else c.centerText(integer(std::abs(g.angle))+"°",at.x,at.y+16,14,white,.3f,true);
        return;
    }
    const V2 at=screen->uv*V2(c.w,c.h);
    const auto r=v::route_pin_px;
    c.ring(at,r,5,fade(ink,.86f),28);
    c.ring(at,r,2,selected?amber:white,28);
    if(selected) {
        for(float side:{-1.f,1.f})c.line(at+V2(r*side,0),at+V2((r+9)*side,0),3,amber);
        if(g.progress>0)c.ring(at,r-5,3,aqua,24,0,g.progress*2*std::numbers::pi_v<float>);
    }
    if(!label.empty())c.centerText(label,at.x,at.y+r+6,14,white,.2f,true);
}

void card(Canvas& c,const Guide& g,const sim::State& jet,const sim::Encounter& f,
          const Options& o,const Controls& controls) {
    const auto x=v::route_card.x,y=c.h-v::route_card.y,w=v::route_card.z;
    const float left=x+13,right=x+w-13;
    c.rect(x,y,w,v::route_card_height,fade(ink,display::panel_alpha),dims::corner);
    auto line=[&](float top,const std::string& title,const std::string& value,Color tone=white) {
        c.label(title,left,y+top,13,fog,Canvas::Align::left,.7f);
        c.right(value,right,y+top-2,15,tone);
    };
    auto bar=[&](float top,float value,Color color=aqua) {
        c.rect(left,y+top,right-left,4,ash,2);
        c.rect(left,y+top,(right-left)*value,4,color,2);
    };
    if(g.task==Task::choose) {
        line(12,"MARSH",f.route.high?"> HIGH":"HIGH",f.route.high?amber:fog);
        line(38,"LAKES",!f.route.high?"> LOW":"LOW",!f.route.high?amber:fog);
        line(66,"AIM",height(g.altitude,o.metric));
        if(o.hints)c.centerText(key(controls,Do::lock)+"    SWITCH",x+w/2,y+90,14,aqua);
    } else if(leg::patrol(f)&&!g.supply) {
        line(8,"POPPED",std::to_string(f.popped)+" / "+std::to_string(f.pilots.size()),aqua);
        line(30,"MSL  "+std::to_string(f.stock.missiles),"FLARES  "+std::to_string(f.stock.flares));
        line(53,"JUICE",integer(100*jet.juice)+"%");
        bar(73,jet.juice,amber);
        line(84,f.stock.overheated?"COOL":"HEAT",integer(100*f.stock.heat)+"%");
        bar(104,f.stock.heat,f.stock.overheated?amber:aqua);
    } else {
        const auto radius=leg::listeningRadius(f);
        if(g.task==Task::align&&g.distance>radius) {
            line(10,"LISTEN IN",range(g.distance-radius,o.metric),aqua);
            bar(31,radius/g.distance);
        } else {
            line(10,g.supply?"REFILL":"SIGNAL",integer(100*g.progress)+"%",aqua);
            bar(31,g.progress);
        }
        line(43,"AIM",height(g.altitude,o.metric));
        if(g.preview)line(67,"NEXT",std::abs(g.nextAngle)<v::route_preview_deg?"AHEAD":
                            g.nextAngle<0?"LEFT":"RIGHT",amber);
        else line(67,"COURSE",heading(g.bearing));
        if(g.centered&&g.preview)line(91,"ON LINE","+"+integer(f.route.phase==Phase::lakes?
                                         v::lake_bonus_points:v::route_bonus_points),aqua);
        else line(91,"SCORE",std::to_string(f.score));
    }
}
} // namespace

std::string outboundCommand(const Guide& g) {return command(g);}
std::string outboundAdvice(const Guide& g,const sim::State& jet,const sim::Encounter& f,
                            const Options& o,const Controls& controls) {
    return advice(g,jet,f,o,controls);
}

void outboundPanel(Canvas& c,const engine::render::Perspective& camera,const sim::State& jet,
                   const sim::Encounter& f,const Options& o,const Controls& controls) {
    const auto g=::game::outboundGuide(jet,f);
    compass(c,g,f,o.metric);
    card(c,g,jet,f,o,controls);
    if(g.task==Task::choose) {
        marker(c,camera,g,jet,f.route.alternate,false,f.route.high?"LOW LAKES":"HIGH MARSH");
        marker(c,camera,g,jet,g.mark,true,f.route.high?"HIGH MARSH":"LOW LAKES");
    } else if(!leg::patrol(f)||g.supply||std::abs(g.angle)>dims::turn_cue_deg)
        marker(c,camera,g,jet,g.mark,true,g.supply?"JUICE BOX":"");
    const bool danger=f.hud.incoming||jet.stall||jet.bailed;
    if(o.hints||danger)messageLine(c,c.h-44,advice(g,jet,f,o,controls),danger?amber:white);
}
} // namespace ui
