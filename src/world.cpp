#include "desi/world.hpp"
#include <cstdint>
#include <sstream>

namespace desi {
int World::chunkIndex(float coordinate) { return static_cast<int>(std::floor(coordinate/chunkSize)); }
static uint32_t hashCell(int x,int z) {
    uint32_t h=static_cast<uint32_t>(x)*0x9e3779b9u ^ static_cast<uint32_t>(z)*0x85ebca6bu;
    h ^= h>>16; h*=0x7feb352du; h^=h>>15; h*=0x846ca68bu; return h^(h>>16);
}
District World::districtAt(int x,int z) const {
    auto cell=districts_.find({x,z});
    if(cell!=districts_.end()) return cell->second;
    int band=((x%8)+8)%8;
    if(band==0 && ((z%4)+4)%4==3) return District::Residential;
    if(band==2 || band==5 || band==6) return District::Residential;
    if(band==3) return District::River;
    if(band==4) return District::Park;
    if(band==7) return District::Industrial;
    return District::Commercial;
}
bool World::loadPhase(const std::string& text,std::string& error) {
    std::istringstream in(text); std::string key; int version,phase,ox,oz,w,h;
    auto fail=[&]() { error="Invalid or overlapping map phase"; return false; };
    if(!(in>>key>>version) || key!="DESI_MAP" || version!=1 ||
       !(in>>key>>phase) || key!="phase" || phase<1 || phases_.count(phase) ||
       !(in>>key>>ox>>oz) || key!="origin" || ox< -10000 || ox>10000 || oz< -10000 || oz>10000 ||
       !(in>>key>>w>>h) || key!="size" || w<1 || h<1 || w>128 || h>128 ||
       !(in>>key) || key!="cells") return fail();
    std::map<std::pair<int,int>,District> cells;
    for(int z=0;z<h;++z) {
        std::string row; if(!(in>>row) || static_cast<int>(row.size())!=w) return fail();
        for(int x=0;x<w;++x) {
            District d;
            switch(row[x]) {
                case 'C': d=District::Commercial; break;
                case 'R': d=District::Residential; break;
                case 'I': d=District::Industrial; break;
                case 'P': d=District::Park; break;
                case 'W': d=District::River; break;
                default: return fail();
            }
            std::pair<int,int> position={ox+x,oz+z};
            if(districts_.count(position)) return fail();
            cells.emplace(position,d);
        }
    }
    in>>std::ws; if(!in.eof()) return fail();
    districts_.insert(cells.begin(),cells.end()); phases_.insert(phase); chunks_.clear();
    error.clear(); return true;
}
Chunk World::generate(int x,int z) const {
    Chunk c; c.district=districtAt(x,z); float ox=x*chunkSize, oz=z*chunkSize;
    auto box=[&](Vec3 p,Vec3 s,Vec3 tint,Material m,bool shadow=true) {
        c.boxes.push_back({{ox+p.x,p.y,oz+p.z},s,tint,m,shadow});
    };
    auto model=[&](Vec3 p,Vec3 s,MeshKind kind,float yaw=0) {
        box(p,s,{1,1,1},Material::Solid);
        c.boxes.back().mesh=kind; c.boxes.back().yaw=yaw;
    };
    auto wall=[&](float x,float z,float w,float d) {
        c.walls.push_back({ox+x-w/2,ox+x+w/2,oz+z-d/2,oz+z+d/2});
    };
    const Vec3 white={1,1,1}, curb={0.66f,0.65f,0.59f};
    box({16,-0.22f,16},{32,0.4f,32},white,Material::Ground,false);
    // Roads meet at the south-west corner of every cell.
    box({16,0.005f,0},{32,0.035f,7},white,Material::Road,false);
    box({0,0.008f,16},{7,0.035f,32},white,Material::Road,false);
    box({17.8f,0.04f,5.1f},{27.5f,0.10f,2.8f},curb,Material::Concrete,false);
    box({5.1f,0.04f,18},{2.8f,0.10f,27},curb,Material::Concrete,false);
    for(int i=0;i<4;++i) {
        float p=7.0f+i*6.0f;
        box({p,0.04f,0},{2.8f,0.012f,0.12f},{0.96f,0.78f,0.28f},Material::Solid,false);
        box({0,0.045f,p},{0.12f,0.012f,2.8f},{0.96f,0.78f,0.28f},Material::Solid,false);
    }
    uint32_t h=hashCell(x,z);
    float width=10.0f+static_cast<float>(h%4), depth=10.0f+static_cast<float>((h>>4)%4);
    float height=6.0f+static_cast<float>((h>>8)%7)*1.8f;
    float bx=19.0f, bz=19.0f;
    Vec3 colors[]={{0.88f,0.72f,0.51f},{0.68f,0.80f,0.80f},{0.83f,0.64f,0.53f},{0.76f,0.78f,0.65f}};
    if(c.district==District::Residential) {
        for(int i=0;i<2;++i) {
            float hz=i?24.3f:13.2f;
            MeshKind kind=static_cast<MeshKind>(static_cast<unsigned>(MeshKind::HouseA)+(h+i)%3);
            model({19,2.575f,hz},{9.2f,5.15f,8.5f},kind);
            wall(19,hz,9.2f,8.5f);
        }
    } else if(c.district==District::Park) {
        for(float tx:{11.5f,19.0f,26.5f}) for(float tz:{11.0f,22.5f}) {
            model({tx,2.25f,tz},{3.4f,4.5f,3.4f},MeshKind::Tree);
            wall(tx,tz,0.4f,0.4f);
        }
        box({19,0.035f,16.8f},{22,0.07f,2.0f},curb,Material::Concrete,false);
    } else if(c.district==District::River) {
        box({18.5f,0.008f,16},{21,0.035f,25},{0.65f,0.90f,1},Material::Glass,false);
        wall(18.5f,16,21,25);
        box({7.7f,0.05f,16},{0.65f,0.10f,25},curb,Material::Concrete,false);
        box({29.3f,0.05f,16},{0.65f,0.10f,25},curb,Material::Concrete,false);
    } else {
        if(c.district==District::Industrial) { height=5.5f; width=15; depth=12; }
        box({bx,height/2,bz},{width,height,depth},colors[(h>>16)%4],Material::Facade);
        box({bx,height+0.17f,bz},{width+0.55f,0.34f,depth+0.55f},curb,Material::Concrete);
        box({bx,height+0.72f,bz},{width*0.38f,0.8f,depth*0.4f},{0.55f,0.58f,0.55f},Material::Concrete);
        wall(bx,bz,width,depth);
    }
    // Street lamps use the same instanced mesh as the buildings.
    box({7.2f,2.1f,8.0f},{0.14f,4.2f,0.14f},{0.19f,0.22f,0.23f},Material::Solid);
    box({6.8f,4.15f,8.0f},{0.95f,0.18f,0.34f},{0.95f,0.85f,0.55f},Material::Solid);
    for(float p:{10.0f,13.0f,16.0f}) {
        box({p,0.53f,5.5f},{0.28f,0.90f,0.28f},{0.82f,0.65f,0.30f},Material::Solid);
        c.boxes.back().mesh=MeshKind::Bollard;
    }
    // Parked vehicles have original bodywork, glazing, lights and wheels.
    MeshKind car=static_cast<MeshKind>(static_cast<unsigned>(MeshKind::CarA)+h%3);
    if(x!=0 || z!=0) {
        model({20,0.74f,2.2f},{2.15f,1.48f,4.0f},car,-pi/2);
        wall(20,2.2f,4.0f,2.15f);
    }
    MeshKind other=static_cast<MeshKind>(static_cast<unsigned>(MeshKind::CarA)+(h+1)%3);
    model({2.2f,0.74f,22},{2.15f,1.48f,4.0f},other);
    wall(2.2f,22,2.15f,4.0f);
    return c;
}
void World::update(Vec3 p) {
    int cx=chunkIndex(p.x), cz=chunkIndex(p.z);
    for(auto it=chunks_.begin();it!=chunks_.end();) {
        if(std::abs(it->first.first-cx)>2 || std::abs(it->first.second-cz)>2) it=chunks_.erase(it);
        else ++it;
    }
    for(int x=cx-2;x<=cx+2;++x) for(int z=cz-2;z<=cz+2;++z)
        if(!chunks_.count({x,z})) chunks_.emplace(std::make_pair(x,z),generate(x,z));
}
bool World::blocked(float x,float z,float r) const {
    for(const auto& entry:chunks_) for(const auto& b:entry.second.walls) {
        float qx=std::clamp(x,b.minX,b.maxX), qz=std::clamp(z,b.minZ,b.maxZ);
        float dx=x-qx,dz=z-qz;
        if(dx*dx+dz*dz<r*r) return true;
    }
    return false;
}
Vec3 World::move(Vec3 p,Vec3 delta,float r) const {
    // Substeps prevent crossing thin walls during long frames.
    int steps=std::max(1,static_cast<int>(std::ceil(std::sqrt(delta.x*delta.x+delta.z*delta.z)/0.2f)));
    for(int i=0;i<steps;++i) {
        float x=p.x+delta.x/steps; if(!blocked(x,p.z,r)) p.x=x;
        float z=p.z+delta.z/steps; if(!blocked(p.x,z,r)) p.z=z;
    }
    return p;
}
std::vector<Box> World::actors(float seconds) const {
    std::vector<Box> result; result.reserve(chunks_.size()*2);
    for(const auto& entry:chunks_) {
        int x=entry.first.first,z=entry.first.second; uint32_t h=hashCell(x,z);
        float ox=x*chunkSize,oz=z*chunkSize;
        for(int i=0;i<2;++i) {
            float seed=static_cast<float>((h>>(i*8))%100)*0.0628f;
            float t=seconds*0.14f+seed, wave=std::sin(t), direction=std::cos(t);
            Vec3 p; float yaw;
            if(i==0) {
                p={ox+5.1f,1.05f,oz+18+wave*9};
                yaw=direction>0?pi:0;
            } else {
                p={ox+18+wave*8,1.05f,oz+5.1f};
                yaw=direction>0?-pi/2:pi/2;
            }
            MeshKind kind=static_cast<MeshKind>(static_cast<unsigned>(MeshKind::NpcA)+((h>>(i*4))%4));
            float scale=0.94f+static_cast<float>((h>>(i*6+3))%9)*0.012f;
            result.push_back({p,{0.94f*scale,1.91f*scale,0.52f*scale},{1,1,1},
                              Material::Solid,true,kind,yaw,seconds*8+seed,std::abs(direction)});
        }
    }
    return result;
}
}
