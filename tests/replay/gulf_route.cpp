#include "outbound.hpp"

namespace {
using namespace route_rehearsal;
using Cue=game::Guidance::Cue;

// Only use the live route marker, aircraft instruments and the displayed
// lock, launch and incoming-fruit instructions. The stick pilot can turn
// onto the southern track without changing the selected contact.
class Pilot {
    std::deque<Hands> queue;
    bool south,switched{},launching{},defending{};
    float cruise;
  public:
    Pilot(const Sortie& r,bool low,int delay):
        queue(std::size_t(delay)),south(low),cruise(r.jet.throttle) {}

    Hands inputs(const Sortie& r) {
        const auto& jet=r.jet;
        const auto& f=r.f;
        const bool easyPilot=jet.mode==Mode::easy;
        Hands next{};
        glm::vec3 mark;
        bool steady=false,launch=false,flare=false;
        if(outbound::guided(f)) {
            const auto cue=game::outboundGuide(jet,f);
            mark=cue.mark;
            if(cue.task==Task::choose&&south&&f.route.high) {
                if(!easyPilot)mark=f.route.alternate;
                else if(!switched) {next.press.lock=true; switched=true;}
            }
            next.axis.roll=float(cue.turn==Guide::Turn::right)-float(cue.turn==Guide::Turn::left);
            if(cue.turn==Guide::Turn::hold)
                next.axis.pitch=float(cue.height==Height::climb)-float(cue.height==Height::descend);
            next.press.guns=cue.task==Task::gun;
            launch=cue.task==Task::launch;
            flare=cue.task==Task::flare;
            steady=launch||flare||cue.task==Task::wait||cue.task==Task::extend;
        } else {
            const auto h=game::guidance(jet,f);
            mark=h.mark;
            mark.y=jet.position.y;
            launch=h.cue==Cue::launch;
            flare=game::flareWindow(jet,f);
            steady=launch||h.cue==Cue::travel;
            if(!steady&&std::abs(h.angle)>swan_data::turn_hold_deg)next.axis.roll=h.angle>0?1.f:-1.f;
        }
        next.press.missile=launch&&!launching;
        next.press.flares=flare&&!defending;
        launching=launch;
        defending=flare;
        queue.push_back(next);
        auto delayed=queue.front();
        queue.pop_front();
        if(!easyPilot)delayed.axis=analog(jet,mark,cruise,steady);
        return delayed;
    }
};

bool retry(const Profile& p,bool south) {
    Sortie r(p,true);
    const auto& f=r.f;
    const Fix initial(p);
    if(initial!=Fix(f)||f.clean||f.score!=p.points||f.hits!=p.hits||f.popped!=p.pops||f.secret!=p.found||
       (p.section&&f.stock.missiles!=p.stores))return false;
    Pilot pilot(r,south,usual);
    for(int i=0;i<play::ticks(450)&&initial==Fix(f)&&f.result==Result::flying;++i) {
        const auto hands=pilot.inputs(r);
        r.advance(hands.axis,hands.press);
    }
    if(f.result==Result::won)return !(f.medals&2);
    if(f.result==Result::flying&&initial!=Fix(f))return true;
    std::fprintf(stderr,"Retry stalled on return %d, contact %d, wave %d, reason %d\n",
                 p.section,p.station,p.beat,int(f.reason));
    return false;
}

bool full(world::Stream* tiles,Mode mode,Jet type,bool south,int delay,bool miss=false) {
    auto p=promoted(route::submarine,mode,type);
    if(p.mission!=route::submarine||!p.briefPending||p.entry(route::submarine)!=game::LogEntry::resume)return false;
    p.briefPending=false;
    Sortie r(p,true);
    const auto& f=r.f;
    if(f.route.phase!=Phase::search)return false;
    Pilot pilot(r,south,delay);
    bool high=false,low=false,recovered=false;
    int calls=0,pulseTicks=0,leaders=0,shots=0,scouts=0,interruption=0;
    std::vector<Profile> saved;
    for(int i=0;i<play::ticks(peel_data::route_limit_s)&&f.result==Result::flying;++i) {
        if(r.cinematic) {
            ++interruption;
            r.advance({},{});
            continue;
        }
        const auto pos=r.jet.position+r.origin;
        if(tiles&&i%(10*hz)==0)world::test::settle(*tiles,world::projected(pos,world::fort()));
        const auto before=Fix(f);
        const auto phase=f.route.phase;
        const auto clock=f.secondsLeft;
        high|=phase==Phase::north;
        low|=phase==Phase::south;
        auto hands=pilot.inputs(r);
        if(outbound::active(f)) {
            if(outbound::line(f).empty()||route::armed(f)!=outbound::boats(f))return false;
            if(outbound::sonar(f)) {
                pulseTicks+=int(f.route.tracking);
                if(i%hz==0)hands.press.guns=hands.press.missile=hands.press.orange=hands.press.flares=true;
                if(f.hud.target>=0||std::ranges::any_of(f.shots,[](const auto& shot){return shot.active;}))return false;
            }
            if(outbound::boats(f)&&f.hud.target>=0) {
                // Skip one complete launch window. The guidance must give
                // us room to turn and line up a second approach.
                if(miss&&!recovered) {
                    recovered=game::outboundGuide(r.jet,f).task==Task::extend;
                    hands.press.missile=false;
                }
                const auto& v=play::slot(f.vessels,f.hud.target);
                const auto at=v.position+r.origin;
                if(v.kind!=Kind::peelboat||v.hidden||world::protectedFlight(at.x,at.z)||
                   world::height(at.x,at.z)>0)return false;
                leaders+=int(std::hypot(v.velocity.x,v.velocity.z)>10);
            }
            scouts=f.popped;
        } else if(hands.press.missile)++shots;
        r.advance(hands.axis,hands.press);
        if(f.secondsLeft>clock||glm::distance(pos,r.jet.position+r.origin)>r.jet.speed*tick+.25f)return false;
        if(phase!=f.route.phase) {
            int lines=0;
            for(int n=0;n<f.eventCount;++n)lines+=play::slot(f.events,n).cue==sim::Cue::line;
            if(lines!=1)return false;
            ++calls;
        }
        if(before!=Fix(f)) {
            p.record(f);
            if(Fix(p)!=Fix(f)||!p.continuing()||!p.valid(15))return false;
            saved.push_back(p);
        }
    }
    const auto seconds=float(f.ticks)*tick;
    std::printf("M05 %s, mode %d, jet %d, delay %d, %.1f s, %zu saves, %d scouts, %d hits, medals %d, result %d\n",
                south?"south":"north",int(mode),int(type),delay,seconds,saved.size(),scouts,f.hits,f.medals,int(f.result));
    if((miss&&!recovered)||r.finish().result!=Result::won||scouts!=gulf::scoutCount()||
       f.popped!=3||shots<5||f.hits<9||r.log.reveals!=1||
       r.log.rearmed<2||!r.log.salvos||high==south||low!=south||leaders<hz||pulseTicks<hz||calls!=7||
       interruption!=play::ticks(peel_data::reveal_s+gag_data::boss_seconds)||seconds<12*60||seconds>18*60)return false;
    if(!p.award(f,false,route::last)||!p.actComplete||p.continuing()||p.briefPending||!p.valid(15)||
       p.mission!=route::last||p.section||p.station||p.stores||p.entry(route::last)!=game::LogEntry::replay)return false;
    if(p.award(f,true,route::last)||!p.actComplete||p.briefPending)return false;
    const auto found=std::ranges::find_if(saved,[](const auto& bookmark) {
        return bookmark.section==int(Phase::wakeNorth)||bookmark.section==int(Phase::wakeSouth);
    });
    if(found==saved.end())return false;
    auto unfinished=*found;
    unfinished.medals[std::size_t(route::last-1)]=1;
    if(unfinished.award(f,true,route::last)!=(f.medals&~1)||Fix(unfinished)!=Fix(*found)||
       !unfinished.continuing()||unfinished.stores!=found->stores||!unfinished.valid(15))return false;
    if(mode==Mode::easy&&!miss)for(const auto& save:saved)if(!retry(save,south))return false;
    return true;
}

bool recover() {
    auto p=promoted(route::submarine,Mode::easy,Jet::tangent);
    p.briefPending=false;
    auto jet=onRunway();
    p.record(outbound::launch(jet,route::submarine,Phase::raceSouth,1));
    Sortie shortRun(p);
    if(outbound::active(shortRun.f)||shortRun.f.mission!=route::submarine||!p.valid(15))return false;
    auto bad=p;
    ++bad.stores;
    if(bad.valid(15))return false;
    bad=p;
    bad.station=2;
    if(bad.valid(15))return false;
    Sortie switcher(p,true);
    switcher.advance({},{});
    if(switcher.f.hud.target!=0)return false;
    for(int next:{1,0}) {
        switcher.advance({},{.lock=true});
        switcher.advance({},{});
        if(switcher.f.hud.target!=next||switcher.f.stock.missiles!=p.stores)return false;
    }
    p.stores=0;
    Sortie empty(p,true);
    Pilot pilot(empty,true,usual);
    const auto& f=empty.f;
    for(int i=0;i<play::ticks(230)&&f.result==Result::flying&&!empty.log.rearmed;++i) {
        const auto hands=pilot.inputs(empty);
        empty.advance(hands.axis,hands.press);
    }
    return empty.log.rearmed&&f.stock.missiles==int(missile_data::carried)&&outbound::boats(f);
}
} // namespace

int main() {
    if(!recover())return 1;
    world::Stream stream;
    const bool mapped=world::test::available();
    if(mapped)stream.load(world::test::directory());
    auto* tiles=mapped?&stream:nullptr;
    if(!full(tiles,Mode::easy,Jet::tangent,false,usual))return 2;
    if(!full(tiles,Mode::easy,Jet::tangent,true,2*usual))return 3;
    if(!full(tiles,Mode::sim,Jet::pulpWagon,true,usual))return 4;
    if(!full(tiles,Mode::sim,Jet::zephyrPeel,false,usual))return 5;
    if(!full(nullptr,Mode::easy,Jet::tangent,true,usual,true))return 6;
    return 0;
}
