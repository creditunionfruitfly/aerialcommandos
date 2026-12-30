#pragma once
#include "leaf_map.hpp"
#include "materials.hpp"

namespace world::detail::leaf {
namespace m = leaf_map;
enum class Plant { bough, palm, reed, grass };

// A leaf is a tapered stroke in one quadrant. All four quadrants are original
// and periodic at the common margin. The broad leaves have an asymmetric rib.
// Keep the uncovered texels green across mip levels to avoid bright outlines.
template<unsigned edge>
struct Sheet {
    static constexpr auto levels = std::bit_width(edge);
    using Texture = engine::render::Texture;
    using Format = engine::render::Format;
    Texture color{"Leaf tips",edge,edge,levels,Format::srgb8,{}};
    Texture normals{"Folded leaves",edge,edge,levels,Format::rgba8,{}};
    Texture orm{"Canopy moisture",edge,edge,levels,Format::rgba8,{}};
    Random rng{std::uint32_t(m::seed)};

    static vec2 uv(Plant kind, vec2 local) {
        const auto cell = vec2(unsigned(kind)%2,unsigned(kind)/2);
        return (cell + m::margin + local*(1.f-2.f*m::margin))*.5f;
    }

    void stroke(Plant kind, vec2 a, vec2 b, float halfWidth, float value, bool blade = false) {
        constexpr float size = float(edge/2);
        const auto low = glm::max(glm::ivec2(0), glm::ivec2((glm::min(a,b)-halfWidth)*size));
        const auto high = glm::min(glm::ivec2(int(edge/2)-1), glm::ivec2((glm::max(a,b)+halfWidth)*size));
        const auto origin = (unsigned(kind)%2)*(edge/2) + (unsigned(kind)/2)*(edge*edge/2);
        const auto along = b-a, across = vec2(along.y, -along.x);
        const float dd = glm::dot(along, along);
        if (dd <= 0) return;
        const auto u = along/dd;
        const auto widthAxis = across/std::sqrt(dd);
        const auto v = widthAxis/halfWidth;
        for (int y = low.y; y <= high.y; ++y) {
            for (int x = low.x; x <= high.x; ++x) {
                const auto offset = (vec2(x,y)+.5f)/size-a;
                const float t = glm::dot(offset,u);
                if (t<0 || t>1) continue;
                const float half = blade ? 1.f-t : 4*t*(1.f-t);
                const float q = glm::dot(offset,v);
                if (std::abs(q) > half) continue;
                const auto index = (origin+unsigned(y)*edge+unsigned(x))*4;
                const float roll = q/(half+m::lip);
                const float shade = value + roll*m::height + noise(x,y)*m::grain;
                const auto rgb = channel(glm::sqrt(glm::max(0.f,shade)));
                const auto normal = glm::normalize(vec3(widthAxis*roll*m::normal_strength,1))*.5f + .5f;
                color.bytes[index] = color.bytes[index+1] = color.bytes[index+2] = rgb;
                color.bytes[index+3] = 255;
                normals.bytes[index] = channel(normal.x);
                normals.bytes[index+1] = channel(normal.y);
                normals.bytes[index+2] = channel(normal.z);
                orm.bytes[index] = channel(m::soft+(1.f-m::soft)*t);
                orm.bytes[index+1] = channel(m::gloss);
            }
        }
    }

    void leaflets() {
        for (int i = 0; i < int(m::leaflets); ++i) {
            const float t = float(i)/m::leaflets;
            for (float sign : {-1.f,1.f}) {
                const float phase = t + rng.range(-m::leaflet_drift,m::leaflet_drift)/m::leaflets;
                if (phase<=0 || rng.unit()<m::missing_leaflet) continue;
                const float span = m::lance * std::sin(.5f*turn*phase);
                const float along = m::inset + (1.f-m::inset)*phase;
                const auto start = vec2(.5f,along);
                const float length = span * rng.range(m::soft,1.f);
                const auto tip = start + vec2(length*sign,m::fold*(1.f-phase));
                stroke(Plant::palm,start,tip,m::leaflet_half,rng.range(m::tint_low,m::tint_high),true);
            }
        }
        stroke(Plant::palm,{.5f,0},{.5f,1.f},m::spine,m::tint_high);
    }

    void blades(Plant kind) {
        for (int i = 0; i < int(m::stalks); ++i) {
            const float side = rng.range(-m::lance,m::lance);
            const auto start = vec2(.5f+side*m::tuft,0.f);
            const float top = kind == Plant::grass ? m::mown_height : 1.f;
            const auto end = vec2(.5f+side,top*rng.range(m::height,1.f-std::abs(side)));
            const auto bend = glm::mix(start,end,.5f) - vec2(side*m::fold,0);
            const auto tint = rng.range(m::tint_low,m::tint_high);
            stroke(kind,start,bend,m::stalk_half,tint*m::soft);
            stroke(kind,bend,end,m::stalk_half,tint,true);
        }
    }

    void bough() {
        for (int i = 0; i < int(m::twigs); ++i) {
            const auto ray = circle(turn*rng.unit());
            const auto at = vec2(.5f) + ray * (std::sqrt(rng.unit())*m::patch);
            const float tint = rng.range(m::tint_low,m::tint_high);
            for (int j = 0; j < int(m::leaves); ++j) {
                const auto axis = circle(turn*rng.unit());
                const auto base = at + axis * rng.range(0,m::sprig);
                stroke(Plant::bough,base,base+axis*m::leaf_major*2.f,m::leaf_minor,tint);
            }
        }
    }

    MeshBuilder::Maps finish(MeshBuilder& builder) {
        for (auto* map : {&color,&normals,&orm}) map->bytes.reserve(edge*edge*6);
        const auto blank = channel(std::sqrt(m::tint_low));
        for (unsigned i = 0; i < edge*edge; ++i) {
            color.bytes.insert(color.bytes.end(),{blank,blank,blank,0});
            normals.bytes.insert(normals.bytes.end(),{128,128,255,255});
            orm.bytes.insert(orm.bytes.end(),{255,255,0,255});
        }
        bough();
        leaflets();
        blades(Plant::grass);
        blades(Plant::reed);
        for (auto* map : {&color,&normals,&orm}) finishLevels(*map);
        // The palm occupies the upper right quadrant. Below three texels
        // per blade the stem otherwise vanishes, briefly leaving bare poles.
        // Bring the mean up to the first surviving alpha code at those mips.
        std::size_t offset=0;
        for (unsigned n=edge; n>1; offset+=n*n*4, n/=2) {
            if (n/2>2) continue;
            const auto visit = [&](auto process) {
                for (unsigned y=0; y<n/2; ++y)
                    for (unsigned x=n/2; x<n; ++x) process(color.bytes[offset+4*(y*n+x)+3]);
            };
            unsigned sum=0;
            visit([&](auto a) { sum+=a; });
            const float target=std::ceil(m::cutoff*255.f)*float(n*n/4);
            if (sum && float(sum)<target)
                visit([&](auto& a) { a=channel(float(a)*target/(255.f*float(sum))); });
        }
        return {.albedo=builder.texture(std::move(color)),.normal=builder.texture(std::move(normals)),
                .orm=builder.texture(std::move(orm))};
    }
};

using Atlas = Sheet<unsigned(m::edge)>;

inline void card(Batch& batch, Plant plant, vec3 a, vec3 b, vec3 width, vec3 bottom, vec3 top,
                 float low = 0, float high = 1) {
    const auto base = batch.next();
    const auto tangent = glm::normalize(width);
    const auto normal = glm::normalize(glm::cross(tangent,b-a));
    const auto rise = glm::normalize(b-a);
    for (int i = 0; i < 4; ++i) {
        const bool upper = i > 1;
        const bool right = i == 1 || i == 2;
        const auto p = (upper ? b : a) + (right ? width : -width);
        const auto uv = Atlas::uv(plant,{right ? 1.f : 0.f,upper ? high : low});
        const auto curve = (right ? tangent : -tangent) + (upper ? rise : -rise);
        const auto n = plant == Plant::bough ? glm::normalize(normal+curve*m::curl) : normal;
        const auto u = glm::normalize(tangent - n*glm::dot(n,tangent));
        batch.mesh.vertices.push_back({p, n, uv, {u,1}, {upper ? top : bottom,1}});
    }
    batch.face(base,base+1,base+2);
    batch.face(base,base+2,base+3);
}
} // namespace world::detail::leaf
