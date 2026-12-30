#include "render/materials.hpp"
#include <array>
#include <stdexcept>

int main() {
    struct Draw { unsigned indexCount,material; };
    struct Material { int shader; bool doubleSided,blend; };
    struct Scene {
        std::array<Draw,4> draws{{{12,3},{6,0},{6,2},{6,1}}};
        std::array<Material,4> materials{{{-1,true,false},{-1,true,true},{0,true,true},{1,true,false}}};
    } scene;
    if(!raster::fixedMaterials(scene))throw std::runtime_error("expected both stock variants");
    scene.draws.back().indexCount=3;
    if(raster::fixedMaterials(scene))throw std::runtime_error("counted a free draw or sea shader as steam");
    scene.draws.back().indexCount=6;
    scene.materials[0].doubleSided=false;
    if(raster::fixedMaterials(scene))throw std::runtime_error("missing the solid two-sided projectile");
    scene.materials[0].doubleSided=true;
    scene.materials[1].blend=false;
    if(raster::fixedMaterials(scene))throw std::runtime_error("missing the opacity variant");
}
