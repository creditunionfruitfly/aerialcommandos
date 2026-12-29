#include "landscape.hpp"
#include "approach.hpp"
#include "harbor.hpp"
#include "chart_settings.hpp"
#include "detail.hpp"
#include "cover.hpp"
#include "ground_map.hpp"
#include "eola.hpp"
#include "materials.hpp"
#include "tile_lod.hpp"

#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>

namespace world {
namespace {
namespace lod = tile_lod;
using namespace engine::render;
using glm::vec2, glm::vec3;

constexpr unsigned cells = unsigned(lod::patch_cells);
constexpr unsigned across = cells + 1;
constexpr unsigned surfaceCount = across * across;
constexpr unsigned count = surfaceCount + 4 * across;
constexpr int north = int(chart_settings::extent_m);

unsigned edgeVertex(unsigned side, unsigned i) {
    switch (side) {
        case 0: return i;
        case 1: return cells + i * across;
        case 2: return surfaceCount - 1 - i;
        default: return (cells - i) * across;
    }
}

void triangles(Geometry& shape, unsigned first) {
    // Each patch uses the same topology. A short downward seam skirt hides
    // stale edges only during bounded refresh after a tile arrives.
    const auto face = [&](unsigned a, unsigned b, unsigned c) {
        shape.indices.push_back(first + a);
        shape.indices.push_back(first + b);
        shape.indices.push_back(first + c);
    };
    for (unsigned j = 0; j < cells; ++j) {
        for (unsigned i = 0; i < cells; ++i) {
            const auto k = j * across + i;
            face(k, k + across, k + 1);
            face(k + 1, k + across, k + across + 1);
        }
    }
    for (unsigned side = 0; side < 4; ++side) {
        for (unsigned j = 0; j < cells; ++j) {
            const auto t = edgeVertex(side, j), u = edgeVertex(side, j + 1);
            const auto lo = surfaceCount + side * across + j;
            face(t, u, lo);
            face(u, lo + 1, lo);
        }
    }
}

cover::Surface surfaceAt(Patch p, int i, int j) {
    const int x = p.x + i * p.step, z = p.z + j * p.step;
    static const auto base = fort();
    const auto get = [](int east, int south) {
        const Projected at{double(east),double(north-south)};
        const auto sample = atlas().sample(at);
        auto finish = cover::paint(sample,east,north-south);
        const vec2 localAt(float(at.east-base.east),float(base.north-at.north));
        finish.height = tampa::approach::grade(localAt,finish.height,true);
        finish.height = tampa::river::grade(localAt,finish.height,true);
        const auto delta = localAt.x-eola::pin.x;
        if (std::abs(delta)<-urban_tint::west_m) {
            const vec2 place(delta,float(base.north-at.north)-eola::pin.y);
            const float edge=eola::cityEdge(place);
            if (edge>0) {
                finish.height-=central::substrate_m*glm::smoothstep(0.f,central::feather_m,edge);
                if (eola::within(place)) finish.height=eola::underlay(eola::offset(place),finish.height);
            }
        }
        return finish;
    };
    const int vertical = i == 0 ? p.edges[0] : i == int(cells) ? p.edges[1] : p.step;
    const int horizontal = j == 0 ? p.edges[2] : j == int(cells) ? p.edges[3] : p.step;
    const int large = std::max(vertical, horizontal);
    if (large <= p.step) return get(x, z);
    // Interpolate the finished material as well as the geometry. A field
    // sampled independently at a hanging vertex would open a color seam.
    const int dx = horizontal == large ? x % large : 0;
    const int dz = vertical == large ? z % large : 0;
    if (!dx && !dz) return get(x, z);
    const auto a = get(x - dx, z - dz);
    const auto b = get(x - dx + (dx ? large : 0), z - dz + (dz ? large : 0));
    const float w = float(dx + dz) / float(large);
    return {std::lerp(a.height,b.height,w),glm::mix(a.uv,b.uv,w),glm::mix(a.tint,b.tint,w),
            std::lerp(a.developed,b.developed,w)};
}

void fill(std::span<Vertex> vertices, Patch p) {
    const auto home = fort();
    for (unsigned j = 0; j < across; ++j) {
        for (unsigned i = 0; i < across; ++i) {
            const auto surface = surfaceAt(p,int(i),int(j));
            const auto site = p.point(int(i),int(j));
            const auto at = vec3(local(site,home,surface.height));
            vertices[j*across+i] = {at,detail::up,surface.uv,{1,0,0,1},{surface.tint,surface.developed}};
        }
    }
    for (unsigned j = 0; j < across; ++j) {
        for (unsigned i = 0; i < across; ++i) {
            const auto k = j * across + i;
            const auto left = vertices[i ? k-1 : k].position;
            const auto right = vertices[i < cells ? k+1 : k].position;
            const auto top = vertices[j ? k-across : k].position;
            const auto bottom = vertices[j < cells ? k+across : k].position;
            const auto axis = glm::normalize(right - left);
            vertices[k].normal = glm::normalize(glm::cross(bottom - top, axis));
            vertices[k].tangent = {axis, 1};
        }
    }
    for (unsigned side = 0; side < 4; ++side) {
        for (unsigned k = 0; k < across; ++k) {
            auto v = vertices[edgeVertex(side, k)];
            v.position.y -= lod::seam_depth_m;
            vertices[surfaceCount + side * across + k] = v;
        }
    }
}

// This is the same three-map budget as the previous surface. Only the
// albedo needs individual roof and canopy marks at flight altitude.
MeshBuilder::Maps surfaceMaps(MeshBuilder& builder) {
    namespace d = ground_detail;
    constexpr unsigned width = cover::field::width;
    constexpr unsigned side = unsigned(lod::surface_pixels);
    constexpr unsigned step = width/side;
    static_assert(std::has_single_bit(side) && width%side==0);
    Texture color{"Florida ground cover",width,width,std::bit_width(width),Format::srgb8,cover::field::texture()};
    Texture normal{"Canopy relief",side,side,std::bit_width(side),Format::rgba8,{}};
    Texture orm{"Soil texture",side,side,std::bit_width(side),Format::rgba8,{}};
    const auto sample=[&](unsigned x,unsigned z) {
        return float(color.bytes[4*((z%side)*step*width+(x%side)*step)+1])/255.f;
    };
    normal.bytes.reserve(side*side*6);
    orm.bytes.reserve(side*side*6);
    for (unsigned z=0;z<side;++z) {
        for (unsigned x=0;x<side;++x) {
            const auto u=(sample(x+side-1,z)-sample(x+1,z))*d::relief;
            const auto v=(sample(x,z+side-1)-sample(x,z+1))*d::relief;
            const auto n=glm::normalize(vec3(u,v,1))*.5f+.5f;
            normal.bytes.insert(normal.bytes.end(),{
                detail::channel(n.x),detail::channel(n.y),detail::channel(n.z),255});
            const auto rough=d::roughness+(sample(x,z)-d::mean)*d::roughness_range;
            orm.bytes.insert(orm.bytes.end(),{255,detail::channel(rough),0,255});
        }
    }
    return detail::finishMaps(builder,color,normal,orm);
}

Scene build(std::span<const Patch> patches) {
    namespace d = ground_detail;
    MeshBuilder builder;
    const auto maps = surfaceMaps(builder);
    // Cutoff stays disabled and the material base stays opaque. Vertex and
    // map alpha carry urban modulation only, including on the web player.
    const auto material = builder.material({.name = "Florida coast and cover", .normalScale = lod::surface_relief,
        .shader = int(d::shader_index), .parameters = {d::contrast,d::wet_taper_m,d::submerged,d::neutral}}, maps);
    Geometry shape;
    std::vector<std::uint32_t> sections;
    std::vector<MeshBuilder::MaterialId> finishes;
    shape.vertices.resize(patches.size() * count);
    shape.indices.reserve(patches.size() * cells * (cells + 4) * 6);
    for (std::size_t i = 0; i < patches.size(); ++i) {
        // A hidden spare still needs a valid vertex frame when the stage admits it.
        const auto patch = patches[i].step ? patches[i] : patches.front();
        fill(std::span(shape.vertices).subspan(i * count, count), patch);
        const auto begin = shape.indices.size();
        triangles(shape, unsigned(i * count));
        sections.push_back(std::uint32_t(shape.indices.size() - begin));
        finishes.push_back(material);
    }
    const auto mesh = builder.geometry(std::move(shape), sections);
    builder.mesh(mesh, finishes);
    return builder.finish();
}
} // namespace

void TerrainSurface::load(engine::stage::Stage& stage, const std::filesystem::path& content) {
    stream.load(content);
    rings.reset(fort(), 0);
    const auto patches = rings.patches();
    model = stage.load(build(patches), "Florida terrain");
    object = stage.spawn(model);
    displayed.assign(patches.begin(), patches.end());
    publication.reset(patches.size());
    ++displayedRevision;
    scratch.resize(count);
    for (std::size_t i = 0; i < patches.size(); ++i)
        if (!patches[i].step) (void)stage.show(object, unsigned(i), false);
}

void TerrainSurface::place(engine::stage::Stage& stage, vec3 position, vec3 origin) {
    const auto eye = projected(position, fort());
    stream.update(eye);
    bool dirty = origin != shift;
    if (dirty) {
        (void)stage.move(object, glm::translate(glm::mat4(1), -origin), engine::stage::Motion::teleport);
        shift = origin;
    }
    const bool moving = rings.advance(eye, position.y);
    const auto patches = rings.patches();
    for (auto i : publication.updates(displayed, patches, moving, eye)) {
        const auto& next = patches[i];
        if (next.step) {
            fill(scratch, next);
            if (!stage.reshape(model, std::uint32_t(i * count), scratch))
                throw std::runtime_error("Terrain pool is no longer on stage");
            dirty = true;
        }
        if (bool(displayed[i].step) != bool(next.step)) {
            (void)stage.show(object, unsigned(i), bool(next.step));
            dirty = true;
        }
        displayed[i] = next;
    }
    if (dirty) ++displayedRevision;
}
} // namespace world
