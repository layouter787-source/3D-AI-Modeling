#pragma once

#include <string>

#include "core/polymesh.h"
#include "core/scene.h"

namespace core {

struct ImportedGltfMesh {
    PolyMesh topology;
    std::vector<Vec3> vertexColors;
    std::string name;
    Material material;
};

// Loads the static triangle geometry from a binary glTF (GLB) file.
// Node transforms are baked into the vertices and geometry is normalized to the editor grid.
bool importGlb(const std::string& path, ImportedGltfMesh& output, std::string& error);

}  // namespace core
