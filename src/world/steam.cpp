#include "steam.hpp"
#include "coasts.hpp"
#include "materials.hpp"
#include "mist.hpp"
#include <glm/gtc/matrix_transform.hpp>

namespace world {
namespace m = mist;
namespace detail {
namespace {
engine::render::Texture veil() {
    const auto size = unsigned(m::size_px);
    engine::render::Texture map{"Vapor",size,size,std::bit_width(size),engine::render::Format::srgb8,{}};
    map.bytes.reserve(size*size*6);
    for (unsigned j = 0; j < size; ++j) {
        for (unsigned i = 0; i < size; ++i) {
            const vec2 uv = (vec2(i,j)+.5f)/float(size);
            float curl = 0;
            for (int k = 0; k < 3; ++k) curl += m::bands[k]*periodic(uv,int(m::cells[k]));
            const float vertical = 4*uv.y*(1-uv.y);
            const float horizontal = 4*uv.x*(1-uv.x);
            const float w = vertical*horizontal;
            const float alpha = w*w*glm::smoothstep(-1.f,1.f,curl*m::turbulence*turn);
            map.bytes.insert(map.bytes.end(),{255,255,255,channel(alpha)});
        }
    }
    finishLevels(map);
    return map;
}
} // namespace

Scene steam() {
    Batch vapor;
    for (unsigned i = 0; i < unsigned(m::planes); ++i) {
        const auto a = turn*float(i)/m::planes;
        const auto d = horizontal(circle(a));
        const auto center = d*m::spread_m*noise(int(i),0);
        const auto reach = glm::cross(up,d)*m::wisp_m;
        const auto high = center+(up+d*m::lean)*m::rise_m;
        const auto top = m::spread_factor*reach;
        const auto first = vapor.next();
        vapor.quad(center-reach,center+reach,high+top,high-top,m::tint);
        auto& vertices = vapor.mesh.vertices;
        vertices[first].uv = {0,0};
        vertices[first+1].uv = {1,0};
        vertices[first+2].uv = {1,1};
        vertices[first+3].uv = {0,1};
    }
    MeshBuilder builder;
    const auto map = builder.texture(veil());
    vapor.submit(builder,{.name="Warm mist",.blend=true,.doubleSided=true,.reflection=0},{.albedo=map});
    return builder.finish();
}
} // namespace detail

void Steam::load(engine::stage::Stage& stage) {
    const auto vapor = stage.load(detail::steam(), "Steam");
    plumes_.clear();
    for (unsigned i = 0; i < unsigned(mist::batches); ++i) {
        const auto object = stage.spawn(vapor);
        (void)stage.show(object,false);
        plumes_.push_back({object});
    }
    visible_ = false;
}

void Steam::place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin, double seconds) {
    const float fade = 1 - glm::smoothstep(m::fade_m,m::visible_m,glm::distance(position,coasts::spring));
    const bool visible = fade > 0;
    if (!visible && !visible_) return;
    for (std::size_t i = 0; i < plumes_.size(); ++i) {
        auto& plume = plumes_[i];
        if (visible != visible_) (void)stage.show(plume.object,visible);
        if (!visible) continue;
        const float offset = float(i)/m::batches;
        const float phase = float(glm::fract(seconds/double(m::period_s)+offset));
        const float angle = detail::turn*(offset+phase*m::swirl);
        const auto w = glm::smoothstep(0.f,m::fade_in,phase)*(1-glm::smoothstep(m::fade_in,1.f,phase));
        const auto drift = detail::horizontal(detail::circle(angle)*m::drift_m,m::rise_m)*phase;
        const auto translation = glm::translate(glm::mat4(1),coasts::spring-origin+drift);
        const auto matrix = glm::rotate(translation,angle,detail::up);
        const bool cut = !visible_ || origin != origin_ || phase < plume.phase;
        const auto motion = cut ? engine::stage::Motion::teleport : engine::stage::Motion::continuous;
        (void)stage.move(plume.object,matrix,motion);
        (void)stage.opacity(plume.object,w*m::opacity*fade);
        plume.phase = phase;
    }
    visible_ = visible;
    origin_ = origin;
}
} // namespace world
