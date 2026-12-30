#pragma once
#include "display.hpp"
#include <algorithm>
#include <glm/vec2.hpp>

namespace ui {
// Use the same point sizes for pointer targets, HUD and movie playback.
struct Layout {
    float scale=1,w=1280,h=display::height;
    void fit(unsigned width,unsigned height) {
        scale=std::min(float(width)/display::sizing_width,float(height)/display::height);
        w=float(width)/scale;
        h=float(height)/scale;
    }
    glm::vec2 center() const {return {w*.5f,h*.5f};}
};
} // namespace ui
