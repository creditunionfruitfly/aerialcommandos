#pragma once
#include "actions.hpp"
#include "display.hpp"
#include "host/hud.hpp"
#include "sim/flight.hpp"
#include <array>
#include <cmath>
#include <string>

namespace ui {
// Keep a short trail of inputs so even a single press survives until it can be read.
class FlightHud {
    static constexpr std::size_t count = std::size_t(Do::squad) + 1;
    std::array<float, count> remaining{};
    std::array<int, count> direction{};
    host::Overlay overlay;
    engine::gpu::Hud surface;

  public:
    explicit FlightHud(const std::filesystem::path& content) : overlay(content) {}

    void sample(const engine::input::State& state, const engine::input::Actions& player) {
        for (const auto& action : player.list()) {
            const Do id = Do(action.id.value);
            float value;
            if (id == Do::pitch)
                value = -state.stick(id).y;
            else if (id == Do::roll)
                value = state.stick(id).x;
            else if (action.type == engine::input::Type::axis)
                value = state.axis(id);
            else
                value = state.down(id) || state.pressed(id) ? 1.f : 0.f;
            const auto index = action.id.value;
            if (value != 0) {
                remaining[index] = display::show_s;
                direction[index] = action.type == engine::input::Type::button ? 0 : (value > 0 ? 1 : -1);
            } else {
                remaining[index] = std::max(0.f, remaining[index] - sim::tick);
            }
        }
    }

    std::string inputs(const engine::input::Actions& player) const {
        std::string line;
        for (const auto& a : player.list()) {
            const auto i = a.id.value;
            if (remaining[i] > 0) {
                if (!line.empty()) line += "   ";
                line += a.name;
                if (direction[i]) line += direction[i] < 0 ? " -" : " +";
            }
        }
        return line;
    }

    const engine::gpu::Hud& draw(unsigned w, unsigned h, const sim::State& jet, bool title, bool paused,
                                 bool blocked, std::string_view active, std::string_view problem,
                                 std::string_view output) {
        using namespace display;
        const float scale = std::min({float(h) / height, float(w) / min_width, max_scale});
        const float bottom = float(h) / scale - margin;
        const float width = float(w) / scale;
        const float x = margin;
        const auto panel = [&](float y, float lines, float extent) {
            const float left = x / 2;
            overlay.rect(glm::vec4(left, y, std::min(extent, width - x), lines * line) * scale,
                         {navy, panel_alpha});
            overlay.rect(glm::vec4(left, y, line / 6, lines * line) * scale, {citrus, 1});
        };
        const auto label = [&](std::string_view words, float y, float size, glm::vec3 color) {
            overlay.text(words, {x, y}, size, {color, 1});
        };
        const auto build = std::string("BUILD  ") + std::string(GAME_COMMIT).substr(0, std::size_t(build_digits));
        const float top = w < menu_width ? narrow_top : wide_top;
        if (title) {
            panel(top, 6, min_width - margin);
            label("CAPY", top, headline, paper);
            label("AERIAL COMMANDOS", top + headline * 1.3f, large, citrus);
            label(active.empty() ? "FORT LOOFAH    /    EASY" : active, top + line * 4.4f, normal, saline);
            panel(bottom - line * 4, 4, min_width - margin);
            label("SPACE    Take flight", bottom - line * 3.8f, normal, paper);
            label(blocked ? "Click to hear the title theme" : "[Main title music]", bottom - line * 2.4f, small, saline);
            label(build, bottom - line * 1.3f, small, paper);
        } else {
            const auto number = [](float n) { return std::to_string(std::lround(n)); };
            const int heading = (int(std::lround(glm::degrees(jet.heading))) % 360 + 360) % 360;
            const std::string bearing = std::to_string(1000 + heading).substr(1);
            panel(top, 5, min_width / 2);
            label(paused ? "PAUSED" : "EASY   /   HDG " + bearing, top + line / 4, small, citrus);
            label(number(jet.speed * seconds_per_hour / metres_per_nm) + " KT", top + line, large, paper);
            label(number(jet.position.y / metres_per_ft) + " FT", top + line * 2.2f, large, paper);
            label("THR   " + number(jet.throttle * 100) + "%", top + line * 3.65f, normal, saline);
            panel(bottom - line * 2.4f, 2.4f, min_width - margin);
            label(active.empty() ? "W/S pitch   A/D bank   X slows down" : active, bottom - line * 2.2f, small, paper);
            label(build, bottom - line * 1.15f, small, saline);
        }
        surface.clear();
        // The host owns font fallback, reload errors and text. Crop its introductory greeting.
        surface.clip({0, top * scale, float(w), float(h) - top * scale});
        overlay.append(surface, w, h, 0, {}, false, {}, problem, output);
        surface.unclip();
        return surface;
    }
};
} // namespace ui
