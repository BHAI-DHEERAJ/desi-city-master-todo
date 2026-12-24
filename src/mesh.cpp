#include "desi/mesh.hpp"
#include <sstream>
#include <limits>
#include <map>
#include <cstring>
#include <cmath>

namespace desi {
bool loadCrowdMesh(const std::string& bytes,MeshData& output,std::string& error) {
    static_assert(sizeof(MeshVertex)==52,"Packed mesh layout must match DNC1");
    auto fail=[&]() { error="Invalid DNC1 crowd mesh"; return false; };
    if(bytes.size()<12 || bytes.compare(0,4,"DNC1")!=0) return fail();
    auto u32=[&](size_t at) {
        const auto* p=reinterpret_cast<const unsigned char*>(bytes.data()+at);
        return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
    };
    uint32_t nv=u32(4),ni=u32(8);
    if(!nv || !ni || nv>1000000 || ni>6000000 || ni%3 ||
       bytes.size()!=12+size_t(nv)*sizeof(MeshVertex)+size_t(ni)*4) return fail();
    MeshData mesh; mesh.vertices.resize(nv); mesh.indices.resize(ni);
    std::memcpy(mesh.vertices.data(),bytes.data()+12,size_t(nv)*sizeof(MeshVertex));
    for(const auto& v:mesh.vertices) {
        for(float x:v.p) if(!std::isfinite(x)) return fail();
        for(float x:v.n) if(!std::isfinite(x)) return fail();
        for(float x:v.uv) if(!std::isfinite(x)) return fail();
        for(float x:v.color) if(!std::isfinite(x)) return fail();
        if(!std::isfinite(v.joint) || v.joint<0 || v.joint>4 ||
           !std::isfinite(v.jointWeight) || v.jointWeight<0 || v.jointWeight>1.0001f) return fail();
    }
    for(uint32_t i=0;i<ni;++i) {
        uint32_t index=u32(12+size_t(nv)*sizeof(MeshVertex)+size_t(i)*4);
        if(index>=nv) return fail();
        mesh.indices[i]=index;
    }
    output=std::move(mesh); error.clear(); return true;
}
namespace {
struct Ref { int p=0,t=0,n=0; };
bool number(const std::string& s,int& out) {
    if(s.empty()) return false;
    try { size_t used=0; long v=std::stol(s,&used);
        if(used!=s.size() || v==0 || v<std::numeric_limits<int>::min() || v>std::numeric_limits<int>::max()) return false;
        out=static_cast<int>(v); return true;
    } catch(...) { return false; }
}
bool reference(const std::string& s,Ref& r) {
    size_t a=s.find('/'), b=a==std::string::npos?a:s.find('/',a+1);
    if(!number(s.substr(0,a),r.p)) return false;
    if(a!=std::string::npos && (b==std::string::npos || b>a+1) && a+1<s.size())
        if(!number(s.substr(a+1,b==std::string::npos?b:b-a-1),r.t)) return false;
    if(b!=std::string::npos && b+1<s.size())
        if(!number(s.substr(b+1),r.n)) return false;
    return true;
}
int resolve(int index,size_t count) {
    if(index>0) return index-1;
    return static_cast<int>(count)+index;
}
}
bool loadObj(const std::string& text,MeshData& output,std::string& error,const std::string& materialText) {
    std::vector<Vec3> positions,normals,colors;
    std::vector<float> joints;
    std::vector<bool> colored;
    std::map<std::string,Vec3> materials;
    {
        std::istringstream mtl(materialText); std::string line,name;
        while(std::getline(mtl,line)) {
            std::istringstream row(line); std::string type; row>>type;
            if(type=="newmtl") row>>name;
            else if(type=="Kd" && !name.empty()) {
                Vec3 c; if(row>>c.x>>c.y>>c.z) materials[name]=c;
            }
        }
    }
    Vec3 materialColor={1,1,1}, dimensions={1,1,1};
    bool meterCoordinates=false,smooth=false;
    float jointGroup=0;
    std::vector<Vec3> smoothNormals;
    std::vector<int> smoothRefs;
    std::vector<std::pair<float,float>> uvs;
    MeshData mesh; std::istringstream input(text); std::string line; int lineNumber=0;
    auto fail=[&]() { error="Invalid OBJ at line "+std::to_string(lineNumber); return false; };
    while(std::getline(input,line)) {
        ++lineNumber; std::istringstream row(line); std::string type; row>>type;
        if(type=="v" || type=="vn") {
            Vec3 v; if(!(row>>v.x>>v.y>>v.z)) return fail();
            if(type=="v") {
                if(meterCoordinates)
                    v={v.x/dimensions.x,(v.y-dimensions.y*0.5f)/dimensions.y,v.z/dimensions.z};
                positions.push_back(v);
                smoothNormals.push_back({});
                Vec3 color={1,1,1}; bool hasColor=static_cast<bool>(row>>color.x>>color.y>>color.z);
                colors.push_back(hasColor?color:Vec3{1,1,1}); colored.push_back(hasColor);
                joints.push_back(jointGroup);
            } else {
                if(meterCoordinates) v={v.x*dimensions.x,v.y*dimensions.y,v.z*dimensions.z};
                normals.push_back(v);
            }
        } else if(type=="#") {
            std::string label; row>>label;
            if(label=="dimensions" && positions.empty()) {
                if(!(row>>dimensions.x>>dimensions.y>>dimensions.z) ||
                   dimensions.x<=0 || dimensions.y<=0 || dimensions.z<=0) return fail();
                meterCoordinates=true;
            } else if(label=="joint_group") {
                float joint; if(!(row>>joint) || joint<0 || joint>4) return fail();
                jointGroup=joint;
            } else if(label=="joint" && !joints.empty()) {
                float joint; if(row>>joint && joint>=1 && joint<=4) joints.back()=joint;
            }
        } else if(type=="usemtl") {
            std::string name; row>>name;
            auto found=materials.find(name); materialColor=found==materials.end()?Vec3{1,1,1}:found->second;
        } else if(type=="s") {
            std::string group; row>>group; smooth=group!="off" && group!="0";
        } else if(type=="vt") {
            float u,v; if(!(row>>u>>v)) return fail(); uvs.emplace_back(u,v);
        } else if(type=="f") {
            std::vector<Ref> face; std::string token;
            while(row>>token) {
                if(token[0]=='#') break;
                Ref r; if(!reference(token,r)) return fail();
                r.p=resolve(r.p,positions.size());
                r.t=r.t?resolve(r.t,uvs.size()):-1;
                r.n=r.n?resolve(r.n,normals.size()):-1;
                if(r.p<0 || static_cast<size_t>(r.p)>=positions.size() ||
                   (r.t!=-1 && (r.t<0 || static_cast<size_t>(r.t)>=uvs.size())) ||
                   (r.n!=-1 && (r.n<0 || static_cast<size_t>(r.n)>=normals.size()))) return fail();
                face.push_back(r);
            }
            if(face.size()<3) return fail();
            for(size_t i=1;i+1<face.size();++i) {
                Ref tri[]={face[0],face[i],face[i+1]};
                Vec3 areaNormal=cross(positions[tri[1].p]-positions[tri[0].p],
                                      positions[tri[2].p]-positions[tri[0].p]);
                Vec3 normal=normalized(areaNormal);
                for(Ref r:tri) {
                    Vec3 p=positions[r.p], n=r.n<0?normal:normalized(normals[r.n]);
                    auto uv=r.t<0?std::pair<float,float>{0,0}:uvs[r.t];
                    mesh.indices.push_back(static_cast<uint32_t>(mesh.vertices.size()));
                    Vec3 color=colored[r.p]?colors[r.p]:materialColor;
                    int smoothIndex=(smooth && r.n<0)?r.p:-1;
                    smoothRefs.push_back(smoothIndex);
                    if(smoothIndex>=0) smoothNormals[smoothIndex]=smoothNormals[smoothIndex]+areaNormal;
                    mesh.vertices.push_back({{p.x,p.y,p.z},{n.x,n.y,n.z},{uv.first,uv.second},
                                             {color.x,color.y,color.z},joints[r.p]});
                }
            }
        }
    }
    if(mesh.indices.empty()) { error="OBJ contains no faces"; return false; }
    for(size_t i=0;i<mesh.vertices.size();++i) if(smoothRefs[i]>=0) {
        Vec3 n=normalized(smoothNormals[smoothRefs[i]]);
        mesh.vertices[i].n[0]=n.x; mesh.vertices[i].n[1]=n.y; mesh.vertices[i].n[2]=n.z;
    }
    output=std::move(mesh); error.clear(); return true;
}
}
