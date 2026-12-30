#include "game/bookmark.hpp"
#include <limits>

int main() {
    using Entry=game::LogEntry;
    game::Logbook save;
    if(!save.valid(15)||save.position!=glm::vec3(0.f)||save.campaignJet!=sim::Jet::tangent||
       save.freeJet!=sim::Jet::tangent) return 1;
    if(save.continuing()||save.entry(1)!=Entry::start||save.entry(2)!=Entry::locked)return 19;
    save.mark(sim::airStart(sim::Mode::sim,{84,326,810},.8f,200,sim::Jet::zephyrPeel),{4096,0,4096},3);
    save.start(sim::Mode::easy,1,sim::Jet::pulpWagon);
    save.medals[0]=5;
    const auto jet=save.resume();
    if(!save.valid(15) || !save.campaign || !save.freeFlight || jet.mode!=sim::Mode::sim ||
       save.campaignJet!=sim::Jet::pulpWagon || jet.jet!=sim::Jet::zephyrPeel ||
       jet.position!=glm::vec3(4180,326,4906) || std::abs(jet.speed-200.f)>.01f) return 2;
    for (int i=0;i<8;++i) {
        auto bad=save;
        switch(i) {
            case 0: bad.position.y=std::numeric_limits<float>::quiet_NaN(); break;
            case 1: bad.mission=-1; break;
            case 2: bad.beat=99; break;
            case 3: bad.speed=std::numeric_limits<float>::infinity(); break;
            case 4: bad.destination=15; break;
            case 5: bad.medals.clear(); break;
            case 6: bad.campaignJet=sim::Jet(-1); break;
            case 7: bad.freeJet=sim::Jet(3); break;
        }
        if(bad.valid(15)) return 3;
    }
    save.mark(sim::onRunway(sim::Mode::easy,sim::Jet::pulpWagon),glm::vec3(0.f),0);
    if(!save.resume().grounded || save.resume().jet!=sim::Jet::pulpWagon || save.medals[0]!=5) return 4;
    save.start(sim::Mode::sim,2);
    if(save.campaignJet!=sim::Jet::tangent || save.resume().jet!=sim::Jet::pulpWagon ||
       save.freeMode!=int(sim::Mode::easy) || save.medals[0]!=5) return 5;

    game::Logbook legacy;
    legacy.campaign=true; legacy.medals[0]=3;
    legacy.upgrade();
    if(!legacy.valid(15)||legacy.mission!=2||!legacy.briefPending||legacy.unlocked(3)||
       legacy.entry(1)!=Entry::replay||legacy.entry(2)!=Entry::resume)return 6;
    legacy.select(4);
    if(legacy.mission!=2)return 7;
    legacy.briefPending=false;
    auto state=sim::onRunway();
    auto flight=sim::campaign::launch(state,2,sim::Beat::range);
    flight.score=150; flight.hits=1; flight.popped=1; flight.secret=true;
    legacy.record(flight);
    auto resume=legacy.launch(state,legacy.mission,sim::Difficulty::regular);
    if(!legacy.valid(15)||resume.beat!=sim::Beat::range||resume.score!=150||!resume.secret||
       resume.hits!=1||resume.popped!=1||resume.clean||resume.vessels[3].active)return 8;
    // A better medal on a replay never rewinds a campaign in another mission.
    auto repeat=sim::wetFeet(state);
    repeat.result=sim::Result::won; repeat.medals=5;
    if(legacy.award(repeat,true,5)!=4||legacy.award(repeat,true,5)!=0||legacy.medals[0]!=7||
       legacy.mission!=2||legacy.beat!=1||legacy.points!=150)return 9;
    // A stale debrief cannot advance the campaign. A replay of an unearned
    // chapter (including a recorded-flight shortcut) cannot grant its finish.
    flight.result=sim::Result::won; flight.medals=7;
    if(legacy.award(flight,true,5)||legacy.award(repeat,false,5)||legacy.medals[1]||
       legacy.unlocked(3)||legacy.mission!=2||legacy.beat!=1||legacy.points!=150)return 20;
    for(int bad:{-1,0,2,4,6,8,15}) {
        flight.medals=bad;
        if(legacy.award(flight,false,5)||legacy.medals[1]||legacy.mission!=2)return 21;
    }
    for(int n=2;n<=5;++n) {
        const int next=std::min(n+1,5);
        auto campaign=sim::campaign::launch(state,n);
        campaign.result=sim::Result::lost;
        if(legacy.award(campaign,false,5)!=0||legacy.mission!=n)return 10;
        campaign.result=sim::Result::won; campaign.medals=3;
        if(legacy.award(campaign,false,5)!=3||legacy.mission!=next||legacy.briefPending!=(n<5)||
           legacy.actComplete!=(n==5)||legacy.continuing()!=(n<5)||legacy.entry(n)!=Entry::replay||
           legacy.beat!=0||legacy.points!=0||!legacy.unlocked(next)||!legacy.valid(15))return 11;
    }
    auto done=legacy;
    done.upgrade();
    auto finale=sim::campaign::launch(state,5);
    finale.result=sim::Result::won; finale.medals=7;
    if(done.award(finale,false,5)||done.award(finale,true,5)!=4||done.award(finale,true,5)||
       !done.actComplete||done.continuing()||done.mission!=5||done.beat||done.briefPending||
       done.medals[4]!=7||done.unlocked(6)||!done.valid(15))return 22;
    auto invalid=done;
    invalid.briefPending=true;
    if(invalid.valid(15))return 23;
    invalid=done; invalid.mission=4;
    if(invalid.valid(15))return 24;
    invalid=done; invalid.medals[4]=0;
    if(invalid.valid(15))return 25;
    for(int slot=0;slot<3;++slot)legacy.equip(std::size_t(slot),-1);
    if(legacy.livery!=std::array{5,5,1}||!legacy.valid(15))return 12;
    legacy.equip(2,1);
    if(legacy.livery[2]!=0)return 13;
    legacy.start(sim::Mode::easy,1);
    legacy.upgrade();
    if(legacy.mission!=1||legacy.medals[4]!=3||legacy.livery[0]!=5||!legacy.valid(15)||
       legacy.actComplete||!legacy.continuing()||legacy.entry(1)!=Entry::replay)return 14;
    // The new campaign and a detached replay can now share a chapter.
    if(legacy.award(repeat,true,5)||legacy.mission!=1||!legacy.briefPending)return 26;
    auto fresh=legacy;
    if(fresh.award(repeat,false,5)||fresh.mission!=2||!fresh.briefPending)return 27;
    auto broken=legacy;
    broken.medals[1]=0;
    if(broken.valid(15))return 15;
    broken=legacy;
    broken.livery[2]=3;
    if(broken.valid(15))return 16;
    broken=legacy;
    broken.mission=2; broken.beat=3; broken.briefPending=false;
    if(broken.valid(15))return 17;
    broken=legacy;
    broken.points=std::numeric_limits<int>::max();
    if(broken.valid(15))return 18;
    return 0;
}
