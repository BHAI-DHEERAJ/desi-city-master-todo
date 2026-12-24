#include "desi/world.hpp"
#include "desi/mesh.hpp"
#include "desi/model_catalog.hpp"
#include "desi/game.hpp"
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
    for(size_t i=2;i<modelPaths.size();++i) {
        std::string name=modelPaths[i];
        std::ifstream input(std::string(DESI_SOURCE_DIR)+"/"+name);
        check(input.good(),"missing model");
        std::string obj((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
        check(loadObj(obj,mesh,error),"model parse failed");
        bool colored=false,animated=false;
        for(const auto& v:mesh.vertices) {
            colored=colored || v.color[0]<0.99f || v.color[1]<0.99f || v.color[2]<0.99f;
            animated=animated || v.joint>0;
        }
        check(colored,"missing vertex colors");
        if(name.find("characters/")!=std::string::npos)
            check(animated,"missing joint assignments");
    }
    w.update({0,0,0});
    check(w.districtAt(3,0)==District::River && w.districtAt(4,0)==District::Park,"districts");
    check(w.actors(1).size()==50,"population");
    World mapped;
    for(const char* file:{"phase_01.map","phase_02.map","phase_03.map"}) {
        std::ifstream input(std::string(DESI_SOURCE_DIR)+"/maps/phases/"+file);
        check(input.good(),"missing map phase");
        std::string data((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
        check(mapped.loadPhase(data,error),"map phase parse");
    }
    check(mapped.districtAt(0,-1)==District::Residential && mapped.districtAt(3,0)==District::River,
          "map phase placement");
    check(!mapped.loadPhase("DESI_MAP 1 phase 4 origin 0 0 size 1 1 cells C",error),"overlap rejected");
    check(!mapped.loadPhase("DESI_MAP 1 phase 4 origin 20 20 size 2 1 cells C?",error),"bad cell rejected");
    mapped.update({8,0,8});
    Game game; game.player={12,0.07f,5.2f};
    check(game.canInteract() && game.interact(mapped) && game.driving,"vehicle entry");
    Vec3 start=game.vehicle.position;
    for(int i=0;i<20;++i) game.update(mapped,0.05f,0,-1,0);
    check(game.vehicle.position.x>start.x+2 && game.vehicle.speed>0,"vehicle acceleration");
    check(!game.canInteract(),"cannot exit at speed");
    Game restored; check(restored.restore(game.serialize()) && restored.driving &&
          std::abs(restored.vehicle.position.x-game.vehicle.position.x)<0.001f,"save round trip");
    check(!restored.restore("DESI1 0 0"),"truncated save rejected");
    game.vehicle.speed=0; check(game.interact(mapped) && !game.driving,"vehicle exit");
    std::cout<<"Core tests passed\n";
}
