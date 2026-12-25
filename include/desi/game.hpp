#pragma once
#include "desi/world.hpp"
#include "desi/traffic_catalog.hpp"
#include <string>

namespace desi {
struct Vehicle {
    Vec3 position={12,0.07f,2.2f};
    float heading=pi/2, speed=0;
    uint64_t id=1;
    MeshKind kind=MeshKind::CarF;
    Vec3 tint={1,1,1};
    bool police=false;
    float steering=0;
    bool fits(const World& world,Vec3 at,float angle) const;
    bool blocks(Vec3 at,float radius) const;
    void update(const World& world,float dt,float steer,float throttle);
    Box box() const;
    static Vehicle fromBox(const Box& box);
};
class Game {
public:
    Vec3 player={8,0.07f,8};
    Vehicle vehicle;
    std::vector<Vehicle> parked;
    bool driving=false;
    bool sprinting=false;
    float stamina=100, verticalSpeed=0, jumpTime=0, clock=0;
    float playerHeading=0;
    Vec3 movementVelocity{};
    bool indoors=false;
    Vec3 returnPosition{};
    float food=100, water=100, jobCooldown=0;
    int credits=500, citations=0;
    float policeTimer=0, citationCooldown=0;
    Pose pose=Pose::Idle;
    float poseTime=0;
    float dialogueTime=0;
    unsigned dialogueIndex=0;
    std::string dialogue;
    bool talk(const World& world);
    bool canEnterBuilding(const World& world) const;
    bool enterBuilding(World& world);
    bool work();
    bool buySupplies();
    bool jump();
    void toggleSprint();
    bool canInteract(const World& world) const;
    bool owns(uint64_t id) const;
    std::vector<Box> ownedVehicles() const;
    // Returns true only when entry or exit succeeds.
    bool interact(const World& world);
    bool travel(World& world,Vec3 destination);
    void update(World& world,float dt,float stickX,float stickY,float cameraYaw);
    std::string serialize() const;
    bool restore(const std::string& data);
};
}
