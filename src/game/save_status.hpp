#pragma once
#include <string_view>

namespace game {
// A failed open must protect the original file for the whole session.
// A failed write can be retried at the next checkpoint.
class SaveStatus {
    enum class State { idle, unavailable, unreadable, failed, saved };
    State state=State::idle;
  public:
    constexpr void unavailable() { state=State::unavailable; }
    constexpr void protect() { state=State::unreadable; }
    constexpr bool readOnly() const { return state==State::unavailable||state==State::unreadable; }
    constexpr bool confirmed() const { return state==State::saved; }
    constexpr void wrote(bool ok) {
        if(!readOnly())state=ok?State::saved:State::failed;
    }
    constexpr std::string_view warning() const {
        if(state==State::unreadable)return "Save unreadable. Session only";
        if(readOnly())return "Progress lasts until exit";
        if(state==State::failed)return "Save failed. Progress at risk";
        return {};
    }
};
} // namespace game
