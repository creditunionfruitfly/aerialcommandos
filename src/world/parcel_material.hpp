#pragma once
#include "grain.hpp"
#include "parcel_map.hpp"

namespace world::neighborhood {
namespace paint = parcel_map;
using detail::MeshBuilder,detail::Texel,detail::periodic;
using glm::vec2,glm::vec3;

// One material per sector. Gutters between islands carry the edge
// texels through the first few mips of even a small garage opening.
enum class Finish : unsigned {
    cottage, duplex, garage, warehouse,
    shingle, clay, white, vent,
    oak, bay, laurel, bark,
    shutters, storefront, metal, grille
};
constexpr unsigned columns=4;
inline vec2 texcoord(Finish finish,vec2 uv) {
    const auto id=unsigned(finish);
    const auto inside=paint::border+uv*(1-2*paint::border);
    return (vec2(id%columns,id/columns)+inside)/float(columns);
}

inline Texel finish(Finish kind,vec2 uv,float grain) {
    namespace k=paint;
    const auto dust=k::wall_grain*grain;
    const auto light=k::bright+dust;
    const auto groove=[](float u) { return std::abs(glm::fract(u)-.5f); };
    const auto corrugation=[&](float u) {
        return glm::smoothstep(0.f,.5f,groove(u*k::rib_count));
    };
    const auto grainy=[&](float ridge,float roughness) {
        const auto value=light-k::join*(1-ridge);
        return Texel{vec3(value),ridge*k::rib_depth+dust,value,roughness};
    };
    switch (kind) {
    case Finish::oak: case Finish::bay: case Finish::laurel: {
        const auto p=uv+vec2(float(unsigned(kind)%columns)/float(columns));
        const float shade=periodic(glm::fract(p),int(k::leaf_a));
        const float cluster=periodic(uv,int(k::leaf_b));
        const float leaves=periodic(uv,int(k::leaf_c));
        const float tip=k::leaf_tint*(shade+cluster+leaves+grain);
        const float value=k::leaf_tint+tip;
        return {vec3(value+k::speck*shade,value,value-k::speck*leaves),
                k::leaf_height*tip,glm::clamp(value,k::ambient,1.f),k::bright};
    }
    case Finish::bark:
        return grainy(corrugation(uv.x+periodic(uv,int(k::leaf_a))*k::speck),k::bright);
    case Finish::clay:
    case Finish::shingle: {
        const auto row=uv.y*k::roof_rows;
        const auto tile=uv.x*k::roof_tiles;
        const bool clay=kind==Finish::clay;
        const auto across=clay ? tile : tile+.5f*std::floor(row);
        const auto overlap=glm::fract(row);
        const auto crown=clay ? glm::smoothstep(0.f,.5f,groove(across)) : 1.f;
        const auto seam=groove(across)<k::sash || overlap<k::join;
        const auto mote=detail::noise(int(across),int(row));
        const auto value=light+k::sash*mote-(seam?k::join:0.f)-k::ridge_height*(1-crown);
        return {vec3(value),crown*k::ridge_height+overlap*k::join+dust,
                seam?k::shingle:1.f,k::shingle};
    }
    case Finish::metal:
        return grainy(corrugation(uv.x),k::mortar);
    case Finish::white: {
        const auto rimDistance=glm::min(uv,1.f-uv);
        const bool curb=std::min(rimDistance.x,rimDistance.y)<k::border;
        const bool joint=groove(uv.x*k::shed_bays)<k::border;
        const float v=curb ? 1.f : (light-(joint?k::sash:0.f));
        return {vec3(v),v*float(curb)+dust,v,k::shingle};
    }
    case Finish::grille:
        return grainy(corrugation(uv.y),k::mortar);
    case Finish::vent: {
        const auto p=glm::fract(uv*2.f)-.5f;
        const auto r=glm::length(p);
        const auto ring=groove(r*k::rib_count);
        const auto inside=r<k::casement;
        const auto v=inside ? k::ambient+ring : light;
        return {vec3(v),inside?ring:1.f,v,k::mortar};
    }
    default: break;
    }

    const bool shop=kind==Finish::warehouse || kind==Finish::storefront;
    const bool doubleRow=kind==Finish::duplex || shop;
    const auto line=uv.x*(shop?k::shed_bays:k::bays);
    const auto room=groove(line);
    const float floor=doubleRow ? glm::fract((uv.y-k::sash)*2) : uv.y;
    const float bottom=doubleRow ? k::casement : k::spandrel;
    const bool opening=uv.y>k::casement && floor>bottom && floor<k::lintel && room<k::casement;
    if (kind==Finish::garage && groove(uv.x)<k::casement && uv.y<k::lintel)
        return grainy(corrugation(uv.y),k::shingle);
    if (opening) {
        const bool rail=room<k::border || room>k::casement-k::border ||
                        floor>k::lintel-k::border || floor<bottom+k::border;
        if (rail) return {k::rail,1.f,1.f,k::mortar};
        const auto glass=k::pane*(light+k::rib_depth*floor);
        return {glass,dust,k::shingle,k::glass_matte,k::mortar};
    }
    if (kind==Finish::shutters && floor>bottom && floor<k::lintel && room>k::casement)
        return {k::rail*light,k::ridge_height,light,k::mortar};
    if (kind==Finish::warehouse) return grainy(corrugation(uv.x),k::shingle);
    const float wear=periodic(uv,int(k::leaf_a));
    const auto shade=light+k::join*wear;
    return {vec3(shade),dust,shade,k::bright};
}

inline MeshBuilder::Maps materials(MeshBuilder& mesh) {
    constexpr auto edge=columns*unsigned(paint::cell_px);
    return detail::grain(mesh,"Residential streets",edge,paint::relief,[](vec2 st,float grain) {
        const auto xy=st*float(columns);
        const auto cell=glm::uvec2(xy);
        const auto p=(glm::fract(xy)-paint::border)/(1-2*paint::border);
        const auto uv=glm::clamp(p,vec2(0),vec2(1));
        return finish(Finish(cell.y*columns+cell.x),uv,grain);
    });
}
} // namespace world::neighborhood
