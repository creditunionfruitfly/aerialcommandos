#include "skyline.hpp"
#include "materials.hpp"
#include "city_paint.hpp"
#include "city_windows.hpp"
#include <array>

namespace world::detail {
namespace {
namespace c = city_paint;
namespace d = district;
namespace w = city_windows;
using urban::Building, urban::Form, urban::Tier, urban::Skin;

vec3 paint(const Building& b) {
    constexpr std::array palette{c::ivory, c::limestone, c::apricot, c::silver, c::bronze, c::sapphire, c::foam};
    return palette[std::size_t(b.lot.tone)];
}

// Floor-to-floor texture coordinates keep vertical posts, courses and blinds
// aligned to each elevation. The pane normals vary slightly across the glass.
MeshBuilder::Maps windows(MeshBuilder& builder, bool ribbon) {
    using namespace engine::render;
    const auto edge = unsigned(w::edge);
    const unsigned levels = std::bit_width(edge);
    Texture color{"Curtain wall", edge, edge, levels, Format::srgb8, {}};
    Texture normal{"Recessed glazing", edge, edge, levels, Format::rgba8, {}};
    Texture orm{"Glass and reveals", edge, edge, levels, Format::rgba8, {}};
    for (auto* map : {&color, &normal, &orm}) map->bytes.reserve(edge*edge*6);
    const vec2 cells(w::panes, w::rows);
    const auto texel = cells / float(edge);
    const auto lips = ribbon ? vec2(w::sash, w::course) : vec2(w::post, w::rail);
    for (unsigned y = 0; y < edge; ++y) {
        for (unsigned x = 0; x < edge; ++x) {
            const vec2 uv = (vec2(x,y) + .5f) * texel;
            const vec2 pane = glm::fract(uv) - .5f;
            const vec2 gap = .5f - glm::abs(pane) - lips;
            const int col = int(uv.x), row = int(uv.y);
            const auto tint = noise(col, row);
            const auto blind = noise(row, -col);
            const bool glass = gap.x >= 0 && gap.y >= 0;
            const bool shade = blind + .5f < w::blinds_chance && pane.y > blind + w::closed_panels;
            vec3 albedo = ribbon ? w::panel : w::frame;
            vec2 relief(0.f);
            float ao = 1;
            if (glass) {
                albedo = shade ? w::blinds : glm::mix(w::gray, w::sky, .5f + pane.y);
                albedo *= 1.f + w::drift*tint;
                relief = pane * w::ripple;
                if (gap.x < texel.x) relief.x -= glm::sign(pane.x)*w::recess;
                if (gap.y < texel.y) relief.y -= glm::sign(pane.y)*w::recess;
                if (gap.y < texel.y && pane.y > 0) albedo *= w::shadow;
                if (gap.x < texel.x || gap.y < texel.y) ao = w::occlusion;
            }
            const auto n = glm::normalize(vec3(relief,1))*.5f + .5f;
            const auto rgb = glm::sqrt(albedo);
            color.bytes.insert(color.bytes.end(), {channel(rgb.r), channel(rgb.g), channel(rgb.b), 255});
            normal.bytes.insert(normal.bytes.end(), {channel(n.x), channel(n.y), channel(n.z), 255});
            orm.bytes.insert(orm.bytes.end(), {channel(ao), channel(glass ? w::glass_roughness : w::wall_roughness),
                                                channel(glass ? w::glass_metal : 0.f), 255});
        }
    }
    return finishMaps(builder, color, normal, orm);
}

void facade(Batch& batch, const Tier& tier, int i, vec3 tint) {
    const auto a = tier.corner(i+1, false), b = tier.corner(i, false);
    const auto c0 = tier.corner(i, true), d0 = tier.corner(i+1, true);
    const auto id = batch.next();
    batch.quad(a, b, c0, d0, tint);
    const auto width = std::max(1.f, std::round(glm::distance(b,a) / w::bay_m));
    const auto floors = std::max(1.f, std::round((tier.high - tier.low) / w::floor_m));
    const auto start = vec2(float(i), float(i % int(w::rows))*w::pane_row_scale);
    for (unsigned v = 0; v < 4; ++v) {
        auto& p = batch.mesh.vertices[id+v];
        const float above = glm::clamp((p.position.y - tier.building.lot.ground) / tier.building.lot.height, 0.f, 1.f);
        p.color *= vec4(vec3(std::lerp(d::skirt_shade, 1.f, std::sqrt(above))),1);
        const vec2 tile((v == 1 || v == 2) ? width : 0.f, v >= 2 ? floors : 0.f);
        p.uv = (start + tile) / vec2(w::panes,w::rows);
    }
}

void roof(Batch& trim, const Tier& tier, vec3 tint) {
    const auto first = trim.next();
    for (int i = 0; i < tier.sides(); ++i) {
        const vec3 point = tier.corner(i, true);
        trim.mesh.vertices.push_back({point, up, xz(point)/d::roof_pitch_m, {1,0,0,-1}, {tint,1}});
    }
    for (int i = 1; i + 1 < tier.sides(); ++i) {
        const auto index = first + std::uint32_t(i);
        trim.face(first, index+1, index);
    }
}

void belt(Batch& trim, const Tier& tier, int side, float level, float width, vec3 color) {
    const auto a = tier.corner(side+1, false), b = tier.corner(side, false);
    const auto n = glm::normalize(glm::cross(b-a,up));
    const auto left = a + (level-tier.low)*up, right = b + (level-tier.low)*up;
    const auto lower = width*up;
    trim.quad(left + n*width, right + n*width, right + n*width + lower, left + n*width + lower, color);
    trim.quad(left + lower + n*width, right + lower + n*width, right + lower, left + lower, color);
}

void crown(Batch& trim, const Tier& tier) {
    const auto form = tier.building.lot.form;
    if (form == Form::block || form == Form::drum) return;
    for (int i = 0; i < tier.sides(); ++i) {
        const auto p = tier.corner(i,false), q = tier.corner(i,true);
        if (tier.skin == Skin::copper || (form == Form::crown && tier.skin == Skin::zinc)) {
            trim.rod(p,q,d::rib_width_m,d::balcony_m,c::cornice,4);
            const auto edge = tier.corner(i+1,false);
            const float run = glm::distance(p,edge);
            if (form == Form::ridge && run >= d::gable_length_m) {
                const auto far = tier.corner(i+1,true);
                const int posts = int(d::gable_posts);
                const auto out = glm::normalize(glm::cross(up,edge-p));
                for (int j = 0; j < posts; ++j) {
                    auto start = glm::mix(p, edge, float(j)/d::gable_posts);
                    auto end = glm::mix(p, edge, float(j+1)/d::gable_posts);
                    const auto top = glm::mix(q, far, (float(j)+.5f)/d::gable_posts);
                    const auto tip = glm::mix((start+end)*.5f,top,d::terrace_scale) + d::ridge_recess_m*out;
                    trim.rod(start,tip,d::balcony_m,d::rib_width_m,c::cornice,4);
                    trim.rod(end,tip,d::balcony_m,d::rib_width_m,c::cornice,4);
                    trim.rod(tip,top,d::balcony_m,d::balcony_m,c::metal,4);
                }
            }
        }
        if ((tier.skin != Skin::pane && tier.skin != Skin::ribbon) || tier.high - tier.low < d::belt_spacing_m)
            continue;
        if (form == Form::step || form == Form::column || form == Form::ridge) {
            const auto count = std::round((tier.high-tier.low) / (w::floor_m*d::cap_bands));
            for (int j = 1; j < int(count); ++j)
                belt(trim,tier,i,std::lerp(tier.low,tier.high,float(j)/count),d::balcony_m,c::cornice);
        }
        if (form == Form::terrace) {
            const auto count = std::round((tier.high-tier.low) / w::floor_m);
            for (int j = 1; j < int(count); ++j) {
                const auto level = std::lerp(tier.low, tier.high, float(j)/count);
                belt(trim, tier, i, level, d::balcony_m, c::ivory);
            }
        } else if (form != Form::step) {
            const auto count = std::round(glm::distance(p,tier.corner(i+1,false)) / d::belt_spacing_m);
            for (int j = 0; j < int(count); ++j) {
                const auto offset = glm::mix(p, tier.corner(i+1,false), float(j)/count);
                trim.rod(offset, offset + q - p, d::rib_width_m, d::rib_width_m, paint(tier.building), 4);
            }
        }
    }
}

// Billboards and signs stay out. Parapets, access hatches and fans break up
// the largest shapes in a view from the cockpit.
void equipment(Batch& metal, Batch& trims, const Tier& tier, Random& random) {
    const auto& b = tier.building;
    if (tier.skin == Skin::copper || b.lot.form == Form::crown || b.lot.form == Form::step) return;
    // Keep the smaller edge roofs flat. Their surveyed height already
    // includes the roofline and the window and parapet meshes remain.
    if (b.lot.form==Form::block && b.lot.height<d::low_m.x) return;
    const auto lift = b.roof();
    const auto startMetal = metal.next();
    const auto startTrim = trims.next();
    const auto shade = 1.f - d::detail_variation * random.unit();
    const auto shift = vec3(random.range(-1,1) * tier.cap.x, 0, random.range(-1,1) * tier.cap.y) * d::house_shift;
    const auto mount = b.lot.form == Form::block ? d::skylight_m : d::roof_room_m;
    const float pitch = d::vent_pitch_m;
    const auto end = int(random.unit() * (d::vent_rows+1));
    metal.box(shift + up*(mount.y*.5f), mount, c::metal * shade);
    metal.slab(shift + up*(mount.y + d::sunshade_m), mount.x, mount.z, c::bitumen);
    const auto count = std::min(end,int((tier.cap.x - std::abs(shift.x))*2.f/pitch));
    for (int i = 0; i < count; ++i) {
        const auto x = (float(i) - .5f*float(count-1))*pitch;
        const auto z = shift.z > 0 ? -pitch : pitch;
        if (tier.cap.y <= pitch + d::vent_m.z*.5f) break;
        const vec3 foot(x + shift.x, 0, z);
        metal.box(foot + up*(d::vent_m.y*.5f), d::vent_m, c::metal);
        const auto lip = foot + up*d::vent_m.y;
        trims.rod(lip, lip + up*d::sunshade_m, d::intake_m, d::grille_m, c::grille, 8, true);
    }
    if (count && tier.cap.x > mount.x && tier.cap.y > mount.z) {
        const auto a = shift + vec3(-mount.x, d::sunshade_m, 0);
        const auto z = shift + vec3(mount.x, d::sunshade_m, 0);
        trims.rod(a,z,d::sunshade_m,d::sunshade_m,c::metal,4);
    }
    const auto axis = [&](vec3 v) {
        return vec3(b.right.x*v.x + b.along.x*v.z, v.y, b.right.y*v.x + b.along.y*v.z);
    };
    const auto place = [&](Batch& batch, std::uint32_t start) {
        for (auto index = start; index < batch.next(); ++index) {
            auto& v = batch.mesh.vertices[index];
            v.position = axis(v.position) + b.at(vec2(0.f), lift);
            v.normal = axis(v.normal);
            v.tangent = {axis(vec3(v.tangent)),v.tangent.w};
        }
    };
    place(metal, startMetal);
    place(trims, startTrim);
}
} // namespace

static Scene skyline(std::span<const Building> sites) {
    Batch stone, panes, bands, metal;
    stone.repeat = d::roof_pitch_m;
    for (const auto& building : sites) {
        const auto tint = paint(building);
        urban::tiers(building, [&](const Tier& tier) {
            for (int i = 0; i < tier.sides(); ++i) {
                const auto shade = 1.f - d::side_shade*(.5f + noise(i, int(building.lot.center.x)));
                switch (tier.skin) {
                case Skin::stone: facade(stone, tier, i, tint*shade); break;
                case Skin::ribbon: facade(bands, tier, i, tint*shade); break;
                case Skin::pane: facade(panes, tier, i, tint*shade); break;
                case Skin::copper: facade(metal, tier, i, c::copper*shade); break;
                case Skin::zinc: facade(metal, tier, i, c::metal*shade); break;
                }
            }
            if (tier.skin == Skin::copper) roof(metal, tier, c::copper);
            else {
                const float value = d::deck_variation*noise(int(building.lot.center.x), int(building.lot.center.y));
                roof(stone, tier, (tier.high == building.roof() ? c::roof : c::bitumen)*(1.f+value));
            }
        });
    }
    MeshBuilder mesh;
    stone.submit(mesh, {.name="Pale stone", .roughness=c::concrete_roughness}, aggregate(mesh,unsigned(w::edge),true));
    panes.submit(mesh, {.name="Recessed glazing", .metallic=1}, windows(mesh,false));
    bands.submit(mesh, {.name="Spandrel ribbon", .metallic=1}, windows(mesh,true));
    metal.submit(mesh, {.name="Copper and zinc", .roughness=c::metal_roughness, .metallic=c::metallic});
    return mesh.finish();
}

static Scene fixtures(std::span<const Building> sites) {
    Batch trim, metal;
    Random random{std::uint32_t(d::seed)};
    for (const auto& building : sites) {
        urban::tiers(building, [&](const Tier& tier) {
            crown(trim, tier);
            if (tier.high == building.roof()) equipment(metal, trim, tier, random);
        });
    }
    MeshBuilder mesh;
    trim.submit(mesh, {.name="Window rails", .roughness=c::roof_roughness});
    metal.submit(mesh, {.name="Roof fans", .roughness=c::metal_roughness, .metallic=c::metallic});
    return mesh.finish();
}
Scene downtown() { return skyline(urban::downtown()); }
Scene rooftops() { return fixtures(urban::downtown()); }
Scene lakefront() { return skyline(urban::lakefront()); }
Scene lakefrontRoofs() { return fixtures(urban::lakefront()); }
} // namespace world::detail
