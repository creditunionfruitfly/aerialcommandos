#include "ui/deck.hpp"
#include <glm/common.hpp>
#include <cstdio>
#include <stdexcept>

namespace {
using ui::Deck;
void expect(bool condition,const char* problem) {
    if(!condition)throw std::runtime_error(problem);
}
void verify(unsigned w,unsigned h,bool range) {
    ui::Layout canvas;
    canvas.fit(w,h);
    const Deck menu(canvas,range);
    const auto primary=menu.primary;
    const auto hit=[&](glm::vec2 p) {
        // A pointing device reports physical pixels, including at Retina scale.
        return menu.hit(glm::round(p*canvas.scale)/canvas.scale);
    };
    for(int row=0;row<menu.count();++row) {
        const auto r=menu.button(row);
        expect(r.x>=0 && r.x+r.w<=canvas.w && r.y>=0 && r.y+r.h<=canvas.h,"Title cropped");
        for(float u:{.18f,.5f,.82f})for(float v:{.25f,.5f,.75f})
            expect(hit({r.x+u*r.w,r.y+v*r.h})==row,"Visible card misses pointer");
        if(row+1<primary)expect(hit({r.x+.5f*r.w,r.y+r.h})==-1,"Gap selects another flight");
        if(row>=primary && row+1<menu.count()) {
            const auto next=menu.button(row+1);
            expect(r.x+r.w<next.x && hit({(r.x+r.w+next.x)*.5f,r.y+.5f*r.h})==-1,"Tools touch");
        }
        for(bool saved:{false,true})for(bool focus:{false,true}) {
            const auto uv=menu.print(row,focus,true,saved);
            expect(uv.x>=0 && uv.y>=0 && uv.x+uv.z<=1.00001f && uv.y+uv.w<=1.00001f,"Title cell outside atlas");
            expect((uv.x>=.5f)==focus,"Wrong focus variant");
            expect((uv.y==Deck::resumeY/Deck::sheetHeight)==(saved && row==0),"Continue tag on wrong flight");
        }
        expect(menu.sideways(menu.sideways(row,1),-1)==row,"Left and right disagree");
        if(row<primary)expect(menu.sideways(row,1)==row,"Horizontal input skips a flight");
    }
    expect(menu.sideways(primary,-1)==menu.count()-1 && menu.sideways(primary,1)==primary+1,"Tool navigation failed");
    expect(menu.print(0,true,false,true)==Deck::uv(Deck::offline,true),"Locked campaign lights up");
    const auto locks=menu.place(Deck::offline);
    expect(locks.y+locks.h<canvas.h-86,"Music caption covers offline modes");
    for(float u:{.3f,.7f})expect(hit({locks.x+u*locks.w,locks.y+.5f*locks.h})==-1,"Offline modes are clickable");
    expect(hit({.8f*canvas.w,.45f*canvas.h})==-1,"Commando is a menu action");
}
}

int main() {
    for(bool range:{true,false}) {
        verify(800,720,range);
        verify(960,720,range);
        verify(960,540,range);
        verify(1280,720,range);
        verify(1440,900,range);
        verify(2560,1080,range);
        verify(2880,1800,range);
        verify(3840,2160,range);
    }
    std::puts("Title focus, Continue, disabled modes, gaps and scaled picks passed.");
}
