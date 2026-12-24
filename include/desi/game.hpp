#pragma once
#include "desi/world.hpp"
#include <string>

namespace desi {
struct Vehicle {
    Vec3 position={12,0.07f,2.2f};
    float heading=pi/2, speed=0;
    bool fits(const World& world,Vec3 at,float angle) const;
    bool blocks(Vec3 at,float radius) const;
    void update(const World& world,float dt,float steer,float throttle);
};
class Game {
public:
    Vec3 player={8,0.07f,8};
    Vehicle vehicle;
    bool driving=false;
    bool sprinting=false;
    float stamina=100, verticalSpeed=0, jumpTime=0, clock=0;
    int credits=500, citations=0;
    float policeTimer=0, citationCooldown=0;
    Pose pose=Pose::Idle;
    float poseTime=0;
    float dialogueTime=0;
    unsigned dialogueIndex=0;
    std::string dialogue;
    bool talk(const World& world);
    bool jump();
    void toggleSprint();
    bool canInteract() const;
    // Returns true only when entry or exit succeeds.
    bool interact(const World& world);
    bool travel(World& world,Vec3 destination);
    void update(World& world,float dt,float stickX,float stickY,float cameraYaw);
    std::string serialize() const;
    bool restore(const std::string& data);
};
}
