#include "desi/world.hpp"
#include "desi/mesh.hpp"
#include <cmath>
#include <iostream>
#include <cstdlib>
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
    std::cout<<"Core tests passed\n";
}
