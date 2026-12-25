#include "desi/world.hpp"
#include "desi/crowd_catalog.hpp"
#include "desi/traffic_catalog.hpp"
#include <cstdint>
#include <sstream>

namespace desi {
int World::chunkIndex(float coordinate) { return static_cast<int>(std::floor(coordinate/chunkSize)); }
static uint32_t hashCell(int x,int z) {
    uint32_t h=static_cast<uint32_t>(x)*0x9e3779b9u ^ static_cast<uint32_t>(z)*0x85ebca6bu;
    h ^= h>>16; h*=0x7feb352du; h^=h>>15; h*=0x846ca68bu; return h^(h>>16);
}
static uint64_t parkedId(int x,int z,unsigned slot) {
    return (uint64_t{1}<<63) | (uint64_t(static_cast<uint32_t>(x)&0x7fffffff)<<32) |
           (uint64_t(static_cast<uint32_t>(z)&0xffffff)<<8) | slot;
}
bool World::inCity(int x,int z) const {
    return inMiami(x,z) || (x>=cityMinX_ && x<=cityMaxX_ && z>=cityMinZ_ && z<=cityMaxZ_);
}
District World::districtAt(int x,int z) const {
    if(inCity(x,z)) return waterCells_.count({x,z})?District::River:District::Commercial;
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
    if(!(in>>key>>version) || key!="DESI_MAP" || (version!=1 && version!=2) ||
       !(in>>key>>phase) || key!="phase" || phase<1 || phases_.count(phase) ||
       !(in>>key>>ox>>oz) || key!="origin" || ox< -10000 || ox>10000 || oz< -10000 || oz>10000 ||
       !(in>>key>>w>>h) || key!="size" || w<1 || h<1 || w>128 || h>128 ||
       !(in>>key) || (version==1 && key!="cells") || (version==2 && key!="fill")) return fail();
    std::map<std::pair<int,int>,District> cells;
    auto district=[](char symbol,District& d) {
        switch(symbol) {
            case 'C': d=District::Commercial; break;
            case 'R': d=District::Residential; break;
            case 'I': d=District::Industrial; break;
            case 'P': d=District::Park; break;
            case 'W': d=District::River; break;
            case 'D': d=District::Desert; break;
            case 'F': d=District::Forest; break;
            case 'N': d=District::NeonCity; break;
            case 'V': d=District::Village; break;
            case 'B': d=District::Base; break;
            case 'S': d=District::CoastCity; break;
            case 'A': d=District::CoastWater; break;
            default: return false;
        }
        return true;
    };
    if(version==1) for(int z=0;z<h;++z) {
        std::string row; if(!(in>>row) || static_cast<int>(row.size())!=w) return fail();
        for(int x=0;x<w;++x) {
            District d;
            if(!district(row[x],d)) return fail();
            std::pair<int,int> position={ox+x,oz+z};
            if(districts_.count(position)) return fail();
            cells.emplace(position,d);
        }
    } else {
        char symbol; District base;
        if(!(in>>symbol) || !district(symbol,base)) return fail();
        for(int z=0;z<h;++z) for(int x=0;x<w;++x) {
            if(districts_.count({ox+x,oz+z})) return fail();
            cells[{ox+x,oz+z}]=base;
        }
        while(in>>key) {
            int x,z,pw,ph; District d;
            if(key!="patch" || !(in>>x>>z>>pw>>ph>>symbol) || !district(symbol,d) ||
               x<0 || z<0 || pw<1 || ph<1 || x+pw>w || z+ph>h) return fail();
            for(int j=z;j<z+ph;++j) for(int i=x;i<x+pw;++i) cells[{ox+i,oz+j}]=d;
        }
    }
    in>>std::ws; if(!in.eof()) return fail();
    districts_.insert(cells.begin(),cells.end()); phases_.insert(phase); chunks_.clear();
    error.clear(); return true;
}
bool World::loadCity(const std::string& text,std::string& error) {
    std::istringstream in(text); std::string key; int version,x0,z0,x1,z1;
    auto fail=[&]() { error="Invalid city features"; return false; };
    if(!(in>>key>>version) || key!="DESI_CITY" || version!=1 ||
       !(in>>key>>x0>>z0>>x1>>z1) || key!="bounds" || x0>x1 || z0>z1 ||
       x0< -10000 || x1>10000 || z0< -10000 || z1>10000 || x1-x0>512 || z1-z0>512) return fail();
    std::map<std::pair<int,int>,std::vector<CityFeature>> features;
    std::set<std::pair<int,int>> water;
    while(in>>key) {
        if(key=="watercell") {
            int x,z; if(!(in>>x>>z) || x<x0 || x>x1 || z<z0 || z>z1) return fail();
            water.insert({x,z}); continue;
        }
        CityFeature f{};
        if(key=="road") f.kind=CityFeature::Kind::Road;
        else if(key=="bridge") f.kind=CityFeature::Kind::Bridge;
        else if(key=="building") f.kind=CityFeature::Kind::Building;
        else if(key=="park") f.kind=CityFeature::Kind::Park;
        else if(key=="water") f.kind=CityFeature::Kind::Water;
        else if(key=="crosswalk") f.kind=CityFeature::Kind::Crosswalk;
        else return fail();
        if(!(in>>f.x>>f.z>>f.width>>f.depth>>f.height>>f.yaw) ||
           !std::isfinite(f.x) || !std::isfinite(f.z) || !std::isfinite(f.width) ||
           !std::isfinite(f.depth) || !std::isfinite(f.height) || !std::isfinite(f.yaw) ||
           f.width<=0 || f.depth<=0 || f.width>10000 || f.depth>10000 || f.height<0 || f.height>100) return fail();
        int x=chunkIndex(f.x),z=chunkIndex(f.z);
        if(x<x0 || x>x1 || z<z0 || z>z1) return fail();
        features[{x,z}].push_back(f);
    }
    if(!in.eof()) return fail();
    cityMinX_=x0; cityMinZ_=z0; cityMaxX_=x1; cityMaxZ_=z1;
    cityFeatures_=std::move(features); waterCells_=std::move(water); chunks_.clear(); error.clear(); return true;
}
bool World::loadTraffic(const std::string& text,std::string& error) {
    auto fail=[&]() { error="Invalid traffic routes"; return false; };
    std::istringstream in(text); std::string key; int version;
    if(!(in>>key>>version) || key!="DESI_TRAFFIC" || version!=1) return fail();
    std::vector<TrafficRoute> routes;
    std::map<std::pair<int,int>,std::set<size_t>> cells;
    while(in>>key) {
        TrafficRoute route; size_t count;
        if(key!="route" || !(in>>route.id>>route.width>>count) || count<2 || count>10000 ||
           !std::isfinite(route.width) || route.width<2 || route.width>32 || routes.size()>10000) return fail();
        for(size_t i=0;i<count;++i) {
            float x,z;
            if(!(in>>x>>z) || !std::isfinite(x) || !std::isfinite(z) || std::abs(x)>100000 || std::abs(z)>100000)
                return fail();
            Vec3 p={x,0,z};
            if(route.points.empty()) { route.points.push_back(p); route.distance.push_back(0); continue; }
            Vec3 d=p-route.points.back(); float len=std::sqrt(dot(d,d));
            if(len<0.01f) continue;
            float total=route.distance.back()+len;
            int steps=std::max(1,static_cast<int>(std::ceil(len/16)));
            for(int j=0;j<=steps;++j) {
                Vec3 q=route.points.back()+d*(static_cast<float>(j)/steps);
                cells[{chunkIndex(q.x),chunkIndex(q.z)}].insert(routes.size());
            }
            route.points.push_back(p); route.distance.push_back(total);
        }
        if(route.points.size()<2 || route.distance.back()<1) return fail();
        routes.push_back(std::move(route));
    }
    if(!in.eof() || routes.empty()) return fail();
    routes_=std::move(routes); routeCells_=std::move(cells); error.clear(); return true;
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
    auto door=[&](float x,float z) { c.entrances.push_back({ox+x,0.07f,oz+z}); };
    // A reusable interior, reached through street entrances.
    if(x==1500 && z==1500) {
        box({16,-0.12f,16},{20,0.30f,20},{0.78f,0.72f,0.61f},Material::Concrete,false);
        for(float side:{7.0f,25.0f}) {
            box({side,1.8f,16},{0.36f,3.6f,18.4f},{0.76f,0.70f,0.60f},Material::Facade);
            wall(side,16,0.36f,18.4f);
            box({16,1.8f,side},{18.4f,3.6f,0.36f},{0.76f,0.70f,0.60f},Material::Facade);
            wall(16,side,18.4f,0.36f);
        }
        box({16,3.7f,16},{18.4f,0.22f,18.4f},{0.85f,0.82f,0.74f},Material::Concrete);
        box({16,3.53f,16},{3.5f,0.07f,1.1f},{1.0f,0.86f,0.64f},Material::Emissive,false);
        box({16,0.55f,10},{7.0f,1.1f,1.4f},{0.53f,0.37f,0.24f},Material::Concrete);
        box({16,1.13f,10},{7.3f,0.14f,1.6f},{0.72f,0.65f,0.53f},Material::Concrete);
        wall(16,10,7.3f,1.6f);
        for(float zt:{13.0f,17.0f}) {
            box({10,0.6f,zt},{1.5f,1.2f,2.8f},{0.55f,0.43f,0.30f},Material::Concrete);
            wall(10,zt,1.5f,2.8f);
        }
        return c;
    }
    if(inCity(x,z)) {
        auto cityBox=[&](Vec3 p,Vec3 size,Vec3 tint,Material mat,bool shadow,float yaw=0) {
            c.boxes.push_back({p,size,tint,mat,shadow,MeshKind::Box,yaw});
        };
        bool sea=waterCells_.count({x,z})!=0;
        cityBox({ox+16,sea?-0.55f:-0.22f,oz+16},{32,sea?0.5f:0.4f,32},
                sea?Vec3{0.40f,0.75f,0.86f}:Vec3{0.73f,0.72f,0.67f},
                sea?Material::Glass:Material::Concrete,false);
        auto found=cityFeatures_.find({x,z});
        if(found==cityFeatures_.end()) return c;
        for(const auto& f:found->second) {
            float co=std::cos(f.yaw),si=std::sin(f.yaw);
            auto at=[&](float dx,float y,float dz) { return Vec3{f.x+co*dx+si*dz,y,f.z-si*dx+co*dz}; };
            if(f.kind==CityFeature::Kind::Road || f.kind==CityFeature::Kind::Bridge) {
                bool bridge=f.kind==CityFeature::Kind::Bridge;
                cityBox(at(0,bridge?0.015f:0.005f,0),{f.width,0.10f,f.depth},{1,1,1},Material::Road,false,f.yaw);
                if(f.width>=5.5f && f.depth>=3) {
                    // Keep curb sections clear of intersecting streets.
                    int sections=std::max(1,static_cast<int>(std::ceil(f.depth/4)));
                    float length=f.depth/sections;
                    if(!bridge) for(float side:{-1.0f,1.0f}) for(int j=0;j<sections;++j) {
                        float along=-f.depth/2+(j+0.5f)*length;
                        Vec3 p=at(side*(f.width/2+0.52f),0.035f,along);
                        bool junction=false;
                        int cx=chunkIndex(p.x),cz=chunkIndex(p.z);
                        for(int ix=cx-1;ix<=cx+1 && !junction;++ix) for(int iz=cz-1;iz<=cz+1 && !junction;++iz) {
                            auto near=cityFeatures_.find({ix,iz}); if(near==cityFeatures_.end()) continue;
                            for(const auto& other:near->second) {
                                if(other.kind!=CityFeature::Kind::Road && other.kind!=CityFeature::Kind::Bridge) continue;
                                if(std::abs(std::sin(other.yaw-f.yaw))<0.5f) continue;
                                float dx=p.x-other.x,dz=p.z-other.z,c=std::cos(other.yaw),s=std::sin(other.yaw);
                                if(std::abs(c*dx-s*dz)<other.width/2+0.8f &&
                                   std::abs(s*dx+c*dz)<other.depth/2+1.0f) { junction=true; break; }
                            }
                        }
                        if(!junction) cityBox(p,{1.04f,0.13f,length}, {0.76f,0.74f,0.67f},
                                              Material::Concrete,false,f.yaw);
                    }
                    if(f.width>=7 && f.depth>=5) {
                        int marks=std::max(1,static_cast<int>(f.depth/6));
                        for(int j=0;j<marks;++j) {
                            float along=-f.depth/2+(j+0.5f)*f.depth/marks;
                            cityBox(at(0,0.064f,along),{0.12f,0.012f,std::min(2.5f,f.depth*0.45f)},
                                    {0.91f,0.81f,0.48f},Material::Solid,false,f.yaw);
                        }
                    }
                }
                if(bridge) for(float side:{-1.0f,1.0f}) {
                    cityBox(at(side*(f.width/2-0.12f),0.49f,0),{0.20f,0.85f,f.depth},
                            {0.72f,0.72f,0.67f},Material::Concrete,true,f.yaw);
                }
            } else if(f.kind==CityFeature::Kind::Crosswalk) {
                for(int stripe=0;stripe<6;++stripe)
                    cityBox(at((stripe-2.5f)*f.width/6,0.072f,0),{f.width/10,0.012f,f.depth},
                            {0.89f,0.88f,0.79f},Material::Solid,false,f.yaw);
            } else if(f.kind==CityFeature::Kind::Building) {
                uint32_t hash=hashCell(static_cast<int>(f.x),static_cast<int>(f.z));
                const Vec3 colors[]={{0.82f,0.74f,0.61f},{0.74f,0.78f,0.76f},{0.84f,0.68f,0.57f},{0.69f,0.72f,0.77f}};
                cityBox(at(0,f.height/2,0),{f.width,f.height,f.depth},colors[hash%4],Material::Facade,true,f.yaw);
                cityBox(at(0,f.height+0.12f,0),{f.width+0.18f,0.24f,f.depth+0.18f},
                        {0.58f,0.59f,0.57f},Material::Concrete,true,f.yaw);
                float ex=(std::abs(co)*f.width+std::abs(si)*f.depth)/2;
                float ez=(std::abs(si)*f.width+std::abs(co)*f.depth)/2;
                c.walls.push_back({f.x-ex,f.x+ex,f.z-ez,f.z+ez});
                c.entrances.push_back(at(0,0.07f,-f.depth/2-0.9f));
            } else if(f.kind==CityFeature::Kind::Water) {
                cityBox(at(0,0.002f,0),{f.width,0.025f,f.depth},{0.44f,0.78f,0.90f},Material::Glass,false,f.yaw);
            } else if(f.kind==CityFeature::Kind::Park) {
                cityBox(at(0,0.01f,0),{f.width,0.05f,f.depth},{0.60f,0.82f,0.48f},Material::Ground,false,f.yaw);
                int nx=std::min(5,static_cast<int>(f.width/7)), nz=std::min(5,static_cast<int>(f.depth/7));
                for(int a=0;a<nx;++a) for(int b=0;b<nz;++b) {
                    Vec3 p=at((a+0.5f)*f.width/nx-f.width/2,2.25f,(b+0.5f)*f.depth/nz-f.depth/2);
                    c.boxes.push_back({p,{3.4f,4.5f,3.4f},{1,1,1},Material::Solid,true,MeshKind::Tree});
                }
            }
        }
        // Park a vehicle beside selected street segments when the footprint is clear.
        uint32_t seed=hashCell(x,z);
        if(seed%3==0) for(const auto& f:found->second) {
            if(f.kind!=CityFeature::Kind::Road || f.width<5.0f || f.depth<7.0f) continue;
            float side=(seed&1?1.0f:-1.0f)*(f.width/2-1.05f);
            Vec3 p={f.x+std::cos(f.yaw)*side,0.74f,f.z-std::sin(f.yaw)*side};
            bool clear=true;
            for(const auto& b:c.walls) {
                float qx=std::clamp(p.x,b.minX,b.maxX),qz=std::clamp(p.z,b.minZ,b.maxZ);
                if((p.x-qx)*(p.x-qx)+(p.z-qz)*(p.z-qz)<4.8f) { clear=false; break; }
            }
            if(!clear) continue;
            MeshKind kind=trafficModels[(seed>>5)%trafficModels.size()];
            p.y=isBike(kind)?0.65f:0.74f;
            c.boxes.push_back({p,vehicleSize(kind),trafficPaints[(seed>>9)%trafficPaints.size()],
                               Material::Solid,true,kind,f.yaw,0,0,Pose::Idle,0,false,parkedId(x,z,20)});
            break;
        }
        return c;
    }
    const Vec3 white={1,1,1}, curb={0.66f,0.65f,0.59f};
    if(c.district==District::CoastWater) {
        box({16,-0.28f,16},{32,0.45f,32},{0.45f,0.82f,0.91f},Material::Glass,false);
        if(z==-22 || z==-6) {
            box({16,0.005f,0},{32,0.10f,7},white,Material::Road,false);
            for(float side:{-3.4f,3.4f}) {
                box({16,0.40f,side},{32,0.70f,0.22f},curb,Material::Concrete);
            }
        }
        return c;
    }
    if(c.district==District::CoastCity) {
        uint32_t h=hashCell(x,z);
        box({16,-0.22f,16},{32,0.4f,32},{0.77f,0.75f,0.68f},Material::Concrete,false);
        box({16,0.005f,0},{32,0.06f,7},white,Material::Road,false);
        box({0,0.008f,16},{7,0.06f,32},white,Material::Road,false);
        box({17,0.035f,5.2f},{28,0.10f,2.9f},curb,Material::Concrete,false);
        box({5.2f,0.035f,18},{2.9f,0.10f,26},curb,Material::Concrete,false);
        for(float q:{8.0f,14.0f,20.0f,26.0f}) {
            box({q,0.042f,0},{2.6f,0.012f,0.12f},{0.95f,0.84f,0.48f},Material::Solid,false);
            box({0,0.045f,q},{0.12f,0.012f,2.6f},{0.95f,0.84f,0.48f},Material::Solid,false);
        }
        for(int i=0;i<5;++i)
            box({6.0f+i*0.75f,0.046f,0},{0.40f,0.012f,5.4f},{0.90f,0.89f,0.79f},Material::Solid,false);
        const Vec3 colors[]={{0.92f,0.69f,0.60f},{0.64f,0.81f,0.79f},
                             {0.88f,0.77f,0.55f},{0.76f,0.70f,0.86f}};
        float height=6.0f+static_cast<float>(h%4)*2.7f;
        float width=10.0f+static_cast<float>((h>>4)%3);
        box({19,height/2,19},{width,height,10},colors[(h>>8)%4],Material::Facade);
        wall(19,19,width,10);
        door(19,13.1f);
        box({19,height+0.16f,19},{width+0.6f,0.32f,10.6f},curb,Material::Concrete);
        box({20,height+0.62f,20},{3.2f,0.9f,2.7f},colors[(h>>8)%4],Material::Concrete);
        for(float y=3.0f;y<height-0.5f;y+=2.7f) {
            box({19,y,13.7f},{width+0.2f,0.16f,1.25f},curb,Material::Concrete);
            box({19,y+0.58f,13.15f},{width,0.08f,0.08f},{0.36f,0.40f,0.40f},Material::Solid);
        }
        box({19,1.25f,13.94f},{width*0.76f,2.1f,0.10f},{0.7f,0.88f,0.94f},Material::Glass,false);
        box({19,2.5f,13.2f},{width*0.84f,0.16f,1.6f},colors[(h>>12)%4],Material::Solid);
        for(float tz:{12.0f,25.0f}) {
            box({8.4f,1.65f,tz},{0.28f,3.3f,0.28f},{0.47f,0.34f,0.22f},Material::Solid);
            for(int j=0;j<6;++j) {
                float a=j*pi/3;
                box({8.4f+std::sin(a)*0.85f,3.3f,tz+std::cos(a)*0.85f},
                    {0.53f,0.23f,2.1f},{0.36f,0.63f,0.29f},Material::Ground);
                c.boxes.back().yaw=a;
            }
            wall(8.4f,tz,0.35f,0.35f);
        }
        MeshKind kind=trafficModels[(h>>10)%trafficModels.size()];
        model({21,isBike(kind)?0.65f:0.74f,2.1f},vehicleSize(kind),kind,-pi/2);
        c.boxes.back().vehicleId=parkedId(x,z,10);
        return c;
    }
    if(c.district==District::Desert || c.district==District::Forest) {
        uint32_t seed=hashCell(x,z);
        bool desert=c.district==District::Desert;
        box({16,-0.22f,16},{32,0.4f,32},desert?Vec3{0.76f,0.57f,0.32f}:Vec3{0.22f,0.35f,0.17f},Material::Solid,false);
        for(int i=0;i<9;++i) {
            float tx=5.0f+(i%3)*10.5f+static_cast<float>((seed>>(i*3%24))%5)*0.38f;
            float tz=5.0f+(i/3)*10.5f+static_cast<float>((seed>>(i*2%24))%5)*0.38f;
            if(desert) {
                model({tx,0.40f,tz},{9.0f,0.8f,8.0f},MeshKind::Dune,static_cast<float>((seed>>(i*3%24))%6)*pi/6);
            } else {
                float scale=0.75f+static_cast<float>((seed>>(i*3%24))%6)*0.07f;
                model({tx,2.25f*scale,tz},{3.4f*scale,4.5f*scale,3.4f*scale},MeshKind::Tree);
                wall(tx,tz,0.45f,0.45f);
            }
        }
        return c;
    }
    if(c.district==District::Village || c.district==District::NeonCity || c.district==District::Base) {
        bool neon=c.district==District::NeonCity, base=c.district==District::Base;
        box({16,-0.22f,16},{32,0.4f,32},neon?Vec3{0.10f,0.13f,0.20f}:Vec3{0.55f,0.55f,0.37f},Material::Solid,false);
        box({16,0.01f,0},{32,0.06f,5},white,Material::Road,false);
        box({0,0.01f,16},{5,0.06f,32},white,Material::Road,false);
        if(neon) {
            uint32_t h=hashCell(x,z); float height=13.0f+static_cast<float>(h%7)*3.0f;
            Vec3 glow=(h%2)?Vec3{0.10f,0.84f,1.0f}:Vec3{1.0f,0.12f,0.58f};
            box({19,height/2,19},{13,height,13},{0.19f,0.24f,0.32f},Material::Facade);
            box({19,height+0.2f,19},{13.5f,0.4f,13.5f},{0.24f,0.29f,0.36f},Material::Concrete);
            for(float y=2;y<height;y+=3.0f) {
                box({19,y,12.46f},{12.8f,0.17f,0.12f},glow,Material::Emissive,false);
                box({12.46f,y,19},{0.12f,0.17f,12.8f},glow,Material::Emissive,false);
            }
            wall(19,19,13,13);
            door(19,11.6f);
        } else if(base) {
            box({19,0.02f,19},{22,0.08f,22},curb,Material::Concrete,false);
            box({19,3.5f,22},{17,7,11},{0.54f,0.58f,0.45f},Material::Facade);
            box({19,7.2f,22},{17.5f,0.4f,11.5f},{0.39f,0.43f,0.35f},Material::Concrete);
            wall(19,22,17,11);
            door(19,15.6f);
            model({19,2.575f,10},{9.2f,5.15f,8.5f},MeshKind::HouseB); wall(19,10,9.2f,8.5f);
            door(19,5.0f);
        } else {
            for(float hz:{13.0f,24.0f}) {
                model({19,2.575f,hz},{9.2f,5.15f,8.5f},hz<20?MeshKind::HouseA:MeshKind::HouseC);
                wall(19,hz,9.2f,8.5f);
                door(19,hz-5.2f);
            }
            model({9,2.25f,20},{3.4f,4.5f,3.4f},MeshKind::Tree); wall(9,20,0.4f,0.4f);
        }
        return c;
    }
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
            door(19,hz-5.2f);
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
        door(bx,bz-depth/2-0.9f);
    }
    // Street lamps use the same instanced mesh as the buildings.
    box({7.2f,2.1f,8.0f},{0.14f,4.2f,0.14f},{0.19f,0.22f,0.23f},Material::Solid);
    box({6.8f,4.15f,8.0f},{0.95f,0.18f,0.34f},{0.95f,0.85f,0.55f},Material::Solid);
    for(float p:{10.0f,13.0f,16.0f}) {
        box({p,0.53f,5.5f},{0.28f,0.90f,0.28f},{0.82f,0.65f,0.30f},Material::Solid);
        c.boxes.back().mesh=MeshKind::Bollard;
    }
    // Parked vehicles have original bodywork, glazing, lights and wheels.
    MeshKind car=static_cast<MeshKind>(static_cast<unsigned>(MeshKind::CarA)+h%5);
    if(x!=0 || z!=0) {
        model({20,0.74f,2.2f},{2.15f,1.48f,4.0f},car,-pi/2);
        c.boxes.back().vehicleId=parkedId(x,z,1);
    }
    MeshKind other=static_cast<MeshKind>(static_cast<unsigned>(MeshKind::CarA)+(h+1)%5);
    model({2.2f,0.74f,22},{2.15f,1.48f,4.0f},other);
    c.boxes.back().vehicleId=parkedId(x,z,2);
    model({7.4f,0.65f,24},{0.85f,1.30f,2.10f},MeshKind::Motorcycle);
    c.boxes.back().vehicleId=parkedId(x,z,3);
    model({8.3f,0.65f,25.9f},{0.85f,1.30f,2.10f},MeshKind::ScooterAlt);
    c.boxes.back().vehicleId=parkedId(x,z,4);
    return c;
}
void World::updateTiles(int cx,int cz) {
    constexpr int n=miamiCells/tileCells;
    auto needed=[&](int tx,int tz) {
        int x=miamiX+tx*tileCells,z=miamiZ+tz*tileCells;
        return cx+2>=x && cx-2<x+tileCells && cz+2>=z && cz-2<z+tileCells;
    };
    for(auto it=tileRoutes_.begin();it!=tileRoutes_.end();) {
        int tx=it->first.first,tz=it->first.second;
        if(needed(tx,tz)) { ++it; continue; }
        int x0=miamiX+tx*tileCells,z0=miamiZ+tz*tileCells;
        for(int x=x0;x<x0+tileCells;++x) for(int z=z0;z<z0+tileCells;++z) {
            cityFeatures_.erase({x,z}); waterCells_.erase({x,z});
        }
        it=tileRoutes_.erase(it);
    }
    if(!tileLoader_) return;
    for(int tx=0;tx<n;++tx) for(int tz=0;tz<n;++tz) {
        if(!needed(tx,tz) || tileRoutes_.count({tx,tz})) continue;
        std::string data=tileLoader_(tx,tz),error;
        data.erase(std::remove(data.begin(),data.end(),'\r'),data.end());
        size_t split=data.find("\ntraffic\n");
        std::string city=data.substr(0,split);
        World tile;
        if(!tile.loadCity(city,error)) continue;
        int x0=miamiX+tx*tileCells,z0=miamiZ+tz*tileCells;
        if(tile.cityMinX_!=x0 || tile.cityMinZ_!=z0 ||
           tile.cityMaxX_!=x0+tileCells-1 || tile.cityMaxZ_!=z0+tileCells-1) continue;
        if(split!=std::string::npos) {
            auto routes=data.substr(split+9);
            if(!routes.empty() && !tile.loadTraffic("DESI_TRAFFIC 1\n"+routes,error)) continue;
        }
        cityFeatures_.merge(tile.cityFeatures_); waterCells_.merge(tile.waterCells_);
        tileRoutes_.emplace(std::make_pair(tx,tz),std::move(tile.routes_));
    }
}
void World::update(Vec3 p) {
    int cx=chunkIndex(p.x), cz=chunkIndex(p.z);
    updateTiles(cx,cz);
    for(auto it=chunks_.begin();it!=chunks_.end();) {
        if(std::abs(it->first.first-cx)>2 || std::abs(it->first.second-cz)>2) it=chunks_.erase(it);
        else ++it;
    }
    for(int x=cx-2;x<=cx+2;++x) for(int z=cz-2;z<=cz+2;++z)
        if(!chunks_.count({x,z})) chunks_.emplace(std::make_pair(x,z),generate(x,z));
}
bool World::blocked(float x,float z,float r) const {
    int cx=chunkIndex(x),cz=chunkIndex(z);
    if(districtAt(cx,cz)==District::CoastWater) {
        bool bridge=(cx>=216 && cx<248) &&
            (std::abs(z+22*chunkSize)<3.5f-r || std::abs(z+6*chunkSize)<3.5f-r);
        if(!bridge) return true;
    }
    if(inCity(cx,cz) && waterCells_.count({cx,cz})) {
        bool onBridge=false;
        for(int a=cx-1;a<=cx+1;++a) for(int b=cz-1;b<=cz+1;++b) {
            auto found=cityFeatures_.find({a,b}); if(found==cityFeatures_.end()) continue;
            for(const auto& f:found->second) if(f.kind==CityFeature::Kind::Bridge) {
                float dx=x-f.x,dz=z-f.z,c=std::cos(f.yaw),s=std::sin(f.yaw);
                float localX=c*dx-s*dz,localZ=s*dx+c*dz;
                if(std::abs(localX)<f.width/2-r && std::abs(localZ)<f.depth/2+0.1f) onBridge=true;
            }
        }
        if(!onBridge) return true;
    }
    for(const auto& entry:chunks_) for(const auto& b:entry.second.walls) {
        float qx=std::clamp(x,b.minX,b.maxX), qz=std::clamp(z,b.minZ,b.maxZ);
        float dx=x-qx,dz=z-qz;
        if(dx*dx+dz*dz<r*r) return true;
    }
    return false;
}
bool World::nearbyEntrance(Vec3 p,Vec3& entrance) const {
    float best=2.5f*2.5f; bool found=false;
    for(const auto& chunk:chunks_) for(Vec3 e:chunk.second.entrances) {
        float dx=e.x-p.x,dz=e.z-p.z,d=dx*dx+dz*dz;
        if(d<best) { best=d; entrance=e; found=true; }
    }
    return found;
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
std::vector<Box> World::actors(float seconds,Vec3 focus,float radius) const {
    std::vector<Box> result; result.reserve(chunks_.size()*2);
    auto nearFocus=[&](Vec3 p) {
        float dx=p.x-focus.x,dz=p.z-focus.z;
        return radius<0 || dx*dx+dz*dz<=radius*radius;
    };
    auto person=[&](Vec3 p,float yaw,uint32_t seed,float phase,float movement,bool base) {
        if(!nearFocus(p)) return;
        unsigned index=seed%crowdNames.size();
        bool police=!base && seed%9==0;
        if(police) index=policeCrowd;
        else if(index==policeCrowd) index=(index+1)%crowdNames.size();
        float scale=0.92f+static_cast<float>((seed>>8)%13)*0.012f;
        Vec3 tint=crowdPalettes[(seed>>12)%crowdPalettes.size()];
        if(police) tint=crowdPalettes[0];
        MeshKind kind=base?MeshKind::NpcA:crowdKind(index);
        if(base) tint={0.63f,0.68f,0.46f};
        Pose pose=movement<=0.01f?Pose::Idle:
                  ((!police && seed%11==0)?Pose::Run:Pose::Walk);
        if(pose==Pose::Run) phase*=1.5f;
        if(pose==Pose::Idle) movement=0;
        result.push_back({p,{0.94f*scale,1.91f*scale,0.52f*scale},tint,
                          Material::Solid,true,kind,yaw,phase,movement,pose,0});
    };
    for(const auto& entry:chunks_) {
        int x=entry.first.first,z=entry.first.second; uint32_t h=hashCell(x,z);
        if(std::abs(x-1500)<=2 && std::abs(z-1500)<=2) continue;
        float ox=x*chunkSize,oz=z*chunkSize;
        if(radius>=0 && (std::abs(ox+16-focus.x)>radius+24 || std::abs(oz+16-focus.z)>radius+24)) continue;
        if(inCity(x,z)) {
            auto found=cityFeatures_.find({x,z});
            if(found==cityFeatures_.end()) continue;
            int count=0;
            for(const auto& f:found->second) {
                if(f.kind!=CityFeature::Kind::Road || f.depth<4 || f.width<5.5f || count>=4) continue;
                uint32_t seed=h+count++*937u;
                bool still=seed%7==0 && seed%9!=0;
                float extent=std::max(1.0f,f.depth*0.34f);
                float t=(still?0:seconds)*(seed%11==0?2.7f:1.5f)/extent+static_cast<float>(h%100)*0.06f+count*2;
                float side=(seed&1?1.0f:-1.0f)*(f.width/2+0.54f)+std::cos(t)*0.12f;
                float along=std::sin(t)*extent;
                float co=std::cos(f.yaw),si=std::sin(f.yaw);
                Vec3 p={f.x+co*side+si*along,1.05f,f.z-si*side+co*along};
                if(!nearFocus(p)) continue;
                if(blocked(p.x,p.z,0.32f)) continue;
                float dx=-std::sin(t)*0.12f,dz=std::cos(t)*extent;
                float heading=f.yaw+std::atan2(-dx,-dz);
                person(p,heading,seed,seconds*8+t,still?0:std::min(1.0f,std::abs(std::cos(t))*1.4f),false);
            }
            continue;
        }
        District district=districtAt(x,z);
        if(district==District::Desert || district==District::Forest) continue;
        for(int i=0;i<2;++i) {
            float seed=static_cast<float>((h>>(i*8))%100)*0.0628f;
            uint32_t id=h+static_cast<uint32_t>(i)*937u;
            bool still=id%7==0 && id%9!=0 && district!=District::Base;
            float t=(still?0:seconds)*0.14f+seed, wave=std::sin(t), direction=std::cos(t);
            Vec3 p; float yaw;
            if(i==0) {
                p={ox+5.1f,1.05f,oz+18+wave*9};
                yaw=direction>0?pi:0;
            } else {
                p={ox+18+wave*8,1.05f,oz+5.1f};
                yaw=direction>0?-pi/2:pi/2;
            }
            person(p,yaw,id,seconds*8+seed,std::abs(direction),
                   district==District::Base);
        }
    }
    return result;
}
bool World::nearPolice(Vec3 position,float seconds,float radius) const {
    for(const Box& b:actors(seconds)) {
        Vec3 d=b.center-position; d.y=0;
        if(b.mesh==crowdKind(policeCrowd) && dot(d,d)<radius*radius) return true;
    }
    return false;
}
NpcRole World::nearbyRole(Vec3 position,float seconds,float radius) const {
    NpcRole role=NpcRole::None; float best=radius*radius;
    for(const Box& b:actors(seconds)) {
        Vec3 d=b.center-position; d.y=0; float distance=dot(d,d);
        if(distance>=best) continue;
        best=distance;
        if(b.mesh==crowdKind(policeCrowd)) role=NpcRole::Police;
        else if(b.mesh==crowdKind(6)) role=NpcRole::Worker;
        else if(b.mesh==crowdKind(3) || b.mesh==crowdKind(7) || b.mesh==crowdKind(8) || b.mesh==crowdKind(11))
            role=NpcRole::Office;
        else role=NpcRole::Civilian;
    }
    return role;
}
std::vector<Box> World::traffic(float seconds) const {
    std::set<size_t> active;
    for(const auto& chunk:chunks_) {
        auto found=routeCells_.find(chunk.first);
        if(found!=routeCells_.end()) active.insert(found->second.begin(),found->second.end());
    }
    std::vector<Box> result;
    auto emit=[&](const TrafficRoute& route,uint64_t baseId) {
        float length=route.distance.back();
        uint32_t seed=static_cast<uint32_t>(route.id^(route.id>>32));
        int count=std::clamp(static_cast<int>(length/100),1,12);
        for(int i=0;i<count;++i) {
            uint32_t h=seed+static_cast<uint32_t>(i)*2654435761u;
            // Travel around rounded turnarounds at half speed. The lane position
            // and heading remain continuous at both ends of the route.
            float radius=std::min(2.0f,route.width*0.23f);
            float turnLength=2*pi*radius, cycle=2*length+2*turnLength;
            float travel=std::fmod(seconds*(5.5f+(h%35)*0.1f)+
                                   static_cast<float>(h%10000)*0.01f+i*cycle/count,cycle);
            auto point=[&](float at) {
                at=std::clamp(at,0.0f,length);
                auto it=std::upper_bound(route.distance.begin(),route.distance.end(),at);
                size_t end=std::clamp(static_cast<size_t>(it-route.distance.begin()),size_t(1),route.points.size()-1);
                Vec3 dir=(route.points[end]-route.points[end-1])*(1/(route.distance[end]-route.distance[end-1]));
                return route.points[end-1]+dir*(at-route.distance[end-1]);
            };
            auto tangent=[&](float at) {
                Vec3 v=point(std::min(length,at+1.5f))-point(std::max(0.0f,at-1.5f));
                float n=std::sqrt(dot(v,v));
                return n>0.001f?v*(1/n):Vec3{0,0,1};
            };
            Vec3 p{},d{};
            float lane=baseId<(uint64_t{1}<<62)?-1.0f:1.0f;
            auto right=[&](Vec3 v) { return Vec3{-v.z*lane,0,v.x*lane}; };
            if(travel<length) {
                d=tangent(travel); p=point(travel)+right(d)*radius;
            } else if(travel<length+turnLength) {
                float a=(travel-length)/(2*radius);
                d=tangent(length); Vec3 side=right(d);
                p=point(length)+side*(radius*std::cos(a))+d*(radius*std::sin(a));
                d=d*std::cos(a)-side*std::sin(a);
            } else if(travel<2*length+turnLength) {
                float at=length-(travel-length-turnLength);
                d=tangent(at)*(-1); p=point(at)+right(d)*radius;
            } else {
                float a=(travel-2*length-turnLength)/(2*radius);
                d=tangent(0); Vec3 side=right(d);
                p=point(0)-side*(radius*std::cos(a))-d*(radius*std::sin(a));
                d=side*std::sin(a)-d*std::cos(a);
            }
            if(!chunks_.count({chunkIndex(p.x),chunkIndex(p.z)})) continue;
            bool police=h%17==0;
            MeshKind kind=police?MeshKind::CarA:trafficModels[(h>>5)%trafficModels.size()];
            bool bike=kind>=MeshKind::Motorcycle && kind<=MeshKind::ScooterAlt;
            p.y=bike?0.65f:0.74f;
            Vec3 size=bike?Vec3{0.85f,1.3f,2.1f}:Vec3{2.15f,1.48f,4.0f};
            Vec3 paint=police?Vec3{1,1,1}:trafficPaints[(h>>9)%trafficPaints.size()];
            result.push_back({p,size,paint,Material::Solid,true,kind,std::atan2(-d.x,-d.z),0,0,Pose::Idle,0,police,
                              baseId+static_cast<uint64_t>(i)});
        }
    };
    for(size_t index:active) emit(routes_[index],2+static_cast<uint64_t>(index)*16);
    for(const auto& tile:tileRoutes_) {
        uint64_t tileId=static_cast<uint64_t>(tile.first.first*18+tile.first.second);
        for(size_t i=0;i<tile.second.size();++i)
            emit(tile.second[i],(uint64_t{1}<<62) | (tileId<<24) | (static_cast<uint64_t>(i)<<4));
    }
    return result;
}
std::vector<Box> World::vehicles(float seconds) const {
    auto result=traffic(seconds);
    for(const auto& chunk:chunks_) for(const auto& b:chunk.second.boxes)
        if(b.vehicleId) result.push_back(b);
    return result;
}
}
