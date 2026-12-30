#pragma once
#include "cinema_data.hpp"
#include <algorithm>

namespace film {
// A decoded movie occupies a child window on Windows. Only the two bars
// outside it can carry game text. A live briefing draws in the HUD itself.
struct Framing {
    float width,height,side,top,captionTop,badgeTop;
};
constexpr Framing framing(float w,float h,bool decoded) {
    using namespace cinema_data;
    const float reserve=decoded?caption_y:0.f;
    const float pictureH=std::min(h-reserve*2,w*height/width);
    const float pictureW=std::min(w,pictureH*width/height);
    const float top=(h-pictureH)*.5f;
    return {pictureW,pictureH,(w-pictureW)*.5f,top,
            h-top+reserve-caption_y,top-reserve+badge_y};
}
} // namespace film
