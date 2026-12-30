#pragma once
#include "actions.hpp"
#include "display.hpp"
#include "ui/menu.hpp"
#include "views.hpp"
#include "wet_copy.hpp"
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
    void radar(Canvas& c,const sim::State& jet,const sim::Encounter& f,glm::vec3 beacon) const;
    void instruments(Canvas& c,const sim::State& jet,bool metric) const;
    void sights(Canvas& c,const engine::render::Perspective& camera,const sim::State& jet,
                const sim::Encounter& f,glm::vec3 beacon,bool marker) const;

  public:
    std::string caption, notice;
    float noticeLeft{};
    bool board{}, waypoint{};
    void message(std::string text) {notice=std::move(text); noticeLeft=play_data::notice_s;}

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

    void draw(Canvas& c,const engine::render::Perspective& camera,const sim::State& jet,
              const sim::Encounter& f,glm::vec3 origin,const Menu& menu,const Views& views,
              const ::game::Saves& saves,std::string_view actions,const engine::input::Actions& controls);
};
} // namespace ui
