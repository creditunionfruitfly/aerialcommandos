#include "fleet.hpp"
#include "fruit.hpp"
#include "fleet_art.hpp"
#include "fruit_art.hpp"
#include "pressure_data.hpp"
#include "sim/campaign.hpp"
#include "world/detail.hpp"
#ifndef __EMSCRIPTEN__
#include "host/world.hpp"
#endif
#include <cstdio>
#include <cstring>
#include <utility>

namespace art {
namespace {
using engine::render::MeshBuilder;
using glm::vec3;
namespace f=fleet_art;
namespace p=fruit_art;

// When a player skips a briefing on a slow connection the objective must
// already be visible. These single-draw shapes use the rig's pivot in metres.
// Only build one if a pilot actually reaches the craft ahead of its pack.
engine::render::Scene silhouette(sim::Kind kind) {
    world::detail::Batch b;
    const auto sides=[&](auto draw) {
        for(float sign:{-1.f,1.f})draw(vec3(sign,1,1));
    };
    if(kind==sim::Kind::swan) {
        globe(b,{},f::swan_oval,f::ivory);
        const auto neck=[&](vec3 a,vec3 next) {
            b.rod(a,next,f::neck_r,f::neck_r,f::ivory,int(p::segments));
            globe(b,next,vec3(f::neck_r),f::ivory);
        };
        neck(f::swan_neck,f::swan_bow);
        neck(f::swan_bow,f::swan_curve);
        neck(f::swan_curve,f::swan_head);
        globe(b,f::swan_head,f::swan_face,f::ivory);
        globe(b,f::swan_head+f::swan_bill_offset,f::swan_bill,p::rind);
        sides([&](vec3 mirror) {
            globe(b,mirror*f::swan_wing,f::swan_feathers,p::pith);
            globe(b,f::swan_head+mirror*f::swan_eye,f::swan_dot,f::ink);
        });
    } else if(kind==sim::Kind::guide) {
        globe(b,{},f::guide_hull,p::rind);
        globe(b,f::hood_at,f::hood,p::blue);
        sides([&](vec3 mirror) {
            b.quad(f::wing_root,mirror*f::wing_tip,mirror*f::edge,f::tail_root,f::ivory);
            globe(b,mirror*f::fin,f::fin_oval,p::blue);
        });
    } else {
        constexpr auto& plan=sim::campaign::plan(sim::campaign::submarine);
        constexpr auto radius=plan.beats.back().wave.front().radius;
        constexpr vec3 station{0,0,2*radius*pressure_data::chamber_spacing};
        for(int i=-1;i<=1;++i)
            globe(b,f::sub_rise+float(i)*station,f::sub_oval,f::gold);
        globe(b,f::sub_tower_at,f::sub_tower,p::blue);
        sides([&](vec3 mirror) {
            const auto eye=mirror*f::sub_eye-station;
            globe(b,eye,f::sub_lid,f::ivory);
            globe(b,eye+f::sub_fore,f::sub_dot,f::ink);
        });
        b.rod(f::sub_tower_at,f::scope,f::scope_r,f::scope_r,p::blue,int(p::segments),true);
        b.rod(f::scope,f::scope+f::scope_arm,f::scope_r,f::scope_r,f::ink,int(p::segments),true);
    }
    MeshBuilder builder;
    b.submit(builder,{.name="Vinyl",.roughness=f::gold_roughness,.doubleSided=true});
    return builder.finish();
}
} // namespace

#ifdef __EMSCRIPTEN__
void Fleet::Pack::close() {
    if(transfer) {
        transfer->userData=nullptr;
        emscripten_fetch_close(std::exchange(transfer,nullptr));
    }
}
#endif

void Fleet::Pack::poll(Stage& stage,[[maybe_unused]] const std::filesystem::path& root) {
    if(ready || failed)return;
#ifdef __EMSCRIPTEN__
    if(!requested) {
        requested=true;
        emscripten_fetch_attr_t options{};
        emscripten_fetch_attr_init(&options);
        std::memcpy(options.requestMethod,"GET",4);
        options.attributes=EMSCRIPTEN_FETCH_LOAD_TO_MEMORY|EMSCRIPTEN_FETCH_REPLACE;
        options.timeoutMSecs=std::uint32_t(f::request_s*1000);
        options.userData=this;
        options.onsuccess=options.onerror=[](emscripten_fetch_t* task) {
            if(auto* pack=static_cast<Pack*>(task->userData))pack->reading=false;
        };
        reading=true;
        transfer=emscripten_fetch(&options,name);
        if(!transfer)reading=false;
    }
    if(reading)return;
#endif
    // Always commit on the game thread, ahead of Stage::update and sync.
    try {
#ifdef __EMSCRIPTEN__
        if(!transfer || transfer->status!=200 || !transfer->data ||
           transfer->numBytes>std::size_t(f::max_bytes))
            throw std::runtime_error("Incomplete theater pack");
        const std::span<const std::byte> bytes{reinterpret_cast<const std::byte*>(transfer->data),
                                               std::size_t(transfer->numBytes)};
#else
        const auto bytes=host::readFile(root/name);
#endif
        if(bytes.empty() || bytes.size()>std::size_t(f::max_bytes))
            throw std::runtime_error("Invalid theater pack length");
        model=stage.load(bytes,name);
        if(!stage.rig(model)) {
            (void)stage.unload(model);
            throw std::runtime_error("Missing theater rig");
        }
        ready=true;
        if(stage.loaded(proxy))(void)stage.unload(proxy);
    } catch(const std::exception& error) {
        failed=true;
        std::fprintf(stderr,"%s uses its flight silhouette. %s\n",name,error.what());
    }
#ifdef __EMSCRIPTEN__
    close();
#endif
}

void Fleet::prepare(Stage& stage,int mission) {
    switch(mission) {
    case sim::campaign::swans: swan.poll(stage,directory); break;
    case sim::campaign::precision: guide.poll(stage,directory); break;
    case sim::campaign::submarine: submarine.poll(stage,directory); break;
    default: break;
    }
}

Fleet::Model Fleet::model(Stage& stage,sim::Kind kind) {
    auto& pack=kind==sim::Kind::swan?swan:kind==sim::Kind::guide?guide:submarine;
    if(pack.ready)return pack.model;
    if(!stage.loaded(pack.proxy))pack.proxy=stage.load(silhouette(kind),"Flight silhouette");
    return pack.proxy;
}
unsigned Fleet::loaded() const {
    return unsigned(swan.ready)+unsigned(guide.ready)+unsigned(submarine.ready);
}
unsigned Fleet::failed() const {
    return unsigned(swan.failed)+unsigned(guide.failed)+unsigned(submarine.failed);
}
} // namespace art
