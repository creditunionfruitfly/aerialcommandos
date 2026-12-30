#pragma once
#include "play_data.hpp"
#include "sim/campaign.hpp"
#include "missile_data.hpp"
#include "gag_data.hpp"
#include "sortie_data.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace game {
inline constexpr int missions=int(play_data::mission_count);
static_assert(missions == std::size(sim::campaign::book));
enum class LogEntry { locked, start, resume, replay };

// Save the last safe approach, never an awkward bank or a failing timer.
struct Progress {
    int beat{}, points{}, pops{}, hits{}, mouthfuls{};
    int section{},station{},stores{};
    bool found{};
    bool savesMissiles(int chapter) const {
        return section==int(sim::outbound::Phase::tank)||(section&&chapter==sim::campaign::submarine);
    }
    void record(const sim::Encounter& f) {
        beat=int(f.beat);
        section=beat?0:int(f.route.phase);
        station=section?f.route.station:0;
        stores=section&&f.mission==sim::campaign::barges?f.stock.oranges:
               savesMissiles(f.mission)?f.stock.missiles:0;
        points=f.score; pops=f.popped; hits=f.hits; mouthfuls=f.bottle.mouthfuls;
        found=f.secret;
    }
    void apply(sim::Encounter& f) const {
        if(!beat&&!section)return;
        if(section&&f.mission==sim::campaign::barges)f.stock.oranges=stores;
        if(savesMissiles(f.mission))f.stock.missiles=stores;
        f.score=points; f.popped=pops; f.hits=hits;
        f.bottle.count=f.bottle.mouthfuls=mouthfuls;
        f.secret=found;
        if(found)for(auto& v:f.vessels)if(v.kind==sim::Kind::duck&&v.hidden)v.active=false;
    }
    sim::Encounter launch(sim::State& jet,int number,sim::Difficulty level,bool flyRoute=false) const {
        using Phase=sim::outbound::Phase;
        const bool route=flyRoute&&number>=sim::campaign::swans&&number<=sim::campaign::last&&!beat;
        auto f=route?sim::outbound::launch(jet,number,Phase(section),station):
                     sim::campaign::launch(jet,number,sim::Beat(beat));
        if(flyRoute&&number>=sim::campaign::barges&&beat) {
            f.route.phase=Phase::arrived;
            f.secondsLeft=sim::outbound::duration(number);
        }
        f.difficulty=level;
        if(!section||route)apply(f);
        return f;
    }
};
struct Logbook : Progress {
    bool campaign{}, freeFlight{};
    bool briefPending{}, actStarted{}, actComplete{};
    int mission=1, difficulty=1, mode{}, freeMode{};
    // Old saves predate aircraft selection. Missing fields keep the Tangent.
    sim::Jet campaignJet=sim::Jet::tangent, freeJet=sim::Jet::tangent;
    std::vector<int> medals=std::vector<int>(missions);
    // One mission number per finish, clean-run or hidden-duck award.
    // Zero selects the aircraft's original decoration.
    std::array<int,3> livery{};
    glm::vec3 position{0.f};
    float heading{}, speed{};
    bool grounded{};
    int destination{};

    bool valid(int destinations) const {
        const auto known=[](sim::Jet jet){return jet>=sim::Jet::tangent && jet<=sim::Jet::zephyrPeel;};
        if (!known(campaignJet) || !known(freeJet)) return false;
        if (!sim::campaign::valid(mission,beat) || difficulty<0 || difficulty>2 ||
            mode<0 || mode>1 || freeMode<0 || freeMode>1 || medals.size()!=missions) return false;
        const auto capacity=section&&mission==sim::campaign::barges?sim::loadout(campaignJet).oranges:
                            savesMissiles(mission)?int(missile_data::carried):0;
        if(!sim::outbound::valid(mission,section,station) ||
           (section&&(!campaign||beat||briefPending)) || stores<0||stores>capacity)return false;
        if (points<0 || pops<0 || hits<0 || mouthfuls<0 || points>int(sortie_data::score_ceiling) ||
            pops>int(sortie_data::score_ceiling) || hits>int(sortie_data::score_ceiling) ||
            mouthfuls>int(gag_data::dogfight_most_per_mission) || (briefPending&&beat))return false;
        for (int n=1;n<=missions;++n) {
            const int bits=medals[std::size_t(n-1)];
            if(bits && (bits<0 || bits>7 || !(bits&1) || !unlocked(n)))return false;
        }
        if(!unlocked(mission))return false;
        if(actComplete&&(!campaign||mission!=sim::campaign::last||briefPending||beat||
                         !(medals[std::size_t(mission-1)]&1)))return false;
        for(std::size_t i=0;i<livery.size();++i)if(!owned(i,livery[i]))return false;
        using namespace play_data;
        return destination>=0 && destination<destinations && std::isfinite(heading) &&
            std::abs(position.x)<=max_east_south_m && std::abs(position.z)<=max_east_south_m &&
            position.y>=0 && position.y<=max_height_m && speed>=0 && speed<=max_save_speed;
    }
    bool unlocked(int n) const {
        return n==1 || (n>1 && n<=sim::campaign::last && (medals[std::size_t(n-2)]&1));
    }
    bool continuing() const {return campaign&&!actComplete;}
    LogEntry entry(int n) const {
        if(!unlocked(n))return LogEntry::locked;
        // A new playthrough keeps previous medals. Even if its next mission
        // has the same number, a logbook replay must leave Continue untouched.
        if(medals[std::size_t(n-1)]&1)return LogEntry::replay;
        if(!campaign&&n==1)return LogEntry::start;
        if(continuing()&&mission==n)return LogEntry::resume;
        return LogEntry::locked;
    }
    bool owned(std::size_t kind,int n) const {
        return kind<livery.size() && (!n || (n>0 && n<=sim::campaign::last &&
               (medals[std::size_t(n-1)] & (1<<kind))));
    }
    void equip(std::size_t kind,int direction) {
        if(kind>=livery.size()||!direction)return;
        auto& n=livery[kind];
        constexpr int count=sim::campaign::last+1;
        do n=(n+count+(direction<0?-1:1))%count; while(!owned(kind,n));
    }
    void select(int number) {
        if(!unlocked(number))return;
        static_cast<Progress&>(*this)={};
        mission=number; campaign=briefPending=actStarted=true; actComplete=false;
    }
    void start(sim::Mode control, int level, sim::Jet selected=sim::Jet::tangent) {
        campaignJet=selected;
        mode=int(control); difficulty=level;
        select(1);
    }
    // M3 saved a completed Wet Feet in slot one at beat zero. Move only
    // that legacy save to Swan Song, never an in-progress replay.
    void upgrade() {
        if(!actStarted&&campaign&&mission==1&&!beat&&(medals[0]&1))select(2);
        actStarted=true;
    }
    int award(const sim::Encounter& f,bool replay,int last) {
        if(f.result!=sim::Result::won||!f.campaign||!unlocked(f.mission)||f.mission>last||
           f.medals<1||f.medals>7||!(f.medals&1))return 0;
        auto& earned=medals[std::size_t(f.mission-1)];
        // A replay can fill a missing medal only on a previously won
        // flight. Only the active campaign can grant a first finish.
        if(replay ? !(earned&1) : (!continuing()||mission!=f.mission))return 0;
        const int added=f.medals&~earned;
        earned|=f.medals;
        if(!replay) {
            select(std::min(last,f.mission+1));
            if(f.mission==sim::campaign::last) {
                // Keep mission 5 in the save, without queuing its briefing.
                actComplete=true;
                briefPending=false;
            }
        }
        return added;
    }
    void mark(const sim::State& jet, glm::vec3 origin, int point) {
        freeFlight=true;
        freeMode=int(jet.mode);
        freeJet=jet.jet;
        position=jet.position+origin;
        speed=jet.speed;
        heading=jet.heading;
        grounded=jet.grounded;
        destination=point;
    }
    // A free-flight position resumes in trimmed flight to avoid loading into an unrecoverable dive.
    sim::State resume() const {
        const auto control = static_cast<sim::Mode>(freeMode);
        if (grounded) return sim::onRunway(control,freeJet);
        return sim::airStart(control,position,heading,speed,freeJet);
    }
};

// Preserve saved chapters even in a build with fewer routes. A pilot can
// still choose New Campaign, but a hidden route must never restart at takeoff.
struct CampaignAccess {
    int last;
    std::array<bool,sim::campaign::last> approaches;

    constexpr bool includes(int chapter) const {return chapter>0&&chapter<=last;}
    constexpr bool extended(int chapter) const {
        return includes(chapter)&&approaches[std::size_t(chapter-1)];
    }
    bool resume(const Logbook& book) const {
        return book.continuing()&&includes(book.mission)&&(!book.section||extended(book.mission));
    }
    LogEntry entry(const Logbook& book,int chapter) const {
        if(!includes(chapter))return LogEntry::locked;
        const auto row=book.entry(chapter);
        return row==LogEntry::resume&&!resume(book)?LogEntry::locked:row;
    }
};
} // namespace game
