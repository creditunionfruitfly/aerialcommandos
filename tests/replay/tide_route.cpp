#include "outbound.hpp"

namespace {
using namespace route_rehearsal;

// Follow the visible commands, including the warning and the second
// approach after a miss. A keyboard pilot uses only one axis at a time.
class Pilot {
    std::deque<Hands> queue;
    float cruise;
    bool tight,switched{},dropping{},skip;
  public:
    int drops{};
    Pilot(const Sortie& r,bool low,int delay,bool miss=false):
        queue(std::size_t(delay)),cruise(r.jet.throttle),tight(low),skip(miss) {}

    void fly(Sortie& r,const Guide& cue) {
        const auto& jet=r.jet;
        const auto& f=r.f;
        auto mark=cue.mark;
        Hands next{};
        if(cue.task==Task::choose&&tight&&f.route.high) {
            // A compass change is optional. The pilot can fly the other
            // line directly, without touching the target selector.
            if(jet.mode==Mode::sim)mark=f.route.alternate;
            else if(!switched) {next.press.lock=true; switched=true;}
        }
        next.axis.roll=float(cue.turn==Guide::Turn::right)-float(cue.turn==Guide::Turn::left);
        if(cue.turn==Guide::Turn::hold)
            next.axis.pitch=float(cue.height==Height::climb)-float(cue.height==Height::descend);
        if(cue.task==Task::drop&&!dropping) {
            next.press.orange=!skip;
            skip=false;
        }
        dropping=cue.task==Task::drop;
        queue.push_back(next);
        auto hands=queue.front();
        queue.pop_front();
        if(jet.mode==Mode::sim) {
            const bool steady=dropping||cue.task==Task::extend||cue.task==Task::fall;
            hands.axis=analog(jet,mark,cruise,steady);
        }
        drops+=int(hands.press.orange);
        r.advance(hands.axis,hands.press);
    }
};

Profile start(Mode mode,Jet type) {
    Profile p;
    p.start(mode,int(Difficulty::regular),type);
    p.medals[0]=3;
    p.select(route::swans);
    const auto swans=recorded(route::swans,mode,type);
    p.award(swans.f,false,route::last);
    return p;
}

bool retry(const Profile& p,bool low) {
    const Fix fix(p);
    Sortie r(p,true);
    const auto& f=r.f;
    if(fix!=Fix(f)||f.clean||f.hits!=p.hits||f.score!=p.points||f.popped!=p.pops||f.secret!=p.found||
       (p.section&&f.stock.oranges!=p.stores))return false;
    if(f.route.phase==Phase::outer) {
        Sortie lost(p,true);
        for(int i=0;i<play::ticks(500)&&lost.f.result==Result::flying;++i)lost.advance({},{});
        auto save=p;
        if(lost.f.result!=Result::lost||lost.f.reason!=Reason::leftCourse||
           save.award(lost.f,false,route::last)||Fix(save)!=fix)return false;
    }
    Pilot pilot(r,low,usual);
    for(int i=0;i<play::ticks(450)&&fix==Fix(f)&&f.result==Result::flying;++i)
        pilot.fly(r,game::outboundGuide(r.jet,f));
    if(f.result==Result::won)return !(f.medals&2);
    if(f.result==Result::flying&&fix!=Fix(f))return true;
    std::fprintf(stderr,"Retry stalled at flight %d, marker %d, wave %d, reason %d\n",
                 p.section,p.station,p.beat,int(f.reason));
    return false;
}

bool full(world::Stream* tiles,Mode mode,Jet type,bool low,int delay,bool miss=false) {
    auto p=start(mode,type);
    if(p.mission!=route::barges||!p.briefPending||p.entry(route::barges)!=game::LogEntry::resume)return false;
    p.briefPending=false;
    Sortie r(p,true);
    const auto& f=r.f;
    if(f.route.phase!=Phase::sweep)return false;
    Pilot pilot(r,low,delay,miss);
    bool wide=false,tight=false,turnedBack=false;
    int calls=0,looks=0;
    std::vector<Profile> saved;
    for(int i=0;i<play::ticks(tide_data::route_limit_s)&&f.result==Result::flying;++i) {
        const auto pos=r.jet.position+r.origin;
        if(tiles&&i%(10*hz)==0)world::test::settle(*tiles,world::projected(pos,world::fort()));
        if(!outbound::guided(f)||world::protectedFlight(pos.x,pos.z))return false;
        const auto phase=f.route.phase;
        const auto spoken=phase==Phase::outer||phase==Phase::rack||phase==Phase::wide;
        if(spoken==outbound::line(f).empty()||f.stock.missiles)return false;
        if(f.hud.target>=0) {
            const auto& target=play::slot(f.vessels,f.hud.target);
            const auto at=target.position+r.origin;
            if(!route::armed(f)||target.kind!=Kind::barge||target.hidden||
               world::protectedFlight(at.x,at.z)||world::height(at.x,at.z)>0)return false;
        }
        const auto before=Fix(f);
        const auto clock=f.secondsLeft;
        const auto cue=game::outboundGuide(r.jet,f);
        wide|=phase==Phase::wide;
        tight|=phase==Phase::tight;
        turnedBack|=cue.task==Task::extend;
        if(cue.preview)++looks;
        pilot.fly(r,cue);
        if(f.secondsLeft>clock||glm::distance(pos,r.jet.position+r.origin)>r.jet.speed*tick+.25f)return false;
        if(phase!=f.route.phase) {
            int lines=0;
            for(int j=0;j<f.eventCount;++j)lines+=play::slot(f.events,j).cue==Cue::line;
            const bool expected=f.route.phase==Phase::arrived||!outbound::line(f).empty();
            if(lines!=int(expected))return false;
            calls+=lines;
        }
        if(before!=Fix(f)) {
            p.record(f);
            if(!p.valid(15)||Fix(f)!=Fix(p)||p.unlocked(route::precision))return false;
            saved.push_back(p);
        }
    }
    const float seconds=float(f.ticks)*tick;
    std::printf("M03 %s, mode %d, jet %d, delay %d, %.1f s, %zu saves, %d drops, %d hits, medals %d, result %d\n",
                low?"tight":"wide",int(mode),int(type),delay,seconds,saved.size(),pilot.drops,f.hits,f.medals,int(f.result));
    if(f.result!=Result::won||f.popped!=4||f.hits!=9||pilot.drops<9||!r.log.rearmed||r.log.shifts<2||
       !r.recording.ready()||wide==low||tight!=low||calls!=(low?3:4)||looks<hz)return false;
    if(miss?!turnedBack:seconds<12*60||seconds>18*60)return false;
    if(!p.award(f,false,route::last)||p.mission!=route::precision||p.stores||!p.briefPending)return false;
    // A completed pilot flying a fresh campaign may also replay a
    // chapter. Preserve the original approach, including its cargo.
    const auto bay=std::ranges::find_if(saved,[](const auto& v){return v.section==int(Phase::bay);});
    if(bay==saved.end())return false;
    auto current=*bay;
    current.medals[2]=1;
    if(current.award(f,true,route::last)!=(f.medals&~1)||Fix(current)!=Fix(*bay)||
       current.mission!=route::barges||current.stores!=bay->stores||!current.valid(15))return false;
    if(mode==Mode::easy&&!miss)for(const auto& save:saved)if(!retry(save,low))return false;
    return true;
}

bool safeguards() {
    auto p=start(Mode::easy,Jet::tangent);
    p.briefPending=false;
    auto state=onRunway();
    auto flight=outbound::launch(state,route::barges,Phase::inlet);
    p.record(flight);
    // A prior offshore bookmark is safe if the long approach is disabled.
    Sortie shortRun(p);
    if(outbound::guided(shortRun.f)||shortRun.f.mission!=route::barges||shortRun.f.score)return false;
    if(!p.valid(15))return false;
    auto bad=p;
    bad.section=int(Phase::flock);
    if(bad.valid(15))return false;
    bad=p;
    ++bad.stores;
    if(bad.valid(15))return false;
    // Low stores on a safe approach must still give the player a way
    // to leave with enough oranges to clear the channel.
    p.stores=1;
    Sortie refill(p,true);
    Pilot pilot(refill,false,usual);
    for(int i=0;i<play::ticks(120)&&!refill.f.route.station;++i) {
        const auto cue=game::outboundGuide(refill.jet,refill.f);
        if(!cue.supply)return false;
        pilot.fly(refill,cue);
    }
    if(!refill.log.rearmed||refill.f.stock.oranges!=loadout(p.campaignJet).oranges)return false;
    for(auto phase:{Phase::sweep,Phase::rack,Phase::lines,Phase::wide,Phase::inlet,Phase::bay}) {
        p.record(outbound::launch(state,route::barges,phase));
        Sortie safe(p,true);
        const auto& f=safe.f;
        for(int i=0;i<hz;++i) {
            safe.advance({},{.guns=true,.missile=true,.orange=true,.flares=true});
            if(f.hits||f.stock.oranges!=p.stores||route::armed(f)||
               std::ranges::any_of(f.shots,[](const auto& shot){return shot.active;}))return false;
        }
    }
    return true;
}
} // namespace

int main() {
    if(!safeguards())return 1;
    world::Stream stream;
    const bool mapped=world::test::available();
    if(mapped)stream.load(world::test::directory());
    auto* tiles=mapped?&stream:nullptr;
    if(!full(tiles,Mode::easy,Jet::tangent,false,usual))return 2;
    if(!full(tiles,Mode::easy,Jet::tangent,true,2*usual))return 3;
    if(!full(tiles,Mode::sim,Jet::pulpWagon,true,usual))return 4;
    if(!full(tiles,Mode::sim,Jet::zephyrPeel,false,usual))return 5;
    if(!full(nullptr,Mode::easy,Jet::tangent,false,usual,true))return 6;
    return 0;
}
