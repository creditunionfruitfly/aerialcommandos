#pragma once
#include "box_section.hpp"
#include "bridge_colors.hpp"
#include "grain.hpp"
#include "levels.hpp"
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>

namespace world::detail::deck {
namespace c=bridge_colors;
namespace d=bridge_details;
namespace g=girder;
namespace s=tampa::soffit;
constexpr float repeat=g::segment_m*g::panels;

// A form seam runs across each precast unit. Fine board lines and tie
// recesses affect roughness and normal as well as the colour at a low pass.
inline MeshBuilder::Maps concrete(MeshBuilder& mesh) {
    return grain(mesh,"Cast faces",unsigned(d::texture_edge),g::relief,[](vec2 uv,float grit) {
        const auto tile=uv*vec2(g::panels,g::lifts);
        const auto cell=glm::fract(tile);
        const auto edge=.5f-glm::abs(cell-.5f);
        const auto seam=1.f-glm::smoothstep(0.f,g::joint,edge.x);
        const auto board=1.f-glm::smoothstep(0.f,g::joint,edge.y);
        const auto tie=vec2((glm::fract(tile.x*g::bolt_pitch)-.5f)/g::bolt_pitch,
                            (cell.y-.5f)*g::panels/g::lifts);
        const auto pocket=1.f-glm::smoothstep(0.f,g::bolt,glm::length(tie));
        const auto shade=std::max({seam,pocket,board*g::wash});
        const auto rain=periodic(uv,int(g::stain_cells))*g::wash;
        const auto dust=periodic(uv,int(g::pore_cells))*g::scale;
        const auto variation=noise(int(tile.x),int(tile.y))*g::tint;
        const auto relief=g::aggregate*grit+dust;
        const auto cloud=g::surface+relief+rain+variation;
        return Texel{vec3(std::lerp(cloud,g::pocket,shade)),relief-shade,
                     std::lerp(1.f,g::pocket,shade),g::rough+rain};
    });
}

inline MeshBuilder::Maps road(MeshBuilder& mesh) {
    return grain(mesh,"Bay aggregate",unsigned(d::texture_edge),g::relief,[](vec2 uv,float grit) {
        const auto patch=periodic(uv,int(g::stain_cells))*g::tint;
        const auto grain=periodic(uv,int(g::pore_cells))*g::wash+grit*g::aggregate;
        return Texel{vec3(g::surface+patch+grain),grain,1,g::rough-grain};
    });
}

inline MeshBuilder::Maps jacket(MeshBuilder& mesh) {
    return grain(mesh,"Stay jackets",unsigned(g::jacket_pixels),g::jacket_relief,[](vec2 uv,float salt) {
        const auto edge=std::abs(glm::fract(uv.x+uv.y*g::wraps)-.5f);
        const auto rib=1.f-glm::smoothstep(0.f,g::trim,edge);
        const auto film=g::wax*(salt+rib);
        return Texel{vec3(1.f-g::wax+film),rib+film,1.f,g::rough-film,1.f};
    });
}

// Oval pier sections and the tilted rocks use nonuniform frames. Map
// normals by the inverse transpose and tangents by the frame itself.
inline void place(Batch& batch, std::uint32_t first, vec3 base, glm::mat3 axes) {
    const auto normal=glm::transpose(glm::inverse(axes));
    for (auto i=first;i<batch.next();++i) {
        auto& v=batch.mesh.vertices[i];
        v.position=base+axes*v.position;
        v.normal=glm::normalize(normal*v.normal);
        v.tangent={glm::normalize(axes*vec3(v.tangent)),v.tangent.w};
    }
}

struct Cut {
    s::Outline profile;
    std::array<float,s::half*2> distance{};
    const tampa::Section& frame;
    explicit Cut(const tampa::Section& at) : profile(s::section(at.s)),frame(at) {
        for (unsigned i=1;i<profile.size();++i)
            distance[i]=distance[i-1]+glm::length(profile[i]-profile[i-1]);
    }
    vec3 point(unsigned i) const {return frame.point(profile[i].x,profile[i].y);}
    vec2 uv(unsigned i) const {return vec2(frame.s,distance[i])/repeat;}
};

// Rejoin the same rim vertices through the bends. The x positions strictly
// decrease below the outside lip. Measure the deviation at both ends of
// each interval using one interpolation weight for the whole span.
inline void simplify(Reduction& level, const Layered& deck, std::size_t start, std::uint32_t vertex,
                     const Cut& a, const Cut& z, std::span<const unsigned> keep) {
    constexpr auto last=s::half*2-1;
    float bound=0;
    for (std::size_t i=1;i<keep.size();++i) {
        const auto l=keep[i-1],r=keep[i];
        if (r==l+1) continue;
        const auto midpoint=[&](unsigned k) {return (a.profile[k]+z.profile[k])*.5f;};
        const auto span=midpoint(r)-midpoint(l);
        for (unsigned j=l+1;j<r;++j) {
            const auto t=glm::clamp(glm::dot(midpoint(j)-midpoint(l),span)/glm::dot(span,span),0.f,1.f);
            for (const auto* cut : {&a,&z}) {
                const auto q=glm::mix(cut->profile[l],cut->profile[r],t);
                bound=std::max(bound,glm::length(q-cut->profile[j]));
            }
        }
    }
    // Keep the full perimeter on either side of a region boundary. The
    // neighboring batch can use a different level without opening a slit.
    const auto join=[](const Cut& cut) {
        return std::abs(std::abs(cut.frame.s)-g::zone_m)<=bridge_layout::step_m*.5f;
    };
    level.replace(deck.mesh.indices,start,bound,[&](auto face) {
        const auto panel=[&](unsigned l,unsigned r) {
            const auto p=vertex+4*l,q=vertex+4*r;
            if (join(z)) {
                for (auto i=p;i<q;i+=4) face(p,i+1,i+2);
            } else face(p,p+1,q-2);
            if (join(a)) {
                for (auto i=p;i<q;i+=4) face(i,q-2,i+3);
            } else face(p,q-2,q-1);
        };
        for (std::size_t i=1;i<keep.size();++i) {
            panel(keep[i-1],keep[i]);
            panel(last-keep[i],last-keep[i-1]);
        }
        panel(keep.back(),last-keep.back());
    });
}

inline void precast(Layered& batch, const tampa::Section& first, const tampa::Section& second) {
    const Cut a(first),z(second);
    const auto start=batch.mark();
    const auto vertex=batch.next();
    const auto shade=1.f+noise(int(first.s),int(second.s))*d::shade;
    for (unsigned i=1;i<a.profile.size();++i) {
        const auto side=std::min(i,unsigned(a.profile.size())-i);
        const auto tint=side==1 ? c::warm : c::concrete*(side<=3 ? g::rain_shadow :
                        (side<7 ? g::web_shade : g::cast_shade));
        const auto id=batch.next();
        batch.quad(a.point(i-1),z.point(i-1),z.point(i),a.point(i),shade*tint);
        batch.mesh.vertices[id].uv=a.uv(i-1);
        batch.mesh.vertices[id+1].uv=z.uv(i-1);
        batch.mesh.vertices[id+2].uv=z.uv(i);
        batch.mesh.vertices[id+3].uv=a.uv(i);
    }
    constexpr unsigned middle[]{0,1,3,5,6,7,8,10};
    constexpr unsigned distant[]{0,1,4,7,8,10};
    simplify(batch.middle,batch,start,vertex,a,z,middle);
    simplify(batch.distant,batch,start,vertex,a,z,distant);
}
} // namespace world::detail::deck
