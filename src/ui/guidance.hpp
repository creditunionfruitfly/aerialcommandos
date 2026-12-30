#pragma once
#include "actions.hpp"
#include "game/guidance.hpp"
#include "ui/canvas.hpp"

namespace ui {
std::string pairKey(const engine::input::Actions& controls,Do action,bool positive);
std::string flightAdvice(const sim::State& jet,const sim::Encounter& f,bool metric,bool inverted,
                         const engine::input::Actions& controls);
std::string trainingAdvice(const sim::State& jet,const sim::Encounter& f,glm::vec3 origin,
                           bool metric,bool inverted,const engine::input::Actions& controls);
std::string guidePrompt(const ::game::Guidance& guide,const sim::Encounter& f,bool metric,
                        const engine::input::Actions& controls);
void routePanel(Canvas& canvas,const ::game::Guidance& guide,const sim::State& jet,const sim::Encounter& f,
                bool metric,const engine::input::Actions& controls);
std::string direction(const ::game::Guidance& guide,const sim::State& jet,const sim::Encounter& f,
                      bool inverted,const engine::input::Actions& controls);
void messageLine(Canvas& canvas,float bottom,std::string_view text,Color color);
} // namespace ui
