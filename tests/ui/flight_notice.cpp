#include "ui/flight_notice.hpp"
#include "game/save_status.hpp"
#include "ui/layout.hpp"
#include "gag_data.hpp"
#include "gesture.hpp"
#include "guidance_data.hpp"
#include "swan_data.hpp"
#include <algorithm>
#include <cstdio>
#include <utility>

constexpr bool saveFailures() {
    game::SaveStatus slot;
    if(slot.readOnly()||slot.confirmed()||!slot.warning().empty())return false;
    slot.wrote(true);
    if(!slot.confirmed()||!slot.warning().empty())return false;
    slot.wrote(false);
    if(slot.confirmed()||slot.warning().empty()||slot.readOnly())return false;
    slot.wrote(true);
    if(!slot.confirmed()||!slot.warning().empty())return false;
    slot.unavailable();
    if(!slot.readOnly()||slot.confirmed()||slot.warning().empty())return false;
    slot.protect();
    slot.wrote(true);
    return slot.readOnly()&&!slot.confirmed()&&!slot.warning().empty();
}
static_assert(saveFailures());

int main() {
    using ui::flightNotice,ui::FlightNotice,ui::savedRow;
    static_assert(flightNotice(true,true,true,true)==FlightNotice::boundary);
    static_assert(flightNotice(false,true,true,true)==FlightNotice::control);
    static_assert(flightNotice(false,false,true,false)==FlightNotice::error);
    static_assert(flightNotice(false,false,true,true)==FlightNotice::saved);
    static_assert(flightNotice(false,false,false,true)==FlightNotice::none);
    static_assert(savedRow.y>display::throttle_row.y+display::throttle_height);
    constexpr float right=savedRow.x+savedRow.z,bottom=savedRow.y+display::saved_height;
    static_assert(bottom<185-6,"Squad strip must clear the save notice on narrow screens");
    for(const auto& [width,height]:{std::pair{360u,800u},{640u,360u},{800u,720u},{960u,720u},
            {960u,540u},{1280u,720u},{1365u,767u},{1440u,900u},{2560u,1080u},{3840u,2160u}}) {
        ui::Layout view;
        view.fit(width,height);
        // Leave the whole centre column clear for the largest lock, range
        // label and turn cues. The duck occupies the opposite radar column.
        const float sight=view.w*.5f-display::lock_max-display::lock_stroke;
        const float duck=view.w-33-display::radar_radius-68;
        const float portrait=view.h-gesture::screen_above-gesture::screen_label-gesture::screen_border-
                             gesture::screen_width*gag_data::size_h/gag_data::size_w;
        if(savedRow.x<0||right>=std::min({sight,duck,guidance_data::margin})||
           bottom>=std::min(portrait,view.h-swan_data::route_card.y)) {
            std::fprintf(stderr,"Save confirmation overlaps the flight HUD at %u x %u\n",width,height);
            return 1;
        }
    }
}
