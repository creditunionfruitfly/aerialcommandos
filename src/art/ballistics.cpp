#include "ballistics.hpp"
#include "fruit.hpp"
#include "moves.hpp"
#include <glm/gtc/quaternion.hpp>
#include <numbers>

namespace art {
using engine::stage::Stage, engine::stage::Motion;
using glm::vec3, glm::mat4;
namespace a=fruit_art;
void Prop::hide(Stage& stage) {
    if(shown)(void)stage.show(id,false);
    shown=false;
}
void Prop::pose(Stage& stage,const mat4& at,bool jump) {
    (void)stage.move(id,at,shown&&!jump?Motion::continuous:Motion::teleport);
    if(!shown)(void)stage.show(id,true);
    shown=true;
}

void Ballistics::load(Stage& stage) {
    for(std::size_t i=0;i<racks.size();++i)racks[i].model=stage.load(projectile(sim::Shot(i)),"Fruit");
    const auto cloud=stage.load(puff(),"Belt steam");
    for(auto& item:steam) {
        item.id=stage.spawn(cloud);
        (void)stage.show(item.id,false);
    }
    for(unsigned i=0;i<unsigned(a::burst_variants);++i) {
        const auto conf=stage.load(confetti(i),"Pop");
        const auto create=[&](auto& items) {
            for(std::size_t j=i;j<items.size();j+=unsigned(a::burst_variants)) {
                items[j].id=stage.spawn(conf);
                (void)stage.show(items[j].id,false);
            }
        };
        create(pops); create(holes);
    }
}
void Ballistics::reset(Stage& stage) {
    for(auto& rack:racks)for(auto& item:rack.items)item.hide(stage);
    for(auto& item:steam)item.hide(stage);
    for(auto& b:pops) { b.progress=1; b.hide(stage); }
    for(auto& b:holes) { b.progress=1; b.hide(stage); }
    used=0;
}
void Ballistics::event(const sim::Event& cue,const sim::Encounter& fight,vec3 origin) {
    const auto start=[&](Burst& burst,float radius) {
        burst.absolute=cue.position+origin;
        burst.progress=0; burst.radius=radius; burst.fresh=true;
    };
    if(cue.cue==sim::Cue::pop && cue.subject>=0 && std::size_t(cue.subject)<pops.size()) {
        const auto i=std::size_t(cue.subject);
        start(pops[i],fight.vessels[i].hull.front().radius);
    }
    if(cue.cue==sim::Cue::puncture)start(holes[puncture++%holes.size()],a::spritz_radius);
}
void Ballistics::place(Stage& stage,const sim::Encounter& fight,const sim::State& jet,vec3 origin,float lag,float dt) {
    constexpr vec3 nose{0,0,-1},up{0,1,0};
    const mat4 body=jetPose(jet);
    const float time=float(fight.ticks)*sim::tick-lag;
    const auto bursts=[&](auto& pool,float duration) {
        for(auto& b:pool) {
            if(b.progress>=1) { b.hide(stage); continue; }
            const auto t=b.progress;
            const auto p=b.absolute-origin-up*(t*t*b.radius*a::burst_drop);
            const auto rotation=glm::rotate(glm::translate(mat4(1),p),t*a::burst_spin,up);
            const auto size=std::lerp(a::burst_start,a::burst_growth,t*(2-t))*b.radius;
            b.pose(stage,glm::scale(rotation,vec3(size)),b.fresh);
            (void)stage.opacity(b.id,1-t*t);
            b.fresh=false;
            b.progress+=dt/duration;
        }
    };
    bursts(pops,a::burst_duration); bursts(holes,a::spritz_duration);
    for(std::size_t i=0;i<steam.size();++i) {
        auto& puff=steam[i];
        if(!fight.stock.overheated) {puff.hide(stage);continue;}
        const float t=glm::fract(time/a::steam_cycle+float(i)/a::steam_puffs);
        const auto p=a::steam_out+vec3(0,a::steam_lift*t*t,a::steam_trail*t);
        puff.pose(stage,glm::scale(glm::translate(body,p),vec3(a::steam_radius*(t+a::shimmer))),t<dt/a::steam_cycle);
        (void)stage.opacity(puff.id,(1-t)*fight.stock.heat);
    }
    // Keep a round paired with its simulation slot for motion vectors. Free slots before
    // assigning incoming rounds. The high-water mark is bounded by the simulation pool.
    used=0;
    for(std::size_t k=0;k<racks.size();++k) {
        auto& rack=racks[k];
        for(auto& item:rack.items)if(item.shown) {
            const auto& s=fight.shots[std::size_t(item.slot)];
            if(!s.active||std::size_t(s.kind)!=k)item.hide(stage);
        }
    }
    for(std::size_t i=0;i<fight.shots.size();++i) {
        const auto& s=fight.shots[i];
        if(!s.active)continue;
        auto& rack=racks[std::size_t(s.kind)];
        auto& pool=rack.items;
        Round* round=nullptr;
        for(auto& item:pool) {
            if(item.shown&&item.slot==int(i)) { round=&item; break; }
            if(!item.shown&&!round)round=&item;
        }
        if(!round) {
            round=&pool.emplace_back();
            round->id=stage.spawn(rack.model);
        }
        const float age=std::max(0.f,s.age-lag);
        // Ease released stores away from their hardpoints into the simulated path.
        vec3 offset{};
        if(!s.enemy) {
            if(s.kind==sim::Shot::carrot)offset=a::muzzle;
            if(s.kind==sim::Shot::orange)offset=-up*a::orange_underside;
            if(s.kind==sim::Shot::missile)offset=a::missile_sling;
            if(s.kind==sim::Shot::peel)offset=-up*a::peel_underside;
        }
        const auto p=s.position-s.velocity*std::min(s.age,lag)+
            glm::mat3(body)*offset*(1-glm::smoothstep(0.f,a::launch_s,age));
        auto at=glm::translate(mat4(1),p);
        if(glm::dot(s.velocity,s.velocity)>0)
            at*=glm::mat4_cast(glm::quat(nose,glm::normalize(s.velocity)));
        if(s.kind==sim::Shot::peel||s.kind==sim::Shot::orange)at=glm::rotate(at,age*a::spin,nose);
        if(s.glow) {
            const auto length=std::lerp(a::gun_length,a::trail_m,glm::smoothstep(0.f,a::trail_age,age));
            at=glm::translate(at,-nose*(length-a::gun_length)*.5f);
            at=glm::scale(at,{a::trail_r/a::gun_radius,a::trail_r/a::gun_radius,length/a::gun_length});
        }
        round->pose(stage,at,age<round->lastAge);
        round->slot=int(i); round->lastAge=age;
        const auto light=s.glow?a::tracer:s.kind==sim::Shot::peel?a::heat:vec3(0);
        if(light!=round->radiance) {
            (void)stage.glow(round->id,light);
            round->radiance=light;
        }
        ++used;
    }
}
} // namespace art
