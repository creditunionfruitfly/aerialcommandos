#pragma once
#include "parcel_mesh.hpp"
#include <engine/stage/stage.hpp>
#include <stdexcept>

namespace world::neighborhood {
// Vertices and draw sections are allocated once. Rewriting a sector never
// changes an index or creates an object, a texture or a material.
struct Pool {
    Grid grid;
    std::array<unsigned,count+1> offset{};
    std::vector<Vertex> scratch;
    engine::stage::Model model;
    engine::stage::Object object;

    engine::render::Scene build() {
        MeshBuilder builder;
        const auto material=builder.material({.name="Residential parcels",.roughness=paint::varnish,.metallic=1},
                                              materials(builder));
        detail::Geometry geometry;
        std::array<std::uint32_t,count> sections{};
        const std::vector<MeshBuilder::MaterialId> finishes(count,material);
        for (unsigned i=0;i<count;++i) {
            unsigned size=0;
            for (const auto& p : grid.sectors[i].pattern) size+=capacity(p.kind);
            if (!size) throw std::logic_error("Empty neighborhood topology");
            offset[i+1]=offset[i]+size;
            if (size>scratch.capacity()) scratch.reserve(size);
        }
        if (offset.back()*sizeof(Vertex)>std::size_t(cfg::resident_mib)*(1u<<20))
            throw std::logic_error("Neighborhood vertex pool exceeds budget");
        geometry.vertices.reserve(offset.back());
        geometry.indices.reserve(offset.back()*3);
        Mesh mesh{geometry.vertices,&geometry.indices};
        for (unsigned i=0;i<count;++i) {
            const auto first=geometry.indices.size();
            // Admit a complete, hidden drawing while terrain is arriving.
            for (const auto& parcel : grid.sectors[i].pattern) {
                auto r=parcel.radius*d::metres_per_pixel;
                if (parcel.kind==Kind::crown) r*=cfg::crown_scale;
                mesh.add(parcel,{horizontal(parcel.center*d::metres_per_pixel,cfg::dry_m),{r.x,0},{0,r.y}});
            }
            if (mesh.next()!=offset[i+1]) throw std::logic_error("Parcel vertex count changed");
            sections[i]=std::uint32_t(geometry.indices.size()-first);
        }
        const auto id=builder.geometry(std::move(geometry),sections);
        builder.mesh(id,finishes);
        return builder.finish();
    }

    void load(engine::stage::Stage& stage,std::span<const Parcel> plan) {
        grid.reset(plan);
        model=stage.load(build(),"Florida neighborhoods");
        object=stage.spawn(model);
        for (unsigned i=0;i<count;++i) (void)stage.show(object,i,false);
        (void)stage.show(object,false);
    }

    std::span<const Vertex> vertices(const Sector& sector) {
        scratch.clear();
        Mesh mesh{scratch};
        // Suppress unoccupied triangles inside the sector's active bounds.
        // An entirely empty sector is hidden with no upload at all.
        const auto anchor=std::ranges::find_if(sector.sites,&Site::occupied);
        if (anchor==sector.sites.end()) throw std::logic_error("Empty parcel update");
        const Vertex idle{anchor->base,up,{0,0},{1,0,0,1},glm::vec4(1)};
        for (std::size_t j=0;j<sector.pattern.size();++j) {
            const auto& p=sector.pattern[j];
            const auto& site=sector.sites[j];
            if (site.occupied()) mesh.add(p,site);
            else scratch.insert(scratch.end(),capacity(p.kind),idle);
        }
        return scratch;
    }

    bool update(engine::stage::Stage& stage,Projected eye,float altitude) {
        const bool active=grid.active;
        const auto changed=grid.advance(eye,altitude,[&](unsigned key,const Sector& sector,bool show) {
            if (show && !stage.reshape(model,offset[key],vertices(sector)))
                throw std::runtime_error("Neighborhood pool is no longer on stage");
            if (show!=sector.visible) (void)stage.show(object,key,show);
        });
        if (active!=grid.active) (void)stage.show(object,grid.active);
        return changed || active!=grid.active;
    }
};
} // namespace world::neighborhood
