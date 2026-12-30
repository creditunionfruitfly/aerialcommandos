#include "fruit.hpp"
#include "pellets.hpp"
#include "fruit_art.hpp"
#include "orange_data.hpp"
#include "world/detail.hpp"
#include <numbers>

namespace art {
namespace {
using world::detail::Batch, world::detail::Random, engine::render::Scene, engine::render::MeshBuilder;
using glm::vec3;
using namespace fruit_art;
constexpr float tau=2*std::numbers::pi_v<float>;
constexpr vec3 x{1,0,0},y{0,1,0},z{0,0,1};

Scene mesh(Batch& pieces, std::string name, float alpha=1.f) {
    MeshBuilder builder;
    pieces.submit(builder,{.name=std::move(name),.base={1,1,1,alpha},.roughness=fruit_roughness,
                           .blend=alpha<1,.doubleSided=true});
    return builder.finish();
}

} // namespace

// A shared pole at each end keeps each inflatable closed without zero-area triangles.
void globe(Batch& b, vec3 p, vec3 radius, vec3 colour) {
    constexpr unsigned n=unsigned(segments), bands=n/2;
    const auto start=b.next();
    const auto vertex=[&](vec3 normal,vec3 tangent,float tone) {
        b.mesh.vertices.push_back({p+radius*normal,glm::normalize(normal/radius),{},
                                   {glm::normalize(tangent*radius),1},{colour*tone,1}});
    };
    vertex(-y,x,1);
    for(unsigned row=1;row<bands;++row) {
        const float lat=tau*(float(row)/bands-.5f)*.5f;
        for(unsigned i=0;i<n;++i) {
            const float angle=tau*float(i)/n;
            const vec3 axis{std::cos(angle),0,-std::sin(angle)};
            vertex(std::cos(lat)*axis+std::sin(lat)*y,glm::cross(y,axis),1-shimmer*float((i+row)%2));
        }
    }
    const auto top=b.next();
    vertex(y,x,1);
    for(unsigned i=0;i<n;++i) {
        const auto low=start+1+i,next=start+1+(i+1)%n;
        b.face(start,next,low);
        for(unsigned j=0;j<bands-2;++j) {
            const unsigned u=low+j*n,v=next+j*n;
            b.face(u,v,v+n); b.face(u,v+n,u+n);
        }
        b.face(top,low+(bands-2)*n,next+(bands-2)*n);
    }
}

namespace {
void carrotBody(Batch& b,bool guided) {
    const auto r=guided?missile_radius:gun_radius;
    const auto l=guided?missile_length:gun_length;
    const auto band=[&](float from,float to,float a,float end,vec3 tint,bool cap=false) {
        b.rod(from*l*z,to*l*z,r*a,r*end,tint,int(segments),cap);
    };
    band(-.5f,-.32f,.07f,.53f,carrot,true);
    band(-.32f,.08f,.53f,.91f,carrot);
    band(.08f,.13f,.91f,.94f,pith);
    band(.13f,.25f,.94f,1.f,carrot);
    band(.25f,.27f,1.f,1.f,guided?blue:pith);
    band(.27f,.33f,1.f,.81f,rind,true);
    for(unsigned i=0;i<unsigned(petals);++i) {
        const float a=tau*float(i)/petals;
        const vec3 up{std::sin(a),std::cos(a),0};
        const auto side=glm::cross(up,z);
        const auto base=.29f*l*z+up*r*.38f;
        const auto tip=.5f*l*z+up*r*(guided?2.55f:1.37f);
        b.rod(base,tip,r*.21f,r*.06f,leaf,6,true);
        b.quad(base-side*r*.32f,base+side*r*.32f,tip+side*r*.54f,tip-side*r*.54f,leaf);
        if(guided) {
            b.quad(z*(.16f*l)+up*r,z*(.29f*l)+up*r*2.1f,z*(.4f*l)+up*r*2.1f,z*(.32f*l)+up*r*.75f,pith);
        }
    }
    if(guided)globe(b,.33f*l*z,vec3(r*.5f),pith);
}
} // namespace

Scene projectile(sim::Shot kind) {
    Batch b;
    switch(kind) {
    case sim::Shot::carrot: carrotBody(b,false); break;
    case sim::Shot::missile: carrotBody(b,true); break;
    case sim::Shot::orange: {
        const auto r=orange_data::diameter_m*.5f;
        globe(b,{},vec3(r),rind);
        b.rod(y*(.89f*r),y*(1.15f*r),r*.09f,r*.07f,leaf,6,true);
        b.quad(y*r,y*r+x*r*.2f-z*r*.19f,y*r+x*r*.63f,y*r+x*r*.21f+z*r*.19f,leaf);
        break;
    }
    case sim::Shot::juice:
        globe(b,{},vec3(1,1,1.71f)*glob_radius,glob);
        globe(b,(x+z)*glob_radius,vec3(glob_radius*.24f),pith);
        break;
    case sim::Shot::peel:
        for(unsigned i=0;i<unsigned(petals);++i) {
            auto strip=[&](float t) {
                const float a=tau*(float(i)/petals+t);
                return z*(peel_length*(t-.5f))+(std::cos(a)*x+std::sin(a)*y)*(peel_length*(.1f+t*.42f));
            };
            for(unsigned j=0;j<unsigned(segments);++j) {
                const auto u=strip(float(j)/segments),v=strip(float(j+1)/segments);
                const auto edge=glm::normalize(glm::cross(z,v-u))*peel_strip;
                b.quad(u-edge,u+edge,v+edge,v-edge,j%2?pith:rind);
            }
        }
        break;
    }
    return mesh(b,"Citrus");
}

Scene confetti(unsigned seed) {
    Batch b;
    Random rng{seed};
    constexpr std::array palette{pith,rind,carrot,leaf,foam,blue};
    for(unsigned i=0;i<unsigned(bits);++i) {
        const auto a=tau*rng.unit(),bump=rng.range(-1,1);
        const vec3 line{std::cos(a),0,std::sin(a)};
        const vec3 p=(std::sqrt(1-bump*bump)*line+y*bump)*rng.range(.22f,1);
        const auto tangent=glm::cross(y,line)*rng.range(.007f,.026f);
        const auto tip=(line+rng.range(-1,1)*y)*rng.range(.01f,.065f);
        b.quad(p-tangent,p+tangent,p+tangent+tip,p-tangent+tip,palette[i%palette.size()]);
    }
    return mesh(b,"Peel confetti");
}
Scene puff() {
    Batch b;
    globe(b,{},vec3(1),foam);
    return mesh(b,"Steam",steam_opacity);
}
void Pellets::load(engine::stage::Stage& stage) {
    Batch b;
    globe(b,{},vec3(gesture::pellet_diameter*.5f),gesture::cocoa);
    const auto model=stage.load(mesh(b,"Pellet"),"Vitamin C");
    for(auto& bead:beads) {
        bead.id=stage.spawn(model);
        bead.shown=false;
        (void)stage.layers(bead.id,1u|portraitLayer);
        (void)stage.show(bead.id,false);
    }
}
void Pellets::place(engine::stage::Stage& stage,const game::Gesture& action,const glm::mat4& jet) {
    for(std::size_t i=0;i<beads.size();++i) {
        if(action.loose[i])beads[i].pose(stage,glm::translate(jet,action.pellets[i]));
        else beads[i].hide(stage);
    }
}
} // namespace art
