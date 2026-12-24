#pragma once
#include "desi/math.hpp"
#include <map>
#include <vector>
#include <utility>
#include <set>
#include <string>

namespace desi {
enum class Material : unsigned { Ground, Road, Facade, Concrete, Glass, Solid, Emissive, Count };
enum class MeshKind : unsigned {
    Box, Bollard, Player, NpcA, NpcB, NpcC,
    CarA, CarB, CarC, CarD, CarE, CarF, HouseA, HouseB, HouseC, Tree,
    Motorcycle, Scooter, ScooterAlt, Dune, Count
};
enum class District { Commercial, Residential, Industrial, Park, River, Desert, Forest, NeonCity, Village, Base };
struct Box {
    Vec3 center, size, tint;
    Material material;
    bool castsShadow=true;
    MeshKind mesh=MeshKind::Box;
    float yaw=0, phase=0, walking=0;
};
struct Bounds { float minX,maxX,minZ,maxZ; };
struct Chunk {
    District district=District::Commercial;
    std::vector<Box> boxes;
    std::vector<Bounds> walls;
};
struct CityFeature {
    enum class Kind { Road, Bridge, Building, Park, Water };
    Kind kind;
    float x,z,width,depth,height,yaw;
};
class World {
public:
    static constexpr float chunkSize=32;
    void update(Vec3 position);
    Vec3 move(Vec3 position, Vec3 delta, float radius=0.32f) const;
    bool blocked(float x,float z,float radius) const;
    District districtAt(int x,int z) const;
    bool loadPhase(const std::string& text,std::string& error);
    bool loadCity(const std::string& text,std::string& error);
    std::vector<Box> actors(float seconds) const;
    const std::map<std::pair<int,int>,Chunk>& chunks() const { return chunks_; }
    static int chunkIndex(float coordinate);
private:
    std::map<std::pair<int,int>,Chunk> chunks_;
    std::map<std::pair<int,int>,District> districts_;
    std::set<int> phases_;
    std::map<std::pair<int,int>,std::vector<CityFeature>> cityFeatures_;
    std::set<std::pair<int,int>> waterCells_;
    int cityMinX_=1,cityMinZ_=1,cityMaxX_=0,cityMaxZ_=0;
    bool inCity(int x,int z) const;
    Chunk generate(int x,int z) const;
};
}
