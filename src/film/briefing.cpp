#include "briefing.hpp"
#include "art/library.hpp"
#include "brief_data.hpp"
#include "film/framing.hpp"
#include "film_cut.hpp"
#include "sim/campaign.hpp"
#include "gag_data.hpp"
#include "officer.hpp"
#include "stairs_data.hpp"
#include "world/detail.hpp"
#include <numbers>

namespace film {
namespace b=brief_data;
using glm::vec3,glm::mat4;
constexpr vec3 up{0,1,0},right{1,0,0};
constexpr std::array starts{b::introduce_s,b::call_sign_s,b::reply_s,b::name_s};
static_assert(std::size(speech::ids)==starts.size()*sim::campaign::last);
static_assert(std::size(speech::opening)==std::size(speech::ids));

struct Briefing::Officer final : engine::animation::Finish {
    int jaw{}, head{};
    float time{}, gape{};
    std::array<float,15> speech{};
    explicit Officer(const engine::animation::Rig& rig) : jaw(rig.bone("jaw")),head(rig.bone("head")) {
        if(jaw<0||head<0)throw std::runtime_error("Colonel needs head and jaw controls");
    }
    void apply(engine::animation::Player& pose,const Frame&) override {
        const auto tilt=glm::radians(b::head_shift_deg)*std::sin(time);
        (void)pose.amend([&](std::span<engine::animation::Transform> bones,std::span<float>) {
            auto& chin=bones[std::size_t(jaw)].rotation;
            chin=glm::normalize(chin*glm::angleAxis(-glm::radians(b::jaw_speech_deg)*gape,right));
            auto& skull=bones[std::size_t(head)].rotation;
            skull=glm::normalize(skull*glm::angleAxis(tilt,up));
        });
        for(std::size_t i=1;i<speech.size();++i)if(speech[i]>b::face_min)
            (void)pose.morph("viseme_"+std::string(engine::animation::MOUTH_SHAPES[i]),speech[i]);
        const float blink=1-std::min(std::abs(time-b::blink_s),std::abs(time-b::blink_again_s))/b::lid_sec;
        if(blink>0) {
            (void)pose.morph("eyeBlinkLeft",blink);
            (void)pose.morph("eyeBlinkRight",blink);
        }
    }
};

std::string_view Briefing::shot() const { return briefing::names[cut.shot()]; }

void Briefing::load(host::World& world) {
    auto& stage=world.stage;
    engine::render::MeshBuilder builder;
    ::world::detail::Batch patch;
    patch.box(b::cover,b::patch_size,b::patch_tint);
    patch.submit(builder,{.name="Cadet"});
    cover=stage.spawn(stage.load(builder.finish(),"Blank name tape"));
    stairs=art::imported(world,"stairs.pack").object;
    const auto& officer=art::imported(world,"marmalade.pack");
    art::solidFur(world,officer);
    actor=officer.object;
    const auto* skeleton=stage.rig(officer.model);
    if(!skeleton)throw std::runtime_error("Missing Marmalade rig");
    colonel=std::make_shared<Officer>(*skeleton);
    if(!stage.finish(actor,colonel))throw std::runtime_error("Cannot bind Marmalade's expressions");
    cut=engine::camera::Film(briefing::shots);
    for(auto object:{actor,stairs,cover})(void)stage.show(object,false);
}

void Briefing::begin(host::World& world,const sim::State& jet,int mission) {
    base=std::size_t(std::clamp(mission,1,sim::campaign::last)-1)*starts.size();
    auto& stage=world.stage;
    const auto place=[&](auto object,vec3 at,float degrees) {
        const auto matrix=glm::rotate(glm::translate(jetPose(jet),at),glm::radians(degrees),up);
        (void)stage.move(object,matrix,engine::stage::Motion::teleport);
        (void)stage.show(object,true);
    };
    place(actor,officer::position,officer::yawDeg);
    place(stairs,stairs_data::position,stairs_data::yawDeg);
    if(mission==1)place(cover,vec3(0.f),0);
    if(!stage.play(actor,"idle",true,0))throw std::runtime_error("Missing officer's idle");
    skip.reset(); speaker=-1;
    cut.play();
}

void Briefing::showOfficer(engine::stage::Stage& stage,bool visible) const {
    if(stage.visible(actor)==visible)return;
    for(auto object:{actor,stairs})(void)stage.show(object,visible);
}

void Briefing::end(host::World& world,art::Controls& pilot) {
    cut.stop();
    for(auto object:{actor,stairs,cover})(void)world.stage.show(object,false);
    pilot.speech={};
    pilot.action=::game::gestureAt({});
}

bool Briefing::update(FirstPose::Step step,host::World& world,art::Controls& pilot,audio::Deck& deck,
                      flight_camera::Rigs& views,const ui::Options& options) {
    skip.update(step.input);
    const float seconds=step.scene;
    cut.update(seconds);
    if(!cut.playing()||skip.amount>=1) {
        end(world,pilot);
        return false;
    }
    deck.time(seconds);
    for(std::size_t i=0;i<starts.size();++i)if(cut.passed(starts[i])) {
        speaker=int(i);
        deck.say(speech::ids[base+i],true);
    }
    const float t=cut.time();
    if(cut.passed(b::rattle_s))deck.vitamin("vitamins_rattle_full");
    if(cut.passed(b::bottle_s+gag_data::preflight_seconds*gesture::fly_from))deck.vitamin("vitamins_pour");
    if(cut.passed(b::gulp_s))deck.briefingGulp();
    if(cut.passed(b::pencil_s))deck.finishGulp(base==0);
    if(cut.passed(b::salute_s))(void)world.stage.play(actor,"salute",false);
    const float pouring=t-b::bottle_s;
    sim::Bottle bottle;
    bottle.visible=pouring>=0&&pouring<gag_data::preflight_seconds;
    bottle.seconds=pouring;
    bottle.fill=pouring/gag_data::preflight_seconds<b::fill_fraction?gag_data::preflight_fill_0:gag_data::preflight_fill_1;
    const float hold=pouring<gag_data::preflight_seconds*gesture::lower?0.f:
        1-glm::smoothstep(b::gulp_s,b::gulp_s+b::answer_release_s,t);
    pilot.action=::game::gestureAt(bottle,true,hold);
    // The preflight mouthful waits until the end of his muffled reply.
    auto& throat=pilot.action.throat;
    for(std::size_t i=0;i<throat.size();++i) {
        const float progress=(t-b::gulp_s)*float(throat.size())/b::answer_release_s;
        throat[i]=1-glm::smoothstep(0.f,1.f,std::abs(progress-float(i)));
    }
    pilot.time=colonel->time=t;
    colonel->gape=0; colonel->speech={}; pilot.speech={};
    if(speaker>=0) {
        const auto i=std::size_t(speaker);
        const auto frame=std::size_t((t-starts[i])*speech::fps);
        const auto& levels=speech::opening[base+i];
        if(frame<std::size(levels)) {
            auto viseme=host::quiet?std::array<float,15>{}:deck.mouth();
            const float envelope=levels[frame];
            // At first load or in silent recordings, the same recorded envelope
            // drives the jaw while the mixer's phoneme analysis becomes ready.
            if(*std::max_element(viseme.begin()+1,viseme.end())<b::mouth_min)viseme[10]=envelope;
            if(speaker==2) {
                pilot.speech=viseme;
                pilot.action.jaw=std::max(pilot.action.jaw,glm::radians(b::jaw_speech_deg)*envelope);
            } else {
                colonel->gape=envelope;
                colonel->speech=viseme;
            }
        }
    }
    auto frame=engine::camera::within(jetPose(pilot.jet),cut.state());
    if(options.steady)frame.lens.stop=frame.lens.shutter=frame.handheld=0;
    views.cameras.offer(flight_camera::View::film,frame,{int(cam_film::priority),0,0,"Briefing"});
    views.step(seconds);
    return true;
}

void letterbox(ui::Canvas& c,std::string_view line,float skip,bool decoded) {
    using namespace cinema_data;
    using namespace ui;
    const auto frame=framing(c.w,c.h,decoded);
    const float top=frame.top,side=frame.side;
    c.rect(0,0,c.w,top,ink);c.rect(0,c.h-top,c.w,top,ink);
    c.rect(0,0,side,c.h,ink);c.rect(c.w-side,0,side,c.h,ink);
    if(!line.empty()) {
        const float w=std::min(c.w-2*caption_gutter,caption_size*(float(line.size())*.59f+2));
        const float cap=frame.captionTop;
        c.rect((c.w-w)*.5f,cap,w,plate_h,fade(ink,.87f),4);
        c.centerText(line,c.w*.5f,cap+(plate_h-caption_size)*.44f,caption_size,white);
    }
    const float x=c.w-badge_x-badge_w-side;
    c.rect(x,frame.badgeTop,badge_w,badge_h,fade(ink,.7f),4);
    c.centerText("Hold a key to skip",x+badge_w*.5f,frame.badgeTop+(badge_h-key_label)*.42f,key_label,white);
    if(skip>0)c.rect(x,frame.badgeTop+badge_h-2,badge_w*skip,2,amber);
}
void Briefing::paint(ui::Canvas& c,const audio::Deck& deck,bool captionsOn,bool delayed) const {
    if(delayed)return letterbox(c,briefing::preparing,skip.amount);
    std::string_view line=deck.caption();
    std::string simultaneous;
    if(cut.time()>=b::rattle_s&&cut.time()<b::rattle_s+b::rattle_caption_s) {
        if(!line.empty())simultaneous=std::string(line)+"   ";
        simultaneous+=gag_data::rattle_caption;
        line=simultaneous;
    }
    letterbox(c,captionsOn?line:std::string_view{},skip.amount);
}
} // namespace film
