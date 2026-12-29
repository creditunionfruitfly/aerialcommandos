#pragma once
#include "host/world.hpp"

namespace art {
// The starter imports and places every pack. Reuse those handles to avoid a
// second set of meshes and textures. The game owns their poses and visibility.
inline const host::Model& imported(const host::World& world,std::string_view pack) {
    for(const auto& item:world.models)if(item.name==pack)return item;
    throw std::runtime_error("Missing staged model "+std::string(pack));
}
} // namespace art
