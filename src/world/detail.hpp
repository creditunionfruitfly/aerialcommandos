#pragma once
// Build each static material as a single indexed draw. All colours are linear.
#include "scatter.hpp"
#include <engine/render/mesh.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace world::woodland { struct Forest; }
namespace world::detail {
using glm::vec4;
using engine::render::Geometry, engine::render::MeshBuilder, engine::render::Scene, engine::render::Vertex;
struct Batch {
    Geometry mesh;
    float repeat = 1.f;

    void submit(MeshBuilder& builder, engine::render::Material surface, MeshBuilder::Maps maps = {}) {
        if (mesh.indices.empty()) return;
        const auto finish = builder.material(std::move(surface), maps);
        builder.mesh(std::move(mesh), finish);
    }

    std::uint32_t next() const { return std::uint32_t(mesh.vertices.size()); }

    void face(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        mesh.indices.push_back(a);
        mesh.indices.push_back(b);
        mesh.indices.push_back(c);
    }

    // Counterclockwise as seen from outside. The first edge points along texture U.
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 tint) {
        const vec3 tangent = glm::normalize(b - a);
        const vec3 normal = glm::normalize(glm::cross(tangent, d - a));
        const vec3 bitangent = glm::cross(normal, tangent);
        const auto first = next();
        for (const vec3 p : {a, b, c, d}) {
            const vec2 uv{glm::dot(p, tangent), glm::dot(p, bitangent)};
            mesh.vertices.push_back({p, normal, uv / repeat, {tangent, 1}, {tint, 1}});
        }
        face(first, first + 1, first + 2);
        face(first, first + 2, first + 3);
    }

    void slab(vec3 p, float width, float depth, vec3 tint) {
        const vec3 dx{width * .5f, 0, 0}, dz{0, 0, depth * .5f};
        quad(p - dx + dz, p + dx + dz, p + dx - dz, p - dx - dz, tint);
    }

    void stripe(vec2 a, vec2 b, float width, float y, vec3 tint) {
        const vec2 d = glm::normalize(b - a);
        const auto h = horizontal(vec2(-d.y, d.x) * (.5f * width));
        quad(horizontal(a, y) + h, horizontal(b, y) + h, horizontal(b, y) - h, horizontal(a, y) - h, tint);
    }

    void box(vec3 p, vec3 size, vec3 tint) {
        const vec3 x{size.x * .5f, 0, 0}, y{0, size.y * .5f, 0}, z{0, 0, size.z * .5f};
        for (float sign : {-1.f, 1.f}) {
            const vec3 q = p + sign * x;
            const vec3 t = sign * z;
            quad(q + t - y, q - t - y, q - t + y, q + t + y, tint);
            const vec3 r = p + t;
            const vec3 s = sign * x;
            quad(r - s - y, r + s - y, r + s + y, r - s + y, tint);
        }
        slab(p + y, size.x, size.z, tint);
        quad(p - y - x - z, p - y + x - z, p - y + x + z, p - y - x + z, tint);
    }

    // Reuse the seam position exactly, but give its two sides different U.
    // Reusing its UV as well would smear the last face across the entire map.
    static void tube(std::uint32_t first, int count, bool ends, int step, auto emit) {
        for (int i = 0; i < count; i += step) {
            const auto a = first + std::uint32_t(2*i), b = a + std::uint32_t(2*step);
            emit(a, b, b+1);
            emit(a, b+1, a+1);
        }
        if (!ends) return;
        const auto foot = first + std::uint32_t(2 * (count + 1));
        const auto cap = foot + std::uint32_t(count);
        for (int i = step; i + step < count; i += step) {
            const auto j = std::uint32_t(i), k = std::uint32_t(i + step);
            emit(foot, foot+k, foot+j);
            emit(cap, cap+j, cap+k);
        }
    }

    void rod(vec3 a, vec3 b, float r0, float r1, vec3 tint, int count, bool ends = false) {
        const auto first = next();
        const float length = glm::distance(a, b);
        const vec3 axis = (b-a) / length;
        const vec3 across = glm::normalize(glm::cross(axis, std::abs(axis.y) < .9f ? up : vec3(1, 0, 0)));
        const vec3 forward = glm::cross(axis, across);
        const float slope = (r0 - r1) / length;
        const auto wraps = std::max(1.f, std::round(turn * .5f * (r0+r1) / repeat));
        const auto v = glm::fract(glm::dot(a, axis) / repeat);
        for (int i = 0; i <= count; ++i) {
            const float u = float(i) / float(count);
            const auto cs = i == count ? vec2(1,0) : circle(turn * u);
            const vec3 side = across * cs.x + forward * cs.y;
            const vec4 tangent{forward * cs.x - across * cs.y, 1};
            const vec3 normal = glm::normalize(side + slope * axis);
            mesh.vertices.push_back({a + side * r0, normal, {u*wraps, v}, tangent, {tint, 1}});
            mesh.vertices.push_back({b + side * r1, normal, {u*wraps, v+length/repeat}, tangent, {tint, 1}});
        }
        if (ends) {
            for (unsigned k : {0u, 1u}) {
                for (int i = 0; i < count; ++i) {
                    const vec3 point = mesh.vertices[first + std::uint32_t(2*i) + k].position;
                    const auto offset = point - (k ? b : a);
                    const auto uv = vec2(glm::dot(offset, across), glm::dot(offset, forward)) / repeat;
                    mesh.vertices.push_back({point, k ? axis : -axis, uv, {across, k ? 1.f : -1.f}, {tint, 1}});
                }
            }
        }
        tube(first,count,ends,1,[&](auto a0, auto a1, auto a2) { face(a0,a1,a2); });
    }

};

Scene island();
Scene buildings();
float canopyShade(vec2 position);
struct Planting { Scene canopy, foliage; };
Planting vegetation();
Planting vegetation(const woodland::Forest& cover);
Scene eolaPark();
Scene lakefront();
Scene lakefrontRoofs();
Scene bathhouse();
Scene garden();
Scene steam();
Scene spray();
Scene bridge(unsigned* cableDraw=nullptr);
Scene stayCover();
Scene bridgeFinish();
Scene waterfront();
Scene downtown();
Scene rooftops();
} // namespace world::detail
