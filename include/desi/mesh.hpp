#pragma once
#include "desi/math.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace desi {
struct MeshVertex {
    float p[3], n[3], uv[2];
    float color[3]={1,1,1};
    float joint=0;
    float jointWeight=1;
};
struct MeshData {
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;
};
// Reads polygonal OBJ faces with positive or negative indices. Missing normals
// are calculated per triangle and missing texture coordinates default to zero.
bool loadObj(const std::string& text, MeshData& output, std::string& error,
             const std::string& materials={});
bool loadCrowdMesh(const std::string& bytes,MeshData& output,std::string& error);
}
