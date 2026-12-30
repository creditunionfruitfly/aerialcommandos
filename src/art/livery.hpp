#pragma once
#include "sim/aero.hpp"
#include <engine/stage/stage.hpp>
#include <array>

namespace art {
// Cosmetics only. The logbook owns the three choices and the unlock rules.
class Livery {
    using Stage=engine::stage::Stage;
    using Model=engine::stage::Model;
    using Object=engine::stage::Object;
    using Choices=std::array<int,3>;
    struct Paint {
        glm::vec4 base{1};
        int albedo{-1};
    };
    struct Decal {
        Model model{};
        Object object{};
        int texture{-1};
        bool visible{};
        void hide(Stage&);
    };
    struct Jet {
        std::array<Paint,4> original{};
        std::array<Decal,2> decals{};
        int paint{};
        bool saved{};
    };
    std::array<Jet,3> aircraft{};
    std::array<Choices,5> installed{};
    int showing{-1};
    int texture(Stage&,std::size_t slot,int medal);
    void paint(Stage&,Model,std::size_t jet,int medal);
  public:
    // Reset after replacing the stage. No art is decoded before a selection.
    void reset() { *this=Livery{}; }
    void place(Stage&,Object plane,sim::Jet jet,const Choices&,bool visible);
    // sRGB with straight alpha. A negative slot is the unmodified factory trim.
    Choices swatches(Stage&,const Choices&);
};
} // namespace art
