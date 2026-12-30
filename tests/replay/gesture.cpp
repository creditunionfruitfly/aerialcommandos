#include "game/gags.hpp"
#include "bind_pose.hpp"
#include "gag_data.hpp"
#include "label.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

int main() {
    namespace b=bind_pose;
    namespace g=gesture;
    float gap=0,travel=0,peak=0;
    for(int variant=-3;variant<3;++variant) {
        sim::Bottle action;
        action.visible=true;
        action.floating=variant==-2;
        action.idle=variant>=0;
        action.idleVariant=variant;
        action.fill=action.idle?0:gag_data::fill_0;
        auto path=game::gestureAt(action);
        const bool brief=variant==-3;
        const float end=action.idle?gag_data::idle_seconds:brief?gag_data::preflight_seconds:gag_data::dogfight_seconds;
        decltype(path.loose) loose{};
        decltype(path.throat) swallow{};
        for(int frame=0;frame<=int(std::round(end*easy::tick_hz));++frame) {
            action.seconds=frame*sim::tick;
            const auto next=game::gestureAt(action,brief);
            if(brief) {
                if(next.strength==1&&!rehearsal::readable(next,g::briefing_eye))return 7;
                // At the same tilt, the wrist roll must not steer the spout.
                auto inFlight=action;
                inFlight.seconds=action.seconds/end*gag_data::dogfight_seconds;
                const auto other=game::gestureAt(inFlight);
                if(glm::distance(next.twist*g::bottle_spout,other.twist*g::bottle_spout)>g::flex_tolerance)return 8;
            }
            const auto elbow=b::upperarm_L+next.shoulder*(b::forearm_L-b::upperarm_L);
            const auto hand=elbow+(next.shoulder*next.elbow)*(b::hand_L-b::forearm_L);
            const auto tab=next.lidOffset+next.lid*g::hinge_m;
            if(glm::distance(tab,g::hinge_m)>g::flex_tolerance)return 6;
            const auto delta=glm::distance(next.bottle,path.bottle);
            if(!std::isfinite(delta)||!std::isfinite(glm::length(hand)))return 1;
            if(next.strength>0)gap=std::max(gap,glm::distance(hand,next.bottle+next.twist*g::throttle_grip));
            travel=std::max(travel,delta);
            for(std::size_t i=0;i<loose.size();++i)loose[i]|=next.loose[i];
            for(std::size_t i=0;i<swallow.size();++i)swallow[i]=std::max(swallow[i],next.throat[i]);
            peak=std::max(peak,next.cheeks);
            path=next;
        }
        if(action.idle) {
            if(std::ranges::any_of(loose,[](bool visible){return visible;})||path.jaw!=0)return 2;
        } else {
            if(!std::ranges::all_of(loose,[](bool visible){return visible;}))return 3;
            if(!brief&&*std::ranges::min_element(swallow)<.9f)return 4;
        }
        if(glm::distance(path.bottle,b::bottle)>g::flex_tolerance)return 5;
    }
    std::printf("Greatest paw offset %.6f m, bottle travel per tick %.6f m, peak cheeks %.2f\n",gap,travel,peak);
    return gap>g::sip_slack_m||travel>glm::length(g::bottle_spout)||peak<1.f;
}
