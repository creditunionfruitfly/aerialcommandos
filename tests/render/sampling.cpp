#include "render/sampling.hpp"
#include <initializer_list>
#include <stdexcept>

namespace {
using raster::Sampling, raster::Upscaler;
void check(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}

void firstRequest() {
    Sampling view;
    check(view.count==1&&view.upscalePrepared,"scripted capture starts prepared");
    const auto choose=[&](unsigned count,bool requested,bool initial=false) {
        return view.select(count,requested,Upscaler::onRequest,initial);
    };
    check(!choose(1,false,true)&&!view.upscalePrepared,"defer while Off");
    check(!choose(1,false)&&!view.upscalePrepared,"preset alone cannot start the scaler");
    check(choose(1,true)&&view.upscalePrepared,"first request needs a new renderer");
    check(!choose(1,true),"changing mode keeps the renderer");
    check(!choose(1,false)&&view.upscalePrepared,"Off keeps an existing reservation");
    check(!choose(1,true)&&view.upscalePrepared,"re-enable without recompilation");
    check(choose(4,false)&&!view.upscalePrepared,"MSAA replaces the single-sample renderer");
    check(!choose(4,false)&&view.count==4,"Cinematic retains four samples");
    check(choose(1,false)&&!view.upscalePrepared,"return to Off defers again");
    check(choose(4,false)&&choose(1,true)&&view.upscalePrepared,"direct MSAA to upscaling");
    check(!choose(1,false,true)&&!view.upscalePrepared,"new run does not inherit a previous reservation");
}

void focusChanges() {
    using raster::Focus;
    Sampling view;
    const auto select=[&](Focus filter,bool initial=false,bool upscale=false) {
        return view.select(1,upscale,Upscaler::onRequest,initial,filter);
    };
    check(view.focus==Focus::layered,"default for captures and native players");
    check(!select(Focus::compact,true)&&view.focus==Focus::compact,"Auto on browser launch");
    check(!select(Focus::compact),"unchanged settings reuse the renderer");
    check(select(Focus::layered)&&view.focus==Focus::layered,"manual lens filter at one sample");
    check(!select(Focus::layered),"manual levels share the filter");
    check(select(Focus::layered,false,true),"first upscale request rebuilds");
    check(select(Focus::compact)&&view.upscalePrepared,"back to Auto keeps the scaler");
    check(view.select(4,false,Upscaler::onRequest,false,Focus::compact)&&
          !view.upscalePrepared&&view.focus==Focus::compact,"MSAA and Auto focus");
    check(!select(Focus::layered,true)&&view.focus==Focus::layered,"manual on restart");
}

void storedModes() {
    for(const auto policy:{Upscaler::atStartup,Upscaler::onRequest,Upscaler::unavailable}) {
        for(bool saved:{false,true}) {
            Sampling view;
            check(!view.select(1,saved,policy,true),"initial setup must not reload");
            const bool prepared=policy==Upscaler::atStartup||(saved&&policy==Upscaler::onRequest);
            check(view.upscalePrepared==prepared,"saved mode at launch");
            check(view.select(4,true,policy,false)&&!view.upscalePrepared,"four samples take precedence");
            check(!view.select(4,false,policy,true)&&!view.upscalePrepared,"saved four samples");
            check(view.select(1,false,policy,false),"four to one sample requires a fresh renderer");
            check(view.upscalePrepared==(policy==Upscaler::atStartup),"native and benchmark reservations");
            if(policy==Upscaler::unavailable)
                check(!view.select(1,true,policy,false)&&!view.upscalePrepared,"unavailable build");
        }
    }
}
}
int main() {
    firstRequest();
    storedModes();
    focusChanges();
}
