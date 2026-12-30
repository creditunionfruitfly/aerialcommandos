#include "livery.hpp"
#include "coating.hpp"
#include "world/inflate.hpp"
#include <engine/render/mesh.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <span>
#include <stdexcept>
#include <string_view>

namespace art {
namespace {
using namespace engine::render;
using glm::vec3;
struct SurfacePoint {
    std::int16_t mm[3],normal[3];
    std::uint16_t uv[2];
};
struct Patch {
    std::span<const SurfacePoint> vertices;
    std::span<const std::uint16_t> triangles;
};
struct PaintPlan {
    std::string_view names[4];
    Patch patches[2];
    unsigned patterns;
};
struct Layer {
    unsigned width,height;
    std::span<const std::uint8_t> data;
};
struct Finishes {
    Layer images[3];
    unsigned trim,light,ink;
};
#include "markings.inc"

float linear(unsigned channel) {
    const float value=float(channel)/255;
    return value<=.04045f?value/12.92f:std::pow((value+.055f)/1.055f,2.4f);
}
vec3 enamel(unsigned color) {
    return {linear(color>>16),linear((color>>8)&255),linear(color&255)};
}

// Downsample in linear light and weight by coverage. Transparent pixels in
// the artwork must not darken the enamel rim at oblique chase-camera angles.
void reduce(Texture& image,unsigned width,unsigned height) {
    static const auto decode=[] {
        std::array<unsigned,256> table{};
        for(unsigned i=0;i<table.size();++i)table[i]=unsigned(.5f+65535*linear(i));
        return table;
    }();
    static const auto encode=[] {
        std::array<std::uint8_t,65536> table{};
        unsigned k=0;
        for(unsigned i=0;i<table.size();++i) {
            if(k+1<decode.size() && 2*i>decode[k]+decode[k+1])++k;
            table[i]=std::uint8_t(k);
        }
        return table;
    }();
    const auto w=std::max(1u,width/2),h=std::max(1u,height/2);
    auto& pixels=image.bytes;
    const auto off=pixels.size()-width*height*4;
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
        std::array<unsigned,3> sum{};
        unsigned alpha=0;
        for(unsigned j=0;j<2;++j)for(unsigned i=0;i<2;++i) {
            const auto row=std::min(height-1,2*y+j);
            const auto col=std::min(width-1,2*x+i);
            const auto p=off+4*(row*width+col);
            const unsigned a=pixels[p+3];
            for(unsigned k=0;k<3;++k)sum[k]+=a*decode[pixels[p+k]];
            alpha+=a;
        }
        for(auto value:sum)pixels.push_back(alpha?encode[(value+alpha/2)/alpha]:std::uint8_t(0));
        pixels.push_back(std::uint8_t((alpha+2)/4));
    }
}

Texture artwork(const Layer& source,const std::string& title) {
    const auto w=source.width,h=source.height;
    Texture image{title,w,h,std::uint32_t(std::bit_width(std::max(w,h))),Format::srgb8,{}};
    image.bytes.reserve(std::size_t(w)*h*6);
    image.bytes.resize(std::size_t(w)*h*4);
    if(!world::storage::inflate(source.data,image.bytes))
        throw std::runtime_error("Invalid medal texture "+title);
    for(unsigned level=1;level<image.levels;++level)
        reduce(image,std::max(1u,w>>(level-1)),std::max(1u,h>>(level-1)));
    return image;
}

Scene applique(const Patch& patch) {
    Geometry mesh;
    mesh.vertices.reserve(patch.vertices.size());
    for(const auto& point:patch.vertices) {
        const auto xyz=[](const auto& a){return vec3(a[0],a[1],a[2]);};
        const auto normal=glm::normalize(xyz(point.normal));
        const auto axis=std::abs(normal.y)>std::abs(normal.z)?vec3(0,0,1):vec3(0,1,0);
        const auto tangent=glm::normalize(glm::cross(axis,normal));
        const auto uv=glm::vec2(point.uv[0],point.uv[1])/65535.f;
        mesh.vertices.push_back({xyz(point.mm)/1000.f,normal,uv,{tangent,1},{1,1,1,1}});
    }
    mesh.indices.assign(patch.triangles.begin(),patch.triangles.end());
    MeshBuilder builder;
    const auto finish=builder.material({.name="Enamel",.roughness=coating::decal_roughness,
                                         .cutoff=coating::cutoff,.coat=coating::coat});
    builder.mesh(std::move(mesh),finish);
    return builder.finish();
}
} // namespace

int Livery::texture(Stage& stage,std::size_t slot,int medal) {
    static_assert(std::size(finishes)==std::tuple_size_v<decltype(installed)>);
    if(medal<=0||std::size_t(medal)>installed.size())return -1;
    const auto index=std::size_t(medal-1);
    auto& key=installed[index][slot];
    if(!key) {
        const auto name="Medal "+std::to_string(medal)+" layer "+std::to_string(slot);
        // The swatch model owns the texture on this stage, like a HUD sprite.
        // It is never spawned. The same slot paints all three jets and the menu.
        MeshBuilder builder;
        const auto sample=builder.material({.name=name});
        builder.mesh(triangles({{{0,0,0},{1,0,0},{0,1,0}}}),sample);
        const auto holder=stage.load(builder.finish(),name);
        if(!stage.retexture(holder,name,artwork(finishes[index].images[slot],name)))
            throw std::runtime_error("Missing medal holder "+name);
        key=stage.materials(holder)[0].albedo+1;
    }
    return key-1;
}
Livery::Choices Livery::swatches(Stage& stage,const Choices& choices) {
    return {texture(stage,0,choices[0]),texture(stage,1,choices[1]),texture(stage,2,choices[2])};
}

void Livery::paint(Stage& stage,Model model,std::size_t jet,int medal) {
    auto& entry=aircraft[jet];
    const auto map=texture(stage,0,medal);
    const auto& plan=plans[jet];
    for(std::size_t i=0;i<entry.original.size();++i) {
        if(plan.names[i].empty())continue;
        auto* material=stage.material(model,plan.names[i]);
        if(!material)throw std::runtime_error("Missing flight paint "+std::string(plan.names[i]));
        auto& stock=entry.original[i];
        if(!entry.saved)stock={material->base,material->albedo};
        // Preserve the original normal, metal and roughness maps and avoid
        // materials shared with Commando. Even his irises share a paint name.
        material->base=stock.base;
        if(i<plan.patterns) {
            const int index=map>=0?map:stock.albedo;
            Texture replacement=stage.scene().textures.at(std::size_t(index));
            if(!stage.retexture(model,plan.names[i],std::move(replacement)))
                throw std::runtime_error("Missing flight paint "+std::string(plan.names[i]));
        }
        if(map>=0) {
            const auto& item=finishes[std::size_t(medal-1)];
            if(i<plan.patterns)material->base={i==0?coating::white:coating::secondary,1};
            else material->base={enamel(i==1?item.ink:i==2?item.trim:item.light),1};
        }
    }
    entry.saved=true;
    entry.paint=medal;
}

void Livery::Decal::hide(Stage& stage) {
    if(visible)(void)stage.show(object,false);
    visible=false;
}

void Livery::place(Stage& stage,Object plane,sim::Jet jet,const Choices& choices,bool visible) {
    static_assert(std::size(plans)==std::tuple_size_v<decltype(aircraft)>);
    const int current=visible?int(jet):-1;
    if(showing>=0&&showing!=current)
        for(auto& item:aircraft[std::size_t(showing)].decals)item.hide(stage);
    showing=current;
    if(!visible)return;
    const auto index=std::size_t(jet);
    auto& entry=aircraft.at(index);
    if(entry.paint!=choices[0])paint(stage,stage.modelOf(plane),index,choices[0]);
    for(std::size_t i=0;i<entry.decals.size();++i) {
        auto& item=entry.decals[i];
        const auto map=texture(stage,i+1,choices[i+1]);
        if(map<0) {
            item.hide(stage);
            continue;
        }
        if(!stage.alive(item.object)) {
            item.model=stage.load(applique(plans[index].patches[i]),i?"COMMANDO badge":"Nose art");
            item.object=stage.spawn(item.model);
        }
        if(item.texture!=map) {
            Texture image=stage.scene().textures.at(std::size_t(map));
            if(!stage.retexture(item.model,"Enamel",std::move(image)))
                throw std::runtime_error("Missing flight decal");
            item.texture=map;
        }
        const auto motion=item.visible?engine::stage::Motion::continuous:engine::stage::Motion::teleport;
        (void)stage.move(item.object,stage.where(plane),motion);
        if(!item.visible)(void)stage.show(item.object,true);
        item.visible=true;
    }
}
} // namespace art
