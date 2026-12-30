#include "outbound.hpp"

namespace {
using namespace route_rehearsal;

// Only Guidance::Cue::pair asks for a switch. The line shown during
// lock acquisition must not ask the pilot to reset that same lock.
constexpr auto pairLine=route::plan(route::swans).beats[std::size_t(Beat::range)].instruction;
static_assert(pairLine.find("{lock}")==std::string_view::npos&&
              pairLine.find("{missile}")!=std::string_view::npos);

// The old 23-degree turn cue left a blind band outside the 20-degree
// lock cone. Check both directions at every lake checkpoint, before and
// during acquisition. Once locked, the launch has priority.
bool turnSignals() {
    using Cue=game::Guidance::Cue;
    for(auto mode:{Mode::easy,Mode::sim})for(auto beat:{Beat::departure,Beat::range,Beat::parade}) {
        Sortie r(route::swans,mode,Jet::tangent,beat);
        r.advance({},{});
        if(r.f.hud.target<0)return false;
        const auto d=r.f.hud.waypoint-r.jet.position;
        const float bearing=std::atan2(d.x,-d.z);
        for(float side:{-1.f,1.f}) {
            for(float error=swan_data::turn_hold_deg+.25f;error<=guidance_data::turn_cue_deg+1;error+=.25f) {
                r.jet.heading=bearing-glm::radians(side*error);
                r.f.stock.lock=error<missile_data::cone_deg?.5f:0.f;
                const auto g=game::guidance(r.jet,r.f);
                if(g.cue!=Cue::turn||g.angle*side<=0) {
                    std::fprintf(stderr,"Swan %d missing turn at %.2f degrees\n",int(beat),side*error);
                    return false;
                }
            }
            if(beat==Beat::parade) {
                r.jet.heading=bearing-glm::radians(side*missile_data::cone_deg*.5f);
                r.f.stock.lock=1;
                if(game::guidance(r.jet,r.f).cue!=Cue::launch)return false;
            }
        }
    }
    return true;
}

Profile firstFlight(Mode mode,Jet type) {
    Profile p;
    p.start(mode,int(Difficulty::regular),type);
    Run run(mode,type);
    Lesson pilot;
    const auto carried=run.fight.stock.missiles;
    for(int i=0;i<maxFlight&&run.fight.result==Result::flying;++i)
        run.fly(pilot.controls(run,i),engage(run.fight,carried));
    p.award(run.fight,false,route::last);
    return p;
}

bool retried(const Profile& p,bool low) {
    Sortie r(p,true);
    const auto& f=r.f;
    const Fix start(p);
    if(start!=Fix(f)||f.score!=p.points||f.hits!=p.hits||f.popped!=p.pops||f.secret!=p.found||
       f.clean||r.jet.jet!=p.campaignJet||r.jet.mode!=Mode(p.mode)||f.difficulty!=Difficulty(p.difficulty))return false;
    if(f.route.phase==Phase::tank&&f.stock.missiles!=p.stores)return false;
    if(outbound::patrol(f)) {
        Sortie lost(p,true);
        for(int i=0;i<play::ticks(150)&&lost.f.result==Result::flying;++i)lost.advance({},{});
        auto retry=p;
        if(lost.f.reason!=Reason::leftCourse||lost.f.result!=Result::lost||
           retry.award(lost.f,false,route::last)||Fix(retry)!=start)return false;
    }
    RoutePilot pilot(r,low,usual);
    for(int i=0;i<play::ticks(450)&&f.result==Result::flying&&start==Fix(f);++i)pilot.fly(r);
    if(f.result==Result::won)return (f.medals&2)==0;
    if(f.result==Result::flying&&Fix(f)!=start)return true;
    std::fprintf(stderr,"Retry stuck in section %d, signal %d, wave %d, reason %d\n",
                 p.section,p.station,p.beat,int(f.reason));
    return false;
}

bool full(world::Stream* tiles,Mode mode,Jet type,bool low,int delay,bool retries=false) {
    auto p=firstFlight(mode,type);
    if(p.mission!=route::swans||!p.briefPending||p.entry(2)!=game::LogEntry::resume)return false;
    p.briefPending=false;
    Sortie shortRun(p);
    if(outbound::active(shortRun.f))return false;
    Sortie r(p,true);
    if(r.f.route.phase!=Phase::trail)return false;
    RoutePilot pilot(r,low,delay);
    const auto& f=r.f;
    int calls=0,previews=0;
    bool tookLow=false,tookHigh=false,waitedForPop=false;
    std::vector<Profile> saved;
    for(int i=0;i<play::ticks(swan_data::route_limit_s)&&f.result==Result::flying;++i) {
        if(!clearOfTanker(r))return false;
        const auto pos=r.jet.position+r.origin;
        if(tiles&&i%(10*hz)==0)world::test::settle(*tiles,world::projected(pos,world::fort()));
        const auto before=Fix(f);
        const auto clock=f.secondsLeft;
        const auto phase=f.route.phase;
        if(outbound::active(f)) {
            if(outbound::line(f).empty()||route::armed(f)!=outbound::patrol(f))return false;
            const auto cue=game::outboundGuide(r.jet,f);
            if(cue.preview)++previews;
            if(outbound::patrol(f)&&f.popped+1==int(f.pilots.size())&&cue.canSwitch)return false;
            if(outbound::patrol(f)&&f.hud.target>=0&&play::slot(f.vessels,f.hud.target).hull.front().leak>0) {
                if(cue.task!=Task::wait) {
                    std::fprintf(stderr,"Asked for another shot at a punctured aircraft on tick %d\n",i);
                    return false;
                }
                waitedForPop=true;
            }
        }
        pilot.fly(r);
        if(f.secondsLeft>clock||glm::distance(pos,r.jet.position+r.origin)>r.jet.speed*tick+.25f)return false;
        if(phase!=f.route.phase) {
            int lines=0;
            for(int j=0;j<f.eventCount;++j)lines+=play::slot(f.events,j).cue==sim::Cue::line;
            if(lines!=1)return false;
            ++calls;
        }
        tookLow|=f.route.phase==Phase::lakes;
        tookHigh|=f.route.phase==Phase::marsh;
        if(before!=Fix(f)) {
            p.record(f);
            if(!p.valid(15)||Fix(f)!=Fix(p)||p.unlocked(3))return false;
            saved.push_back(p);
        }
    }
    const float seconds=float(f.ticks)*tick;
    std::printf("M02 %s, mode %d, jet %d, delay %d, %.1f s, %zu fixes, %d hits, medals %d, result %d\n",
                low?"lakes":"marsh",int(mode),int(type),delay,seconds,saved.size(),f.hits,f.medals,int(f.result));
    if(f.result!=Result::won||f.popped!=4||r.log.rearmed<1||r.log.shifts<2||!r.recording.ready()||
       tookLow!=low||tookHigh==low||calls!=7||previews<hz||seconds<12*60||seconds>18*60)return false;
    if(f.medals!=3||r.log.discoveries||!waitedForPop)return false;
    if(!p.award(f,false,route::last)||p.mission!=3||p.section||p.station||!p.briefPending)return false;
    // A replay can improve medals while Continue still belongs to an
    // unfinished campaign on the same city approach.
    auto city=std::ranges::find_if(saved,[](const auto& fix){return fix.section==int(Phase::city);});
    if(city==saved.end())return false;
    auto continuing=*city;
    continuing.medals[1]=1;
    const auto current=continuing;
    if(continuing.award(f,true,route::last)!=(f.medals&~1)||Fix(current)!=Fix(continuing)||
       continuing.mission!=current.mission||continuing.points!=current.points||
       continuing.briefPending||!continuing.valid(15))return false;
    const auto later=p;
    if(p.award(f,true,route::last)||p.mission!=later.mission||Fix(p)!=Fix(later)||!p.valid(15))return false;
    if(retries)for(const auto& fix:saved)if(!retried(fix,low))return false;
    return true;
}

bool recover() {
    auto p=firstFlight(Mode::easy,Jet::tangent);
    p.briefPending=false;
    Sortie r(p,true);
    RoutePilot pilot(r,false,usual);
    const auto& f=r.f;
    // Ignore the first turn and pull away. Before patrol even held
    // triggers must leave the caller safe and the racks full.
    bool lostSignal=false;
    for(int i=0;i<play::ticks(250)&&outbound::pursuit(f);++i) {
        if(i<play::ticks(35))r.advance({.roll=i<play::ticks(7)?-1.f:0.f},{.guns=true,.missile=true});
        else pilot.fly(r);
        lostSignal|=game::outboundGuide(r.jet,f).task==Task::regain;
        if(f.stock.missiles!=int(missile_data::carried)||f.popped||f.hits||
           std::ranges::any_of(f.shots,[](auto& shot){return shot.active;}))return false;
    }
    return lostSignal&&outbound::patrol(f);
}

bool saves() {
    auto p=firstFlight(Mode::easy,Jet::tangent);
    p.briefPending=false;
    auto jet=onRunway(Mode::easy,Jet::tangent);
    p.record(outbound::launch(jet,route::swans,Phase::marsh,3));
    if(!p.valid(15)||p.mission!=route::swans||p.section!=int(Phase::marsh)||p.station!=3)return false;
    // With the experiment off, a prior branch save still opens the
    // original Swan Song safely without borrowing its radio state.
    Sortie shortRun(p);
    if(shortRun.f.route.phase!=Phase::none||shortRun.f.mission!=route::swans||shortRun.f.score)return false;
    for(int i=0;i<10;++i) {
        auto bad=p;
        switch(i) {
        case 0:bad.station=-1;break;
        case 1:bad.station=99;break;
        case 2:bad.section=-1;break;
        case 3:bad.section=99;break;
        case 4:bad.section=0;break;
        case 5:bad.mission=1;break;
        case 6:bad.beat=1;break;
        case 7:bad.briefPending=true;break;
        case 8:bad.stores=1;break;
        case 9:bad.campaign=false;break;
        }
        if(bad.valid(15))return false;
    }
    return true;
}
} // namespace

int main() {
    world::Stream stream;
    const bool mapped=world::test::available();
    if(mapped)stream.load(world::test::directory());
    auto* tiles=mapped?&stream:nullptr;
    if(!turnSignals()||!recover()||!saves())return 1;
    if(!full(tiles,Mode::easy,Jet::tangent,false,usual,true))return 2;
    if(!full(tiles,Mode::easy,Jet::tangent,true,2*usual,true))return 3;
    if(!full(tiles,Mode::sim,Jet::pulpWagon,true,usual))return 4;
    if(!full(tiles,Mode::sim,Jet::zephyrPeel,false,usual))return 5;
    return 0;
}
