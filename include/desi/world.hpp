#pragma once
#include "desi/math.hpp"
#include <map>
#include <vector>
#include <utility>

namespace desi {
enum class Material : unsigned { Ground, Road, Facade, Concrete, Glass, Solid, Count };
enum class MeshKind : unsigned { Box, Bollard };
struct Box {
    Vec3 center, size, tint;
    Material material;
    bool castsShadow=true;
    MeshKind mesh=MeshKind::Box;
};
struct Bounds { float minX,maxX,minZ,maxZ; };
struct Chunk { std::vector<Box> boxes; std::vector<Bounds> walls; };
class World {
public:
    static constexpr float chunkSize=32;
    void update(Vec3 position);
    Vec3 move(Vec3 position, Vec3 delta, float radius=0.32f) const;
    bool blocked(float x,float z,float radius) const;
    const std::map<std::pair<int,int>,Chunk>& chunks() const { return chunks_; }
    static int chunkIndex(float coordinate);
private:
    std::map<std::pair<int,int>,Chunk> chunks_;
    static Chunk generate(int x,int z);
};
}
