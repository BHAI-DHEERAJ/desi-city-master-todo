#include "desi/mesh.hpp"
#include <sstream>
#include <limits>

namespace desi {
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
bool loadObj(const std::string& text,MeshData& output,std::string& error) {
    std::vector<Vec3> positions,normals,colors;
    std::vector<float> joints;
    std::vector<std::pair<float,float>> uvs;
    MeshData mesh; std::istringstream input(text); std::string line; int lineNumber=0;
    auto fail=[&]() { error="Invalid OBJ at line "+std::to_string(lineNumber); return false; };
    while(std::getline(input,line)) {
        ++lineNumber; std::istringstream row(line); std::string type; row>>type;
        if(type=="v" || type=="vn") {
            Vec3 v; if(!(row>>v.x>>v.y>>v.z)) return fail();
            if(type=="v") {
                positions.push_back(v);
                Vec3 color={1,1,1}; float joint=0;
                if(row>>color.x>>color.y>>color.z) { if(!(row>>joint)) joint=0; }
                else color={1,1,1};
                colors.push_back(color); joints.push_back(joint);
            } else normals.push_back(v);
        } else if(type=="#" && !joints.empty()) {
            std::string label; float joint;
            if(row>>label>>joint && label=="joint" && joint>=1 && joint<=4)
                joints.back()=joint;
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
                Vec3 normal=normalized(cross(positions[tri[1].p]-positions[tri[0].p],
                                             positions[tri[2].p]-positions[tri[0].p]));
                for(Ref r:tri) {
                    Vec3 p=positions[r.p], n=r.n<0?normal:normalized(normals[r.n]);
                    auto uv=r.t<0?std::pair<float,float>{0,0}:uvs[r.t];
                    mesh.indices.push_back(static_cast<uint32_t>(mesh.vertices.size()));
                    Vec3 color=colors[r.p];
                    mesh.vertices.push_back({{p.x,p.y,p.z},{n.x,n.y,n.z},{uv.first,uv.second},
                                             {color.x,color.y,color.z},joints[r.p]});
                }
            }
        }
    }
    if(mesh.indices.empty()) { error="OBJ contains no faces"; return false; }
    output=std::move(mesh); error.clear(); return true;
}
}
