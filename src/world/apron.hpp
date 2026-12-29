#pragma once

#include "airfield.hpp"
#include "grass.hpp"
#include "loofah_service.hpp"
#include "ramp.hpp"
#include "runway.hpp"
#include <array>

namespace world::detail::parking {
namespace a = airfield;
namespace l = ramp;
namespace y = loofah_service;

// Patchiness spans several pours, with a little independent tint per pour.
// Near the taxi lane and hangar doors the same concrete carries wheel grime.
inline void slab(Batch& batch, vec3 center, vec3 size, bool rampSurface = false) {
    const int cols = int(std::ceil(size.x/l::joint_m));
    const int rows = int(std::ceil(size.z/l::joint_m));
    const float dx = size.x/float(cols), dz = size.z/float(rows);
    for (int i = 0; i < cols; ++i) {
        for (int j = 0; j < rows; ++j) {
            const auto at = center + vec3((float(i)+.5f)*dx - .5f*size.x, 0, (float(j)+.5f)*dz - .5f*size.z);
            const float corner = std::min({float(i), float(j), float(cols-i-1), float(rows-j-1)});
            const auto age = grass::field(xz(at)/l::weather_span_m);
            auto tint = glm::mix(a::concrete, l::seal, corner == 0 ? l::curb_shade : 0.f);
            if (rampSurface) {
                const auto dzHangar = std::abs(std::remainder(at.z - a::hangar_base.z, a::hangar_pitch_m));
                const float track = std::min(std::abs(at.x - a::taxi_east_m),dzHangar);
                const float wear = 1.f - glm::smoothstep(l::tow_lane_m, l::tow_spacing_m, track);
                tint = glm::mix(tint, a::blacktop, wear*l::rubber_mix);
            }
            batch.slab(at, dx, dz, tint*(1.f + l::pad_shade*noise(i,j) + l::weather*age));
        }
    }
}

inline void box(Batch& ink, vec3 at, float width, float depth, float stroke, vec3 tint) {
    for (float sign : {-1.f,1.f}) {
        ink.slab(at + vec3(sign*width*.5f,0,0),stroke,depth,tint);
        ink.slab(at + vec3(0,0,sign*depth*.5f),width,stroke,tint);
    }
}

inline void hatches(Batch& ink, vec3 at, float width, float depth) {
    box(ink,at,width,depth,l::box_mark_m,l::sun);
    const float first = -.5f * depth + l::box_inset_m;
    const float end = .5f * depth - l::box_inset_m;
    for (float z = first; z < end-l::hatch_interval_m; z += l::hatch_interval_m) {
        const vec2 a = xz(at) + vec2(-.5f*width + l::box_inset_m,z + l::hatch_interval_m);
        const vec2 b = xz(at) + vec2(.5f*width - l::box_inset_m,z);
        ink.stripe(a, b, l::hatch_width_m, at.y, l::sun);
    }
}

inline void number(Batch& ink, vec3 position, int digit, float side, float width, float height, float t, vec3 tint) {
    constexpr std::array masks{0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    const auto mask = masks[std::size_t(digit)%masks.size()];
    for (int i = 0; i < 7; ++i) {
        if ((mask & (1<<i)) == 0) continue;
        const bool across = i%3 == 0;
        const float x = across ? 0.f : (i <= 2 ? 1.f : -1.f)*.5f*(width-t);
        const float z = i == 6 ? 0.f : (i == 0 || i == 1 || i == 5 ? -1.f : 1.f) *
                                         (height-t)*(across ? .5f : .25f);
        ink.slab(position + vec3(x,0,z)*side, across ? width : t, across ? t : .5f*(height-t), tint);
    }
}

inline void stand(Batch& ink, Batch& marks, float z, int index, float h) {
    const auto id = vec3(l::turn_square.x, h, z + l::turn_square.z - a::hangar_base.z);
    marks.slab(id-up*l::paint_lift_m, l::turn_square_m, l::turn_square_m, a::blacktop);
    box(ink, id, l::turn_square_m, l::turn_square_m, l::box_mark_m, a::paint);
    number(ink, id, index+1, 1.f, l::field_id_width_m, l::field_id_height_m, l::field_id_stroke_m, l::sun);

    for (float sign : {-1.f,1.f}) {
        const vec3 pad(l::stand_east_m, h, z + sign*l::stand_column_m);
        box(ink, pad, l::stand_swath_m, l::box_depth_m, l::side_width_m, a::paint);
        hatches(ink, pad + vec3(l::stand_column_m,0,0), l::box_width_m, l::box_depth_m);
        const float radius = l::turn_radius_m;
        const vec2 center(a::taxi_east_m + radius, z + sign*radius);
        for (int k = 0; k < int(l::skid_tracks); ++k) {
            const float shift = l::tow_lane_m * noise(k,index);
            const auto tire = [&](float t) {
                const vec2 p = circle(.25f*turn*t);
                return center - (radius+shift)*vec2(p.x,sign*p.y);
            };
            for (int j = 0; j < int(l::turns); ++j) {
                const float low = float(j)/l::turns, high = float(j+1)/l::turns;
                if (tire(low).x < a::taxi_east_m + a::taxi_width_m*.5f) continue;
                marks.stripe(tire(low),tire(high),l::skid_width_m,h-l::paint_lift_m,
                             glm::mix(l::worn,a::rubber,.5f+noise(j,k)*l::rubber_mix));
            }
        }
    }
}

inline void helipad(Batch& marks, Batch& ink, float h) {
    const auto center = l::empty_bay+up*h;
    const auto width = l::landing_square_m;
    const auto stroke = l::landing_stroke_m;
    marks.slab(center-up*l::paint_lift_m,width,width,l::seal);
    box(ink,center,width,width,stroke,a::paint);
    for (int j = 0; j < int(l::landing_steps); ++j) {
        const auto point = [&](int i) { return xz(center)+l::landing_ring_m*circle(turn*float(i)/l::landing_steps); };
        ink.stripe(point(j),point(j+1),stroke,h,l::sun);
    }
    for (float sign : {-1.f,1.f})
        ink.slab(center + vec3(sign*l::landing_bar_m*.5f,0,0),stroke,l::stand_radius_m,a::paint);
    ink.slab(center,l::landing_bar_m,stroke,a::paint);
}

inline void surface(Batch& ink, Batch& marks, float h) {
    for (int i = 0; i < int(a::hangar_count); ++i)
        stand(ink, marks, a::hangar_base.z + float(i)*a::hangar_pitch_m, i, h);
    helipad(marks,ink,h);
    const float first = a::apron.z - .5f*a::apron_size.z;
    const float end = a::apron.z + .5f*a::apron_size.z;
    const float x = a::taxi_east_m + a::taxi_width_m*.5f + l::drain_inset_m;
    for (float z = first+l::center_inset_m; z < end; z += l::drain_step_m) {
        marks.slab({x,h-l::paint_lift_m,z},l::drain_width_m,l::drain_length_m,l::drain);
        ink.slab({x+l::border_m,h,z}, l::side_width_m,l::dashes_m,a::paint);
    }
    const auto along = [&](vec3 center,vec3 size) {
        const float shift = size.x*.5f-l::border_m;
        for (float sign : {-1.f,1.f})
            hatches(ink, center+vec3(sign*shift,h,0),l::box_width_m,size.z-2*l::border_m);
    };
    along(y::fuel,y::fuel_pad);
    along(y::compound,y::compound_size);
}
} // namespace world::detail::parking
