#include "game/gags.hpp"
#include "bind_pose.hpp"
#include "boss_data.hpp"
#include "bottle_camera.hpp"
#include "jar_ink.hpp"
#include "gag_data.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

int main() {
    namespace a=boss_data;
    namespace b=bind_pose;
    constexpr auto length=gag_data::boss_seconds;
    static_assert(length==5);
    const auto start=game::bossGesture(0);
    const auto hold=game::bossGesture(a::hush_s);
    const auto end=game::bossGesture(length);
    const auto tip=game::bossGesture(a::pour_s);
    if(start.fill!=1||end.fill!=0||!end.boss||end.eyes!=1||tip.jaw<=0||
       hold.cheeks!=1||hold.eyes!=0||hold.jaw>0||hold.fill!=0)return 1;
    if((tip.twist*gesture::bottle_spout).y>-.95f*gesture::bottle_spout.y||
       (tip.head*gesture::lip).y<=0)return 2;
    // The far side of the muzzle frames the stream. Sample the lower lip
    // in the moving jaw's frame and the upper lip in the skull's frame.
    const auto hinge=b::jaw-b::head;
    const auto lower=hinge+glm::angleAxis(-tip.jaw,glm::vec3(1,0,0))*(a::lower_lip-hinge);
    const auto mouth=b::head+tip.head*glm::mix(lower,a::raised_lip,.5f);
    const auto spout=tip.bottle+tip.twist*gesture::bottle_spout;
    const auto clearance=glm::distance(mouth,spout)-a::rim_m;
    constexpr glm::vec3 forward{0,0,-1};
    if(clearance<0||clearance>gesture::pellet_diameter||
       spout.y<=(mouth+tip.head*a::past_lip).y||(tip.head*forward).x>=0||(end.head*forward).x<=0)return 8;
    float gap=0,travel=0,ear=0;
    auto previous=start;
    decltype(start.loose) loose{};
    decltype(start.throat) peaks{};
    std::array<int,4> at{};
    for(int i=0;i<=int(length*easy::tick_hz);++i) {
        const auto t=i*sim::tick;
        const auto pose=game::bossGesture(t);
        if(t>=a::pour_s&&t<=a::cheeks_s) {
            // Project the lens into the jar. The cylinder can hide the C
            // even while the centre of the label is facing the audience.
            const auto lens=glm::inverse(pose.twist)*(bottle_camera::eye-pose.bottle);
            const auto centre=glm::radians(jar_ink::turn_degrees);
            const auto half=(jar_ink::width+jar_ink::stroke)/(2*jar_ink::radius);
            for(float angle:{centre-half,centre+half}) {
                const glm::vec3 normal{-std::sin(angle),0,-std::cos(angle)};
                if(glm::dot(lens,normal)<=jar_ink::radius)return 10;
            }
            if(std::abs(std::atan2(-lens.x,-lens.z)-centre)*jar_ink::radius>jar_ink::stroke)return 11;
        }
        const auto elbow=b::upperarm_L+pose.shoulder*(b::forearm_L-b::upperarm_L);
        const auto hand=elbow+(pose.shoulder*pose.elbow)*(b::hand_L-b::forearm_L);
        if(!std::isfinite(glm::length(hand))||!std::isfinite(glm::length(pose.lidOffset))||
           pose.fill>previous.fill)return 3;
        if(pose.strength>0)gap=std::max(gap,glm::distance(hand,pose.bottle+pose.twist*gesture::throttle_grip));
        travel=std::max(travel,glm::distance(previous.bottle,pose.bottle));
        for(std::size_t n=0;n<pose.loose.size();++n) {
            if(!pose.loose[n])continue;
            loose[n]=true;
            if(previous.loose[n]&&pose.pellets[n].y>=previous.pellets[n].y)return 9;
            if(t<a::pour_s||t>a::cheeks_s||!std::isfinite(glm::length(pose.pellets[n])))return 4;
        }
        for(std::size_t n=0;n<pose.throat.size();++n)if(pose.throat[n]>peaks[n]) {
            peaks[n]=pose.throat[n];
            at[n]=i;
        }
        if(t>=a::hush_s&&t<a::gulp_s) {
            ear=std::max(ear,std::abs(pose.ear));
            if(pose.cheeks!=hold.cheeks||pose.bottle!=hold.bottle||pose.head!=hold.head||
               pose.lidOffset!=hold.lidOffset||pose.throat!=hold.throat||pose.smile!=hold.smile)return 5;
        }
        previous=pose;
    }
    std::printf("Boss gesture. Paw gap %.6f m, lip gap %.5f m, maximum movement %.5f m, "
                "ear %.4f rad, swallow %d %d %d %d\n",
                gap,clearance,travel,ear,at[0],at[1],at[2],at[3]);
    if(gap>gesture::sip_slack_m||travel>glm::length(gesture::bottle_spout)||!ear)return 6;
    if(!std::ranges::all_of(loose,[](bool shown){return shown;})||
       !std::ranges::is_sorted(at)||*std::ranges::min_element(peaks)<.9f)return 7;
    return 0;
}
