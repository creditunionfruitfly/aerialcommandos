#include "ui/outbound.hpp"

namespace ui {
namespace {
namespace leg=sim::outbound;
namespace v=swan_data;
namespace cargo=tide_data;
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
    case Phase::sweep:return here("SWEEP");
    case Phase::outer:return "OUTER PAIR";
    case Phase::breakAway:return "RUNNER";
    case Phase::lines:return "PICK LINE";
    case Phase::wide:return "WIDE";
    case Phase::tight:return "TIGHT";
    case Phase::inlet:return here("COAST");
    case Phase::bay:return here("BAY");
    case Phase::arrived:return "CHANNEL";
    case Phase::form:return "FORM UP";
    case Phase::bank:return here("BANK");
    case Phase::display:return "DISPLAY";
    case Phase::highPass:return here("HIGH");
    case Phase::lowPass:return here("LOW");
    case Phase::join:return here("ARC");
    case Phase::trim:return here("DESCENT");
    case Phase::search:return here("SONAR");
    case Phase::echoFork:return "CONTACTS";
    case Phase::north:return "NORTH";
    case Phase::south:return "SOUTH";
    case Phase::raceNorth:case Phase::raceSouth:return here("SCOUTS");
    case Phase::wakeNorth:case Phase::wakeSouth:return here("WAKE");
    case Phase::deep:return here("DEEP");
    default:return {};
    }
}

std::string command(const Guide& g) {
    if(g.task==Task::launch)return "LAUNCH";
    if(g.task==Task::flare)return "FLARES";
    if(g.task==Task::drop)return "DROP";
    if(g.task==Task::fall)return "AWAY";
    if(g.task==Task::extend)return "FLY CLEAR";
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
    case Task::lineUp:return g.centered?"ON LINE":"LINE UP";
    case Task::sweep:return "FIND WAKES";
    case Task::formation:return g.centered?"ON WING":"FORM UP";
    case Task::trim:return "HOLD LINE";
    case Task::ping:return g.centered?"SCANNING":"FOLLOW PING";
    default:return "HOLD "+heading(g.bearing);
    }
}

std::string advice(const Guide& g,const sim::State& jet,const sim::Encounter& f,
                   const Options& o,const Controls& controls) {
    if(f.hud.incoming||jet.stall||jet.bailed)return direction({},jet,f,o.invert,controls);
    const bool easy=jet.mode==sim::Mode::easy;
    if(g.task==Task::launch)return key(controls,Do::missile)+"    Full lock. Send one missile.";
    if(g.task==Task::drop)return key(controls,Do::orange)+"    Drop one orange now.";
    if(g.task==Task::fall)return "Orange away. Hold steady for the splash.";
    if(g.task==Task::extend)return "Fly clear. Wait for the turn cue to try another pass.";
    if(g.power)return axis(controls,Do::throttle,true)+"    Add power before the turn.";
    if(g.slow)return easy?"Release boost. Approach the blimp at cruise.":
                            axis(controls,Do::throttle,false)+"    Reduce power for the refuel.";
    if(g.turn==Turn::left||g.turn==Turn::right) {
        const bool right=g.turn==Turn::right;
        if(g.fine)return axis(controls,Do::roll,right)+(right?"    Fine bank right.":"    Fine bank left.")+
                         " Release to level.";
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
    case Task::follow:return "Stay on the caller's tail and follow its turns.";
    case Task::lock:
        return std::string(leg::boats(f)?"Center the Peelboat. ":"Center the aircraft for lock. ")+
            key(controls,Do::lock)+" changes target.";
    case Task::wait:return "Missile away. Wait for the pop.";
    case Task::gun:return key(controls,Do::guns)+"    Aim at the lead dot. Fire short bursts.";
    case Task::rearm:return "Fly beside the blimp for "+integer(juice_data::rearm_s)+" seconds to rearm.";
    case Task::stay:return "Stay alongside Juice Box. Hold this height.";
    case Task::choose:
        if(f.mission==sim::campaign::submarine)
            return "Choose either echo. "+key(controls,Do::lock)+" switches the compass.";
        if(f.mission==sim::campaign::barges)
            return "Fly either line. "+key(controls,Do::lock)+" switches the compass.";
        return "Fly either route. "+key(controls,Do::lock)+" switches the compass.";
    case Task::sweep:
        if(f.route.station+1==leg::stations(f))return "Two wakes on the scope. Fly to the last marker.";
        return "Climb above "+height(cargo::sweep_floor_m,o.metric)+" and cross each sweep marker.";
    case Task::coast:
        if(f.route.phase==Phase::wide)return "Round the outer marker to line up both decks.";
        if(f.route.phase==Phase::inlet)return "Racks safe. Follow the coast markers into the bay.";
        return "Swing north to line up with the channel.";
    case Task::lineUp:
        if(f.hud.dropSolution&&f.hud.releaseIn<=cargo::drop_warning_s)
            return "Keep the cross on the deck. Press "+key(controls,Do::orange)+" at DROP.";
        if(f.route.phase==Phase::breakAway)return "One slipped south. Lead the moving deck.";
        if(f.route.phase==Phase::tight)return "Low and level. Turn for the next deck after the pop.";
        return "Lead the moving deck. "+key(controls,Do::lock)+" changes target.";
    case Task::listen:return "Hold steady. Let the signal fill.";
    case Task::formation:
        if(f.route.heard)return "Stay with Satsuma. Watch for the next turn.";
        if(f.route.phase==Phase::lowPass)return "Skim the low markers. Level off to earn the bonus.";
        return "Match Satsuma's height. Keep the lead centered.";
    case Task::bank:
        return "Finish the turn with wings level. Follow Satsuma.";
    case Task::trim:
        return "Make small corrections. Keep the lead centered.";
    case Task::ping:
        if(g.centered)return "Keep the wings steady until the pulse fills.";
        if(f.route.phase==Phase::deep)return "Deep return. Swing north with the trail.";
        if(f.route.phase==Phase::wakeNorth||f.route.phase==Phase::wakeSouth)
            return "The wake is moving. Cross the ring with wings level.";
        return "Fly over each green return. Hold the marked height.";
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
    const bool ready=g.task==Task::launch||g.task==Task::drop||g.task==Task::flare;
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
    if(g.task==Task::choose&&f.mission==sim::campaign::submarine) {
        line(7,f.route.high?"> NORTH":"NORTH","HIGH",f.route.high?amber:fog);
        c.label("Slower scouts",left,y+25,14,white);
        line(49,!f.route.high?"> SOUTH":"SOUTH","LOW",!f.route.high?amber:fog);
        c.label("Fast boats   +"+integer(peel_data::south_bonus),left,y+67,14,white);
        if(o.hints)c.centerText(key(controls,Do::lock)+"    SWITCH",x+w/2,y+91,14,aqua);
    } else if(g.task==Task::ping) {
        const auto reach=sim::gulf::reach(f);
        if(g.distance>reach)line(9,"SCAN IN",range(g.distance-reach,o.metric),aqua);
        else line(9,"PULSE",integer(100*g.progress)+"%",aqua);
        bar(29,g.progress);
        line(41,"AIM",height(g.altitude,o.metric));
        if(g.preview&&f.route.phase==Phase::search&&f.route.station+1==leg::stations(f))
            line(66,"NEXT","CHOICE",amber);
        else if(g.preview)line(66,"NEXT",std::abs(g.nextAngle)<v::route_preview_deg?"AHEAD":
                                 g.nextAngle<0?"LEFT":"RIGHT",amber);
        else line(66,"COURSE",heading(g.bearing));
        line(89,"WINGS",g.centered?"STEADY":"LEVEL",g.centered?aqua:white);
    } else if(leg::boats(f)&&!g.supply) {
        line(8,"SCOUTS",std::to_string(f.popped)+" / "+std::to_string(sim::gulf::scoutCount()),aqua);
        line(30,"MSL  "+std::to_string(f.stock.missiles),"FLARES  "+std::to_string(f.stock.flares));
        line(53,"JUICE",integer(100*jet.juice)+"%");
        bar(73,jet.juice,amber);
        line(84,"LOCK",integer(100*g.progress)+"%");
        bar(104,g.progress);
    } else if(g.task==Task::choose&&f.mission==sim::campaign::precision) {
        line(7,f.route.high?"> HIGH":"HIGH","PANORAMA",f.route.high?amber:fog);
        c.label("Wide turns inland",left,y+25,14,white);
        line(49,!f.route.high?"> LOW":"LOW","WEAVE",!f.route.high?amber:fog);
        c.label("Tight turns   +"+integer(needle_data::weave_points),left,y+67,14,white);
        if(o.hints)c.centerText(key(controls,Do::lock)+"    SWITCH",x+w/2,y+91,14,aqua);
    } else if(f.mission==sim::campaign::precision) {
        const auto points=sim::coast::points(f);
        line(9,g.task==Task::bank?"BANK":"ON WING",
             f.route.heard?"+"+std::to_string(points):integer(100*g.progress)+"%",f.route.heard?aqua:amber);
        bar(30,g.progress);
        line(41,"AIM",height(g.altitude,o.metric));
        if(g.preview&&f.route.phase==Phase::bank&&f.route.station+1==leg::stations(f))
            line(66,"NEXT","CHOICE",amber);
        else if(g.preview)line(66,"NEXT",std::abs(g.nextAngle)<v::route_preview_deg?"AHEAD":
                                 g.nextAngle<0?"LEFT":"RIGHT",amber);
        else line(66,"COURSE",heading(g.bearing));
        if(g.fine)line(89,"ASSIST","FINE BANK",aqua);
        else line(89,"SCORE",std::to_string(f.score));
    } else if(g.task==Task::choose&&f.mission==sim::campaign::barges) {
        line(7,f.route.high?"> WIDE":"WIDE","HIGH",f.route.high?amber:fog);
        c.label("Long, straight pass",left,y+25,14,white);
        line(49,!f.route.high?"> TIGHT":"TIGHT","LOW",!f.route.high?amber:fog);
        c.label("Sharp turn   +"+integer(cargo::line_bonus),left,y+67,14,white);
        if(o.hints)c.centerText(key(controls,Do::lock)+"    SWITCH",x+w/2,y+91,14,aqua);
    } else if(g.task==Task::sweep) {
        const auto to=f.vessels.front().position-jet.position;
        if(f.route.station+1==leg::stations(f))line(10,"WAKES","TWO",aqua);
        else if(f.route.station)line(10,"BEARING",heading(glm::degrees(std::atan2(to.x,-to.z))),aqua);
        else line(10,"WAKES","SCAN",aqua);
        line(35,"AIM",height(g.altitude,o.metric));
        line(60,"MIN",height(cargo::sweep_floor_m,o.metric));
        const auto radius=std::min(cargo::sweep_max_m,jet.position.y*cargo::sweep_reach);
        line(86,"REACH",jet.position.y<cargo::sweep_floor_m?"CLIMB":range(radius,o.metric),amber);
    } else if(g.task==Task::coast) {
        line(10,"RACKS","SAFE",aqua);
        line(35,"AIM",height(g.altitude,o.metric));
        line(60,"COURSE",heading(g.bearing));
        if(g.preview)line(86,"NEXT",std::abs(g.nextAngle)<v::route_preview_deg?"AHEAD":
                            g.nextAngle<0?"LEFT":"RIGHT",amber);
        else line(86,"SCORE",std::to_string(f.score));
    } else if(f.mission==sim::campaign::barges&&!g.supply) {
        line(10,"ORANGES",std::to_string(f.stock.oranges),aqua);
        line(35,"AIM",height(g.altitude,o.metric));
        if(g.task==Task::lineUp&&f.hud.dropSolution) {
            const auto cross=f.hud.crossTrack;
            if(g.centered)line(60,"LINE","READY",aqua);
            else line(60,cross<0?"LEFT":"RIGHT",range(std::abs(cross),o.metric),amber);
            line(86,"DROP IN",decimal(std::max(0.f,f.hud.releaseIn))+" s");
        } else {
            line(60,"POPPED",std::to_string(f.popped));
            line(86,"SCORE",std::to_string(f.score));
        }
    } else if(g.task==Task::choose) {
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

void releaseCue(Canvas& c,const Guide& g,const sim::Encounter& f,const Options& o,const Controls& controls) {
    const bool now=g.task==Task::drop;
    const auto& h=f.hud;
    if(!now&&(g.task!=Task::lineUp||!h.dropSolution||h.releaseIn>cargo::drop_warning_s||h.releaseIn<0))return;
    const float w=cargo::drop_panel.x,top=c.h-cargo::drop_panel.y,x=(c.w-w)/2;
    const float progress=now?1.f:1-h.releaseIn/cargo::drop_warning_s;
    const std::string action=o.hints?key(controls,Do::orange)+"    ":"";
    const auto title=now?action+"DROP NOW":"DROP IN    "+decimal(h.releaseIn)+" s";
    c.rect(x,top,w,cargo::drop_panel.z,fade(ink,.9f),dims::corner);
    c.centerText(title,c.w/2,top+5,17,now?amber:white,.5f);
    c.rect(x,top+cargo::drop_panel.z-4,w*progress,4,now?amber:aqua,2);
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
    if(f.mission==sim::campaign::barges)releaseCue(c,g,f,o,controls);
    if(g.task==Task::choose) {
        const bool shipping=f.mission==sim::campaign::barges;
        const bool display=f.mission==sim::campaign::precision;
        const bool sonar=leg::sonar(f);
        const auto high=sonar?"NORTH / HIGH":display?"HIGH / INLAND":shipping?"WIDE / HIGH":"HIGH MARSH";
        const auto low=sonar?"SOUTH / LOW":display?"LOW / WEAVE":shipping?"TIGHT / LOW":"LOW LAKES";
        marker(c,camera,g,jet,f.route.alternate,false,f.route.high?low:high);
        marker(c,camera,g,jet,g.mark,true,f.route.high?high:low);
    } else if(!sim::campaign::armed(f)||g.supply||std::abs(g.angle)>dims::turn_cue_deg)
        marker(c,camera,g,jet,g.mark,true,g.supply?"JUICE BOX":"");
    const bool danger=f.hud.incoming||jet.stall||jet.bailed;
    if(o.hints||danger)messageLine(c,c.h-44,advice(g,jet,f,o,controls),danger?amber:white);
}
} // namespace ui
