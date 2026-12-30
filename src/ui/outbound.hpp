#pragma once
#include "game/outbound.hpp"
#include "ui/guidance.hpp"
#include "ui/options.hpp"

namespace ui {
std::string outboundCommand(const ::game::RouteGuide& guide);
std::string outboundAdvice(const ::game::RouteGuide& guide,const sim::State& jet,
                            const sim::Encounter& f,const Options& options,const engine::input::Actions& controls);
void outboundPanel(Canvas& canvas,const engine::render::Perspective& camera,const sim::State& jet,
                   const sim::Encounter& f,const Options& options,const engine::input::Actions& controls);
} // namespace ui
