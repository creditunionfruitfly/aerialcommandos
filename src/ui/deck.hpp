#pragma once
#include "ui/layout.hpp"
#include <array>
#include <glm/vec4.hpp>

namespace ui {
// Point-space art bounds, shared by the renderer and the mouse/touch picker.
// Focus changes the printed outline inside a cell, never the live target.
struct Deck {
    struct Cell {
        float x,y,w,h;
        bool contains(glm::vec2 p,float dx,float dy) const {
            return p.x>=x+dx && p.x<x+w-dx && p.y>=y+dy && p.y<y+h-dy;
        }
    };
    static constexpr float sheetWidth=2*display::deck_width;
    static constexpr float resumeY=display::deck_offline_y+display::deck_locked;
    static constexpr float sheetHeight=resumeY+display::deck_ribbon;
    static constexpr std::array tools{display::deck_options,display::deck_manual,display::deck_extras};
    static constexpr Cell offline{0,display::deck_offline_y,display::deck_width,display::deck_locked};

    const int primary;
    const float scale,left,top;
    Deck(const Layout& view,bool range)
        : primary(range?3:2),
          scale(std::clamp(view.w/display::deck_scale.z,display::deck_scale.x,display::deck_scale.y)),
          left(display::deck_origin.x*scale+std::max(0.f,view.w-display::deck_scale.z)*display::deck_wide_margin),
          top((view.h-display::height*scale)*.5f) {}

    int count() const { return primary+int(tools.size()); }
    int sideways(int row,int direction) const {
        if(row<primary || row>=count())return row;
        const int total=int(tools.size());
        return primary+(row-primary+direction+total)%total;
    }
    Cell cell(int row) const {
        if(row<primary)return {0,float(row)*display::deck_ribbon,display::deck_width,display::deck_ribbon};
        const auto area=tools[std::size_t(row-primary)];
        return {area.x,area.y,area.z,display::deck_tool};
    }
    // The left column is at rest, the right has focus. The two offline
    // options share a strip opposite the disabled Campaign variant.
    static glm::vec4 uv(Cell area,bool focus=false) {
        return {(area.x+(focus?display::deck_width:0))/sheetWidth,area.y/sheetHeight,
                area.w/sheetWidth,area.h/sheetHeight};
    }
    glm::vec4 print(int row,bool focus,bool campaign,bool saved) const {
        auto area=cell(row);
        if(row==0) {
            if(!campaign)return uv(offline,true);
            if(saved)area.y=resumeY;
        }
        return uv(area,focus);
    }
    Cell place(Cell area) const {
        return {left+area.x*scale,top+(display::deck_origin.y+area.y)*scale,area.w*scale,area.h*scale};
    }
    Cell button(int row) const {
        auto area=cell(row);
        // Distribute the space evenly if Practice Range is gated.
        if(primary==2 && row<primary)area.y+=float(row+1)*display::deck_ribbon/3;
        return place(area);
    }
    int hit(glm::vec2 p) const {
        const auto inset=display::deck_inset*scale;
        for(int row=0;row<count();++row) {
            const auto area=button(row);
            if(row<primary ? area.contains(p,inset.x,inset.y) : area.contains(p,inset.z,inset.z))return row;
        }
        return -1;
    }
};
} // namespace ui
