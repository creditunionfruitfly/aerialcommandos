#include "outbound.hpp"

namespace {
using namespace act_rehearsal;
using wet_rehearsal::clip;
using wet_rehearsal::rad;
using Cue = game::Guidance::Cue;
using Height = game::Guidance::Height;

void turn(const State& jet, Input& stick, float bank, bool holdLift) {
    if (jet.mode == Mode::easy) {
        stick.roll = bank / (easy::bank_limit_deg * rad);
        return;
    }
    stick.roll = clip(3*(bank-jet.bank)/float(aero::airframe(jet.jet).rollRate));
    if (!holdLift) return;
    const float lift = 1 + stick.pitch * (stick.pitch > 0 ? 6 : 3);
    const float load = lift / std::max(.7f,std::cos(jet.bank));
    stick.pitch = clip((load-1)/(load >= 1 ? 6.f : 3.f));
}

void sidestep(const Sortie& r, Input& stick, glm::vec3 start, glm::vec3 right, float aim) {
    const float cross = glm::dot(r.jet.position + r.origin - start, right);
    const float drift = glm::dot(r.jet.velocity,right);
    const float limit = r.f.mission == route::precision ? needle_data::bank_limit_deg-4 : 39;
    const float bank = clip(std::atan((.25f*(aim-cross)-.81f*drift)/air_data::gravity_mps2),limit*rad);
    turn(r.jet,stick,bank,true);
}

// Rehearse with normal stick and trigger inputs, on the same streamed
// terrain as the player. No placement at the collectible or scripted pop.
struct Pilot {
    wet_rehearsal::Lesson lesson;
    glm::vec3 start, right;
    int carried;
    int sighted = -1;
    float side{};
    Cue previous = Cue::close;
    int held{};

    explicit Pilot(const Sortie& run) :
        start(run.jet.position + run.origin),
        right(std::cos(run.jet.heading),0,std::sin(run.jet.heading)),
        carried(run.f.stock.missiles) {
        if (run.f.beat == Beat::approach) {
            // This checkpoint starts on final, gear and flaps already down.
            lesson.leg = wet_rehearsal::Lesson::Leg::inbound;
            lesson.final = -2 * wet_rehearsal::hz;
        }
    }

    void steer(const Sortie& run, Input& stick, int age) const {
        // A gentle S-turn. Give the skyline pass more room, then rejoin
        // the original heading before lining up the next shot.
        const bool narrow = run.f.mission == route::barges || run.f.mission == route::submarine;
        const float offset = narrow ? 55.f : run.f.mission == route::swans ? 135.f : 90.f;
        const float aim = age >= 0 && age < play::ticks(15) ? side * offset : 0.f;
        sidestep(run,stick,start,right,aim);
    }

    void fly(Sortie& run, int frame, int reaction) {
        const auto& jet = run.jet;
        const auto& f = run.f;
        const auto& toy = play::slot(f.vessels,int(sortie_data::duck_slot));
        const auto toDuck = toy.position - jet.position;
        if (reaction >= 0 && sighted < 0 && toy.active && toy.hidden &&
            glm::length(toDuck) < sortie_data::duck_sight_m) {
            sighted = frame;
            side = glm::dot(toDuck,right) > 0 ? 1.f : -1.f;
        }
        if (f.mission == 1) {
            const bool pass = sighted >= 0 && frame-sighted >= reaction && !f.secret &&
                              carried-f.stock.missiles >= 2;
            const auto stick = lesson.controls(jet,jet.position+run.origin,f.beat,frame,pass);
            run.advance(stick,wet_rehearsal::engage(f,carried));
            return;
        }
        const auto guide = game::guidance(jet,f);
        Input stick;
        if (f.mission == route::precision) {
            if (jet.mode == Mode::sim) stick = follow(run);
            else stick.pitch = float(guide.height==Height::climb)-float(guide.height==Height::descend);
        }
        if (sighted >= 0) steer(run,stick,frame-sighted-reaction);
        const auto cue = guide.cue;
        if (cue != previous) { previous=cue; held=0; }
        const bool press = ++held == play::ticks(guidance_data::target_time_s);
        run.advance(stick,{.missile=press&&cue==Cue::launch,.orange=press&&cue==Cue::drop,
                           .lock=press&&cue==Cue::pair});
    }
};

// Branch from each real beat transition without disturbing the full run.
// Fly the rest of the course without seeking any new duck on this branch.
bool retry(const game::Logbook& saved) {
    Sortie run(saved);
    Pilot pilot(run);
    const auto& f = run.f;
    if (f.clean || f.ticks || f.mission != saved.mission || int(f.beat) != saved.beat ||
        f.hits != saved.hits || f.popped != saved.pops || f.score != saved.points ||
        f.secret != saved.found || f.bottle.mouthfuls != saved.mouthfuls ||
        (f.secret && play::slot(f.vessels,int(sortie_data::duck_slot)).active)) return false;
    for (int frame=0; frame<wet_rehearsal::maxFlight && f.result == Result::flying; ++frame)
        pilot.fly(run,frame,-1);
    if (f.result == Result::won && f.medals == (saved.found ? 5 : 1) &&
        f.secret == saved.found && !run.log.discoveries) return true;
    std::fprintf(stderr,"Retry failed at M%02d beat %d, mode %d jet %d, result %d reason %d medals %d\n",
                 saved.mission,saved.beat,saved.mode,int(saved.campaignJet),int(f.result),int(f.reason),f.medals);
    return false;
}

bool fly(game::Logbook& saved, int number, int reaction) {
    if (!saved.continuing() || !saved.briefPending || saved.mission != number ||
        saved.entry(number) != game::LogEntry::resume) return false;
    saved.briefPending=false;
    Sortie run(saved);
    Pilot pilot(run);
    const auto& f = run.f;
    int found = -1;
    for (int frame=0; frame<wet_rehearsal::maxFlight && f.result == Result::flying; ++frame) {
        const auto& toy = play::slot(f.vessels,int(sortie_data::duck_slot));
        const auto before = f.beat;
        pilot.fly(run,frame,reaction);
        if (before != f.beat) {
            saved.record(f);
            if (!saved.valid(int(world::places().size())) || !retry(saved)) return false;
        }
        if (f.secret && found < 0) {
            found = frame;
            if (pilot.sighted < 0 || frame-pilot.sighted < reaction || toy.active || toy.flat ||
                glm::distance(toy.position,run.jet.position) >= sortie_data::discovery_m) return false;
        }
        if (f.mission == route::precision && (f.hits || f.popped || f.stock.rounds || run.jet.bailed)) return false;
    }
    std::printf("M%02d mode %d jet %d, reacted in %d ticks, found at %.2f s, end %.2f s, medal mask %d\n",
                number,saved.mode,int(saved.campaignJet),reaction,double(found)/easy::tick_hz,double(f.ticks)/easy::tick_hz,
                f.medals);
    return f.result == Result::won && f.medals == 7 && found >= 0 && f.secret &&
           run.log.discoveries == 1 && run.recording.ready() && (number != 1 || run.jet.landed) &&
           run.log.checkpoints == (number == 1 ? 3 : 2) &&
           (number != route::submarine || run.log.rearmed == 1) &&
           saved.award(f,false,route::last) == 7 && saved.entry(number) == game::LogEntry::replay;
}

// Wait for the in-game clue, then steer toward the visible toy. On the
// display flight make a shallow excursion and rejoin the leader before
// the channel. Preserve the ordinary pilot's pitch, weapons and timing.
void detour(const Sortie& r, Input& stick, int age) {
    if (age < 0) return;
    if (r.f.mission == route::precision) {
        const auto right = route::courseVector(route::precision,{1,0,0});
        const auto aim = age < play::ticks(15) ? 95.f : 0.f;
        sidestep(r,stick,route::plan(route::precision).anchor,right,aim);
    } else if (!r.f.secret) {
        const auto& duck = play::slot(r.f.vessels,int(sortie_data::duck_slot));
        const auto d = duck.position - r.jet.position;
        const auto yaw = std::remainder(std::atan2(d.x,-d.z)-r.jet.heading,360*rad);
        turn(r.jet,stick,clip(6*yaw,57*rad),false);
    }
}

bool collect(game::Logbook& saved, int number, int reaction, world::Stream* tiles) {
    using namespace route_rehearsal;
    if (saved.mission != number || !saved.briefPending || saved.entry(number) != game::LogEntry::resume)
        return false;
    saved.briefPending = false;
    Sortie r(saved,true);
    RoutePilot pilot(r,r.jet.mode==Mode::sim,reaction);
    const auto& f = r.f;
    if (!outbound::active(f)) return false;
    int seen = -1, found = -1;
    for (int i=0; i<play::ticks(outbound::duration(number)) && f.result==Result::flying; ++i) {
        if (r.cinematic) {
            r.advance({},{});
            continue;
        }
        if (tiles && i%(10*hz)==0) world::test::settle(*tiles,world::projected(r.jet.position+r.origin,world::fort()));
        auto hands = pilot.inputs(r);
        if (seen < 0 && game::duckHint(r.jet,f) != game::DuckHint::quiet) {
            if (outbound::active(f)) return false;
            if (number==route::barges&&!outbound::guided(f)) return false;
            seen = i;
        }
        if (seen >= 0) detour(r,hands.axis,i-seen-reaction);
        const auto before = Fix(f);
        r.advance(hands.axis,hands.press);
        if (f.secret && found < 0) {
            const auto& duck = play::slot(f.vessels,int(sortie_data::duck_slot));
            if (seen < 0 || i-seen < reaction || duck.active || duck.flat ||
                glm::distance(duck.position,r.jet.position) >= sortie_data::discovery_m) return false;
            if (game::duckHint(r.jet,f)!=game::DuckHint::found) return false;
            found = i;
        }
        if (number == route::precision && (route::armed(f) || r.jet.bailed || f.hits || f.popped)) return false;
        if (before != Fix(f)) {
            saved.record(f);
            if (!saved.valid(int(world::places().size())) || Fix(saved) != Fix(f) || saved.found != f.secret)
                return false;
        }
    }
    std::printf("Full M%02d mode %d, found at %.2f s, end %.2f s, medal mask %d, result %d\n",
                number,saved.mode,double(found)/easy::tick_hz,double(f.ticks)/easy::tick_hz,f.medals,int(f.result));
    return found >= 0 && r.log.discoveries == 1 && f.result == Result::won && f.medals == 7 &&
           r.recording.ready() && saved.award(f,false,route::last) == 7;
}

bool fullCampaign(Mode mode, world::Stream* tiles) {
    game::Logbook saved;
    saved.start(mode,int(Difficulty::regular),Jet::tangent);
    if (tiles) world::test::settle(*tiles,world::projected(runway::center,world::fort()));
    const int reaction = play::ticks(.6f);
    if (!fly(saved,1,reaction)) return false;
    for (int n=route::swans; n<=route::last; ++n)
        if (!collect(saved,n,reaction,tiles)) return false;
    for (int n=1; n<=route::last; ++n)
        if (saved.medals[std::size_t(n-1)] != 7 || saved.entry(n) != game::LogEntry::replay) return false;
    return saved.actComplete && saved.mission == route::last && !saved.continuing() && !saved.briefPending &&
           saved.valid(int(world::places().size()));
}
} // namespace

int main() {
    bool passed = true;
    for (const auto mode : {Mode::easy, Mode::sim})
        for (const auto type : {Jet::tangent, Jet::pulpWagon, Jet::zephyrPeel}) {
            game::Logbook saved;
            saved.start(mode,int(Difficulty::regular),type);
            for (int n=1; n<=route::last; ++n) passed &= fly(saved,n,play::ticks(.6f));
            passed &= saved.actComplete && !saved.continuing() && !saved.briefPending &&
                      saved.mission == route::last && saved.valid(int(world::places().size()));
        }
    world::Stream stream;
    const auto mapped = world::test::available();
    if (mapped) stream.load(world::test::directory());
    for (const auto mode : {Mode::easy, Mode::sim})
        passed &= fullCampaign(mode,mapped ? &stream : nullptr);
    return passed ? 0 : 1;
}
