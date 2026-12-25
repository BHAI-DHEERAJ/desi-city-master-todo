#include "desi/game.hpp"
#include <cmath>
#include <iomanip>
#include <sstream>
#include <set>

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
bool trafficOverlap(Vec3 p,float radius,const Box& car) {
    Vec3 d=p-car.center;
    float c=std::cos(car.yaw),s=std::sin(car.yaw);
    float x=c*d.x-s*d.z,z=s*d.x+c*d.z;
    bool bike=isBike(car.mesh);
    float w=bike?0.42f:1.05f, l=bike?1.05f:2.1f;
    float dx=x-std::clamp(x,-w,w),dz=z-std::clamp(z,-l,l);
    return dx*dx+dz*dz<radius*radius;
}
float approach(float current,float target,float amount) {
    return current+std::clamp(target-current,-amount,amount);
}
bool validKind(unsigned k) {
    return isTrafficModel(static_cast<MeshKind>(k));
}
}
bool Vehicle::fits(const World& world,Vec3 at,float angle) const {
    Vec3 f=forward(angle);
    float offset=isBike(kind)?0.65f:1.25f, radius=isBike(kind)?0.36f:0.88f;
    for(float along:{-offset,0.0f,offset}) {
        Vec3 p=at+f*along;
        if(world.blocked(p.x,p.z,radius)) return false;
    }
    return true;
}
bool Vehicle::blocks(Vec3 at,float radius) const {
    Vec3 d=at-position, f=forward(heading), right={std::cos(heading),0,std::sin(heading)};
    float x=dot(d,right), z=dot(d,f);
    float w=isBike(kind)?0.40f:1.0f,l=isBike(kind)?1.02f:1.95f;
    float dx=x-std::clamp(x,-w,w), dz=z-std::clamp(z,-l,l);
    return dx*dx+dz*dz<radius*radius;
}
void Vehicle::update(const World& world,float dt,float steer,float throttle) {
    dt=std::clamp(dt,0.0f,0.05f);
    steer=std::clamp(steer,-1.0f,1.0f); throttle=std::clamp(throttle,-1.0f,1.0f);
    if(std::abs(throttle)>0.05f) {
        float acceleration=throttle*(isBike(kind)?8.0f:7.0f);
        if(speed*throttle<0) acceleration=throttle*13.0f;
        float limit=isBike(kind)?20.0f:24.0f;
        speed=std::clamp(speed+acceleration*dt,-5.0f,limit);
    } else {
        float drag=2.5f*dt;
        speed=std::abs(speed)<=drag?0:std::copysign(std::abs(speed)-drag,speed);
    }
    steering=approach(steering,steer,dt*4.5f);
    float turn=steering*speed*dt*(isBike(kind)?0.17f:0.14f)/(1+std::abs(speed)*0.035f);
    float nextHeading=heading+turn;
    if(fits(world,position,nextHeading)) heading=std::remainder(nextHeading,2*pi);
    Vec3 next=position+forward(heading)*(speed*dt);
    if(fits(world,next,heading)) position=next;
    else speed*=-0.18f;
}
Box Vehicle::box() const {
    Vec3 size=vehicleSize(kind),center=position;
    center.y=isBike(kind)?0.65f:0.74f;
    return {center,size,tint,Material::Solid,true,kind,-heading,0,0,Pose::Idle,0,police,id};
}
Vehicle Vehicle::fromBox(const Box& box) {
    Vehicle v; v.position={box.center.x,0.07f,box.center.z}; v.heading=-box.yaw;
    v.id=box.vehicleId; v.kind=box.mesh; v.tint=box.tint; v.police=box.policeVehicle;
    return v;
}
bool Game::owns(uint64_t id) const {
    if(!id) return false;
    if(vehicle.id==id) return true;
    for(const auto& v:parked) if(v.id==id) return true;
    return false;
}
std::vector<Box> Game::ownedVehicles() const {
    std::vector<Box> result; result.reserve(parked.size()+1);
    result.push_back(vehicle.box());
    for(const auto& v:parked) result.push_back(v.box());
    return result;
}
static bool nearestVehicle(const Game& game,const World& world,Vehicle& found) {
    float best=3.15f;
    auto consider=[&](const Vehicle& v) {
        float d=distanceXZ(game.player,v.position);
        if(d<best && (!isBike(v.kind) || d<2.1f)) { best=d; found=v; }
    };
    consider(game.vehicle);
    for(const auto& v:game.parked) consider(v);
    for(const auto& b:world.vehicles(game.clock))
        if(!game.owns(b.vehicleId)) consider(Vehicle::fromBox(b));
    return found.id!=0;
}
bool Game::canInteract(const World& world) const {
    if(driving) return std::abs(vehicle.speed)<1.5f;
    Vehicle found; found.id=0; return nearestVehicle(*this,world,found);
}
bool Game::interact(const World& world) {
    if(!driving) {
        Vehicle found; found.id=0;
        if(!nearestVehicle(*this,world,found)) return false;
        if(found.id!=vehicle.id) {
            auto existing=std::find_if(parked.begin(),parked.end(),[&](const Vehicle& v){return v.id==found.id;});
            vehicle.speed=0; vehicle.steering=0;
            if(existing!=parked.end()) *existing=vehicle;
            else parked.push_back(vehicle);
            vehicle=found;
        }
        driving=true; player=vehicle.position; vehicle.speed=0; movementVelocity={}; return true;
    }
    if(!canInteract(world)) return false;
    Vec3 right={std::cos(vehicle.heading),0,std::sin(vehicle.heading)};
    for(float side:{1.0f,-1.0f}) {
        Vec3 exit=vehicle.position+right*(side*(isBike(vehicle.kind)?1.0f:1.65f));
        if(!world.blocked(exit.x,exit.z,0.32f) && !vehicle.blocks(exit,0.32f)) {
            player=exit; driving=false; vehicle.speed=0; return true;
        }
    }
    return false;
}
bool Game::travel(World& world,Vec3 destination) {
    world.update(destination);
    if(world.blocked(destination.x,destination.z,0.32f)) { world.update(player); return false; }
    player=destination; driving=false; vehicle.speed=0; vehicle.steering=0;
    verticalSpeed=0; jumpTime=0; pose=Pose::Idle; movementVelocity={};
    indoors=false;
    // Keep the starter vehicle close to the player at each destination.
    for(float offset:{3.0f,-3.0f}) {
        Vec3 at=destination; at.x+=offset;
        if(vehicle.fits(world,at,pi/2)) {
            vehicle.position=at; vehicle.heading=pi/2; break;
        }
    }
    return true;
}
bool Game::jump() {
    if(driving || player.y>0.071f || stamina<8) return false;
    verticalSpeed=5.1f; jumpTime=0; stamina-=8; pose=Pose::Jump; return true;
}
void Game::toggleSprint() { if(!driving && stamina>=5) sprinting=!sprinting; }
bool Game::canEnterBuilding(const World& world) const {
    Vec3 entrance;
    return !driving && (indoors || world.nearbyEntrance(player,entrance));
}
bool Game::enterBuilding(World& world) {
    if(!canEnterBuilding(world)) return false;
    movementVelocity={}; verticalSpeed=0; jumpTime=0; pose=Pose::Idle;
    if(indoors) {
        world.update(returnPosition);
        if(world.blocked(returnPosition.x,returnPosition.z,0.32f)) {
            world.update(player); return false;
        }
        player=returnPosition; indoors=false;
    } else {
        returnPosition=player; player={1500*32.0f+16,0.07f,1500*32.0f+21};
        world.update(player); indoors=true;
    }
    return true;
}
bool Game::work() {
    if(!indoors || jobCooldown>0) return false;
    credits+=75; jobCooldown=30; dialogue="SHIFT COMPLETE +75"; dialogueTime=3; return true;
}
bool Game::buySupplies() {
    if(!indoors || credits<25) return false;
    credits-=25; food=water=100; stamina=100;
    dialogue="SUPPLIES PURCHASED"; dialogueTime=3; return true;
}
bool Game::talk(const World& world) {
    if(driving) return false;
    NpcRole role=world.nearbyRole(player,clock);
    if(role==NpcRole::None) return false;
    static constexpr const char* lines[][3]={
        {"","", ""},
        {"THE WATERFRONT IS BEAUTIFUL TODAY","HAVE YOU VISITED THE VILLAGE","THERE IS ALWAYS SOMETHING HAPPENING HERE"},
        {"WE ARE WORKING ON THE STREET TODAY","PLEASE WATCH YOUR STEP NEAR THE SITE","THE CREW IS TAKING A BREAK SOON"},
        {"I AM HEADING BACK TO THE OFFICE","THE CITY IS BUSY THIS MORNING","GOOD LUCK WITH YOUR DAY"},
        {"PLEASE DRIVE SAFELY","KEEP THE ROAD CLEAR","WATCH FOR PEDESTRIANS"}
    };
    dialogue=lines[static_cast<unsigned>(role)][dialogueIndex++%3];
    dialogueTime=4.0f; return true;
}
void Game::update(World& world,float dt,float x,float y,float yaw) {
    dt=std::clamp(dt,0.0f,0.05f);
    clock+=dt; citationCooldown=std::max(0.0f,citationCooldown-dt);
    jobCooldown=std::max(0.0f,jobCooldown-dt);
    food=std::max(0.0f,food-dt*(sprinting && !driving?0.035f:0.012f));
    water=std::max(0.0f,water-dt*(sprinting && !driving?0.06f:0.02f));
    dialogueTime=std::max(0.0f,dialogueTime-dt);
    auto traffic=world.vehicles(clock);
    auto pedestrians=world.actors(clock,player,9);
    auto occupied=[&](Vec3 p,float radius) {
        for(const Box& car:traffic)
            if(!owns(car.vehicleId) && trafficOverlap(p,radius,car)) return true;
        if(!driving && vehicle.blocks(p,radius)) return true;
        for(const auto& car:parked) if(car.blocks(p,radius)) return true;
        for(const auto& person:pedestrians) {
            float dx=p.x-person.center.x,dz=p.z-person.center.z;
            if(dx*dx+dz*dz<(radius+0.24f)*(radius+0.24f)) return true;
        }
        return false;
    };
    if(driving) {
        Vec3 previous=vehicle.position; float heading=vehicle.heading;
        vehicle.update(world,dt,x,-y);
        Vec3 forwardCar=forward(vehicle.heading);
        float along=isBike(vehicle.kind)?0.65f:1.25f, radius=isBike(vehicle.kind)?0.36f:0.9f;
        if(occupied(vehicle.position,radius) || occupied(vehicle.position+forwardCar*along,radius) ||
           occupied(vehicle.position-forwardCar*along,radius)) {
            vehicle.position=previous; vehicle.heading=heading; vehicle.speed=0;
        }
        player=vehicle.position;
        stamina=std::min(100.0f,stamina+dt*12); pose=Pose::Idle; poseTime=0;
        policeTimer+=dt;
        if(policeTimer>=1.0f) {
            policeTimer=0;
            if(std::abs(vehicle.speed)>14 && citationCooldown<=0 && world.nearPolice(player,clock,20)) {
                ++citations; credits=std::max(0,credits-50); citationCooldown=20;
            }
        }
    } else {
        Vec3 f=forward(yaw), right={std::cos(yaw),0,std::sin(yaw)};
        Vec3 dir=right*x-f*y;
        float length=std::sqrt(dot(dir,dir)); if(length>1) dir=dir*(1/length);
        bool inputMoving=length>0.05f, run=sprinting && inputMoving && stamina>0 && food>0 && water>0;
        Vec3 target=dir*(run?7.0f:4.2f);
        Vec3 change=target-movementVelocity;
        float changeLength=std::sqrt(dot(change,change)), maxChange=dt*(inputMoving?18.0f:24.0f);
        if(changeLength>maxChange) change=change*(maxChange/changeLength);
        movementVelocity=movementVelocity+change;
        float motion=std::sqrt(dot(movementVelocity,movementVelocity));
        bool moving=motion>0.15f;
        if(moving) {
            float desired=std::atan2(movementVelocity.x,-movementVelocity.z);
            float turn=std::remainder(desired-playerHeading,2*pi);
            playerHeading=std::remainder(playerHeading+turn*std::min(1.0f,dt*12),2*pi);
        }
        if(run) stamina=std::max(0.0f,stamina-dt*18);
        else stamina=std::min(100.0f,stamina+dt*12);
        if(stamina<=0) sprinting=false;
        Vec3 delta=movementVelocity*dt;
        Vec3 next=world.move(player,{delta.x,0,0});
        if(!occupied(next,0.32f)) player=next;
        next=world.move(player,{0,0,delta.z});
        if(!occupied(next,0.32f)) player=next;
        if(player.y>0.07f || verticalSpeed>0) {
            jumpTime+=dt; verticalSpeed-=12.0f*dt; player.y+=verticalSpeed*dt;
            if(player.y<=0.07f) { player.y=0.07f; verticalSpeed=0; jumpTime=0; }
        }
        pose=verticalSpeed!=0?Pose::Jump:(moving?(run?Pose::Run:Pose::Walk):Pose::Idle);
        poseTime=jumpTime;
    }
    world.update(player);
}
std::string Game::serialize() const {
    std::ostringstream out; out<<std::setprecision(9)<<"DESI4 "
        <<player.x<<' '<<player.y<<' '<<player.z<<' '
        <<(driving?1:0)<<' '<<stamina<<' '<<credits<<' '<<citations<<' '<<clock<<' '<<playerHeading<<' ';
    auto writeVehicle=[&](const Vehicle& v) {
        out<<v.id<<' '<<static_cast<unsigned>(v.kind)<<' '<<v.position.x<<' '<<v.position.y<<' '
           <<v.position.z<<' '<<v.heading<<' '<<v.tint.x<<' '<<v.tint.y<<' '<<v.tint.z<<' '<<(v.police?1:0)<<' ';
    };
    writeVehicle(vehicle); out<<parked.size()<<' ';
    for(const auto& v:parked) writeVehicle(v);
    out<<(indoors?1:0)<<' '<<returnPosition.x<<' '<<returnPosition.y<<' '<<returnPosition.z<<' '
       <<food<<' '<<water<<' '<<jobCooldown;
    return out.str();
}
bool Game::restore(const std::string& data) {
    std::istringstream in(data); std::string version; Vec3 p,c; float heading; int mode;
    if(!(in>>version)) return false;
    if(version=="DESI3" || version=="DESI4") {
        Game loaded;
        if(!(in>>p.x>>p.y>>p.z>>mode>>loaded.stamina>>loaded.credits>>loaded.citations
             >>loaded.clock>>loaded.playerHeading) || !validPosition(p) || (mode!=0 && mode!=1) ||
           !std::isfinite(loaded.stamina) || loaded.stamina<0 || loaded.stamina>100 ||
           loaded.credits<0 || loaded.citations<0 || !std::isfinite(loaded.clock) ||
           loaded.clock<0 || !std::isfinite(loaded.playerHeading)) return false;
        std::set<uint64_t> ids;
        auto readVehicle=[&](Vehicle& v) {
            unsigned kind; int police;
            if(!(in>>v.id>>kind>>v.position.x>>v.position.y>>v.position.z>>v.heading
                 >>v.tint.x>>v.tint.y>>v.tint.z>>police) || !v.id || !ids.insert(v.id).second ||
               !validKind(kind) || !validPosition(v.position) || !std::isfinite(v.heading) ||
               !std::isfinite(v.tint.x) || !std::isfinite(v.tint.y) || !std::isfinite(v.tint.z) ||
               v.tint.x<0 || v.tint.x>2 || v.tint.y<0 || v.tint.y>2 || v.tint.z<0 || v.tint.z>2 ||
               (police!=0 && police!=1)) return false;
            v.kind=static_cast<MeshKind>(kind); v.police=police!=0;
            v.heading=std::remainder(v.heading,2*pi); return true;
        };
        size_t count;
        if(!readVehicle(loaded.vehicle) || !(in>>count) || count>100000) return false;
        for(size_t i=0;i<count;++i) {
            Vehicle v; if(!readVehicle(v)) return false;
            loaded.parked.push_back(v);
        }
        if(version=="DESI4") {
            int inside;
            if(!(in>>inside>>loaded.returnPosition.x>>loaded.returnPosition.y>>loaded.returnPosition.z
                 >>loaded.food>>loaded.water>>loaded.jobCooldown) || (inside!=0 && inside!=1) ||
               !validPosition(loaded.returnPosition) || !std::isfinite(loaded.food) ||
               !std::isfinite(loaded.water) || !std::isfinite(loaded.jobCooldown) ||
               loaded.food<0 || loaded.food>100 || loaded.water<0 || loaded.water>100 ||
               loaded.jobCooldown<0) return false;
            loaded.indoors=inside!=0;
        }
        in>>std::ws; if(!in.eof()) return false;
        loaded.driving=mode!=0; loaded.player=loaded.driving?loaded.vehicle.position:p;
        loaded.player.y=0.07f; *this=std::move(loaded); return true;
    }
    in.clear(); in.seekg(0);
    if(!(in>>version>>p.x>>p.y>>p.z>>c.x>>c.y>>c.z>>heading>>mode)) return false;
    float savedStamina=100,savedClock=0; int savedCredits=500,savedCitations=0;
    if(version=="DESI2" && !(in>>savedStamina>>savedCredits>>savedCitations>>savedClock)) return false;
    in>>std::ws;
    if(!in.eof() || (version!="DESI1" && version!="DESI2") || !validPosition(p) || !validPosition(c) ||
       !std::isfinite(savedStamina) || savedStamina<0 || savedStamina>100 || savedCredits<0 ||
       savedCitations<0 || !std::isfinite(savedClock) || savedClock<0 ||
       !std::isfinite(heading) || (mode!=0 && mode!=1)) return false;
    player=mode?c:p; vehicle.position=c; vehicle.heading=std::remainder(heading,2*pi);
    vehicle.speed=0; driving=mode!=0; stamina=savedStamina; credits=savedCredits;
    citations=savedCitations; clock=savedClock; player.y=0.07f; return true;
}
}
