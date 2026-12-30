#pragma once
#include "game/saves.hpp"
#include "world/sea.hpp"
#include "sim/combat.hpp"
#include "sim/coast.hpp"
#include "ui/menu.hpp"
#include <cmath>

namespace game {
struct Snapshot {
    sim::State current=sim::airStart(sim::Mode::easy,{0,easy::start_height_m,0});
    sim::Encounter fight=sim::practice();
    glm::vec3 origin{0.f};
};

class Session : public Snapshot {
    Snapshot checkpoint;
    int flaps{},trim{};
    bool held{},detached{};
    void sync() {
        previous=shown=current;
        autoSave=0;
        shownTime=double(current.ticks)*sim::tick;
        shifts=0; rescued=false;
        flaps=trim=0;
    }
    void saveBeat(Saves& saves) {
        Progress progress;
        progress.record(fight);
        // Use the same safe starts for Retry and Continue. A timer almost
        // expired, awkward bank or empty rack cannot poison a checkpoint.
        checkpoint.current=current;
        checkpoint.origin=glm::vec3(0.f);
        const bool extended=fight.route.phase!=sim::outbound::Phase::none;
        checkpoint.fight=progress.launch(checkpoint.current,fight.mission,fight.difficulty,extended);
        checkpoint.fight.clean=false;
        if(!detached) {
            static_cast<Progress&>(saves.pilot)=progress;
            saves.request();
        }
    }
    static int edge(float v,int& last) {
        const int next=int(v>0)-int(v<0);
        const int result=next!=last?next:0;
        last=next;
        return result;
    }
  public:
    sim::State previous=current,shown=current;
    double shownTime{},autoSave{};
    unsigned shifts{};
    bool rescued{},needsBriefing{},onRamp{};
    bool replayMission() const {return detached;}

    void start(ui::Action action,ui::Menu& menu,Saves& saves,bool airborne,int chapter=1,
               bool fullApproach=false) {
        using A=ui::Action;
        // Relocating on the chart preserves the active aircraft, including a
        // resumed flight whose aircraft differs from the new-flight menu.
        const bool relocate=airborne&&action==A::flyTo;
        const auto mode=relocate?current.mode:menu.options.mode;
        const auto selected=relocate?current.jet:menu.options.aircraft;
        auto& pilot=saves.pilot;
        needsBriefing=onRamp=false;
        if(action==ui::Action::checkpoint) {
            static_cast<Snapshot&>(*this)=this->checkpoint;
            (void)rebase();
        } else {
            const auto priorJet=current.jet;
            const auto priorMode=current.mode;
            const auto priorLevel=fight.difficulty;
            const bool wasReplay=detached;
            detached=false;
            origin=glm::vec3(0.f);
            fight=sim::practice(selected,action==A::range);
            const auto spawn=glm::vec3(0,easy::start_height_m,0);
            if(action==A::newGame||action==A::continueGame||action==A::finish||
               action==A::startMission||action==A::advanceMission) {
                const bool fromResult=action==A::finish;
                if(action==A::newGame) {
                    pilot.start(mode,menu.options.difficulty,selected);
                } else if(action==A::startMission) {
                    detached=true;
                    if(chapter<1||chapter>available||(!host::quiet&&pilot.entry(chapter)!=LogEntry::replay))
                        chapter=1;
                } else if(fromResult) {
                    chapter=menu.number;
                    detached=wasReplay||menu.victory||!pilot.continuing()||chapter!=pilot.mission;
                    if(!detached)pilot.select(chapter); // Explicit restart after a loss.
                }
                // Next mission and Continue both load the saved chapter.
                // Only award() advances it, once, at a campaign victory.
                const int number=detached?chapter:pilot.mission;
                current=detached?sim::onRunway(fromResult?priorMode:mode,fromResult?priorJet:selected):
                                 sim::onRunway(sim::Mode(pilot.mode),pilot.campaignJet);
                const auto level=detached?(fromResult?priorLevel:sim::Difficulty(menu.options.difficulty)):
                                 sim::Difficulty(pilot.difficulty);
                const Progress restart{};
                const auto& progress=detached?restart:static_cast<const Progress&>(pilot);
                // Direct quiet exercises keep their focused final approach.
                const bool enabled=(features::swan_route&&number==sim::campaign::swans)||
                                   (features::tide_route&&number==sim::campaign::barges)||
                                   (features::needle_route&&number==sim::campaign::precision)||
                                   (features::peel_route&&number==sim::campaign::submarine);
                const bool full=enabled&&(!host::quiet||!detached||fullApproach);
                fight=progress.launch(current,number,level,full);
                menu.number=fight.mission;
                needsBriefing=detached||pilot.briefPending;
                if(!detached)saves.request();
            } else if(action==ui::Action::runway)current=sim::onRunway(mode,selected);
            else if(action==A::approach)current=sim::approach(mode,selected);
            else if(action==A::resumeFree) {
                current=pilot.resume(); menu.destination=pilot.destination;
            } else if(action==A::flyTo) {
                const auto point=::world::places()[std::size_t(menu.destination)].position;
                const auto from=point+glm::vec3(0,play_data::arrival_height_m,play_data::approach_offset_m);
                current=sim::airStart(mode,menu.destination==0?spawn:from,0,easy::cruise_mps,selected);
            } else current=sim::airStart(mode,spawn,0,easy::cruise_mps,selected);
            if(!fight.campaign&&!fight.sparring)fight.stock={};
            if(!fight.campaign)fight.difficulty=sim::Difficulty(menu.options.difficulty);
            (void)rebase();
            this->checkpoint=*this;
        }
        sync();
        held=action==ui::Action::checkpoint;
    }
    // Every live briefing is at Fort Loofah. Keep the aircraft and course
    // stowed until the film hands control to the first airborne checkpoint.
    void board() {
        const auto number=fight.mission;
        origin=glm::vec3(0.f);
        current=sim::onRunway(current.mode,current.jet);
        fight=sim::wetFeet(current);
        fight.mission=number;
        onRamp=true;
        sync();
    }
    void depart(Saves& saves) {
        if(onRamp) {
            static_cast<Snapshot&>(*this)=checkpoint;
            sync();
            onRamp=false;
        }
        if(needsBriefing&&!detached) {
            saves.pilot.briefPending=false;
            saves.request();
        }
        needsBriefing=false;
    }
    void remember(Saves& saves,int point) {
        if(!saves.ready||saves.readOnly||current.bailed||fight.sparring)return;
        if(!fight.campaign)saves.pilot.mark(current,origin,point);
        saves.request();
        autoSave=0;
    }
    bool retry(const engine::input::State& k) {
        if(!k.down(Do::reset))held=false;
        if(held||k.heldFor(Do::reset)<play_data::retry_hold_s)return false;
        held=true;
        return true;
    }
    sim::Input read(const engine::input::State& k,bool inverted) {
        return {(inverted?1.f:-1.f)*k.stick(Do::pitch).y,k.stick(Do::roll).x,k.axis(Do::yaw),
                k.axis(Do::throttle),k.down(Do::brakes),k.pressed(Do::gear),edge(k.axis(Do::flaps),flaps),
                edge(k.axis(Do::trim),trim),k.pressed(Do::reset)};
    }
    static sim::CombatInput triggers(const engine::input::State& k,bool order) {
        return {k.down(Do::guns),k.pressed(Do::missile),k.pressed(Do::orange),k.pressed(Do::flares),k.pressed(Do::lock),order};
    }
    void simulate(sim::Input in,sim::CombatInput buttons,Saves& saves,int destination) {
        const auto p=current.position+origin;
        const sim::Environment env{.ground=::world::height(p.x,p.z),.runwayCenter=::runway::center-origin,
                                   .obstacle=::world::obstacle,
                                   .noBail=fight.mission==sim::campaign::precision||sim::outbound::coastal(fight)||
                                           ::world::protectedFlight(p.x,p.z)};
        previous=current;
        sim::step(current,sim::coast::controls(current,fight,in),env);
        const auto beat=fight.beat;
        const auto phase=fight.route.phase;
        const auto station=fight.route.station;
        if(fight.campaign||fight.sparring) {
            sim::combat(fight,current,buttons,env,{.height=::world::height,.blocked=::world::blocked,.wave=::world::sea::height});
        } else {
            // Free Flight is unarmed. Keep rescue and the ramp idle without predicting fruit.
            fight.stock={};
            sim::combat(fight,current,{},env);
        }
        if(fight.campaign&&(beat!=fight.beat||phase!=fight.route.phase||station!=fight.route.station))
            saveBeat(saves);
        if(previous.bailed&&!current.bailed) {
            previous=shown=current;
            shownTime=double(current.ticks)*sim::tick;
            rescued=true;
        }
        autoSave+=sim::tick;
        if(autoSave>=play_data::auto_save_s)remember(saves,destination);
    }
    glm::vec3 rebase() {
        const glm::vec3 flat{current.position.x,0,current.position.z};
        if(glm::length(flat)<play_data::step_m)return glm::vec3(0.f);
        const glm::vec3 delta=glm::round(flat);
        origin+=delta; current.position-=delta;
        previous.position-=delta;shown.position-=delta;
        sim::shift(fight,delta);
        ++shifts;
        return delta;
    }
    float interpolate(double remainder) {
        if(!current.ticks)return 0;
        // A forced recovery changes velocity in one tick. Present the corrected
        // pose at that tick to avoid blending through the surface, then wait
        // until the normal interpolation clock catches up.
        const bool jump=previous.discontinuities!=current.discontinuities;
        const double instant=jump?double(current.ticks)*sim::tick:double(previous.ticks)*sim::tick+remainder;
        const float elapsed=float(std::max(0.,instant-shownTime));
        // The first tick after launch or a resume can leave a fraction of a millisecond.
        // Keep both poses until the view advances far enough for the director to measure a pace.
        if (elapsed<play_data::min_pose_s)return 0;
        shown=jump?current:sim::interpolate(previous,current,float(remainder/sim::tick));
        shownTime=instant;
        return elapsed;
    }
    void debrief(ui::Menu& menu,Saves& saves) const {
        menu.show(ui::Page::debrief,true,fight.campaign,fight.sparring);
        menu.victory=fight.result==sim::Result::won;
        menu.replayMission=detached;
        menu.medals=fight.medals; menu.points=fight.score; menu.added=0;
        if(menu.victory) {
            menu.outcome=fight.mission==1?"Wheels dry. Feet wet. You'll do.":
                         std::string(sim::campaign::plan(fight.mission).finish);
            menu.added=saves.pilot.award(fight,detached,available);
            saves.request();
        } else {
            static constexpr std::array causes{"Try the last checkpoint.","The rescue crew brought a towel.",
                "Juiced! Try a fresh flight.","Time's up. Try the checkpoint again.","Stay inside the course.",
                "Gate missed. Follow the lead with wings level."};
            menu.outcome=causes[std::size_t(fight.reason)];
        }
    }
};
} // namespace game
