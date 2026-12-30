#pragma once
#include <algorithm>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace ui {
// These are keyboard codes from the separate navigation map. Only
// shortcuts consumed during live flight conflict with pilot bindings.
constexpr std::string_view flightShortcut(std::string_view code,bool windows) {
    if(code=="KeyP")return "Photo mode";
    if(code=="KeyM")return "the Florida chart";
    if(windows&&code=="F11")return "fullscreen";
    return {};
}

struct FlightKey {
    std::string code,original;
};

// A pilot may already have moved another action onto the default.
// Keep that choice. Prefer an unused letter or digit to stealing it.
inline bool repairFlightKeys(std::span<FlightKey> keys,bool windows) {
    bool changed=false;
    for(auto& key:keys) {
        if(flightShortcut(key.code,windows).empty())continue;
        const auto free=[&](std::string_view candidate) {
            if(candidate.empty()||!flightShortcut(candidate,windows).empty())return false;
            return std::ranges::none_of(keys,[&](const auto& other) {
                // Pitch and roll share a cross. Both throttle pairs
                // also share the same factory power-up key.
                return other.code==candidate&&(key.original.empty()||other.original!=key.original);
            });
        };
        auto replacement=key.original;
        if(!free(replacement)) {
            for(char c:std::string_view("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")) {
                const auto spare=std::string(c>='A'?"Key":"Digit")+c;
                if(free(spare)) {replacement=spare;break;}
            }
        }
        if(free(replacement)) {
            key.code=std::move(replacement);
            changed=true;
        }
    }
    return changed;
}
} // namespace ui
