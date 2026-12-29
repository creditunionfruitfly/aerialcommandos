#include "film/opening.hpp"
#include "film_cut.hpp"
#include "art/library.hpp"
#include <algorithm>
#include <numbers>

namespace film {
namespace d=cinema_data;
using glm::vec3;
constexpr vec3 up{0,1,0};
static_assert(opening::seconds==d::seconds);
static_assert(std::size(opening::shots)==std::size(opening::sets));

void Opening::load(host::World& world) {
    auto& stage=world.stage;
    cut=engine::camera::Film(opening::shots);
    objects.clear();
    visible.assign(std::size(opening::models),false);
    for(const auto* name:opening::models) {
        const auto object=art::imported(world,name).object;
        (void)stage.move(object,glm::mat4(1),engine::stage::Motion::teleport);
        (void)stage.show(object,false);
        (void)stage.layers(object,unsigned(d::set_layer));
        objects.push_back(object);
    }
}

void Opening::begin([[maybe_unused]] void* window,[[maybe_unused]] const std::filesystem::path& folder,
                    [[maybe_unused]] const ui::Options& options,bool replay) {
    running=true;
    extras=replay;
    started=false;
    skip.reset();
    cut.play();
#ifdef CAPY_MOVIE
    if(!host::quiet)(void)video.start(window,folder,options.gains[0]*d::fallback_gain,options.captions);
#endif
}

std::string_view Opening::shot() const {
    return decoded()?"Bath Time's Over":opening::names[cut.shot()];
}
std::string_view Opening::caption() const {return subtitle(time());}

engine::gpu::Lighting Opening::light() const {
    const auto front=-cut.state().forward();
    const auto right=glm::normalize(glm::cross(up,front));
    return {.clear=glm::vec4(opening::sets[cut.shot()].background,1),
            .direction=glm::normalize(front+up*d::key_up+right*d::key_across),.radiance=d::fill};
}

void Opening::sets(host::World& world) {
    auto& stage=world.stage;
    const float frame=1+cut.time()*opening::fps;
    std::array<bool,std::size(opening::models)> show{};
    const auto set=opening::sets[cut.shot()].model;
    // A previous free flight rebases hidden models as well. The director's
    // film tracks always use the miniature's own metre-space coordinates.
    if(!visible[set])(void)stage.move(objects[set],glm::mat4(1),engine::stage::Motion::teleport);
    show[set]=true;
    for(const auto& m:opening::movers) {
        const auto& track=m.keys;
        if(frame<track.front().frame||frame>=track.back().frame+1)continue;
        const auto it=std::upper_bound(track.begin(),track.end(),frame,
            [](float f,const auto& key){return f<key.frame;});
        const auto& a=*(it-1);
        const auto& b=it==track.end()?a:*it;
        const float t=a.frame==b.frame?0.f:(frame-a.frame)/(b.frame-a.frame);
        const float yaw=a.yaw+std::remainder(b.yaw-a.yaw,2*std::numbers::pi_v<float>)*t;
        const auto pose=glm::rotate(glm::translate(glm::mat4(1),glm::mix(a.at,b.at,t)),yaw,up);
        show[m.model]=true;
        using engine::stage::Motion;
        (void)stage.move(objects[m.model],pose,visible[m.model]?Motion::continuous:Motion::teleport);
    }
    for(std::size_t i=0;i<objects.size();++i)if(visible[i]!=show[i]) {
        (void)stage.show(objects[i],show[i]);
        visible[i]=show[i];
    }
}

void Opening::end(host::World& world,audio::Deck& deck) {
    video.stop();
    cut.stop();
    if(soundtrack)(void)deck.sounds.stop(soundtrack);
    soundtrack={};
    for(std::size_t i=0;i<objects.size();++i)if(visible[i]) {
        (void)world.stage.show(objects[i],false);
        visible[i]=false;
    }
    running=false;
}

bool Opening::update(float seconds,host::World& world,audio::Deck& deck,flight_camera::Rigs& views,const ui::Options& options) {
    skip.update(seconds);
    if(skip.amount>=1) {end(world,deck);return false;}
    if(decoded()) {
        const auto result=video.update(seconds,skip.amount);
        if(result==Playback::playing)return true;
        if(result==Playback::finished) {end(world,deck);return false;}
        cut.play(float(video.time()));
        video.stop();
    }
    if(!started && seconds>0) {
        if(!host::quiet)
            soundtrack=deck.sounds.play("film/bath_times_over",{.volume=d::fallback_gain,.from=cut.time(),
                                        .group=engine::sound::groups::all});
        started=true;
    }
    cut.update(seconds);
    if(!cut.playing()){end(world,deck);return false;}
    sets(world);
    auto pose=cut.state();
    pose.lens.frame=d::width/d::height;
    if(options.steady)pose.lens.stop=pose.lens.shutter=pose.handheld=0;
    views.cameras.offer(flight_camera::View::film,pose,{int(cam_film::priority),0,0,"Bath Time's Over"});
    views.step(seconds);
    return true;
}

void Opening::paint(ui::Canvas& canvas,bool captionsOn) const {
    const float t=time();
    if(decoded())canvas.rect(0,0,canvas.w,canvas.h,ui::ink);
    else if(t>=d::title_s) {
        const float scale=std::min(canvas.w/d::width,canvas.h/d::height);
        const float w=scale*d::title_width;
        const float alpha=glm::smoothstep(0.f,d::title_fade_s,t-d::title_s)*
                          glm::smoothstep(0.f,d::title_tail_s,d::seconds-t);
        canvas.image(canvas.art.command,(canvas.w-w)*.5f,(canvas.h-d::height*scale)*.5f+d::title_y*scale,
                     w,w/d::title_aspect,{1,1,1,alpha});
    }
    letterbox(canvas,captionsOn?caption():std::string_view{},skip.amount);
}
} // namespace film
