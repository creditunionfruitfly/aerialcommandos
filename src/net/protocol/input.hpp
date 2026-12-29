#pragma once
#include "sim/flight.hpp"

namespace net::protocol {
// The host accepts normalized pilot inputs only. Results never cross this boundary as commands.
[[nodiscard]] bool valid(const sim::Input& input);
} // namespace net::protocol
