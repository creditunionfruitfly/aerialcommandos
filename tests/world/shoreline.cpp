#include "assets.hpp"
#include "chart_settings.hpp"
#include "world/shoreline.hpp"
#include "world_review.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <vector>

namespace {
using namespace world;
using glm::vec3, glm::dvec2, glm::dvec3;
namespace review = world_review;
constexpr int cells = int(tile_lod::patch_cells);
constexpr int stride = cells+1;
using Mesh = std::array<dvec3,stride*stride>;

double cross2(dvec2 a, dvec2 b) { return a.x*b.y-a.y*b.x; }

void topology() {
    // All five possible offsets on each corner. Rotating the triangle
    // through half a turn covers the other half of the cell.
    constexpr std::array<dvec2,5> offsets{{{0,0},{1,0},{-1,0},{0,1},{0,-1}}};
    for (auto a : offsets) for (auto b : offsets) for (auto c : offsets)
        if (cross2(b-a+dvec2(4,0),c-a+dvec2(0,4)) <= 0)
            throw std::runtime_error("Fold in a shifted terrain triangle");
    for (int i=0; i<=cells; ++i)
        for (int j : {0,1,cells-1,cells})
            if (shoreline::interior(i,j) || shoreline::interior(j,i))
                throw std::runtime_error("Shore fit can change a shared vertex or edge normal");
}

struct View {
    vec3 jet;
    dvec3 eye{}, direction{};
    double lens{};
};

struct Surface {
    Mesh original{}, fitted{};
    double step{};
    int moved{};

    Surface(const Patch& patch, const storage::Tile& tile) : step(patch.step) {
        for (int j=1; j<cells; ++j) for (int i=1; i<cells; ++i) {
            const auto index = std::size_t(j*stride+i);
            const auto initial = patch.point(i,j);
            const auto before = atlas().sample(initial);
            auto site = initial;
            const auto now = shoreline::interior(i,j) ? shoreline::sample(tile,site) : before;
            const auto after = atlas().sample(site);
            if (now.elevation != after.elevation || now.elevation != atlas().floor(site) ||
                now.tint != after.tint || now.layers != after.layers ||
                now.woody != after.woody || now.shore != after.shore)
                throw std::runtime_error("Coast differs from the active source or contact height");
            original[index] = {initial.east,-initial.north,before.elevation};
            fitted[index] = {site.east,-site.north,now.elevation};
            const auto shift = std::abs(site.east-initial.east)+std::abs(site.north-initial.north);
            if (shift==0) continue;
            if (shift*4 != step || (before.elevation<0)!=(after.elevation<0) ||
                std::abs(before.shore)>step || (before.shore<0)!=(after.shore<0))
                throw std::runtime_error("Sample left its bank");
            ++moved;
        }
    }

    // Ray intersection with the water plane. The fixed first row
    // excludes all edge stitching from the comparison.
    bool wet(const Mesh& mesh, dvec2 p, int x, int z) const {
        const auto triangle = [&](int first, int delta) -> std::optional<bool> {
            const auto a=mesh[first], u=mesh[first+delta]-a, v=mesh[first+delta*stride]-a;
            const auto d=p-dvec2(a);
            const auto s=cross2(d,v), t=cross2(u,d), area=cross2(u,v);
            if (s<0 || t<0 || s+t>area) return {};
            return a.z*area+s*u.z+t*v.z < 0;
        };
        for (int j=std::max(1,z-1); j<=std::min(cells-2,z+1); ++j)
            for (int i=std::max(1,x-1); i<=std::min(cells-2,x+1); ++i) {
                if (auto top=triangle(j*stride+i,1)) return *top;
                if (auto bottom=triangle((j+1)*stride+i+1,-1)) return *bottom;
            }
        throw std::runtime_error("Uncovered pixel between shore triangles");
    }
};

enum class Expect { fixed, clearWater, improve };

void inspect(Stream& stream, View view, Expect expect) {
    const auto home = fort(), eye = projected(view.jet,home);
    world::test::settle(stream,eye);
    Rings rings;
    rings.reset(eye,view.jet.y);
    std::vector<Surface> banks;
    int moved=0;
    for (const auto& patch : rings.patches()) {
        const auto* region = shoreline::source(patch);
        if (!region) continue;
        if (patch.step != int(tile_lod::shore_step_m) || region->spec->ring != storage::Ring::region)
            throw std::runtime_error("Coast fit escaped the regional mesh");
        Surface bank(patch,*region);
        if (!bank.moved) continue;
        if (patch.contains(int(eye.east),int(chart_settings::extent_m-eye.north)))
            throw std::runtime_error("Terrain changed under the aircraft");
        moved+=bank.moved;
        if (view.lens) banks.push_back(bank);
    }
    if ((expect==Expect::fixed) != (moved==0))
        throw std::runtime_error("Unexpected shore fit at review station");
    if (banks.empty()) return;
    const auto right = glm::normalize(glm::cross(view.direction,dvec3(0,1,0)));
    const auto up = glm::cross(right,view.direction);
    constexpr double cx=review::shore_width/2, cy=review::shore_height/2;
    const auto lens = cy/std::tan(view.lens/2);
    int before=0,after=0;
    for (int y=0; y<int(review::shore_height); ++y)
        for (int x=0; x<int(review::shore_width); ++x) {
            const auto ray = view.direction*lens + right*(x+.5-cx) + up*(cy-y-.5);
            if (ray.y>=0) continue;
            const auto target = projected(view.eye-ray*(view.eye.y/ray.y),home);
            const dvec2 p(target.east,-target.north);
            for (const auto& bank : banks) {
                const auto uv = (p-dvec2(bank.original[stride+1]))/bank.step;
                if (uv.x<0 || uv.y<0 || uv.x>=cells-2 || uv.y>=cells-2) continue;
                const bool water = atlas().floor(target)<0;
                const int i=int(uv.x)+1,j=int(uv.y)+1;
                before += bank.wet(bank.original,p,i,j)!=water;
                after += bank.wet(bank.fitted,p,i,j)!=water;
                break;
            }
        }
    std::cout<<moved<<" survey shifts, "<<before<<" to "<<after<<" mismatched waterline samples\n";
    if (expect==Expect::clearWater ? (before || after) : (after>=before))
        throw std::runtime_error("Shore fit failed to follow the saved waterline");
}
} // namespace

int main() {
    topology();
    if (!world::test::available()) return 0;
    Stream stream;
    stream.load(world::test::directory());
    using namespace review;
    inspect(stream,{trail_jet,trail_eye,trail_direction,trail_lens},Expect::improve);
    inspect(stream,{course_jet,course_eye,course_direction,course_lens},Expect::improve);
    inspect(stream,{satsuma_jet,satsuma_eye,satsuma_direction,satsuma_lens},Expect::improve);
    inspect(stream,{formation_jet,formation_eye,formation_direction,formation_lens},Expect::improve);
    inspect(stream,{low_satsuma_jet,low_satsuma_eye,low_satsuma_direction,low_satsuma_lens},Expect::clearWater);
    inspect(stream,{low_formation_jet,low_formation_eye,low_formation_direction,low_formation_lens},Expect::improve);
    inspect(stream,{tide_jet,tide_eye,tide_direction,tide_lens},Expect::fixed);
    inspect(stream,{under_span_jet},Expect::fixed);
    for (auto jet : {satsuma_jet,trail_jet}) {
        jet.y=pass_m;
        inspect(stream,{jet},Expect::improve);
    }
    for (auto jet : {tampa::bridge(),vec3(0)}) {
        jet.y=pass_m;
        inspect(stream,{jet},Expect::fixed);
    }
}
