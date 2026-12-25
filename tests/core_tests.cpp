#include "desi/world.hpp"
#include "desi/mesh.hpp"
#include "desi/model_catalog.hpp"
#include "desi/game.hpp"
#include "desi/navigation.hpp"
#include "desi/crowd_catalog.hpp"
#include "desi/traffic_catalog.hpp"
#include <cmath>
#include <iostream>
#include <cstdlib>
#include <fstream>
#include <iterator>
using namespace desi;
static void check(bool value,const char* message) {
    if(!value) { std::cerr<<message<<"\n"; std::exit(1); }
}
int main() {
    check(World::chunkIndex(-0.1f)==-1 && World::chunkIndex(32)==1,"chunk boundaries");
    World w; w.update({8,0,8}); check(w.chunks().size()==25,"initial streaming");
    auto b=w.chunks().at({0,0}).walls.at(0);
    check(w.blocked((b.minX+b.maxX)/2,(b.minZ+b.maxZ)/2,0.32f),"wall overlap");
    Vec3 p=w.move({b.minX-2,0,(b.minZ+b.maxZ)/2},{20,0,0});
    check(p.x<=b.minX-0.3f,"swept movement");
    w.update({320,0,320}); check(w.chunks().size()==25 && !w.chunks().count({0,0}),"stream eviction");
    auto f=Frustum(perspective(pi/2,1,0.1f,100)*lookAt({0,0,0},{0,0,-1}));
    check(f.sphere({0,0,-5},1) && !f.sphere({0,0,5},1),"frustum");
    MeshData mesh; std::string error;
    check(loadObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n",mesh,error) &&
          mesh.indices.size()==3 && mesh.vertices[0].n[2]>0.9f,"OBJ triangulation");
    check(!loadObj("v 0 0 0\nf 1 2 3\n",mesh,error),"invalid OBJ rejected");
    check(loadObj("# dimensions 2 4 2\n# joint_group 1\nv 0 0 0\nv 2 0 0\nv 0 4 0\nusemtl red\ns 1\nf 1 2 3\n",
                  mesh,error,"newmtl red\nKd 0.8 0.2 0.1\n") && mesh.vertices[0].joint==1 &&
          std::abs(mesh.vertices[0].color[0]-0.8f)<0.001f && mesh.vertices[0].p[1]==-0.5f,
          "OBJ materials, dimensions and joints");
    auto checkModel=[&](std::string name,bool animatedRequired,bool textured=false) {
        std::ifstream input(std::string(DESI_SOURCE_DIR)+"/"+name);
        check(input.good(),"missing model");
        std::string obj((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
        name.replace(name.size()-4,4,".mtl");
        std::ifstream material(std::string(DESI_SOURCE_DIR)+"/"+name);
        check(material.good(),"missing material");
        std::string mtl((std::istreambuf_iterator<char>(material)),std::istreambuf_iterator<char>());
        check(loadObj(obj,mesh,error,mtl),"model parse failed");
        bool colored=false,animated=false;
        for(const auto& v:mesh.vertices) {
            colored=colored || v.color[0]<0.99f || v.color[1]<0.99f || v.color[2]<0.99f;
            animated=animated || v.joint>0;
        }
        if(!colored && !textured) std::cerr<<"Model without visible material: "<<name<<"\n";
        check(colored || textured,"missing material colors or texture");
        if(animatedRequired) check(animated,"missing joint assignments");
    };
    for(size_t i=1;i<modelPaths.size();++i) {
        checkModel(modelPaths[i],i>=static_cast<size_t>(MeshKind::Player) && i<=static_cast<size_t>(MeshKind::NpcC),
                   modelTextures[i][0]!=0);
        if(modelTextures[i][0]) {
            std::ifstream texture(std::string(DESI_SOURCE_DIR)+"/"+modelTextures[i],std::ios::binary);
            check(texture.good(),"missing model texture");
        }
        std::string packed=modelPaths[i];
        packed.replace(packed.size()-4,4,".bin");
        std::ifstream binary(std::string(DESI_SOURCE_DIR)+"/"+packed,std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(binary)),std::istreambuf_iterator<char>());
        check(loadCrowdMesh(bytes,mesh,error),"packed model parse");
    }
    checkModel(houseFittingsPath,false);
    for(const char* name:crowdNames) {
        std::string base=std::string(DESI_SOURCE_DIR)+"/models/crowd/"+name+"/";
        size_t counts[2]={};
        for(int i=0;i<2;++i) {
            std::ifstream input(base+(i?"far.bin":"near.bin"),std::ios::binary);
            check(input.good(),"missing crowd mesh");
            std::string bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
            check(loadCrowdMesh(bytes,mesh,error),"invalid crowd mesh");
            counts[i]=mesh.indices.size();
        }
        check(counts[1]<counts[0]/2,"crowd LOD not reduced");
        for(const char* tex:{"color.ppm","normal.ppm"}) {
            std::ifstream input(base+tex,std::ios::binary);
            check(input.good(),"missing crowd texture");
        }
    }
    check(!loadCrowdMesh("DNC1",mesh,error),"truncated crowd mesh accepted");
    check(crowdNames.size()*crowdPalettes.size()>=70 && trafficModels.size()*trafficPaints.size()>=70,
          "appearance catalog size");
    w.update({0,0,0});
    check(w.districtAt(3,0)==District::River && w.districtAt(4,0)==District::Park,"districts");
    check(w.actors(1).size()==50,"population");
    World mapped;
    for(const char* file:{"phase_01.map","phase_02.map","phase_03.map","phase_04.map",
                          "phase_05.map","phase_06.map","phase_07.map","phase_08.map","phase_09.map"}) {
        std::ifstream input(std::string(DESI_SOURCE_DIR)+"/maps/phases/"+file);
        check(input.good(),"missing map phase");
        std::string data((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
        check(mapped.loadPhase(data,error),"map phase parse");
    }
    check(mapped.districtAt(0,-1)==District::Residential && mapped.districtAt(3,0)==District::River,
          "map phase placement");
    check(!mapped.loadPhase("DESI_MAP 1 phase 4 origin 0 0 size 1 1 cells C",error),"overlap rejected");
    check(!mapped.loadPhase("DESI_MAP 1 phase 4 origin 20 20 size 2 1 cells C?",error),"bad cell rejected");
    check(!mapped.loadPhase("DESI_MAP 2 phase 9 origin 300 0 size 2 2 fill D patch 1 1 2 2 F",error),
          "out of bounds patch rejected");
    std::ifstream cityFile(std::string(DESI_SOURCE_DIR)+"/maps/osm/mumbai_worli/city.features");
    check(cityFile.good(),"missing city features");
    std::string city((std::istreambuf_iterator<char>(cityFile)),std::istreambuf_iterator<char>());
    check(mapped.loadCity(city,error),"city feature parse");
    std::ifstream trafficFile(std::string(DESI_SOURCE_DIR)+"/maps/osm/mumbai_worli/traffic.routes");
    check(trafficFile.good(),"missing traffic routes");
    std::string routes((std::istreambuf_iterator<char>(trafficFile)),std::istreambuf_iterator<char>());
    check(mapped.loadTraffic(routes,error),"traffic route parse");
    check(!mapped.loadTraffic("DESI_TRAFFIC 1 route 1 5 2 0",error),"invalid traffic accepted");
    mapped.update({8,0,8});
    bool movingTraffic=false;
    for(int t=0;t<30;++t) {
        auto cars=mapped.traffic(static_cast<float>(t));
        if(!cars.empty()) movingTraffic=true;
    }
    check(movingTraffic,"no traffic near Mumbai spawn");
    bool policeFound=false;
    for(int x=-2;x<=2 && !policeFound;++x) for(int z=-2;z<=2 && !policeFound;++z) {
        mapped.update({x*32.0f,0,z*32.0f});
        for(const Box& actor:mapped.actors(1)) if(actor.mesh==crowdKind(policeCrowd)) {
            check(mapped.nearPolice(actor.center,1,1),"police proximity");
            Game speaker; speaker.player=actor.center; speaker.clock=1;
            check(speaker.talk(mapped) && !speaker.dialogue.empty(),"police conversation");
            policeFound=true; break;
        }
    }
    check(policeFound,"no police patrols");
    check(!mapped.loadCity("DESI_CITY 1 bounds 0 0 1 1 road 0",error),"invalid city rejected");
    check(mapped.districtAt(56,-14)==District::Desert && mapped.districtAt(88,-14)==District::Forest &&
          mapped.districtAt(120,-14)==District::NeonCity && mapped.districtAt(152,-14)==District::Village &&
          mapped.districtAt(184,-14)==District::Base,"region placement");
    check(mapped.districtAt(220,-26)==District::CoastCity &&
          mapped.districtAt(240,-26)==District::CoastWater,"coastal region");
    mapped.update({240*32.0f,0,-22*32.0f});
    check(!mapped.blocked(240*32.0f+8,-22*32.0f,0.32f) &&
          mapped.blocked(240*32.0f+8,-22*32.0f+10,0.32f),"coastal bridge and water");
    for(size_t i=0;i<destinations.size();++i) {
        Game traveler;
        check(traveler.travel(mapped,destinations[i].position),"region travel spawn");
        check(travelHit(travelButton(i,1000,500).x+1,travelButton(i,1000,500).y+1,1000,500)==static_cast<int>(i),
              "travel button hit");
    }
    World miami;
    miami.setTileLoader([](int x,int z) {
        std::ifstream input(std::string(DESI_SOURCE_DIR)+"/maps/osm/miami/tiles/"+
                            std::to_string(x)+"_"+std::to_string(z)+".city");
        return std::string((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    });
    miami.update(destinations[7].position);
    check(miami.loadedTileCount()>0 && miami.loadedTileCount()<=4,"Miami tile streaming budget");
    check(!miami.blocked(destinations[7].position.x,destinations[7].position.z,0.32f),"Miami spawn clearance");
    bool cityGeometry=false;
    for(const auto& chunk:miami.chunks()) if(chunk.second.boxes.size()>2) cityGeometry=true;
    check(cityGeometry,"Miami streamed geometry");
    miami.update(destinations[0].position);
    check(miami.loadedTileCount()==0,"Miami tile eviction");
    World drivingWorld; drivingWorld.update({8,0,8});
    Game game; game.player={12,0.07f,5.2f};
    check(game.canInteract(drivingWorld) && game.interact(drivingWorld) && game.driving,"vehicle entry");
    Vec3 start=game.vehicle.position;
    for(int i=0;i<20;++i) game.update(drivingWorld,0.05f,0,-1,0);
    check(game.vehicle.position.x>start.x+2 && game.vehicle.speed>0,"vehicle acceleration");
    check(!game.canInteract(drivingWorld),"cannot exit at speed");
    Game restored; check(restored.restore(game.serialize()) && restored.driving &&
          std::abs(restored.vehicle.position.x-game.vehicle.position.x)<0.001f,"save round trip");
    check(!restored.restore("DESI1 0 0"),"truncated save rejected");
    game.vehicle.speed=0; check(game.interact(drivingWorld) && !game.driving,"vehicle exit");
    const Box* other=nullptr;
    auto available=drivingWorld.vehicles(0);
    for(const auto& b:available) if(b.vehicleId && b.vehicleId!=game.vehicle.id) { other=&b; break; }
    check(other!=nullptr,"parked vehicles available");
    game.player={other->center.x+1.2f,0.07f,other->center.z};
    uint64_t selected=other->vehicleId;
    check(game.interact(drivingWorld) && game.vehicle.id==selected && game.owns(1),"switch vehicle");
    Game savedFleet;
    check(savedFleet.restore(game.serialize()) && savedFleet.vehicle.id==selected && savedFleet.owns(1),
          "vehicle ownership persistence");
    Game runner; runner.toggleSprint();
    for(int i=0;i<20;++i) runner.update(drivingWorld,0.05f,0,-1,0);
    check(runner.pose==Pose::Run && runner.stamina<90,"sprint and stamina");
    check(runner.jump(),"jump start");
    runner.update(drivingWorld,0.05f,0,0,0);
    check(runner.player.y>0.07f && runner.pose==Pose::Jump,"jump motion");
    for(int i=0;i<45;++i) runner.update(drivingWorld,0.05f,0,0,0);
    check(std::abs(runner.player.y-0.07f)<0.001f && runner.stamina>90,"landing and recovery");
    Game saved; check(saved.restore(runner.serialize()) && saved.stamina==runner.stamina &&
                      saved.credits==runner.credits,"progress persistence");
    World interiors; interiors.update({8,0,8});
    Vec3 entrance{}; bool foundEntrance=false;
    for(const auto& chunk:interiors.chunks()) for(Vec3 e:chunk.second.entrances)
        if(!interiors.blocked(e.x,e.z,0.32f)) { entrance=e; foundEntrance=true; break; }
    check(foundEntrance,"building entrance");
    Game visitor; visitor.player=entrance;
    check(visitor.canEnterBuilding(interiors) && visitor.enterBuilding(interiors) && visitor.indoors,
          "enter building");
    check(visitor.work() && !visitor.work() && visitor.credits==575,"job cooldown");
    check(visitor.buySupplies() && visitor.credits==550,"purchase supplies");
    Game indoorSave;
    check(indoorSave.restore(visitor.serialize()) && indoorSave.indoors,"interior persistence");
    check(visitor.enterBuilding(interiors) && !visitor.indoors &&
          std::abs(visitor.player.x-entrance.x)<0.001f,"exit building");
    std::cout<<"Core tests passed\n";
}
