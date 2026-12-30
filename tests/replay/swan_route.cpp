#include "act.hpp"
#include "lesson.hpp"
#include "game/outbound.hpp"
#include "../world/assets.hpp"
#include <deque>

namespace {
using namespace act_rehearsal;
using namespace wet_rehearsal;
using Phase=outbound::Phase;
using Guide=game::RouteGuide;
using Task=Guide::Task;
using Height=game::Guidance::Height;
using Cue=game::Guidance::Cue;
using Profile=game::Logbook;
constexpr int usual=play::ticks(guidance_data::target_time_s);

struct Hands {
    Input axis;
    CombatInput press;
};

// A keyboard pilot reacts only to the current HUD commands. Sim's analog
// pilot also watches the instruments to hold power and load in a turn.
class Pilot {
    std::deque<Hands> queue;
    bool low,switched{},launching{};
    float cruise;
    Cue previous=Cue::close;

    Input analog(const State& jet,glm::vec3 mark) const {
        const auto d=mark-jet.position;
        const auto yaw=std::remainder(std::atan2(d.x,-d.z)-jet.heading,360*rad);
        const auto bank=clip(yaw*3.75f,66*rad);
        const auto path=clip(d.y*.003f,.16f);
        const auto lift=std::cos(jet.climb)+jet.speed/air_data::gravity_mps2*.8f*(path-jet.climb);
        const auto load=lift/std::max(.33f,std::cos(jet.bank));
        return {.pitch=clip((load-1)/(load>=1?6.f:3.f)),
                .roll=clip((bank-jet.bank)*3/float(aero::airframe(jet.jet).rollRate)),
                .throttle=clip(((easy::cruise_mps-jet.speed)*.014f+cruise-jet.throttle)*3)};
    }
  public:
    Pilot(const Sortie& s,bool lakes,int delay):queue(std::size_t(delay)),low(lakes),cruise(s.jet.throttle) {}

    void fly(Sortie& s) {
        const auto& f=s.f;
        const auto& jet=s.jet;
        const bool easyPilot=jet.mode==Mode::easy;
        Hands input{};
        auto& press=input.press;
        glm::vec3 mark;
        if(outbound::active(f)) {
            const auto cue=game::outboundGuide(jet,f);
            mark=cue.mark;
            // Easy changes the compass. Sim deliberately steers to the
            // other opening without selecting it.
            if(cue.task==Task::choose&&low&&f.route.high) {
                if(!easyPilot)mark=f.route.alternate;
                else if(!switched) {press.lock=true; switched=true;}
            }
            input.axis.roll=float(cue.turn==Guide::Turn::right)-float(cue.turn==Guide::Turn::left);
            input.axis.pitch=float(cue.height==Height::climb)-float(cue.height==Height::descend);
            press.missile=!launching&&cue.task==Task::launch;
            launching=cue.task==Task::launch;
            press.guns=cue.task==Task::gun;
            press.flares=f.hud.incoming&&f.stock.flares>0&&f.ticks%hz==0;
        } else {
            const auto h=game::guidance(jet,f);
            mark=h.mark;
            mark.y=jet.position.y;
            if(h.cue!=previous) {
                press.missile=h.cue==Cue::launch;
                press.lock=h.cue==Cue::pair;
                previous=h.cue;
            }
            if((h.cue==Cue::turn||h.cue==Cue::align||h.cue==Cue::close)&&std::abs(h.angle)>2)
                input.axis.roll=h.angle>0?1.f:-1.f;
        }
        queue.push_back(input);
        const auto delayed=queue.front();
        queue.pop_front();
        s.advance(easyPilot?delayed.axis:analog(jet,mark),delayed.press);
    }
};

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

struct Fix {
    int section,station,beat;
    explicit Fix(const Profile& p):section(p.section),station(p.station),beat(p.beat) {}
    explicit Fix(const Encounter& f):section(f.beat==Beat::departure?int(f.route.phase):0),
                                     station(f.route.station),beat(int(f.beat)) {}
    bool operator==(const Fix&) const=default;
};

bool retried(const Profile& p,bool low) {
    Sortie r(p,true);
    const auto& f=r.f;
    const Fix start(p);
    if(start!=Fix(f)||f.score!=p.points||f.hits!=p.hits||f.popped!=p.pops||f.secret!=p.found||
       f.clean||r.jet.jet!=p.campaignJet||r.jet.mode!=Mode(p.mode)||f.difficulty!=Difficulty(p.difficulty))return false;
    if(f.route.phase==Phase::tank&&f.stock.missiles!=p.tankMissiles)return false;
    if(outbound::patrol(f)) {
        Sortie lost(p,true);
        for(int i=0;i<play::ticks(150)&&lost.f.result==Result::flying;++i)lost.advance({},{});
        auto retry=p;
        if(lost.f.reason!=Reason::leftCourse||lost.f.result!=Result::lost||
           retry.award(lost.f,false,route::last)||Fix(retry)!=start)return false;
    }
    Pilot pilot(r,low,usual);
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
    Pilot pilot(r,low,delay);
    const auto& f=r.f;
    int calls=0,previews=0;
    bool tookLow=false,tookHigh=false;
    std::vector<Profile> saved;
    for(int i=0;i<play::ticks(swan_data::route_limit_s)&&f.result==Result::flying;++i) {
        const auto pos=r.jet.position+r.origin;
        if(tiles&&i%(10*hz)==0)world::test::settle(*tiles,world::projected(pos,world::fort()));
        const auto before=Fix(f);
        const auto clock=f.secondsLeft;
        const auto phase=f.route.phase;
        if(outbound::active(f)) {
            if(outbound::line(f).empty()||route::armed(f)!=outbound::patrol(f))return false;
            if(game::outboundGuide(r.jet,f).preview)++previews;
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
    Pilot pilot(r,false,usual);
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
    p.record(outbound::launch(jet,Phase::marsh,3));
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
        case 8:bad.tankMissiles=1;break;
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
    if(!recover()||!saves())return 1;
    if(!full(tiles,Mode::easy,Jet::tangent,false,usual,true))return 2;
    if(!full(tiles,Mode::easy,Jet::tangent,true,2*usual,true))return 3;
    if(!full(tiles,Mode::sim,Jet::pulpWagon,true,usual))return 4;
    if(!full(tiles,Mode::sim,Jet::zephyrPeel,false,usual))return 5;
    return 0;
}
