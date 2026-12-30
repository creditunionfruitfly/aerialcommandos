#include "outbound.hpp"

namespace {
using namespace route_rehearsal;

bool safe(const Sortie& r) {
    const auto& f=r.f;
    if(!f.campaign||route::armed(f)||!route::survey(f)||f.hud.target>=0||r.jet.bailed||
       f.tanker||f.popped||f.hits||f.stock.missiles||f.stock.oranges||f.stock.flares||
       f.stock.rounds||f.hud.incoming||f.bottle.visible||f.bottle.running)return false;
    if(std::ranges::any_of(f.shots,[](const auto& shot){return shot.active;}))return false;
    const auto& lead=f.vessels.front();
    return lead.active&&lead.kind==Kind::guide&&lead.hidden;
}

bool retry(const Profile& p,bool low) {
    const Fix start(p);
    Sortie r(p,true);
    const auto& f=r.f;
    if(Fix(f)!=start||f.clean||f.score!=p.points||f.secret!=p.found||!safe(r))return false;
    RoutePilot pilot(r,low,usual);
    for(int i=0;i<play::ticks(160)&&start==Fix(f)&&f.result==Result::flying;++i) {
        const auto hands=pilot.inputs(r);
        r.advance(hands.axis,hands.press);
        if(!safe(r))return false;
    }
    if(f.result==Result::won)return !(f.medals&2);
    if(f.result==Result::flying&&Fix(f)!=start)return true;
    std::fprintf(stderr,"Stalled on display %d, marker %d, wave %d, reason %d\n",
                 p.section,p.station,p.beat,int(f.reason));
    return false;
}

bool full(world::Stream* tiles,Mode mode,Jet type,bool low,int delay) {
    auto p=promoted(route::precision,mode,type);
    if(p.mission!=route::precision||!p.briefPending||p.entry(route::precision)!=game::LogEntry::resume)return false;
    p.briefPending=false;
    Sortie r(p,true);
    const auto& f=r.f;
    if(f.route.phase!=Phase::form||!safe(r))return false;
    RoutePilot pilot(r,low,delay);
    bool panorama=false,weave=false,protectedSpan=false;
    int calls=0,bonuses=0;
    std::vector<Profile> saved;
    for(int i=0;i<play::ticks(needle_data::route_limit_s)&&f.result==Result::flying;++i) {
        const auto pos=r.jet.position+r.origin;
        if(tiles&&i%(10*hz)==0)world::test::settle(*tiles,world::projected(pos,world::fort()));
        const auto before=Fix(f);
        const auto phase=f.route.phase;
        const auto clock=f.secondsLeft;
        const auto lead=f.vessels.front().position+r.origin;
        const int score=f.score;
        if(outbound::active(f)&&outbound::line(f).empty())return false;
        panorama|=phase==Phase::highPass;
        weave|=phase==Phase::lowPass;
        if(phase==Phase::lowPass&&world::height(pos.x,pos.z)>0)return false;
        protectedSpan|=world::protectedFlight(pos.x,pos.z);
        auto hands=pilot.inputs(r);
        // Even ill-timed trigger presses leave the entire display quiet.
        if(i%hz==0)hands.press.guns=hands.press.orange=hands.press.missile=hands.press.flares=true;
        r.advance(hands.axis,hands.press);
        const auto travel=glm::distance(lead,f.vessels.front().position+r.origin);
        if(f.secondsLeft>clock||glm::distance(pos,r.jet.position+r.origin)>r.jet.speed*tick+.25f||
           travel>2*r.jet.speed*tick||travel<.5f*r.jet.speed*tick||!safe(r))return false;
        bonuses+=int(outbound::active(f)&&f.score>score);
        if(phase!=f.route.phase) {
            int lines=0;
            for(int n=0;n<f.eventCount;++n)lines+=play::slot(f.events,n).cue==Cue::line;
            if(lines!=1)return false;
            ++calls;
        }
        if(before!=Fix(f)) {
            p.record(f);
            if(Fix(p)!=Fix(f)||p.stores||p.unlocked(route::submarine)||!p.valid(15))return false;
            saved.push_back(p);
        }
    }
    const auto seconds=float(f.ticks)*tick;
    std::printf("M04 %s, mode %d, jet %d, delay %d, %.1f s, %zu saves, %d bonuses, medals %d, result %d\n",
                low?"water":"inland",int(mode),int(type),delay,seconds,saved.size(),bonuses,f.medals,int(f.result));
    if(r.finish().result!=Result::won||r.log.checkpoints!=2||r.log.salvos||!protectedSpan||
       weave!=low||panorama==low||!bonuses||calls!=6||seconds<12*60||seconds>18*60)return false;
    if(f.medals!=3||r.log.discoveries)return false;
    if(!p.award(f,false,route::last)||p.mission!=route::submarine||p.stores||!p.briefPending)return false;
    auto last=saved.back();
    last.medals[3]=1;
    const auto existing=last;
    if(last.award(f,true,route::last)!=(f.medals&~1)||last.mission!=route::precision||
       Fix(existing)!=Fix(last)||last.points!=existing.points||!last.valid(15))return false;
    if(mode==Mode::easy)for(const auto& fix:saved)if(!retry(fix,low))return false;
    return true;
}

Profile checkpoint(Phase phase,Mode mode=Mode::easy) {
    auto p=promoted(route::precision,mode,Jet::tangent);
    p.briefPending=false;
    auto jet=onRunway(mode,Jet::tangent);
    p.record(outbound::launch(jet,route::precision,phase));
    return p;
}

bool flySplit(Sortie& r,Hands hands) {
    namespace d=needle_data;
    const auto& guide=r.f.vessels.front();
    const auto at=guide.position+r.origin,velocity=guide.velocity;
    const auto bank=guide.bank;
    r.advance(hands.axis,hands.press);
    // A selector press may change the requested course, never the
    // aircraft pose. Check velocity, roll rate and integrated position.
    return safe(r)&&glm::distance(guide.velocity,velocity)<=d::wing_accel_mps2*tick+.001f&&
           std::abs(guide.bank-bank)<=glm::radians(d::wing_bank_rate_dps)*tick+.00001f&&
           glm::distance(at+guide.velocity*tick,guide.position+r.origin)<.05f;
}

bool selection() {
    const auto p=checkpoint(Phase::display);
    Sortie high(p,true),low(p,true);
    // The low opening is nearer when the fork first appears. It must
    // not lure the guide away from the selected high route.
    if(glm::distance(high.jet.position,high.f.route.alternate)>=
       glm::distance(high.jet.position,high.f.hud.waypoint))return false;
    for(int i=0;i<play::ticks(2);++i) {
        if(!flySplit(high,{})||!flySplit(low,{{},{.lock=i==0}}))return false;
        if(!high.f.route.high||low.f.route.high||
           high.f.vessels.front().velocity.y<=0||low.f.vessels.front().velocity.y>=0)return false;
    }
    for(int i=0;i<play::ticks(5);++i)
        if(!flySplit(low,{{},{.lock=i==0}}))return false;
    if(!low.f.route.high||low.f.vessels.front().velocity.y<=0)return false;

    // Fly the lower line by sight on the stick. The guide joins the
    // descent before the gate even without a selector press.
    Sortie manual(checkpoint(Phase::display,Mode::sim),true);
    RoutePilot pilot(manual,true,usual);
    bool descended=false;
    for(int i=0;i<play::ticks(60)&&manual.f.route.phase==Phase::display;++i) {
        const auto hands=pilot.inputs(manual);
        if(hands.press.lock||!manual.f.route.high||!flySplit(manual,hands))return false;
        descended|=manual.f.route.phase==Phase::display&&manual.f.vessels.front().velocity.y<0;
    }
    return descended&&manual.f.route.phase==Phase::lowPass;
}

bool fineControls() {
    auto p=checkpoint(Phase::trim);
    Sortie r(p,true);
    const auto& jet=r.jet;
    const auto& f=r.f;
    constexpr Input right{.pitch=.5f,.roll=1,.yaw=-.25f,.throttle=.6f};
    constexpr Input left{.pitch=.5f,.roll=-1,.yaw=-.25f,.throttle=.6f};
    auto plain=jet;
    plain.mode=Mode::sim;
    if(coast::controls(plain,f,right)!=right||coast::controls(plain,f,left)!=left)return false;
    const auto scale=coast::sensitivity(jet,f);
    if(scale<=0||scale>=1||!game::outboundGuide(jet,f).fine)return false;
    auto expected=right;
    expected.roll=scale;
    if(coast::controls(jet,f,right)!=expected)return false;
    expected.roll=-scale;
    if(coast::controls(jet,f,left)!=expected||coast::controls(jet,f,{})!=Input{})return false;
    return true;
}

bool missedApproach() {
    auto p=checkpoint(Phase::trim);
    if(!p.valid(15))return false;
    auto bad=p;
    bad.section=int(Phase::bay);
    if(bad.valid(15))return false;
    bad=p;
    bad.station=coast::stations(Phase::trim);
    if(bad.valid(15))return false;
    Sortie shortRun(p);
    if(outbound::active(shortRun.f)||shortRun.f.mission!=route::precision)return false;
    // Leave the line with a manual bank, then let go. The airplane must
    // stay off course and return a safe retry, never fly itself home.
    const auto before=Fix(p);
    Sortie lost(p,true);
    const auto& f=lost.f;
    const auto heading=lost.jet.heading;
    bool steering=true;
    for(int i=0;i<play::ticks(90)&&f.result==Result::flying;++i) {
        if(lost.jet.heading-heading>8*rad)steering=false;
        lost.advance({.roll=steering?1.f:0.f},{});
    }
    const auto cross=glm::dot(lost.jet.position-f.hud.waypoint,route::courseVector(route::precision,{1,0,0}));
    if(f.result!=Result::lost||f.reason!=Reason::missedGate||cross<needle_data::approach_radius_m||
       !safe(lost)||p.award(f,false,route::last)||Fix(p)!=before)return false;
    return retry(p,false);
}

// Drift off the descent path and take over halfway to the edge of the
// opening. The only recovery inputs come from the delayed route cues.
bool edge(bool right,int delay) {
    auto p=checkpoint(Phase::trim);
    Sortie r(p,true);
    const auto& f=r.f;
    const auto heading=r.jet.heading;
    const auto side=route::courseVector(route::precision,{1,0,0});
    bool steering=true;
    for(int i=0;i<play::ticks(30)&&f.result==Result::flying;++i) {
        if(std::abs(r.jet.heading-heading)>5*rad)steering=false;
        r.advance({.roll=steering?(right?1.f:-1.f):0.f},{});
        if(std::abs(glm::dot(r.jet.position-f.hud.waypoint,side))>=needle_data::approach_radius_m*.5f)break;
    }
    if(std::abs(glm::dot(r.jet.position-f.hud.waypoint,side))<needle_data::approach_radius_m*.5f)return false;
    RoutePilot pilot(r,false,delay);
    for(int i=0;i<play::ticks(260)&&f.result==Result::flying;++i) {
        const auto hands=pilot.inputs(r);
        r.advance(hands.axis,hands.press);
    }
    if(f.result==Result::won&&safe(r))return true;
    std::fprintf(stderr,"Recovery failed at delay %d, right %d, leg %d, marker %d, beat %d, reason %d\n",
                 delay,int(right),int(f.route.phase),f.route.station,int(f.beat),int(f.reason));
    return false;
}
} // namespace

int main() {
    if(!selection())return 8;
    if(!fineControls())return 7;
    if(!missedApproach())return 1;
    if(!edge(true,2*usual)||!edge(false,usual))return 6;
    world::Stream stream;
    const bool mapped=world::test::available();
    if(mapped)stream.load(world::test::directory());
    auto* tiles=mapped?&stream:nullptr;
    if(!full(tiles,Mode::easy,Jet::tangent,false,usual))return 2;
    if(!full(tiles,Mode::easy,Jet::tangent,true,2*usual))return 3;
    if(!full(tiles,Mode::sim,Jet::pulpWagon,true,usual))return 4;
    if(!full(tiles,Mode::sim,Jet::zephyrPeel,false,usual))return 5;
    return 0;
}
