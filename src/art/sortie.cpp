#include "sortie.hpp"
#include "ballistics.hpp"
#include "duck_data.hpp"
#include "art/library.hpp"
#include "hull_art.hpp"
#include "pressure_data.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <numbers>

namespace art {
namespace {
using engine::stage::Stage, engine::stage::Model;
using glm::vec3, glm::mat4;
namespace a = hull_art;
constexpr vec3 x{1,0,0}, y{0,1,0}, z{0,0,1};
constexpr float tau = 2*std::numbers::pi_v<float>;

struct Shape final : engine::animation::Finish {
    std::array<int,3> cells{-1,-1,-1};
    std::array<float,3> scale{1,1,1};
    int crew{}, rotor{};
    float fold{}, time{};
    explicit Shape(const engine::animation::Rig& rig) {
        if (rig.bone("front")>=0) cells={rig.bone("front"),rig.bone("rear"),-1};
        else cells={rig.bone("body"),rig.bone("head"),rig.bone("tail")};
        if(cells[0]<0)throw std::runtime_error("Hull has no primary chamber");
        crew=rig.bone("crew");
        rotor=rig.bone("propeller");
    }
    void apply(engine::animation::Player& pose, const Frame&) override {
        (void)pose.amend([&](std::span<engine::animation::Transform> bones, std::span<float>) {
            for(std::size_t i=0;i<cells.size();++i) {
                if(cells[i]<0)continue;
                auto& cell=bones[std::size_t(cells[i])];
                const float slack=(1-scale[i])/(1-pressure_data::min_scale);
                const float wrinkle=slack*a::pleat*std::sin(tau*time*a::pleat_hz+float(i));
                cell.scale*=vec3(scale[i],scale[i]*(1-a::sag*slack)*(1+wrinkle),scale[i]);
                cell.rotation=glm::normalize(cell.rotation*glm::angleAxis(wrinkle+fold*a::fold_roll*(i%2?1.f:-1.f),z));
            }
            if(crew>=0 && fold>0)bones[std::size_t(crew)].scale*=a::fold_thickness;
            if(rotor>=0) {
                auto& blade=bones[std::size_t(rotor)];
                blade.rotation=glm::normalize(blade.rotation*glm::angleAxis(tau*time*a::rotation_hz,z));
            }
        });
    }
};

struct Actor : Prop {
    std::shared_ptr<Shape> shape;
    void create(Stage& stage, Model model, bool pressure=false) {
        id=stage.spawn(model);
        if(!stage.play(id,"idle",true,0))throw std::runtime_error("Missing inflatable rest clip");
        if(pressure) {
            const auto* skeleton=stage.rig(model);
            if(!skeleton)throw std::runtime_error("Missing inflatable rig");
            shape=std::make_shared<Shape>(*skeleton);
            if(!stage.finish(id,shape))throw std::runtime_error("Cannot bind pressure controls");
        }
        (void)stage.show(id,false);
    }
    void place(Stage& stage, const sim::Vessel& v, float lag, float time) {
        if(!v.active) { hide(stage); return; }
        shape->time=time;
        shape->fold=v.fold;
        for(int i=0;i<v.chambers;++i) {
            const auto& cell=v.hull[std::size_t(i)];
            shape->scale[std::size_t(i)]=sim::radius(cell)/cell.radius;
        }
        vec3 p=v.position-v.velocity*lag;
        p.y-=v.fold*v.fold*v.hull.front().radius*a::collapse_drop;
        auto poseAt=glm::translate(mat4(1),p);
        poseAt=glm::rotate(poseAt,-v.heading,y);
        poseAt=glm::rotate(poseAt,v.pitch,x);
        poseAt=glm::rotate(poseAt,-v.bank,z);
        const float size=v.kind==sim::Kind::duck?v.hull.front().radius/duck_data::body_m:1.f;
        const float thickness=std::lerp(1.f,a::fold_thickness,v.fold);
        pose(stage,glm::scale(poseAt,size*vec3(1,thickness,1)));
    }
};
} // namespace

struct Sortie::Scene {
    Stage& stage;
    std::array<Actor,4> ducks;
    std::array<Actor,3+std::size_t(pool_sizes::pilots)> squad;
    std::array<Actor,std::size_t(pool_sizes::crew)> rings, chutes;
    Actor tanker, rescue;
    Prop originalTanker;
    Ballistics fruit;
    unsigned visible{};
    explicit Scene(Stage& active):stage(active) {}
    void setup(const host::World& world) {
        fruit.load(stage);
        const auto model=[&](std::string name) {
            return imported(world,name+".pack").model;
        };
        const auto duck=model("duck"), drone=model("rindcraft");
        for(auto& d:ducks)d.create(stage,duck,true);
        squad[0].create(stage,model("pith"),true);
        squad[1].create(stage,model("peelboat"),true);
        squad[2].create(stage,model("barge"),true);
        for(std::size_t i=3;i<squad.size();++i)squad[i].create(stage,drone,true);
        // Stage uploads a single span between the first and last posed vertex.
        // The original Juice Box slot sits beside Marmalade and Tangent.
        // The reserve slot sits beside the vessels and the rescue floats.
        const auto& support=imported(world,"juicebox.pack");
        tanker.create(stage,support.model,true);
        originalTanker.id=support.object;
        if(!stage.play(originalTanker.id,"idle",true,0)||!stage.finish(originalTanker.id,tanker.shape))
            throw std::runtime_error("Cannot bind the Juice Box at boarding");
        (void)stage.show(originalTanker.id,false);
        const auto ring=model("ring"), chute=model("umbrella");
        for(auto& seat:rings)seat.create(stage,ring);
        for(auto& seat:chutes)seat.create(stage,chute);
        rescue.create(stage,ring);
    }
    void reset() {
        fruit.reset(stage);
        for(auto& d:ducks)d.hide(stage);
        for(auto& v:squad)v.hide(stage);
        for(auto& s:rings)s.hide(stage);
        for(auto& s:chutes)s.hide(stage);
        originalTanker.hide(stage); tanker.hide(stage); rescue.hide(stage); visible=0;
    }
    void place(const sim::Encounter& fight, const sim::State& jet, glm::vec3 origin, float lag, float dt, TankerView view) {
        const float time=float(fight.ticks)*sim::tick-lag;
        visible=0;
        // Tangent begins the pose buffer, so its span can only shrink by
        // keeping the earlier slot until bailout. Both idle clocks advance
        // while hidden and slots change only at an intentional camera cut.
        const bool original=view==TankerView::boarding||(!jet.bailed&&jet.jet==sim::Jet::tangent);
        tanker.shape->time=time;
        const auto placeTanker=[&](Prop& object,bool active) {
            if(active&&fight.tanker&&view!=TankerView::hidden)object.pose(stage,glm::translate(mat4(1),fight.juiceBox));
            else object.hide(stage);
        };
        placeTanker(originalTanker,original);
        placeTanker(tanker,!original);
        const auto team=[&](auto& members) {
            for(std::size_t i=0;i<members.size();++i) {
                members[i].place(stage,fight.vessels[i],lag,time);
                if(members[i].shown)++visible;
            }
        };
        if(fight.campaign)team(ducks);
        if(fight.sparring)team(squad);
        const auto bob=[](vec3 at,float t) {
            return glm::rotate(glm::translate(mat4(1),at),glm::radians(a::drift_deg)*std::sin(tau*a::drift_hz*t),z);
        };
        for(std::size_t i=0;i<fight.crew.size();++i) {
            const auto& seat=fight.crew[i];
            if(!seat.active||!seat.umbrella)chutes[i].hide(stage);
            if(!seat.active||seat.umbrella)rings[i].hide(stage);
            if(seat.active) {
                auto p=seat.position-seat.velocity*lag;
                if(!seat.umbrella)p.y+=a::swimmer_y;
                (seat.umbrella?chutes[i]:rings[i]).pose(stage,bob(p,seat.seconds));
            }
        }
        if(jet.bailed)rescue.pose(stage,glm::scale(bob(jet.position+y*a::swimmer_y,time),vec3(a::swimmer_size)));
        else rescue.hide(stage);
        fruit.place(stage,fight,jet,origin,lag,dt);
    }
};

Sortie::Sortie()=default;
Sortie::~Sortie()=default;
void Sortie::load(host::World& world) {
    scene=std::make_unique<Scene>(world.stage);
    scene->setup(world);
}
void Sortie::reset() { scene->reset(); }
void Sortie::event(const sim::Event& cue,const sim::Encounter& fight,glm::vec3 origin) {
    scene->fruit.event(cue,fight,origin);
}
void Sortie::place(const sim::Encounter& fight,const sim::State& jet,glm::vec3 origin,float lag,float dt,TankerView view) {
    scene->place(fight,jet,origin,lag,dt,view);
}
unsigned Sortie::hulls() const { return scene->visible; }
unsigned Sortie::visibleTankers() const {
    return unsigned(scene->stage.visible(scene->tanker.id))+unsigned(scene->stage.visible(scene->originalTanker.id));
}
unsigned Sortie::projectiles() const { return scene->fruit.count(); }
} // namespace art
