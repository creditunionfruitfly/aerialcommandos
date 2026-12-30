#include "ui/flight.hpp"
#include "ui/guidance.hpp"
#include "ui/outbound.hpp"
#include "wet_flight.hpp"
#include <numbers>

namespace ui {
namespace {
constexpr float tau=2*std::numbers::pi_v<float>;
std::string bearing(int degrees) {
    return std::to_string(1000+(degrees%360+360)%360).substr(1);
}
void strip(Canvas& c,float y,std::string_view text,Color color=white) {
    if(text.empty())return;
    const float w=std::min(c.w-96,std::max(250.f,float(text.size())*9.3f+45.f));
    c.rect((c.w-w)*.5f,y-6,w,35,fade(ink,.85f),5);
    c.centerText(text,c.w*.5f,y,16,color);
}
void duckSign(Canvas& c,::game::DuckHint clue) {
    using D=::game::DuckHint;
    if(clue==D::quiet)return;
    const bool found=clue==D::found;
    const auto fg=found?aqua:amber;
    const V2 at(c.w-33-display::radar_radius,c.h-57-2*display::radar_radius-30);
    c.rect(at.x-68,at.y-16,136,32,fade(ink,.93f),6);
    // A side-on rubber duck and an independent, high contrast arrow.
    const auto d=at+V2(-50,0);
    c.rect(d.x-9,d.y-2,19,10,fg,5);
    c.disc(d+V2(4,-4),6,fg);
    c.rect(d.x+7,d.y-4,6,3,white,1);
    c.disc(d+V2(5,-5),1.5f,ink);
    if(found) {
        c.label("FOUND",at.x-30,at.y-10,14,fg,Canvas::Align::left,1);
        c.line(at+V2(42,0),at+V2(46,5),2,fg);
        c.line(at+V2(46,5),at+V2(55,-5),2,fg);
        return;
    }
    const bool lateral=clue==D::left||clue==D::right;
    const V2 dir(lateral?(clue==D::left?-1.f:1.f):0.f,lateral?0.f:(clue==D::ahead?-1.f:1.f));
    const V2 head=at+V2(49,0)+dir*8.f,wing(-dir.y,dir.x);
    c.line(head-dir*16.f,head,2,white);
    for(float k:{-1.f,1.f})c.line(head-dir*6.f+wing*6.f*k,head,2,white);
    c.label(lateral?(clue==D::left?"LEFT":"RIGHT"):(clue==D::ahead?"AHEAD":"BEHIND"),
            at.x-30,at.y-10,14,white,Canvas::Align::left,1);
}
void photoLight(Canvas& c,const Menu& menu) {
    const auto& p=menu.photo;
    const auto& options=menu.options;
    const bool enabled=p.canChoose(options.samples(),options.upscale);
    const float width=std::clamp(c.w*.38f,390.f,475.f);
    const float x=c.w-width-24;
    c.rect(x,22,width,92,fade(ink,.88f),6);
    c.label(p.drawn?"DXR 1.1":"RASTER",x+15,32,15,amber,Canvas::Align::left,2);
    const auto legend=enabled?(options.photos.trace?"T    Path Traced    On":"T    Path Traced    Off"):
                               "Path Traced unavailable";
    c.right(legend,c.w-39,32,15,enabled?white:fog);
    if(!enabled) {
        std::string explanation(p.restriction(options.samples(),options.upscale));
        // Keep the device limitation and the suggested action on separate lines.
        const auto sentence=explanation.find(". ");
        if(sentence!=std::string::npos)explanation[sentence+1]='\n';
        c.label(explanation,x+15,58,15,fog,Canvas::Align::left,0,false,width-30);
    } else if(!p.failure.empty()) {
        c.label(p.failure,x+15,58,15,amber,Canvas::Align::left,0,false,width-30);
    } else if(!options.photos.trace) {
        c.label("Press T to trace the light in this still.",x+15,62,16,white);
    } else if(!p.drawn) {
        c.label(p.requested.enabled?p.reason:"Preparing the first sample",x+15,62,16,aqua);
    } else {
        c.label(std::to_string(p.samples)+" samples    /    "+std::to_string(p.bounces)+" bounces",x+15,61,16,white);
        c.right(options.photos.denoise?"N   Filter on":"N   Filter off",c.w-39,61,15,aqua);
        c.rect(x+15,94,width-30,4,ash,2);
        c.rect(x+15,94,(width-30)*p.progress(),4,aqua,2);
    }
}
void photo(Canvas& c,const Views& views,const Menu& menu) {
    if(views.hide||views.snap)return;
    photoLight(c,menu);
    const auto& lens=views.glass();
    c.rect(24,22,288,92,fade(ink,.88f),6);
    c.label("PHOTO MODE",39,32,15,amber,Canvas::Align::left,2);
    c.label(integer(lens.focal)+" mm   /   f "+decimal(lens.stop)+"   /   "+integer(lens.shutter)+" deg",39,56,18);
    c.label("Focus   "+decimal(views.focus)+" m",39,83,15,aqua);
    c.rect(0,c.h-75,c.w,75,fade(ink,.85f));
    c.centerText("WASD   Move     Q E   Height     Mouse   Aim     [ ]   Roll     - +   Zoom     H   Hide",c.w*.5f,c.h-65,16);
    const auto take=menu.photo.captureReady()?"Enter   Take photo":"Preparing light";
    c.centerText(std::string("J L   Focus     I K   Iris     U O   Shutter     ")+take+"     P   Fly",c.w*.5f,c.h-37,16,amber);
}
std::string_view tip(const sim::State& jet,const sim::Encounter& f) {
    if(jet.bailed)return "Rescue boat on the way";
    if(f.hud.incoming)return "Incoming fruit    /    F   Drop flares";
    if(jet.intake>0&&jet.flapJam>0)return "Sticky flaps and intake    /    Fly beside Juice Box to rinse";
    if(jet.intake>0)return "Sticky intake    /    Power reduced";
    if(jet.flapJam>0)return "Sticky flaps    /    Reduced travel";
    if(f.stock.rearm>0)return "Stay alongside Juice Box to rinse and rearm";
    if(jet.stall)return "Stall    /    Ease the nose down and add power";
    if(jet.landed)return "Wheels down    /    Hold B and X to stop";
    if(jet.landing)return wet_copy::easy_final;
    if(f.campaign) {
        switch(f.beat) {
            case sim::Beat::departure:return wet_copy::departure;
            case sim::Beat::range:return wet_copy::range;
            case sim::Beat::parade:return wet_copy::parade;
            case sim::Beat::approach:
                if(!f.returning||jet.mode!=sim::Mode::sim)return wet_copy::approach;
                if(jet.gear>0&&jet.flaps>0)return "Gear and flaps down. Track the runway and ease the nose up to land.";
                return wet_copy::sim_final;
        }
    }
    if(jet.grounded)return wet_copy::departure;
    if(float(jet.ticks)*sim::tick>display::tip_s)return {};
    if(f.sparring)return "T   Target    /    Space   Guns    /    V   Missile    /    G   Orange";
    if(jet.gear>0 && jet.mode==sim::Mode::sim)return wet_copy::sim_final;
    return "W S   Pitch     A D   Bank     Shift   Power     X   Slow down     Z   Camera";
}
}

void FlightHud::instruments(Canvas& c,const sim::State& jet,bool metric) const {
    const auto mx=c.w*.5f;
    const float hdg=glm::degrees(jet.heading);
    const auto center=int(std::lround(hdg));
    c.rect(mx-164,21,328,35,fade(ink,.67f),6);
    for(int i=center-30;i<=center+30;++i)if(i%5==0) {
        const auto x=mx+5.1f*(float(i)-hdg);
        if(std::abs(mx-x)<32)continue;
        c.rect(x,24,1,i%15==0?9.f:5.f,fog);
        if(i%15==0)c.centerText(bearing(i),x,34,12,white,1);
    }
    c.rect(mx-30,18,60,40,ink,4);
    c.centerText(bearing(center),mx,23,21,white,1);
    c.rect(mx-4,52,8,8,amber,1,.785f);
    const auto block=[&](float x,std::string_view title,float n,std::string_view unit) {
        c.rect(x,21,165,82,fade(ink,.8f),6);
        c.label(title,x+14,30,12,fog,Canvas::Align::left,1.7f);
        c.label(integer(n),x+13,45,34,white);
        c.right(unit,x+151,66,14,aqua);
    };
    block(24,"AIRSPEED",metric?jet.speed:jet.speed*display::seconds_per_hour/display::metres_per_nm,metric?"m/s":"KT");
    block(c.w-189,"ALTITUDE",metric?jet.position.y:jet.position.y/display::metres_per_ft,metric?"m":"FT");
    c.rect(24,109,165,35,fade(ink,.79f),5);
    c.label("THR",37,117,13,white,Canvas::Align::left,.8f);
    c.rect(74,124,60,6,ash,2);
    c.rect(74,124,60*std::clamp(jet.throttle,0.f,1.f),6,jet.throttle>display::throttle_warning?amber:aqua,2);
    c.right(integer(100*jet.throttle)+"%",179,116,14,white);
    c.rect(c.w-189,109,165,35,fade(ink,.79f),5);
    c.label(jet.mode==sim::Mode::easy?"EASY":"SIM",c.w-174,116,14,amber,Canvas::Align::left,1.5f);
    c.right(decimal(jet.load)+" G",c.w-37,116,15);
    if(jet.gear>0||jet.flaps>0||jet.airbrake>0||jet.trim!=0) {
        const std::string levers=std::string(jet.gear>.5f?"GEAR   ":"")+(jet.flaps>0?"FLAPS "+integer(100*jet.flaps)+"%   ":"")+
            (jet.airbrake>0?"BRAKE   ":"")+(jet.trim!=0?"TRIM "+decimal(jet.trim):"");
        c.right(levers,c.w-27,152,14,white,0,true);
    }
}

void FlightHud::radar(Canvas& c,const sim::State& jet,const sim::Encounter& f,glm::vec3 beacon) const {
    const float r=display::radar_radius;
    const V2 p{c.w-33-r,c.h-57-r};
    c.disc(p,r+5,fade(ink,.78f));
    c.ring(p,r,1,fade(aqua,.6f)); c.ring(p,r*.5f,1,fade(fog,.4f));
    c.rect(p.x-r,p.y,2*r,1,fade(fog,.4f));
    c.rect(p.x,p.y-r,1,2*r,fade(fog,.4f));
    const auto project=[&](glm::vec3 at) {
        const V2 d{at.x-jet.position.x,at.z-jet.position.z};
        const float cs=std::cos(jet.heading), sn=std::sin(jet.heading);
        return p+V2(cs*d.x+sn*d.y,cs*d.y-sn*d.x)*(r-4)/std::max(glm::length(d),display::radar_m);
    };
    for(int i=0;i<int(f.vessels.size());++i) {
        const auto& v=f.vessels[std::size_t(i)];
        if(!v.active||v.flat||v.hidden)continue;
        const auto q=project(v.position);
        c.disc(q,3,amber);
        if(i==f.hud.target)c.ring(q,6,1.5f,white,12);
    }
    if(f.tanker) {
        const auto t=project(f.juiceBox);
        c.rect(t.x-3,t.y-3,6,6,aqua);
    }
    if(waypoint||f.campaign) {
        const auto t=project(beacon);
        c.rect(t.x-3,t.y-3,6,6,white,0,.785f);
    }
    c.line(p-V2(0,7),p+V2(-4,4),2,white); c.line(p-V2(0,7),p+V2(4,4),2,white);
}

void FlightHud::sights(Canvas& c,const engine::render::Perspective& camera,const sim::State& jet,
                       const sim::Encounter& f,glm::vec3 beacon,bool marker) const {
    const auto xy=[&](glm::vec3 point)->std::optional<V2> {
        const auto screen=camera.project(point);
        if(screen&&screen->inside)return screen->uv*V2(c.w,c.h);
        return {};
    };
    if(marker) {
        const float km=glm::distance(beacon,jet.position)/display::dist_km;
        if(const auto aim=xy(beacon);aim && aim->y>85 && aim->y<c.h-134) {
            c.rect(aim->x-8,aim->y-8,16,16,ink,1,.785f);
            c.rect(aim->x-6,aim->y-6,12,12,amber,1,.785f);
            c.centerText(decimal(km)+" km",aim->x,aim->y+14,15,white,0,true);
        } else {
            const auto d=beacon-jet.position;
            const auto t=std::atan2(d.x,-d.z)-jet.heading;
            const V2 pos=c.center()+V2(std::sin(t),-std::cos(t))*174.f;
            c.rect(pos.x-12,pos.y-4,24,8,fade(ink,.85f),2,t);
            c.rect(pos.x-8,pos.y-2,16,4,amber,1,t);
            c.centerText(decimal(km)+" km",pos.x,pos.y+11,15,white,0,true);
        }
    }
    if(!sim::campaign::armed(f))return;
    if(auto ret=xy(jet.position+sim::forward(jet.heading,jet.pitch)*display::reticle_m)) {
        c.disc(*ret,2,white);
        c.ring(*ret,13,1.4f,white,24);
        for(float side:{-1.f,1.f}) c.line(*ret+V2(13*side,0),*ret+V2(25*side,0),2,white);
    }
    if(f.hud.target>=0) {
        if(const auto aim=xy(f.hud.aim)) {
            const bool ready=f.stock.lock>=1;
            const auto tone=ready?amber:aqua;
            auto radius=display::lock_min;
            const auto& vessel=f.vessels[std::size_t(f.hud.target)];
            if(f.hud.chamber>=0 && f.hud.chamber<vessel.chambers) {
                const auto metres=sim::radius(vessel.hull[std::size_t(f.hud.chamber)]);
                for(const auto unit:{glm::vec3(1,0,0),glm::vec3(0,1,0),glm::vec3(0,0,1)})
                    if(const auto rim=xy(f.hud.aim+unit*metres))
                        radius=std::max(radius,glm::distance(*aim,*rim)*display::lock_scale);
            }
            radius=std::min(radius,display::lock_max);
            const bool drop=f.mission==sim::campaign::barges;
            for(int quarter=0;quarter<4;++quarter) {
                const float from=tau*(float(quarter)+display::lock_gap)*.25f;
                const float to=tau*(float(quarter)+display::locked_arc)*.25f;
                c.ring(*aim,radius,display::lock_stroke*2,fade(ink,display::aim_shadow),16,from,to);
                const auto progress=drop?to:std::min(to,tau*f.stock.lock);
                if(progress>from)c.ring(*aim,radius,display::lock_stroke,drop&&f.hud.inBasket?amber:tone,16,from,progress);
            }
            c.centerText(std::string(ready?"LOCK  ":"")+integer(f.hud.distance)+" m",aim->x,
                         aim->y-radius-display::lock_margin,15,white,.5f,true);
        }
        if(f.hud.hasLead) if(const auto lead=xy(f.hud.lead)) {
            c.ring(*lead,display::lead_marker,2,white,16);
            c.disc(*lead,2,amber);
        }
    }
    if(f.hud.hasImpact) if(const auto impact=xy(f.hud.impact)) {
        c.ring(*impact,12,2,aqua,24);
        c.line(*impact-V2(5,0),*impact+V2(5,0),2,aqua);
        c.line(*impact-V2(0,5),*impact+V2(0,5),2,aqua);
    }
}

void FlightHud::draw(Canvas& c,const engine::render::Perspective& camera,const sim::State& jet,
                     const sim::Encounter& f,glm::vec3 origin,const Menu& menu,const Views& views,
                     const ::game::Saves& saves,std::string_view actions,const engine::input::Actions& controls) {
    if(views.photo){photo(c,views,menu);return;}
    const bool armed=sim::campaign::armed(f);
    const bool mission=f.mission>=sim::campaign::swans;
    const bool outbound=sim::outbound::guided(f);
    const auto guide=mission&&!outbound?::game::guidance(jet,f) : ::game::Guidance{};
    if(armed&&jet.canopy>0&&!menu.options.steady) {
        // Keep the horizon, gun sight, captions and instruments readable.
        const float alpha=display::splatter_opacity*jet.canopy;
        const auto side=f.impacts%2?-1.f:1.f;
        for(int i=0;i<int(display::splats);++i) {
            const float phase=tau*float(i)/display::splats;
            const float r=display::splatter_radius*(1+std::sin(phase))*.5f+2;
            const V2 at{c.w*(.5f+side*(.31f+std::cos(phase)*.105f)),
                        c.h*(.41f+display::splatter_arc*std::sin(phase*2))+display::splatter_slide*(1-jet.canopy)};
            c.disc(at,r,{display::splash_tint,alpha});
            c.disc(at-V2(r*.27f,r*.44f),r*.19f,{display::splatter_highlight,alpha});
        }
    }
    const bool marker=mission?guide.supply:f.campaign?f.beat!=sim::Beat::departure&&f.hud.target<0:waypoint;
    const auto& place=::world::places()[std::size_t(menu.destination)];
    const auto beacon=outbound?::game::outboundGuide(jet,f).mark:
                      mission?guide.mark:f.campaign?f.hud.waypoint:place.position-origin;
    if(!views.cameras.live(flight_camera::View::portrait))sights(c,camera,jet,f,beacon,!outbound&&marker);
    instruments(c,jet,menu.options.metric);
    if(armed||mission||waypoint)radar(c,jet,f,beacon);
    if(!outbound&&mission)routePanel(c,guide,jet,f,menu.options.metric,controls);
    if(!outbound&&menu.options.hints&&f.campaign)duckSign(c,::game::duckHint(jet,f));
    if(outbound)outboundPanel(c,camera,jet,f,menu.options,controls);
    else if(f.mission==sim::campaign::swans||f.mission==sim::campaign::barges) {
        const bool missiles=f.mission==sim::campaign::swans;
        const int available=missiles?f.stock.missiles:f.stock.oranges;
        c.rect(24,c.h-177,178,119,fade(ink,.82f),6);
        c.label(missiles?"MISSILES":"ORANGES",37,c.h-163,14,aqua,Canvas::Align::left,1.2f);
        c.right(std::to_string(available),188,c.h-170,21,white);
        c.label("CLEARED",37,c.h-127,14,fog,Canvas::Align::left,1.2f);
        c.right(std::to_string(f.popped)+" / "+std::to_string(guide.total),188,c.h-129,16,white);
        c.label("SCORE",37,c.h-93,14,fog,Canvas::Align::left,1.2f);
        c.right(std::to_string(f.score),188,c.h-95,16,white);
    } else if(armed) {
        c.rect(24,c.h-177,178,119,fade(ink,.82f),6);
        c.label("MSL   "+std::to_string(f.stock.missiles)+"    ORG   "+std::to_string(f.stock.oranges),37,c.h-169,17,white);
        c.label("FLARES   "+std::to_string(f.stock.flares),37,c.h-143,14,aqua);
        for(int i=0;i<2;++i) {
            const auto value=i?f.stock.heat:jet.juice;
            const auto y=c.h-108+float(i)*23;
            c.label(i?(f.stock.overheated?"COOL":"HEAT"):"JUICE",37,y-10,13,fog);
            c.rect(93,y-3,95,6,ash,2);
            c.rect(93,y-3,95*value,6,amber,2);
        }
        if(!mission)c.centerText("SCORE   "+std::to_string(f.score),c.w*.5f,74,14,white,1.2f,true);
    } else if(waypoint)c.centerText(place.name,c.w*.5f,78,16,amber,1,true);
    const bool tipOn=menu.options.hints||jet.stall||jet.bailed||f.hud.incoming;
    if(mission) {
        if(!outbound&&tipOn)messageLine(c,c.h-44,ui::direction(guide,jet,f,menu.options.invert,controls),f.hud.incoming?amber:white);
        if(menu.options.captions)messageLine(c,c.h-100,caption,aqua);
    } else if(f.campaign&&jet.mode==sim::Mode::easy) {
        if(tipOn)messageLine(c,c.h-44,trainingAdvice(jet,f,origin,menu.options.invert,controls),white);
        if(menu.options.captions)messageLine(c,c.h-100,caption,aqua);
    } else {
        if(tipOn)strip(c,c.h-91,tip(jet,f));
        if(menu.options.captions)strip(c,c.h-139,caption,aqua);
    }
    const float noticeY=mission?131.f:116.f;
    const auto warn=mission?sim::campaign::plan(f.mission).warning:wet_flight::edge_warning_m;
    if((armed||mission)&&sim::campaign::margin(f,jet.position+origin)<warn)
        strip(c,noticeY,mission?"Course boundary    /    Turn back toward the marker":
                               "Training boundary    /    Turn back toward Fort Loofah",amber);
    else if(noticeLeft>0)strip(c,noticeY,notice,amber);
    else if(saves.notice>0)strip(c,noticeY,saves.note,aqua);
    c.rect(0,c.h-36,c.w,36,fade(ink,.75f));
    c.label(f.campaign?sim::campaign::name(f.mission).label:f.sparring?"PRACTICE RANGE":"FREE FLIGHT",
            24,c.h-28,13,amber,Canvas::Align::left,1.2f);
    std::string center=actions.empty()?(f.campaign||f.sparring?"P    Photo      /      ESC    Pause":"M    Chart      /      P    Photo      /      ESC    Pause"):std::string(actions);
    if(mission&&actions.empty()) {
        const int seconds=int(std::ceil(f.secondsLeft));
        center=std::to_string(seconds/60)+(seconds%60<10?":0":":")+std::to_string(seconds%60)+
            (c.w>1000?"     /     P   Photo     /     ESC   Pause":"     /     ESC   Pause");
    }
    if(mission&&float(center.size())*8>c.w-510)center=center.substr(0,std::size_t((c.w-510)/8)-3)+"...";
    c.centerText(center,c.w*.5f,c.h-28,14,white,.4f);
    c.right("BUILD    "+std::string(GAME_COMMIT).substr(0,std::size_t(display::build_digits)),c.w-24,c.h-28,13,fog,.5f);
    if(board)strip(c,185,std::string(Options::plane(jet.jet))+"     /     COMMANDO      •      "+
                   std::to_string(f.popped)+" popped      •      "+std::to_string(f.hits)+" hits");
}
} // namespace ui
