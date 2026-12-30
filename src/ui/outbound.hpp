#pragma once
#include "game/outbound.hpp"
#include "ui/guidance.hpp"
#include "ui/options.hpp"

namespace ui {
void outboundPanel(Canvas& canvas,const engine::render::Perspective& camera,const sim::State& jet,
                   const sim::Encounter& f,const Options& options,const engine::input::Actions& controls);
} // namespace ui
