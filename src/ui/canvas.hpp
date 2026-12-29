#pragma once
#include "host/hud.hpp"
#include "world/geo.hpp"
#include "chart_settings.hpp"
#include "display.hpp"
#include <engine/render/mesh.hpp>
#include <cstring>
#include <numbers>

namespace ui {
using V2 = glm::vec2;
using Color = glm::vec4;
inline constexpr Color ink{.004f,.016f,.032f,1}, deep{.006f,.041f,.069f,1}, white{1,.98f,.88f,1};
inline constexpr Color amber{1,.47f,.058f,1}, fog{.49f,.66f,.72f,1}, aqua{.29f,.9f,.8f,1}, ash{.26f,.37f,.43f,1};
inline constexpr Color fade(Color c, float a) { return {c.r,c.g,c.b,c.a*a}; }
inline std::string integer(float n) { return std::to_string(std::lround(n)); }
inline std::string decimal(float n) {
    const auto value = std::lround(n*10);
    return std::string(value<0?"-":"")+std::to_string(std::abs(value)/10)+"."+std::to_string(std::abs(value)%10);
}

struct Art {
    unsigned command{}, crest{}, title{}, chart{}, gradient{};
    static unsigned install(host::World& world, std::string name, unsigned w, unsigned h, std::vector<std::uint8_t> pixels) {
        using namespace engine::render;
        MeshBuilder b;
        auto tex = b.texture({name,w,h,1,Format::srgb8,std::move(pixels)});
        auto mat = b.material({.name = name}, {.albedo = tex});
        b.mesh(triangles({{{0,0,0},{1,0,0},{0,1,0}}}),mat);
        const auto model = world.stage.load(b.finish(), name);
        return unsigned(world.stage.materials(model)[0].albedo);
    }

    void load(host::World& world, const std::filesystem::path& root) {
        const auto read = [&](const char* name) {
            auto bytes = host::readFile(root/"ui"/(std::string(name)+".rgba"));
            if(bytes.size()<8) throw std::runtime_error("Missing image header");
            unsigned w{}, h{};
            std::memcpy(&w, bytes.data(), 4);
            std::memcpy(&h, bytes.data()+4, 4);
            if(!w || !h || std::max(w,h)>4096 || bytes.size()!=8+w*h*4)
                throw std::runtime_error("Invalid image dimensions");
            std::vector<std::uint8_t> texture(bytes.size()-8);
            std::memcpy(texture.data(), bytes.data()+8, texture.size());
            return install(world, name, w, h, std::move(texture));
        };
        command=read("command");
        crest=read("crest");
#ifdef CAPY_TITLE_SCENE
        title=read("title");
#endif
        // One alpha ramp avoids seams between adjacent shaded rectangles on Retina.
        constexpr unsigned ramp=256;
        std::vector<std::uint8_t> shades(ramp*4u,255);
        for(unsigned i=0;i<ramp;++i) {
            const float t=float(i)/float(ramp-1);
            shades[i*4+3]=std::uint8_t(std::lround(255.f*(1.f-t*t*(3.f-2.f*t))));
        }
        gradient=install(world,"Vignette",ramp,1,std::move(shades));
        chart=install(world,"Chart",unsigned(chart_settings::pixels),unsigned(chart_settings::pixels),::world::chart());
    }
};

// Virtual points are common to the two hosts, including pointer hit testing.
struct Layout {
    float scale=1, w=1280, h=720;
    void fit(unsigned width, unsigned height) {
        scale=std::min(float(width)/800.f,float(height)/display::height);
        w=float(width)/scale;
        h=float(height)/scale;
    }
    V2 center() const {return {w*.5f,h*.5f};}
};

class Canvas : public Layout {
    host::Overlay overlay;
  public:
    engine::gpu::Hud hud;
    Art art;
    explicit Canvas(const std::filesystem::path& path) : overlay(path) {}

    void begin(unsigned width, unsigned height) {
        fit(width,height);
        hud.clear();
        // Retain the starter's font sheet and diagnostics. The pilot has a dedicated layout.
        hud.clip({0,0,1,1});
        overlay.append(hud,width,height,0,{},false,{},{}); 
        hud.unclip();
    }
    void rect(float x,float y,float width,float height,Color c,float radius=0,float angle=0) {
        if(width<=0 || height<=0) return;
        hud.rect(glm::vec4(x,y,width,height)*scale,c,{.turn=angle,.corner=radius*scale});
    }
    void disc(V2 p,float radius,Color c) {
        rect(p.x-radius,p.y-radius,radius*2,radius*2,c,radius);
    }
    void line(V2 a,V2 b,float thickness,Color c) {
        const auto center=(a+b)*.5f;
        float length=glm::distance(a,b);
        rect(center.x-length*.5f,center.y-thickness*.5f,length,thickness,c,0,std::atan2(b.y-a.y,b.x-a.x));
    }
    void ring(V2 p,float r,float stroke,Color c,int count=64,float start=0,float end=2*std::numbers::pi_v<float>) {
        const auto v=[&](int i) {
            float a=std::lerp(start,end,float(i)/float(count));
            return p+r*V2(std::sin(a),-std::cos(a));
        };
        for (int i=0;i<count;++i) line(v(i),v(i+1),stroke,c);
    }
    void image(unsigned texture,float x,float y,float width,float height,Color c=Color(1),glm::vec4 uv={0,0,1,1}) {
        hud.sprite(texture,glm::vec4(x,y,width,height)*scale,uv,c);
    }
    using Align = engine::text::Align;
    void label(std::string_view message,float x,float y,float size,Color c=white,Align align=Align::left,
               float spacing=0,bool outline=false,float wrap=0) {
        if(message.empty()) return;
        const engine::text::Style style{.size=std::max(4.f,size*scale),.width=wrap*scale,.spacing=spacing*scale,.align=align};
        const auto print=[&](V2 p,Color color) {
            (void)engine::text::draw(hud,overlay.fonts,overlay.font,message,p*scale,style,color);
        };
        if(outline) print({x,y+1.5f},fade(ink,.95f));
        print({x,y},c);
    }
    void centerText(std::string_view s,float x,float y,float size,Color c=white,float space=0,bool shadow=false) {
        label(s,x,y,size,c,Align::center,space,shadow);
    }
    void right(std::string_view s,float x,float y,float size,Color c=white,float space=0,bool shadow=false) {
        label(s,x,y,size,c,Align::right,space,shadow);
    }
    void feedback(std::string_view problem) {
        if(problem.empty()) return;
        rect(30,h-98,w-60,80,ink);
        label(problem,48,h-88,16,amber,Align::left,0,false,w-96);
    }
};
} // namespace ui
