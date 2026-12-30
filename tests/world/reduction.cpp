#include "world/reduction.hpp"
#include <array>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
} // namespace

int main() {
    using world::detail::Reduction;
    constexpr std::array<std::uint32_t,18> detail{0,1,2, 2,3,4, 4,5,6, 6,7,8, 8,9,10, 10,11,12};
    Reduction simple;
    simple.replace(std::span(detail).first(9),3,.5f,[](auto face) { face(2,4,6); });
    simple.replace(std::span(detail).first(15),12,.25f,[](auto) {});
    simple.copy(detail,detail.size());
    check(simple.indices == std::vector<std::uint32_t>{0,1,2, 2,4,6, 6,7,8, 10,11,12},
          "Unchanged sections must survive between two replacements");
    check(simple.error == .5f, "The largest displacement bounds the whole batch");
    for (const std::size_t end : {0u,17u,19u}) {
        bool rejected = false;
        try {
            simple.copy(detail,end);
        } catch (const std::logic_error&) {
            rejected = true;
        }
        check(rejected, "Reject overlapping, partial or out-of-bounds triangles");
    }
}
