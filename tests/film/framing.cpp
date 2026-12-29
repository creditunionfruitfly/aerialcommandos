#include "film/framing.hpp"
#include "ui/layout.hpp"
#include <utility>
#include <cmath>
#include <cstdio>
#include <cstdlib>

int main() {
    using namespace cinema_data;
    // Endpoints include a tall window, 4:3, 16:10, 16:9, odd sizes and ultrawide.
    for(const auto& [w,h]:{std::pair{800,1200}, {960,720}, {1152,720}, {1280,720},
                         {1365,767}, {1920,1200}, {2560,1080}, {3840,2160}}) {
        const auto require=[&](bool ok) {
            if(!ok) {
                std::fprintf(stderr,"Bad film framing at %d x %d\n",w,h);
                std::abort();
            }
        };
        ui::Layout screen;
        screen.fit(unsigned(w),unsigned(h));
        const auto [scale,cw,ch]=screen;
        const auto frame=film::framing(cw,ch,true);
        const int childH=int(frame.height*scale);
        const int childW=int(frame.width*scale);
        const int childTop=(h-childH)/2;
        require(childH>0&&childH<=h&&childW>0&&childW<=w);
        require(std::abs(frame.width*height/width-frame.height)<.001f);
        require(frame.badgeTop>=0&&frame.width>=badge_x+badge_w);
        require((frame.badgeTop+badge_h)*scale<=float(childTop));
        require(frame.captionTop*scale>=float(childTop+childH));
        require(frame.captionTop+plate_h<=ch);
        const auto live=film::framing(cw,ch,false);
        require(live.height>=frame.height&&live.width>=frame.width);
        require(live.badgeTop>=live.top&&live.captionTop+plate_h<=ch-live.top);
        require(live.top==0||live.side<.001f);
    }
}
