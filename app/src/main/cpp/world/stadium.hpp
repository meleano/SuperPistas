#pragma once

#include "gfx/mesh.hpp"
#include "gfx/renderer.hpp"

namespace sp {

class Stadium {
public:
    void init();
    void destroy();
    void submit(Renderer& renderer) const;

private:
    Mesh groundMesh_;
    Mesh bowlWallMesh_;
    Mesh accentRingMesh_;
    Mesh towersMesh_;
    Mesh towerLightsMesh_;
};

} // namespace sp
