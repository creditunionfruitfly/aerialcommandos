#include "sortie.hpp"
#include "ballistics.hpp"
#include "course.hpp"
#include "breach.hpp"
#include "formation.hpp"
#include "fleet.hpp"
#include "fleet_art.hpp"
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
constexpr vec3 y{0,1,0}, z{0,0,1};
constexpr float tau = 2*std::numbers::pi_v<float>;

struct Shape final : engine::animation::Finish {
    std::array<int,3> cells{-1,-1,-1},crew{-1,-1,-1};
    std::array<float,3> scale{1,1,1};
    int rotor{},crown{};
    float fold{},time{};
    bool crowned{};
    explicit Shape(const engine::animation::Rig& rig) {
        if(rig.bone("center")>=0)cells={rig.bone("front"),rig.bone("center"),rig.bone("rear")};
        else if(rig.bone("front")>=0)cells={rig.bone("front"),rig.bone("rear"),-1};
        else cells={rig.bone("body"),rig.bone("head"),rig.bone("tail")};
        if(cells[0]<0)throw std::runtime_error("Hull has no primary chamber");
        crew={rig.bone("crew"),rig.bone("mate"),rig.bone("captain")};
        rotor=rig.bone("propeller");
        crown=rig.bone("crown");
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
            if(crown>=0&&!crowned)bones[std::size_t(crown)].scale*=a::fold_thickness;
            if(fold>0)for(int pilot:crew)if(pilot>=0)bones[std::size_t(pilot)].scale*=a::fold_thickness;
            if(rotor>=0) {
                auto& blade=bones[std::size_t(rotor)];
                blade.rotation=glm::normalize(blade.rotation*glm::angleAxis(tau*time*a::rotation_hz,z));
            }
        });
    }
};

struct Actor : Prop {
    bool tinted{};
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
    // After a slow transfer Stage::unload invalidates the proxy handles.
    // A fresh copy starts with a teleport, never a motion streak from the old rig.
    Actor* ensure(Stage& stage, Model model) {
        if(!stage.alive(id)) {
            *this=Actor{};
            if(stage.rig(model))create(stage,model,true);
            else {
                id=stage.spawn(model);
                (void)stage.show(id,false);
            }
        }
        return this;
    }
    void place(Stage& stage,const sim::Vessel& v,float lag,float time,bool gilded=false) {
        const bool crowned=formation::crown(v);
        if(tinted!=(crowned&&!gilded)) {
            tinted=crowned&&!gilded;
            (void)stage.tint(id,tinted?fleet_art::gold:vec3(1));
        }
        if(shape) {
            shape->time=time;
            shape->fold=v.fold;
            shape->crowned=crowned;
            for(int i=0;i<v.chambers;++i) {
                const auto& cell=v.hull[std::size_t(i)];
                shape->scale[std::size_t(i)]=sim::radius(cell)/cell.radius;
            }
        }
        auto at=formation::pose(v,lag);
        at[3].y-=v.fold*v.fold*v.hull.front().radius*a::collapse_drop;
        const float size=formation::scale(v);
        const float thickness=std::lerp(1.f,a::fold_thickness,v.fold);
        pose(stage,glm::scale(at,size*vec3(1,thickness,1)));
    }
};
} // namespace

struct Sortie::Scene {
    Stage& stage;
    Fleet fleet;
    Course course;
    Breach breach;
    bool reserved{},gilded{};
    int prepared{};
    Model barge,peelboat;
    std::array<Actor,4> ducks;
    std::array<Actor,3> swans;
    std::array<Actor,2> cargo;
    Actor escort,guide,boss;
    std::array<Actor*,std::size_t(pool_sizes::vessels)> active{};
    std::array<Actor,3+std::size_t(pool_sizes::pilots)> squad;
    std::array<Actor,std::size_t(pool_sizes::crew)> rings, chutes;
    Actor tanker, rescue;
    Prop originalTanker;
    Ballistics fruit;
    unsigned visible{};
    Scene(Stage& scene,const std::filesystem::path& content):stage(scene),fleet(content) {}
    void setup(const host::World& world) {
        fruit.load(stage);
        const auto model=[&](std::string name) {
            return imported(world,name+".pack").model;
        };
        const auto duck=model("duck"), drone=model("rindcraft");
        for(auto& d:ducks)d.create(stage,duck,true);
        squad[0].create(stage,model("pith"),true);
        peelboat=model("peelboat");
        barge=model("barge");
        squad[1].create(stage,peelboat,true);
        squad[2].create(stage,barge,true);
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
    void prepare(int mission) {
        if(!reserved && (mission==sim::campaign::swans||mission==sim::campaign::precision||
                         mission==sim::campaign::submarine)) {
            // One advance of the animated storage for the life of the fleet.
            stage.reserve(std::uint64_t(fleet_art::spare_bytes),std::uint32_t(fleet_art::spare_draws));
            reserved=true;
        }
        course.prepare(stage,mission);
        if(mission==sim::campaign::submarine)breach.prepare(stage);
        fleet.prepare(stage,mission);
        prepared=mission;
    }
    void reset() {
        fruit.reset(stage);
        course.hide(stage);
        breach.hide(stage);
        for(auto* actor:active)if(actor)actor->hide(stage);
        active.fill(nullptr);
        for(auto& s:rings)s.hide(stage);
        for(auto& s:chutes)s.hide(stage);
        originalTanker.hide(stage); tanker.hide(stage); rescue.hide(stage); visible=0;
    }
    // The pearl and gold swans share a rig. During the outgoing pair's last
    // fold only tint the incoming swan. Then dye the vinyl alone, leaving
    // the crew, beak, badges and black eye masks in their original materials.
    void plumage(const sim::Encounter& f) {
        if(f.mission!=sim::campaign::swans)return;
        const auto pearl=[](const sim::Vessel& v) {
            return v.kind==sim::Kind::swan&&formation::visible(v)&&!formation::crown(v);
        };
        const bool gold=formation::crown(f.vessels[0])&&!pearl(f.vessels[1])&&!pearl(f.vessels[2]);
        if(gilded==gold)return;
        const auto model=fleet.model(stage,sim::Kind::swan);
        if(auto* panel=stage.material(model,"Panel")) {
            panel->base=gold?glm::vec4(fleet_art::gold,1):glm::vec4(1);
            panel->roughness=gold?fleet_art::crown_gloss:1.f;
            gilded=gold;
        }
    }
    Actor* select(const sim::Encounter& f,std::size_t i) {
        const auto& v=f.vessels[i];
        if(!formation::visible(v))return nullptr;
        if(f.sparring)return i<squad.size()?&squad[i]:nullptr;
        if(!f.campaign)return nullptr;
        switch(v.kind) {
        case sim::Kind::duck: return i<ducks.size()?&ducks[i]:nullptr;
        case sim::Kind::barge:
            return i==2?&squad[2]:i<cargo.size()?cargo[i].ensure(stage,barge):nullptr;
        case sim::Kind::peelboat: return i==1?&squad[1]:escort.ensure(stage,peelboat);
        case sim::Kind::rindcraft:
            // Campaign patrols use mission target slots, not the sparring
            // layout. The pilot number still selects the same pooled rig.
            if(i>=f.pilots.size()||v.pilot<0||std::size_t(v.pilot)>=f.pilots.size())return nullptr;
            return &squad[3+std::size_t(v.pilot)];
        case sim::Kind::swan:
            return i<swans.size()?swans[i].ensure(stage,fleet.model(stage,v.kind)):nullptr;
        case sim::Kind::guide: return guide.ensure(stage,fleet.model(stage,v.kind));
        case sim::Kind::bigPeel: return boss.ensure(stage,fleet.model(stage,v.kind));
        default: return nullptr;
        }
    }
    void place(const sim::Encounter& fight, const sim::State& jet, glm::vec3 origin, float lag, float dt, TankerView view) {
        const float time=float(fight.ticks)*sim::tick-lag;
        visible=0;
        // Tangent begins the pose buffer, so its span can only shrink by
        // keeping the earlier slot until bailout. Both idle clocks advance
        // while hidden and slots change only at an intentional camera cut.
        const bool original=view==TankerView::boarding||(!jet.bailed&&jet.jet==sim::Jet::tangent);
        tanker.shape->time=time;
        const auto placeTanker=[&](Prop& object,bool selected) {
            if(selected&&fight.tanker&&view!=TankerView::hidden)object.pose(stage,glm::translate(mat4(1),fight.juiceBox));
            else object.hide(stage);
        };
        placeTanker(originalTanker,original);
        placeTanker(tanker,!original);
        const bool flight=view==TankerView::flight;
        if(prepared!=fight.mission)prepare(fight.mission);
        else fleet.prepare(stage,fight.mission);
        if(flight) {
            plumage(fight);
            course.place(stage,fight,lag,jet.position);
            breach.place(stage,fight,origin,lag);
        } else {
            course.hide(stage);
            breach.hide(stage);
        }
        for(std::size_t i=0;i<active.size();++i) {
            auto* actor=flight?select(fight,i):nullptr;
            if(active[i]&&actor!=active[i])active[i]->hide(stage);
            active[i]=actor;
            if(actor) {
                actor->place(stage,fight.vessels[i],lag,time,gilded);
                ++visible;
            }
        }
        const auto bob=[](vec3 at,float t) {
            return glm::rotate(glm::translate(mat4(1),at),glm::radians(a::drift_deg)*std::sin(tau*a::drift_hz*t),z);
        };
        for(std::size_t i=0;i<fight.crew.size();++i) {
            const auto& seat=fight.crew[i];
            if(!flight||!seat.active||!seat.umbrella)chutes[i].hide(stage);
            if(!flight||!seat.active||seat.umbrella)rings[i].hide(stage);
            if(flight&&seat.active) {
                auto p=seat.position-seat.velocity*lag;
                if(!seat.umbrella)p.y+=a::swimmer_y;
                (seat.umbrella?chutes[i]:rings[i]).pose(stage,bob(p,seat.seconds));
            }
        }
        if(flight&&jet.bailed)rescue.pose(stage,glm::scale(bob(jet.position+y*a::swimmer_y,time),vec3(a::swimmer_size)));
        else rescue.hide(stage);
        if(flight)fruit.place(stage,fight,jet,origin,lag,dt);
        else fruit.reset(stage);
    }
};

Sortie::Sortie()=default;
Sortie::~Sortie()=default;
void Sortie::load(host::World& world,const std::filesystem::path& content) {
    scene=std::make_unique<Scene>(world.stage,content);
    scene->setup(world);
}
void Sortie::prepare(int mission) { scene->prepare(mission); }
unsigned Sortie::loaded() const { return scene->fleet.loaded(); }
unsigned Sortie::failed() const { return scene->fleet.failed(); }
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
