#include "gags.hpp"
#include "bind_pose.hpp"
#include "air_data.hpp"
#include "boss_data.hpp"
#include "gag_data.hpp"
#include "wet_flight.hpp"
#include <algorithm>
#include <numbers>

namespace game {
namespace {
namespace b=bind_pose;
namespace g=gesture;
using glm::vec3,glm::quat;
constexpr vec3 x{1,0,0},y{0,1,0},z{0,0,1};
constexpr float tau=2*std::numbers::pi_v<float>;
constexpr quat identity{1,0,0,0};

float rise(float t,float from,float to) {return glm::smoothstep(from,to,t);}
float beat(float t,float from,float a,float bEnd,float to) {
    return rise(t,from,a)*(1-rise(t,bEnd,to));
}

// Two-bone solve in the jet's coordinates. The elbow pole keeps the sleeve
// beside the body. Preserve bone lengths even at full reach.
void reach(Gesture& pose,float grip) {
    const auto upper=b::forearm_L-b::upperarm_L;
    const auto lower=b::hand_L-b::forearm_L;
    const auto target=pose.bottle+pose.twist*g::throttle_grip;
    const auto delta=target-b::upperarm_L;
    const float a=glm::length(upper),c=glm::length(lower);
    const float d=std::clamp(glm::length(delta),std::abs(a-c)+g::flex_tolerance,a+c-g::flex_tolerance);
    const vec3 axis=glm::normalize(delta);
    const vec3 pole=glm::normalize(g::elbow_pole-axis*glm::dot(g::elbow_pole,axis));
    const float reachAlong=(d*d+a*a-c*c)/(2*d);
    const vec3 joint=axis*reachAlong+pole*std::sqrt(std::max(0.f,a*a-reachAlong*reachAlong));
    const quat shoulder(upper,joint);
    const quat elbow(lower,axis*d-joint);
    pose.shoulder=glm::slerp(identity,shoulder,grip);
    pose.elbow=glm::slerp(identity,glm::inverse(shoulder)*elbow,grip);
    pose.wrist=glm::slerp(identity,glm::inverse(elbow)*pose.twist,grip);
}

void empty(Gesture& pose,float t,const sim::Bottle& action) {
    const float side=float(action.idleVariant-1);
    const auto shake=std::sin(tau*g::rattle_hz*action.seconds+side);
    const auto peek=beat(t,g::inspect,g::look_in,g::look_out,g::closed);
    const auto ear=g::at_ear+g::aim_variation*side*z;
    const auto angle=std::lerp(g::ear_arc_deg*shake,g::peek_roll_deg,peek);
    const auto at=glm::mix(ear+y*shake*g::rattle_m,g::peek+side*g::aim_variation*x,peek);
    pose.bottle=glm::mix(b::bottle,at,pose.strength);
    pose.twist=glm::angleAxis(glm::radians(angle*pose.strength),z);
    pose.head=glm::angleAxis(glm::radians(g::peek_pitch_deg*peek),x)*
              glm::angleAxis(glm::radians(g::look_bottle_deg*(1+peek)*pose.strength),y);
    pose.cap=peek;
    pose.wink=peek;
    pose.fold=beat(t,g::closed,g::empty_fold,g::stow,1);
    pose.smile=-pose.fold*g::idle_frown;
}

void pour(Gesture& pose,float t,const sim::Bottle& action,bool preflight,float answer) {
    const float tip=beat(t,g::inspect,g::tip,g::lower,g::straighten);
    const auto shake=std::sin(tau*g::rattle_hz*action.seconds)*g::rattle_m*(1-rise(t,g::lift,g::tip));
    const float gulp=wet_flight::gulp_fraction;
    const auto snapped=action.floating?std::sin(tau*g::rattle_hz*action.seconds)*g::snap_deg:0.f;
    const auto held=glm::mix(g::hold+y*shake,g::pour,tip);
    pose.bottle=glm::mix(b::bottle,held,pose.strength);
    pose.twist=glm::angleAxis(glm::radians(g::label_degrees*pose.strength*(1-tip)),y)*
               glm::angleAxis(glm::radians(g::angle_deg*tip),z);
    if(preflight) {
        // Roll in the paw about the neck. This keeps the label facing
        // the briefing lens without moving the spout or the pellets.
        const auto curve=g::briefing_roll_deg;
        const float roll=curve.x+tip*(curve.y+curve.z*tip*tip);
        pose.twist*=glm::angleAxis(glm::radians(roll*pose.strength),y);
    }
    pose.head=glm::angleAxis(glm::radians(g::lift_head_deg*tip),x)*
              glm::angleAxis(glm::radians(g::look_bottle_deg*pose.strength),y);
    pose.cap=beat(t,g::lift,g::inspect,g::lower,g::straighten);
    pose.jaw=glm::radians(g::jaw_open_deg+snapped)*beat(t,g::open,g::tip,g::close,g::closed);
    pose.cheeks=std::max(answer,rise(t,g::flush,g::lower)*(preflight?1.f:1-rise(t,gulp,gulp+g::gulp_span)));
    pose.smile=beat(t,gulp,glm::min(gulp+g::gulp_width,1.f),g::stow,1);
    if(!preflight)for(std::size_t i=0;i<pose.throat.size();++i) {
        const float u=(t-glm::mix(gulp,gulp+g::gulp_span,float(i)/float(pose.throat.size()-1)))/g::gulp_width;
        pose.throat[i]=1-glm::smoothstep(0.f,1.f,std::abs(u));
    }
    const auto spout=pose.bottle+pose.twist*g::bottle_spout;
    const auto lip=b::head+pose.head*g::lip;
    const auto arch=action.floating?g::zero_g_arch:g::pellet_arch;
    for(std::size_t i=0;i<pose.pellets.size();++i) {
        const float fraction=float(i)/float(pose.pellets.size()-1);
        const float u=(t-g::fly_from-g::fly_spread*fraction)/g::fly_span;
        if(u<0||u>=1)continue;
        const float phase=tau*fraction;
        const auto drift=vec3(std::cos(phase),0,std::sin(phase))*(action.floating?g::drift:g::stream_width_m);
        const float s=action.floating?rise(u,0,1):u;
        pose.pellets[i]=glm::mix(spout,lip,s)+(arch+drift)*(4*s*(1-s));
        pose.loose[i]=true;
    }
}
} // namespace

Gesture gestureAt(const sim::Bottle& action,bool preflight,float answer) {
    Gesture pose;
    pose.bottle=b::bottle;
    pose.cheeks=answer;
    pose.fill=action.count>0?action.fill:1.f;
    if(!action.visible)return pose;
    const float duration=action.idle?gag_data::idle_seconds:preflight?gag_data::preflight_seconds:gag_data::dogfight_seconds;
    const float t=std::clamp(action.seconds/duration,0.f,1.f);
    pose.strength=beat(t,g::grab,g::lift,g::straighten,g::stow);
    pose.fill=action.fill;
    if(action.idle)empty(pose,t,action);
    else pour(pose,t,action,preflight,answer);
    // Rotate about the moulded tab instead of the bone at the lid's centre.
    pose.lid=glm::angleAxis(glm::radians(g::hinge_deg)*pose.cap,x);
    pose.lidOffset=g::hinge_m-pose.lid*g::hinge_m;
    reach(pose,beat(t,0,g::grab,g::stow,1));
    return pose;
}

Gesture bossGesture(float seconds) {
    namespace a=boss_data;
    Gesture pose;
    pose.boss=true;
    const float t=std::clamp(seconds,0.f,gag_data::boss_seconds);
    const float tip=beat(t,a::tip_s,a::pour_s,a::cheeks_s,a::lower_s);
    const float look=beat(t,0,a::lift_s,a::cap_s,a::pour_s);
    const float rattle=std::sin(tau*g::rattle_hz*t)*g::rattle_m*
                       beat(t,a::shake_start_s,a::unscrew_s,a::lift_s,a::shake_stop_s);
    pose.strength=beat(t,a::reach_s,a::lift_s,a::eyes_s,a::stow_s);
    // Work from the open lips back to the spout, then solve the arm.
    // The elbow carries the jar around the cheek on the way up and down.
    const auto mouth=[](float jaw) {
        const auto hinge=b::jaw-b::head;
        const auto lower=hinge+glm::angleAxis(-jaw,x)*(a::lower_lip-hinge);
        return glm::mix(a::raised_lip,lower,.5f);
    };
    const auto turn=[](float yaw,float pitch) {
        return glm::angleAxis(glm::radians(yaw),y)*glm::angleAxis(glm::radians(pitch),x);
    };
    const auto invert=[](float spin,float roll) {
        return glm::angleAxis(glm::radians(spin),y)*glm::angleAxis(glm::radians(roll),z);
    };
    const auto open=mouth(glm::radians(g::jaw_open_deg));
    const auto neck=b::head+turn(a::face_bottle_deg,a::tilt_deg)*(open+a::neck_from_lips);
    const auto upended=neck-invert(a::roll_label_deg,a::pour_deg)*g::bottle_spout;
    const auto held=glm::mix(g::hold+y*rattle,upended,tip)+a::arc_m*(4*tip*(1-tip));
    pose.bottle=glm::mix(b::bottle,held,pose.strength);
    const auto label=glm::angleAxis(glm::radians(g::label_degrees),y);
    // Roll the label into the lens near the top of the lift. A local
    // twist about the neck leaves the stream and the cap release in place.
    pose.twist=invert(std::lerp(g::label_degrees,a::roll_label_deg,tip)*pose.strength,a::pour_deg*tip)
               *glm::angleAxis(glm::radians(a::label_correction_deg*tip*tip),y);

    // Turn into the pour. Settle in profile, lift the chin to swallow, then meet the camera.
    const float pause=beat(t,a::cheeks_s,a::lower_s,a::gulp_s,a::joy_s);
    const float swallow=beat(t,a::gulp_s,a::gulp_s+a::gulp_peak_s,a::relax_s,a::eyes_s);
    const float alert=rise(t,a::relax_s,a::eyes_s);
    pose.head=turn(a::look_deg*look+a::face_bottle_deg*tip+a::pause_yaw_deg*pause+a::eye_yaw_deg*alert,
                   a::nod_deg*look+a::tilt_deg*tip+a::pause_pitch_deg*pause+a::gulp_nod_deg*swallow+a::eye_pitch_deg*alert);
    pose.jaw=glm::radians(g::jaw_open_deg)*beat(t,a::jaw_s,a::pour_s,a::cheeks_s,a::mouth_close_s);
    pose.fill=std::lerp(gag_data::boss_fill_0,gag_data::boss_fill_1,
                        rise(t,a::pour_s,a::cheeks_s-a::flow_s));
    // Once the threads part, solve the cap trajectory in aircraft space
    // and convert back into the moving bottle joint for the rig.
    pose.cap=rise(t,a::unscrew_s,a::cap_s);
    pose.lid=glm::angleAxis(glm::radians(a::twist_deg)*pose.cap,y);
    pose.lidOffset=y*a::thread_m*pose.cap;
    if(t>a::cap_s) {
        const float u=std::min(t-a::cap_s,a::cap_hide_s);
        const auto rest=b::cap-b::bottle;
        const auto path=g::hold+label*(rest+y*a::thread_m)+
                        a::cap_velocity_mps*u-y*(.5f*air_data::gravity_mps2*u*u);
        const auto inverse=glm::inverse(pose.twist);
        pose.lidOffset=inverse*(path-pose.bottle)-rest;
        pose.lid=inverse*label*glm::angleAxis(glm::radians(a::cap_turn_dps)*u,x)*pose.lid;
        pose.lidScale=std::lerp(1.f,g::min_scale,rise(u,a::cap_drop_s,a::cap_hide_s));
    }
    const auto spout=pose.bottle+pose.twist*g::bottle_spout;
    const auto lip=b::head+pose.head*(mouth(pose.jaw)+a::past_lip);
    for(std::size_t i=0;i<pose.pellets.size();++i) {
        const float phase=float(i)/float(pose.pellets.size()-1);
        const auto start=std::lerp(a::pour_s,a::cheeks_s-a::flow_s,phase);
        const auto u=(t-start)/a::flow_s;
        if(u<0||u>=1)continue;
        const auto scatter=vec3(std::cos(tau*phase),0,std::sin(tau*phase))*g::stream_width_m;
        pose.pellets[i]=glm::mix(spout,lip,u)+(y*a::fall_m+scatter)*(4*u*(1-u));
        pose.loose[i]=true;
    }
    // Settle before the pause. The only moving control in the gap is the
    // near ear. Four successive shape keys then carry one lump downward.
    pose.cheeks=beat(t,a::cheeks_s-a::flow_s,a::bulge_s,a::gulp_s,a::relax_s);
    const float twitch=std::clamp((t-a::hush_s)/(a::gulp_s-a::hush_s),0.f,1.f);
    pose.ear=glm::radians(a::ear_deg)*std::sin(tau*twitch)*(1-twitch);
    for(std::size_t i=0;i<pose.throat.size();++i) {
        const float phase=float(i)/float(pose.throat.size()-1);
        const auto since=t-a::gulp_s;
        const auto peak=a::gulp_peak_s+phase*a::gulp_length_s;
        pose.throat[i]=1-rise(std::abs(since-peak),0,a::gulp_peak_s);
    }
    pose.eyes=rise(t,a::joy_s,a::eyes_s);
    pose.smile=rise(t,a::relax_s,a::eyes_s);
    reach(pose,beat(t,0,a::reach_s,a::stow_s,gag_data::boss_seconds));
    return pose;
}
} // namespace game
