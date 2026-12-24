#include "desi/game.hpp"
#include <cmath>
#include <iomanip>
#include <sstream>

namespace desi {
namespace {
Vec3 forward(float h) { return {std::sin(h),0,-std::cos(h)}; }
float distanceXZ(Vec3 a,Vec3 b) {
    float x=a.x-b.x,z=a.z-b.z; return std::sqrt(x*x+z*z);
}
bool validPosition(Vec3 p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
           std::abs(p.x)<100000 && std::abs(p.z)<100000 && std::abs(p.y)<10;
}
}
bool Vehicle::fits(const World& world,Vec3 at,float angle) const {
    Vec3 f=forward(angle);
    for(float offset:{-1.25f,0.0f,1.25f}) {
        Vec3 p=at+f*offset;
        if(world.blocked(p.x,p.z,0.88f)) return false;
    }
    return true;
}
bool Vehicle::blocks(Vec3 at,float radius) const {
    Vec3 d=at-position, f=forward(heading), right={std::cos(heading),0,std::sin(heading)};
    float x=dot(d,right), z=dot(d,f);
    float dx=x-std::clamp(x,-1.0f,1.0f), dz=z-std::clamp(z,-1.95f,1.95f);
    return dx*dx+dz*dz<radius*radius;
}
void Vehicle::update(const World& world,float dt,float steer,float throttle) {
    dt=std::clamp(dt,0.0f,0.05f);
    steer=std::clamp(steer,-1.0f,1.0f); throttle=std::clamp(throttle,-1.0f,1.0f);
    if(std::abs(throttle)>0.05f) {
        float acceleration=throttle*7.0f;
        if(speed*throttle<0) acceleration=throttle*13.0f;
        speed=std::clamp(speed+acceleration*dt,-5.0f,17.0f);
    } else {
        float drag=2.5f*dt;
        speed=std::abs(speed)<=drag?0:std::copysign(std::abs(speed)-drag,speed);
    }
    float nextHeading=heading+steer*speed*dt*0.115f;
    if(fits(world,position,nextHeading)) heading=std::remainder(nextHeading,2*pi);
    Vec3 next=position+forward(heading)*(speed*dt);
    if(fits(world,next,heading)) position=next;
    else speed*=-0.18f;
}
bool Game::canInteract() const {
    return driving?std::abs(vehicle.speed)<1.5f:distanceXZ(player,vehicle.position)<3.1f;
}
bool Game::interact(const World& world) {
    if(!canInteract()) return false;
    if(!driving) {
        driving=true; player=vehicle.position; vehicle.speed=0; return true;
    }
    Vec3 right={std::cos(vehicle.heading),0,std::sin(vehicle.heading)};
    for(float side:{1.0f,-1.0f}) {
        Vec3 exit=vehicle.position+right*(side*1.65f);
        if(!world.blocked(exit.x,exit.z,0.32f) && !vehicle.blocks(exit,0.32f)) {
            player=exit; driving=false; vehicle.speed=0; return true;
        }
    }
    return false;
}
bool Game::travel(World& world,Vec3 destination) {
    world.update(destination);
    if(world.blocked(destination.x,destination.z,0.32f)) { world.update(player); return false; }
    player=destination; driving=false; vehicle.speed=0;
    // Keep the starter vehicle close to the player at each destination.
    for(float offset:{3.0f,-3.0f}) {
        Vec3 at=destination; at.x+=offset;
        if(vehicle.fits(world,at,pi/2)) {
            vehicle.position=at; vehicle.heading=pi/2; break;
        }
    }
    return true;
}
void Game::update(World& world,float dt,float x,float y,float yaw) {
    dt=std::clamp(dt,0.0f,0.05f);
    if(driving) {
        vehicle.update(world,dt,x,-y); player=vehicle.position;
    } else {
        Vec3 f=forward(yaw), right={std::cos(yaw),0,std::sin(yaw)};
        Vec3 dir=right*x-f*y;
        float length=std::sqrt(dot(dir,dir)); if(length>1) dir=dir*(1/length);
        Vec3 delta=dir*(dt*4.2f);
        Vec3 next=world.move(player,{delta.x,0,0});
        if(!vehicle.blocks(next,0.32f)) player=next;
        next=world.move(player,{0,0,delta.z});
        if(!vehicle.blocks(next,0.32f)) player=next;
    }
    world.update(player);
}
std::string Game::serialize() const {
    std::ostringstream out; out<<std::setprecision(9)<<"DESI1 "
        <<player.x<<' '<<player.y<<' '<<player.z<<' '
        <<vehicle.position.x<<' '<<vehicle.position.y<<' '<<vehicle.position.z<<' '
        <<vehicle.heading<<' '<<(driving?1:0);
    return out.str();
}
bool Game::restore(const std::string& data) {
    std::istringstream in(data); std::string version; Vec3 p,c; float heading; int mode;
    if(!(in>>version>>p.x>>p.y>>p.z>>c.x>>c.y>>c.z>>heading>>mode)) return false;
    in>>std::ws;
    if(!in.eof() || version!="DESI1" || !validPosition(p) || !validPosition(c) ||
       !std::isfinite(heading) || (mode!=0 && mode!=1)) return false;
    player=mode?c:p; vehicle.position=c; vehicle.heading=std::remainder(heading,2*pi);
    vehicle.speed=0; driving=mode!=0; return true;
}
}
