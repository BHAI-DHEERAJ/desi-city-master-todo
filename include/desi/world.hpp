#pragma once
#include "desi/math.hpp"
#include <map>
#include <vector>
#include <utility>
#include <set>
#include <string>
#include <cstdint>
#include <functional>

namespace desi {
enum class Material : unsigned { Ground, Road, Facade, Concrete, Glass, Solid, Emissive, Count };
enum class MeshKind : unsigned {
    Box, Bollard, Player, NpcA, NpcB, NpcC,
    CarA, CarB, CarC, CarD, CarE, CarF, HouseA, HouseB, HouseC, Tree,
    Motorcycle, Scooter, ScooterAlt, Dune,
    Crowd0, Crowd1, Crowd2, Crowd3, Crowd4, Crowd5, Crowd6, Crowd7,
    Crowd8, Crowd9, Crowd10, Crowd11, Crowd12, Crowd13, Crowd14, Crowd15,
    Crowd16, Crowd17, Crowd18, Crowd19, Crowd20, Crowd21, Crowd22, Crowd23, Count
};
enum class Pose : unsigned { Walk, Run, Idle, Jump, Seated };
enum class NpcRole { None, Civilian, Worker, Office, Police };
enum class District { Commercial, Residential, Industrial, Park, River, Desert, Forest, NeonCity, Village, Base,
                      CoastCity, CoastWater };
struct Box {
    Vec3 center, size, tint;
    Material material;
    bool castsShadow=true;
    MeshKind mesh=MeshKind::Box;
    float yaw=0, phase=0, walking=0;
    Pose pose=Pose::Walk;
    float poseTime=0;
    bool policeVehicle=false;
    uint64_t vehicleId=0;
};
struct Bounds { float minX,maxX,minZ,maxZ; };
struct Chunk {
    District district=District::Commercial;
    std::vector<Box> boxes;
    std::vector<Bounds> walls;
    std::vector<Vec3> entrances;
};
struct CityFeature {
    enum class Kind { Road, Bridge, Building, Park, Water, Crosswalk };
    Kind kind;
    float x,z,width,depth,height,yaw;
};
class World {
public:
    static constexpr float chunkSize=32;
    static constexpr int miamiX=320,miamiZ=-144,miamiCells=288,tileCells=16;
    static bool inMiami(int x,int z) {
        return x>=miamiX && x<miamiX+miamiCells && z>=miamiZ && z<miamiZ+miamiCells;
    }
    // Tile coordinates are local to Miami, from 0 through 17 on each axis.
    void setTileLoader(std::function<std::string(int,int)> loader) { tileLoader_=std::move(loader); }
    size_t loadedTileCount() const { return tileRoutes_.size(); }
    void update(Vec3 position);
    Vec3 move(Vec3 position, Vec3 delta, float radius=0.32f) const;
    bool blocked(float x,float z,float radius) const;
    District districtAt(int x,int z) const;
    bool loadPhase(const std::string& text,std::string& error);
    bool loadCity(const std::string& text,std::string& error);
    bool loadTraffic(const std::string& text,std::string& error);
    std::vector<Box> actors(float seconds,Vec3 focus={},float radius=-1) const;
    std::vector<Box> traffic(float seconds) const;
    // Parked and moving vehicles in the streamed neighborhood.
    std::vector<Box> vehicles(float seconds) const;
    bool nearPolice(Vec3 position,float seconds,float radius) const;
    NpcRole nearbyRole(Vec3 position,float seconds,float radius=2.5f) const;
    bool nearbyEntrance(Vec3 position,Vec3& entrance) const;
    const std::map<std::pair<int,int>,Chunk>& chunks() const { return chunks_; }
    static int chunkIndex(float coordinate);
private:
    std::map<std::pair<int,int>,Chunk> chunks_;
    std::map<std::pair<int,int>,District> districts_;
    std::set<int> phases_;
    std::map<std::pair<int,int>,std::vector<CityFeature>> cityFeatures_;
    std::set<std::pair<int,int>> waterCells_;
    struct TrafficRoute {
        uint64_t id=0; float width=0;
        std::vector<Vec3> points;
        std::vector<float> distance;
    };
    std::vector<TrafficRoute> routes_;
    std::map<std::pair<int,int>,std::vector<TrafficRoute>> tileRoutes_;
    std::function<std::string(int,int)> tileLoader_;
    void updateTiles(int cx,int cz);
    std::map<std::pair<int,int>,std::set<size_t>> routeCells_;
    int cityMinX_=1,cityMinZ_=1,cityMaxX_=0,cityMaxZ_=0;
    bool inCity(int x,int z) const;
    Chunk generate(int x,int z) const;
};
}
