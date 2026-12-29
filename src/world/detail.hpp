#pragma once
// Build each static material as a single indexed draw. All colours are linear.
#include <engine/render/mesh.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace world::detail {
using glm::vec2, glm::vec3, glm::vec4;
using engine::render::Geometry, engine::render::MeshBuilder, engine::render::Scene, engine::render::Vertex;
constexpr float turn = 2.f * std::numbers::pi_v<float>;
constexpr vec3 up{0, 1, 0};

inline vec2 circle(float t) { return {std::cos(t), std::sin(t)}; }
inline vec3 horizontal(vec2 v, float y = 0) { return {v.x, y, v.y}; }
inline vec2 xz(vec3 v) { return {v.x, v.z}; }

// Integer-only mixing, identical on the two targets, for repeatable prop placement.
inline std::uint32_t mixBits(std::uint32_t value) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

struct Random {
    std::uint32_t index;
    float unit() { return float(mixBits(++index) >> 8) / float(1 << 24); }
    float range(float low, float high) { return std::lerp(low, high, unit()); }
};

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

    // Tapered, smooth shaft. Reuse each ring vertex, including for the seam.
    void rod(vec3 a, vec3 b, float r0, float r1, vec3 tint, int count, bool ends = false) {
        const auto first = next();
        const vec3 axis = glm::normalize(b - a);
        const vec3 across = glm::normalize(glm::cross(axis, std::abs(axis.y) < .9f ? up : vec3(1, 0, 0)));
        const vec3 forward = glm::cross(axis, across);
        const float slope = (r0 - r1) / glm::distance(a, b);
        for (int i = 0; i < count; ++i) {
            const auto cs = circle(turn * float(i) / float(count));
            const vec3 side = across * cs.x + forward * cs.y;
            const vec4 tangent{forward * cs.x - across * cs.y, 1};
            const vec3 normal = glm::normalize(side + slope * axis);
            mesh.vertices.push_back({a + side * r0, normal, {}, tangent, {tint, 1}});
            mesh.vertices.push_back({b + side * r1, normal, {}, tangent, {tint, 1}});
            const auto low = first + std::uint32_t(2 * i);
            const auto other = first + std::uint32_t(2 * ((i + 1) % count));
            face(low, other, other + 1);
            face(low, other + 1, low + 1);
        }
        if (!ends) return;
        for (unsigned k : {0u, 1u}) {
            const auto base = next();
            for (int i = 0; i < count; ++i) {
                const vec3 point = mesh.vertices[first + std::uint32_t(2 * i) + k].position;
                mesh.vertices.push_back({point, k ? axis : -axis, {}, {across, 1}, {tint, 1}});
            }
            for (int i = 1; i + 1 < count; ++i) {
                const auto j = base + std::uint32_t(i);
                face(base, j + 1 - k, j + k);
            }
        }
    }
};

Scene island();
Scene buildings();
Scene vegetation();
Scene spray();
Scene bridge();
Scene bridgeFinish();
} // namespace world::detail
