#include "outbound.hpp"

namespace {
using namespace route_rehearsal;

bool retry(const Profile& p,bool south) {
    Sortie r(p,true);
    const auto& f=r.f;
    const Fix initial(p);
    if(initial!=Fix(f)||f.clean||f.score!=p.points||f.hits!=p.hits||f.popped!=p.pops||f.secret!=p.found||
       (p.section&&f.stock.missiles!=p.stores))return false;
    RoutePilot pilot(r,south,usual);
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
    RoutePilot pilot(r,south,delay);
    bool high=false,low=false,recovered=false;
    int calls=0,pulseTicks=0,leaders=0,shots=0,scouts=0,interruption=0;
    std::vector<Profile> saved;
    for(int i=0;i<play::ticks(peel_data::route_limit_s)&&f.result==Result::flying;++i) {
        if(!clearOfTanker(r))return false;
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
    if(f.medals!=3||r.log.discoveries)return false;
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
    RoutePilot pilot(empty,true,usual);
    const auto& f=empty.f;
    for(int i=0;i<play::ticks(230)&&f.result==Result::flying&&!empty.log.rearmed;++i) {
        const auto hands=pilot.inputs(empty);
        empty.advance(hands.axis,hands.press);
    }
    return empty.log.rearmed&&f.stock.missiles==int(missile_data::carried)&&outbound::boats(f);
}

// Rounded pose relative to Juice Box at tick 45093 of the first northern
// WebGPU flight (5f1f9de). Both escorts are clear. The nose is just five
// degrees off, enough to miss the entire refill window if we only see ALT.
bool tanker(Mode mode,Jet type,int delay,bool miss) {
    using Cue=game::Guidance::Cue;
    Sortie r(route::submarine,mode,type,Beat::range);
    auto& f=r.f;
    r.jet=airStart(mode,f.juiceBox+glm::vec3(-32,67.5f,4534),glm::radians(-4.84f),easy::cruise_mps,type);
    f.stock.missiles=2;
    r.shiftIfNeeded();
    RoutePilot pilot(r,false,delay);
    const auto initial=game::guidance(r.jet,f);
    if(!initial.supply||initial.cue!=Cue::turn||initial.angle<=0)return false;
    bool emptyTurn=false,attached=false,clearBeforeReveal=false;
    for(int stepIndex=0;stepIndex<play::ticks(230)&&f.result==Result::flying;++stepIndex) {
        if(!clearOfTanker(r))return false;
        if(r.cinematic) {
            r.advance({},{});
            continue;
        }
        const auto g=game::guidance(r.jet,f);
        if(g.supply&&g.range>juice_data::rearm_distance_m&&
           std::abs(g.angle)>swan_data::turn_hold_deg&&g.cue!=Cue::turn)return false;
        if(g.supply&&g.cue==Cue::turn&&f.stock.missiles==0)emptyTurn=true;
        if(g.cue==Cue::stay) {
            if(!g.supply||g.offCourse||f.stock.rearm<=0)return false;
            attached=true;
        }
        clearBeforeReveal|=route::survey(f)&&r.log.rearmed>0;
        // Ignore the first refill on the second flight. Recover with the
        // empty rack by following the prompts all the way back to the boss.
        if(miss&&route::survey(f)&&g.supply)r.advance({},{});
        else pilot.fly(r);
    }
    if(f.result==Result::won&&f.hits>=3&&r.log.rearmed==1&&attached&&
       clearBeforeReveal!=miss&&emptyTurn==miss)return true;
    std::fprintf(stderr,"Tanker mode %d, miss %d, beat %d, hits %d, refills %d, reason %d\n",
                 int(mode),miss,int(f.beat),f.hits,r.log.rearmed,int(f.reason));
    return false;
}
} // namespace

int main() {
    if(!recover())return 1;
    for(const auto mode:{Mode::easy,Mode::sim})for(bool miss:{false,true})
        for(auto type:{Jet::tangent,Jet::pulpWagon,Jet::zephyrPeel})for(int delay:{usual,2*usual})
            if(!tanker(mode,type,delay,miss))return 7;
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
