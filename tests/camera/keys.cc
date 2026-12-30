// RaySynapse camera rehearsal. Cast unjittered rays through both directors.
// Pass a directory of grey poses to review the second view in the curved CRT.
#include "keys.hpp"
#include <engine/render/camera-director.hpp>
#include <engine/render/gameplay.hpp>
#include <engine/render/mesh.hpp>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
namespace fs=std::filesystem;
namespace cam=engine::camera;
namespace draw=engine::render;
struct Frame {
    unsigned width,height;
    std::vector<unsigned char> pixels;
    Frame(unsigned w,unsigned h):width(w),height(h),pixels(w*h) {}
    unsigned char sample(glm::vec2 uv) const {
        const auto x=unsigned(std::clamp(uv.x*width,0.f,float(width-1)));
        const auto y=unsigned(std::clamp(uv.y*height,0.f,float(height-1)));
        return pixels[y*width+x];
    }
    void save(const fs::path& file) const {
        std::ofstream image(file,std::ios::binary);
        image << "P5\n" << width << ' ' << height << "\n255\n";
        image.write(reinterpret_cast<const char*>(pixels.data()),std::streamsize(pixels.size()));
        if(!image)throw std::runtime_error("Unable to save camera proof");
    }
};
struct Corner {glm::vec3 point;glm::vec2 uv;};
static_assert(sizeof(Corner)==sizeof(float)*5);

void plate(Frame& target,const draw::Perspective& view,const fs::path& file,const Frame* monitor=nullptr) {
    draw::MeshBuilder meshes;
    std::ifstream input(file,std::ios::binary);
    input.exceptions(std::ios::badbit|std::ios::failbit);
    while(input.peek()!=std::char_traits<char>::eof()) {
        std::uint32_t count{},shade{};
        input.read(reinterpret_cast<char*>(&count),sizeof(count));
        input.read(reinterpret_cast<char*>(&shade),sizeof(shade));
        const auto finish=meshes.material({.name="Rehearsal",.base=glm::vec4(glm::vec3(float(shade)/255.f),1),.doubleSided=true});
        // Keep narrow picking bounds even on the wide exterior.
        while(count) {
            const auto n=std::min(count,24u);
            draw::Geometry mesh;
            for(unsigned i=0;i<n;++i) {
                Corner triangle[3]{};
                input.read(reinterpret_cast<char*>(triangle),sizeof(triangle));
                const auto ab=triangle[1].point-triangle[0].point;
                const auto normal=glm::cross(ab,triangle[2].point-triangle[0].point);
                if(glm::dot(normal,normal)<1.e-20f)continue;
                const auto face=glm::normalize(normal);
                const auto tangent=glm::normalize(glm::cross(face,std::abs(face.x)<.8f?glm::vec3(1,0,0):glm::vec3(0,1,0)));
                for(const auto& vertex:triangle) {
                    mesh.indices.push_back(std::uint32_t(mesh.vertices.size()));
                    mesh.vertices.push_back({vertex.point,face,vertex.uv,{tangent,1},glm::vec4(1)});
                }
            }
            if(!mesh.vertices.empty())meshes.mesh(std::move(mesh),finish);
            count-=n;
        }
    }
    auto scene=meshes.finish();
    const draw::game::World world(scene);
    draw::game::Picker picker(world);
    picker.rebuild();
    const auto key=glm::normalize(glm::vec3(.34,1,.48));
    for(unsigned y=0;y<target.height;++y)for(unsigned x=0;x<target.width;++x) {
        const auto ray=view.ray((x+.5f)/target.width,(y+.5f)/target.height);
        if(!ray)throw std::runtime_error("Invalid rehearsal ray");
        auto& pixel=target.pixels[y*target.width+x];
        const auto hit=picker.raycast(*ray,1);
        if(!hit) { pixel=186; continue; }
        const auto& face=scene.draws[hit->draw];
        const auto grey=scene.materials[face.material].base.r;
        if(grey==0&&monitor)pixel=monitor->sample(hit->uv);
        else pixel=static_cast<unsigned char>(255.f*grey*(.37f+.63f*std::max(0.f,glm::dot(hit->normal,key))));
    }
}

bool play(const fs::path& plates) {
    cam::Film film(keys::shots);
    cam::Director lens,feed;
    unsigned index=0;
    constexpr float dt=1/keys::fps;
    film.play(dt*.5f); // The first update shows precisely this instant.
    constexpr unsigned width=352,height=198;
    for(int n=1;n<=keys::end;++n) {
        // Evaluate at the centre of the frame so exact cut boundaries
        // never depend on accumulated floating-point rounding.
        const float seconds=n==1?dt*.5f:dt;
        film.update(seconds);
        if(index+1<std::size(keys::first)&&n==keys::first[index+1]){++index;lens.cut();}
        if(!film.playing()||film.shot()!=index)throw std::runtime_error("Mistimed cut "+std::to_string(n));
        lens.offer(index,film.state(),{.name=keys::names[index]});
        lens.step(seconds);
        const auto picture=lens.frame(width,height);
        if(!lens.live(index)||lens.changed()==cam::Change::guess||!picture.camera.valid())
            throw std::runtime_error(lens.why()+" at "+std::to_string(n));
        if(n==keys::first[1]||n==keys::first[2])feed.cut();
        feed.offer(index==1?1:2,index==1?keys::pod:keys::studio,{.name="Television"});
        feed.step(seconds);
        const auto tube=feed.frame(192,144);
        if(feed.changed()==cam::Change::guess||!tube.camera.valid())
            throw std::runtime_error(feed.why()+" at "+std::to_string(n));
        if(plates.empty()||n>=keys::black||std::ranges::find(keys::stills,n)==std::end(keys::stills))continue;
        const auto suffix=std::to_string(n);
        Frame news(192,144),house(width,height);
        if(index>0)plate(news,tube.camera,plates/("news-"+suffix+".bin"));
        plate(house,picture.camera,plates/("house-"+suffix+".bin"),&news);
        house.save(plates/(suffix+".pgm"));
        std::cout << n << "  " << keys::names[index] << std::endl;
    }
    film.update(dt);
    if(film.playing())throw std::runtime_error("Film still playing");
    return index+1==std::size(keys::shots);
}
} // namespace

int main(int argc,char** argv) try {
    if(!play(argc==2?fs::path(argv[1]):fs::path{}))return 1;
    std::cout << keys::end << " frames, " << std::size(keys::shots)
              << " cameras, one live TV view and no inferred cuts.\n";
} catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
