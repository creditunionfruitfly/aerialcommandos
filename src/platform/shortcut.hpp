#pragma once
#include <cstdint>

namespace platform {
// Only the activation shortcut belongs to this guard. If the player uses
// Sticky Keys or already disabled the shortcut, leave the controls alone.
class Shortcut {
    const std::uint32_t hotkey;
    bool changed{};
  public:
    explicit Shortcut(std::uint32_t mask) : hotkey(mask) {}
    template<class Write>
    bool update(bool fullscreen,bool inUse,std::uint32_t flags,Write write) {
        if(fullscreen) {
            if(changed||inUse||!(flags&hotkey))return true;
            changed=write(flags&~hotkey);
            return changed;
        }
        if(!changed)return true;
        if(!(flags&hotkey)&&!write(flags|hotkey))return false;
        changed=false;
        return true;
    }
};
} // namespace platform
