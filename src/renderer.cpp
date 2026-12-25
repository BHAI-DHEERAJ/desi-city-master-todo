#include "desi/renderer.hpp"
#include "desi/model_catalog.hpp"
#include "desi/crowd_catalog.hpp"
#include "desi/traffic_catalog.hpp"
#include "desi/navigation.hpp"
#include <android/log.h>
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

namespace desi {
namespace {
constexpr const char* tag="DesiRenderer";
std::vector<unsigned char> readAsset(AAssetManager* manager,const char* path) {
    AAsset* a=AAssetManager_open(manager,path,AASSET_MODE_BUFFER);
    if(!a) { __android_log_print(ANDROID_LOG_ERROR,tag,"Missing asset %s",path); return {}; }
    auto length=AAsset_getLength(a);
    std::vector<unsigned char> data(static_cast<size_t>(length));
    size_t offset=0;
    while(offset<data.size()) {
        int n=AAsset_read(a,data.data()+offset,data.size()-offset);
        if(n<=0) break;
        offset+=static_cast<size_t>(n);
    }
    AAsset_close(a); data.resize(offset); return data;
}
bool readModel(AAssetManager* assets,const char* path,MeshData& model,std::string& error) {
    std::string packedPath(path);
    packedPath.replace(packedPath.size()-4,4,".bin");
    auto bytes=readAsset(assets,packedPath.c_str());
    if(bytes.empty()) { error="Missing packed model"; return false; }
    return loadCrowdMesh(std::string(bytes.begin(),bytes.end()),model,error);
}
void appendMesh(MeshData& target,const MeshData& part) {
    auto offset=static_cast<uint32_t>(target.vertices.size());
    target.vertices.insert(target.vertices.end(),part.vertices.begin(),part.vertices.end());
    for(auto index:part.indices) target.indices.push_back(offset+index);
}
GLuint compile(AAssetManager* manager,const char* path,GLenum type) {
    auto bytes=readAsset(manager,path);
    if(bytes.empty()) return 0;
    const char* source=reinterpret_cast<const char*>(bytes.data());
    GLint length=static_cast<GLint>(bytes.size());
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,&length); glCompileShader(shader);
    GLint ok=0; glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(!ok) {
        char log[2048]{}; glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
        __android_log_print(ANDROID_LOG_ERROR,tag,"%s: %s",path,log);
        glDeleteShader(shader); return 0;
    }
    return shader;
}
GLuint program(AAssetManager* manager,const char* vs,const char* fs) {
    GLuint v=compile(manager,vs,GL_VERTEX_SHADER), f=compile(manager,fs,GL_FRAGMENT_SHADER);
    if(!v || !f) { if(v) glDeleteShader(v); if(f) glDeleteShader(f); return 0; }
    GLuint p=glCreateProgram(); glAttachShader(p,v); glAttachShader(p,f); glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    GLint ok=0; glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok) {
        char log[2048]{}; glGetProgramInfoLog(p,sizeof(log),nullptr,log);
        __android_log_print(ANDROID_LOG_ERROR,tag,"Link: %s",log); glDeleteProgram(p); return 0;
    }
    return p;
}
bool texture(AAssetManager* manager,const char* path,GLuint id) {
    auto data=readAsset(manager,path);
    if(data.size()<12 || data[0]!='P' || data[1]!='6' || data[2]!='\n') return false;
    size_t pos=3;
    while(pos<data.size() && data[pos]!='\n') ++pos;
    if(pos==data.size()) return false;
    int w=0,h=0;
    std::string dimensions(reinterpret_cast<char*>(data.data()+3),pos-3);
    if(std::sscanf(dimensions.c_str(),"%d %d",&w,&h)!=2 || w<=0 || h<=0 || w>4096 || h>4096) return false;
    ++pos;
    if(pos+4>data.size() || std::memcmp(data.data()+pos,"255\n",4)!=0) return false;
    pos+=4;
    if(data.size()-pos!=static_cast<size_t>(w)*h*3) return false;
    glBindTexture(GL_TEXTURE_2D,id); glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,data.data()+pos);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    return true;
}
void matrix(GLuint p,const char* name,const Mat4& m) {
    glUniformMatrix4fv(glGetUniformLocation(p,name),1,GL_FALSE,m.m);
}
void vertexLayout() {
    for(unsigned i:{0u,1u,2u,8u,10u,11u}) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(MeshVertex),reinterpret_cast<void*>(offsetof(MeshVertex,p)));
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(MeshVertex),reinterpret_cast<void*>(offsetof(MeshVertex,n)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(MeshVertex),reinterpret_cast<void*>(offsetof(MeshVertex,uv)));
    glVertexAttribPointer(8,3,GL_FLOAT,GL_FALSE,sizeof(MeshVertex),reinterpret_cast<void*>(offsetof(MeshVertex,color)));
    glVertexAttribPointer(10,1,GL_FLOAT,GL_FALSE,sizeof(MeshVertex),reinterpret_cast<void*>(offsetof(MeshVertex,joint)));
    glVertexAttribPointer(11,1,GL_FLOAT,GL_FALSE,sizeof(MeshVertex),reinterpret_cast<void*>(offsetof(MeshVertex,jointWeight)));
}
}
ScreenControls::ScreenControls(int w,int h) {
    radius=std::min(w,h)*0.115f;
    stickX=radius*1.55f; stickY=h-radius*1.55f;
    pauseX=w-radius*0.75f; pauseY=radius*0.75f; pauseRadius=radius*0.52f;
    actionX=w-radius*1.05f; actionY=h-radius*1.10f; actionRadius=radius*0.65f;
}
bool Renderer::initialize(AAssetManager* assets) {
    assets_=assets;
    scene_=program(assets,"shaders/scene.vert","shaders/scene.frag");
    shadow_=program(assets,"shaders/shadow.vert","shaders/shadow.frag");
    ui_=program(assets,"shaders/ui.vert","shaders/ui.frag");
    sky_=program(assets,"shaders/sky.vert","shaders/sky.frag");
    if(!scene_ || !shadow_ || !ui_ || !sky_) return false;
    glGenTextures(static_cast<GLsizei>(textures_.size()),textures_.data());
    const char* files[]={"textures/ground.ppm","textures/road.ppm","textures/facade.ppm",
                         "textures/concrete.ppm","textures/glass.ppm"};
    for(unsigned i=0;i<5;++i) if(!texture(assets,files[i],textures_[i])) return false;
    const unsigned char white[]={255,255,255};
    for(unsigned i=5;i<textures_.size();++i) {
        glBindTexture(GL_TEXTURE_2D,textures_[i]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,1,1,0,GL_RGB,GL_UNSIGNED_BYTE,white);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    }
    // Shared micro-surface map, including materials without authored UVs.
    glGenTextures(1,&surfaceTexture_);
    if(!texture(assets,"textures/surface.ppm",surfaceTexture_)) return false;
    std::vector<Vertex> verts;
    std::vector<unsigned short> inds;
    auto face=[&](Vec3 n,Vec3 u,Vec3 v) {
        unsigned short first=static_cast<unsigned short>(verts.size());
        for(auto uv:std::array<std::pair<float,float>,4>{{{0,0},{1,0},{1,1},{0,1}}}) {
            Vec3 p=n*0.5f+u*(uv.first-0.5f)+v*(uv.second-0.5f);
            verts.push_back({{p.x,p.y,p.z},{n.x,n.y,n.z},{uv.first,uv.second}});
        }
        for(int i:{0,1,2,0,2,3}) inds.push_back(first+i);
    };
    face({1,0,0},{0,0,-1},{0,1,0}); face({-1,0,0},{0,0,1},{0,1,0});
    face({0,1,0},{1,0,0},{0,0,-1}); face({0,-1,0},{1,0,0},{0,0,1});
    face({0,0,1},{1,0,0},{0,1,0}); face({0,0,-1},{-1,0,0},{0,1,0});
    indexCount_=static_cast<GLint>(inds.size());
    glGenVertexArrays(1,&vao_); glBindVertexArray(vao_);
    glGenBuffers(1,&vertices_); glBindBuffer(GL_ARRAY_BUFFER,vertices_);
    glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(Vertex),verts.data(),GL_STATIC_DRAW);
    vertexLayout();
    glGenBuffers(1,&indices_); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,indices_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,inds.size()*sizeof(unsigned short),inds.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&instances_); glBindBuffer(GL_ARRAY_BUFFER,instances_);
    instanceLayout();
    MeshData houseFittings; std::string fittingError;
    if(!readModel(assets,houseFittingsPath,houseFittings,fittingError)) {
        __android_log_print(ANDROID_LOG_ERROR,tag,"%s: %s",houseFittingsPath,fittingError.c_str()); return false;
    }
    for(unsigned i=1;i<static_cast<unsigned>(MeshKind::Crowd0);++i) {
        MeshData model; std::string error;
        if(!readModel(assets,modelPaths[i],model,error)) {
            __android_log_print(ANDROID_LOG_ERROR,tag,"%s: %s",modelPaths[i],error.c_str()); return false;
        }
        if(i>=static_cast<unsigned>(MeshKind::HouseA) && i<=static_cast<unsigned>(MeshKind::HouseC))
            appendMesh(model,houseFittings);
        if(modelTextures[i][0]) {
            glGenTextures(1,&modelTextures_[i]);
            if(!texture(assets,modelTextures[i],modelTextures_[i])) return false;
        }
        uploadMesh(meshes_[i],model);
    }
    glGenFramebuffers(1,&shadowFbo_); glGenTextures(1,&shadowDepth_);
    glBindTexture(GL_TEXTURE_2D,shadowDepth_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,shadowSize_,shadowSize_,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER,shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadowDepth_,0);
    GLenum none=GL_NONE; glDrawBuffers(1,&none); glReadBuffer(GL_NONE);
    bool complete=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    if(!complete) { __android_log_print(ANDROID_LOG_ERROR,tag,"Shadow framebuffer incomplete"); return false; }
    glGenVertexArrays(1,&uiVao_); glBindVertexArray(uiVao_);
    glGenBuffers(1,&uiBuffer_); glBindBuffer(GL_ARRAY_BUFFER,uiBuffer_);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,2*sizeof(float),nullptr);
    glBindVertexArray(0); return true;
}
void Renderer::instanceLayout() {
    glBindBuffer(GL_ARRAY_BUFFER,instances_);
    for(unsigned i=0;i<4;++i) {
        glEnableVertexAttribArray(3+i);
        glVertexAttribPointer(3+i,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(i*4*sizeof(float)));
        glVertexAttribDivisor(3+i,1);
    }
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7,3,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,tint)));
    glVertexAttribDivisor(7,1);
    glEnableVertexAttribArray(9);
    glVertexAttribPointer(9,2,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,phase)));
    glVertexAttribDivisor(9,1);
    glEnableVertexAttribArray(12);
    glVertexAttribPointer(12,2,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,pose)));
    glVertexAttribDivisor(12,1);
}
void Renderer::uploadMesh(GpuMesh& gpu,const MeshData& model) {
    gpu.count=static_cast<GLsizei>(model.indices.size());
    glGenVertexArrays(1,&gpu.vao); glBindVertexArray(gpu.vao);
    glGenBuffers(1,&gpu.vertices); glBindBuffer(GL_ARRAY_BUFFER,gpu.vertices);
    glBufferData(GL_ARRAY_BUFFER,model.vertices.size()*sizeof(Vertex),model.vertices.data(),GL_STATIC_DRAW);
    vertexLayout();
    glGenBuffers(1,&gpu.indices); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,gpu.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,model.indices.size()*sizeof(uint32_t),model.indices.data(),GL_STATIC_DRAW);
    instanceLayout();
}
void Renderer::unloadCrowd(unsigned c) {
    unsigned i=static_cast<unsigned>(MeshKind::Crowd0)+c;
    for(auto* gpu:{&meshes_[i],&crowdLod_[c]}) {
        glDeleteVertexArrays(1,&gpu->vao); glDeleteBuffers(1,&gpu->vertices); glDeleteBuffers(1,&gpu->indices);
        *gpu={};
    }
    glDeleteTextures(1,&modelTextures_[i]); glDeleteTextures(1,&crowdNormals_[c]);
    modelTextures_[i]=crowdNormals_[c]=0; crowdLoaded_[c]=false;
}
bool Renderer::loadCrowd(unsigned c) {
    unsigned i=static_cast<unsigned>(MeshKind::Crowd0)+c;
    std::string base=std::string("models/crowd/")+crowdNames[c]+"/";
    for(bool low:{false,true}) {
        auto bytes=readAsset(assets_,(base+(low?"far.bin":"near.bin")).c_str());
        MeshData model; std::string error;
        if(!loadCrowdMesh(std::string(bytes.begin(),bytes.end()),model,error)) {
            __android_log_print(ANDROID_LOG_ERROR,tag,"%s: %s",base.c_str(),error.c_str());
            unloadCrowd(c); return false;
        }
        uploadMesh(low?crowdLod_[c]:meshes_[i],model);
    }
    glGenTextures(1,&modelTextures_[i]); glGenTextures(1,&crowdNormals_[c]);
    if(!texture(assets_,(base+"color.ppm").c_str(),modelTextures_[i]) ||
       !texture(assets_,(base+"normal.ppm").c_str(),crowdNormals_[c]) || glGetError()!=GL_NO_ERROR) {
        __android_log_print(ANDROID_LOG_WARN,tag,"Crowd allocation failed: %u",c);
        unloadCrowd(c); return false;
    }
    crowdLoaded_[c]=true; return true;
}
bool Renderer::resizeScene(int width,int height) {
    int w=std::max(1,static_cast<int>(width*renderScale_));
    int h=std::max(1,static_cast<int>(height*renderScale_));
    float cap=std::min(1.0f,std::min(1280.0f/w,720.0f/h));
    w=std::max(1,static_cast<int>(w*cap)); h=std::max(1,static_cast<int>(h*cap));
    if(w==sceneWidth_ && h==sceneHeight_) return sceneFbo_!=0;
    glDeleteFramebuffers(1,&sceneFbo_); glDeleteTextures(1,&sceneColor_); glDeleteRenderbuffers(1,&sceneDepth_);
    sceneFbo_=sceneColor_=sceneDepth_=0; sceneWidth_=sceneHeight_=0;
    glGenFramebuffers(1,&sceneFbo_); glBindFramebuffer(GL_FRAMEBUFFER,sceneFbo_);
    glGenTextures(1,&sceneColor_); glBindTexture(GL_TEXTURE_2D,sceneColor_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sceneColor_,0);
    glGenRenderbuffers(1,&sceneDepth_); glBindRenderbuffer(GL_RENDERBUFFER,sceneDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT16,w,h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,sceneDepth_);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
        __android_log_print(ANDROID_LOG_WARN,tag,"Scaled framebuffer unavailable");
        glDeleteFramebuffers(1,&sceneFbo_); glDeleteTextures(1,&sceneColor_); glDeleteRenderbuffers(1,&sceneDepth_);
        sceneFbo_=sceneColor_=sceneDepth_=0; glBindFramebuffer(GL_FRAMEBUFFER,0); return false;
    }
    sceneWidth_=w; sceneHeight_=h; glBindFramebuffer(GL_FRAMEBUFFER,0); return true;
}
void Renderer::shutdown() {
    glDeleteProgram(scene_); glDeleteProgram(shadow_); glDeleteProgram(ui_); glDeleteProgram(sky_);
    glDeleteVertexArrays(1,&vao_); glDeleteVertexArrays(1,&uiVao_);
    glDeleteBuffers(1,&vertices_); glDeleteBuffers(1,&indices_); glDeleteBuffers(1,&instances_);
    glDeleteBuffers(1,&uiBuffer_); glDeleteTextures(static_cast<GLsizei>(textures_.size()),textures_.data());
    glDeleteTextures(static_cast<GLsizei>(modelTextures_.size()),modelTextures_.data());
    glDeleteTextures(static_cast<GLsizei>(crowdNormals_.size()),crowdNormals_.data());
    glDeleteTextures(1,&surfaceTexture_);
    glDeleteTextures(1,&shadowDepth_); glDeleteFramebuffers(1,&shadowFbo_);
    glDeleteFramebuffers(1,&sceneFbo_); glDeleteTextures(1,&sceneColor_); glDeleteRenderbuffers(1,&sceneDepth_);
    for(auto& gpu:meshes_) {
        glDeleteVertexArrays(1,&gpu.vao); glDeleteBuffers(1,&gpu.vertices); glDeleteBuffers(1,&gpu.indices);
    }
    for(auto& gpu:crowdLod_) {
        glDeleteVertexArrays(1,&gpu.vao); glDeleteBuffers(1,&gpu.vertices); glDeleteBuffers(1,&gpu.indices);
    }
    *this=Renderer{};
}
void Renderer::uploadAndDraw(const std::vector<Instance>& list,MeshKind mesh,bool low) {
    if(list.empty()) return;
    unsigned index=static_cast<unsigned>(mesh); bool model=index!=0;
    const GpuMesh& gpu=low?crowdLod_[index-static_cast<unsigned>(MeshKind::Crowd0)]:meshes_[index];
    glBindVertexArray(model?gpu.vao:vao_); glBindBuffer(GL_ARRAY_BUFFER,instances_);
    glBufferData(GL_ARRAY_BUFFER,list.size()*sizeof(Instance),list.data(),GL_STREAM_DRAW);
    glDrawElementsInstanced(GL_TRIANGLES,model?gpu.count:indexCount_,model?GL_UNSIGNED_INT:GL_UNSIGNED_SHORT,
                            nullptr,static_cast<GLsizei>(list.size()));
}
void Renderer::draw(const World& world,const Frame& f) {
    if(f.width<=0 || f.height<=0) return;
    if(f.frameSeconds>0 && f.frameSeconds<0.2f && !f.paused) {
        if(f.frameSeconds>0.035f) { slowTime_+=f.frameSeconds; fastTime_=0; }
        else if(f.frameSeconds<0.022f) { fastTime_+=f.frameSeconds; slowTime_=0; }
        else { slowTime_=fastTime_=0; }
        if(slowTime_>2 && renderScale_>0.50f) { renderScale_=std::max(0.50f,renderScale_-0.10f); slowTime_=0; }
        if(fastTime_>10 && renderScale_<0.80f) { renderScale_=std::min(0.80f,renderScale_+0.10f); fastTime_=0; }
    }
    bool scaled=resizeScene(f.width,f.height);
    Mat4 vp=perspective(pi/3,static_cast<float>(f.width)/f.height,0.1f,160)*lookAt(f.eye,f.target);
    float dayAngle=f.time*(2*pi/360.0f)+pi/2;
    float elevation=std::sin(dayAngle);
    float daylight=std::clamp((elevation+0.15f)/0.40f,0.0f,1.0f);
    daylight=daylight*daylight*(3-2*daylight);
    float wet=f.indoors?0.0f:std::clamp((std::sin(f.time*(2*pi/180.0f)-1.3f)-0.58f)*3,0.0f,1.0f);
    Vec3 sun=normalized({std::cos(dayAngle)*0.75f,std::max(0.15f,elevation),0.30f});
    Vec3 horizon=Vec3{0.06f,0.08f,0.16f}*(1-daylight)+Vec3{0.66f,0.77f,0.83f}*daylight;
    horizon=horizon*(1-wet*0.20f)+Vec3{0.38f,0.43f,0.48f}*(wet*0.20f);
    Vec3 focus={f.player.x,0,f.player.z};
    Mat4 light=ortho(-30,30,-30,30,1,110)*lookAt(focus+sun*50,focus);
    Frustum frustum(vp);
    auto actors=world.actors(f.time);
    // Keep the eight closest visible character types resident. Upload at most one per frame.
    std::array<float,crowdCount> score; score.fill(1e20f);
    for(const Box& actor:actors) if(isCrowd(actor.mesh) && frustum.sphere(actor.center,2.0f)) {
        unsigned c=static_cast<unsigned>(actor.mesh)-static_cast<unsigned>(MeshKind::Crowd0);
        Vec3 d=actor.center-f.eye;
        score[c]=std::min(score[c],dot(d,d)*(crowdLoaded_[c]?0.75f:1.0f));
    }
    std::array<unsigned,crowdCount> order;
    for(unsigned c=0;c<crowdCount;++c) order[c]=c;
    std::sort(order.begin(),order.end(),[&](unsigned a,unsigned b){return score[a]<score[b];});
    std::array<bool,crowdCount> wanted{};
    unsigned slots=0;
    for(unsigned c:order) if(score[c]<1e19f && !crowdFailed_[c] && slots<8) { wanted[c]=true; ++slots; }
    for(unsigned c=0;c<crowdCount;++c) if(crowdLoaded_[c] && !wanted[c]) unloadCrowd(c);
    for(unsigned c:order) if(wanted[c] && !crowdLoaded_[c]) {
        for(int n=0;n<8 && glGetError()!=GL_NO_ERROR;++n) {}
        if(!loadCrowd(c)) crowdFailed_[c]=true;
        break;
    }
    for(auto& group:batches_) for(auto& batch:group) batch.clear();
    for(auto& group:casters_) group.clear();
    for(auto& batch:lodBatches_) batch.clear();
    for(auto& batch:lodCasters_) batch.clear();
    auto submit=[&](Vec3 p,Vec3 size,Vec3 tint,Material mat,bool cast,float yaw=0,
                    MeshKind mesh=MeshKind::Box,float phase=0,float walking=0,
                    Pose pose=Pose::Walk,float poseTime=0) {
        Instance item{transform(p,size,yaw),tint,phase,walking,static_cast<float>(pose),poseTime};
        float radius=std::sqrt(dot(size,size))*0.5f;
        unsigned index=static_cast<unsigned>(mesh);
        bool low=isCrowd(mesh) && dot(p-focus,p-focus)>14*14;
        unsigned c=low?index-static_cast<unsigned>(MeshKind::Crowd0):0;
        if(frustum.sphere(p,radius+1.0f)) {
            if(low) lodBatches_[c].push_back(item);
            else batches_[index][static_cast<unsigned>(mat)].push_back(item);
        }
        if(cast && dot(p-focus,p-focus)<55*55) {
            if(low) lodCasters_[c].push_back(item);
            else casters_[index].push_back(item);
        }
    };
    auto submitVehicle=[&](Vec3 p,Vec3 size,Vec3 tint,Material mat,bool cast,float yaw,MeshKind kind) {
        const Vec3 sizes[]={{2.183f,1.921f,4.2f},{1.631f,1.887f,4.2f},{1.975f,1.009f,4.2f},
              {2.01f,1.247f,4.2f},{1.73f,1.544f,4.2f},{2.0f,1.48f,4.4f}};
        Vec3 actual=size;
        if(kind>=MeshKind::CarA && kind<=MeshKind::CarF) actual=sizes[static_cast<unsigned>(kind)-static_cast<unsigned>(MeshKind::CarA)];
        else if(kind==MeshKind::Motorcycle) actual={0.706f,1.107f,2.1f};
        else if(kind==MeshKind::Scooter) actual={0.725f,2.172f,2.1f};
        else if(kind==MeshKind::ScooterAlt) actual={0.741f,1.45f,2.1f};
        p.y+=0.5f*(actual.y-size.y);
        submit(p,actual,tint,mat,cast,yaw,kind);
    };
    auto owned=[&](uint64_t id) {
        if(!id) return false;
        for(const Box& b:f.ownedVehicles) if(b.vehicleId==id) return true;
        return false;
    };
    auto rider=[&](const Box& b,MeshKind kind) {
        Vec3 p={b.center.x+std::sin(b.yaw)*0.12f,1.03f,b.center.z+std::cos(b.yaw)*0.12f};
        submit(p,{0.88f,1.80f,0.50f},{1,1,1},Material::Solid,true,b.yaw,kind,0,0,Pose::Seated);
    };
    for(const auto& entry:world.chunks()) for(const Box& b:entry.second.boxes) {
        if(owned(b.vehicleId)) continue;
        if((b.mesh>=MeshKind::CarA && b.mesh<=MeshKind::CarF) ||
           (b.mesh>=MeshKind::Motorcycle && b.mesh<=MeshKind::ScooterAlt))
            submitVehicle(b.center,b.size,b.tint,b.material,b.castsShadow,b.yaw,b.mesh);
        else submit(b.center,b.size,b.tint,b.material,b.castsShadow,b.yaw,b.mesh,b.phase,b.walking);
    }
    for(const Box& b:actors) {
        MeshKind kind=b.mesh;
        if(isCrowd(kind)) {
            unsigned c=static_cast<unsigned>(kind)-static_cast<unsigned>(MeshKind::Crowd0);
            if(!crowdLoaded_[c]) kind=static_cast<MeshKind>(static_cast<unsigned>(MeshKind::NpcA)+c%3);
        }
        submit(b.center,b.size,b.tint,b.material,b.castsShadow,b.yaw,kind,b.phase,b.walking,b.pose,b.poseTime);
    }
    for(const Box& b:world.traffic(f.time)) {
        if(owned(b.vehicleId)) continue;
        submitVehicle(b.center,b.size,b.tint,b.material,b.castsShadow,b.yaw,b.mesh);
        if(isBike(b.mesh)) rider(b,MeshKind::NpcA);
        if(b.policeVehicle) {
            Vec3 right={std::cos(b.yaw),0,-std::sin(b.yaw)};
            for(int side:{-1,1}) {
                Vec3 p={b.center.x,1.99f,b.center.z}; p=p+right*(side*0.23f);
                Vec3 light=side<0?Vec3{0.95f,0.12f,0.10f}:Vec3{0.12f,0.40f,1.0f};
                submit(p,{0.43f,0.17f,0.32f},light,Material::Emissive,false,b.yaw);
            }
        }
    }
    if(!f.driving)
        submit(f.player+Vec3{0,0.955f,0},{0.94f,1.91f,0.52f},{1,1,1},Material::Solid,
               true,-f.playerHeading,MeshKind::Player,f.walkPhase,f.walking,f.pose,f.poseTime);
    for(const Box& b:f.ownedVehicles) submitVehicle(b.center,b.size,b.tint,b.material,b.castsShadow,b.yaw,b.mesh);
    if(f.driving && !f.ownedVehicles.empty() && isBike(f.ownedVehicles.front().mesh))
        rider(f.ownedVehicles.front(),MeshKind::Player);
    glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    glBindFramebuffer(GL_FRAMEBUFFER,shadowFbo_); glViewport(0,0,shadowSize_,shadowSize_);
    glClear(GL_DEPTH_BUFFER_BIT); glUseProgram(shadow_);
    matrix(shadow_,"uLightProjection",light);
    for(unsigned m=0;m<meshCount;++m) uploadAndDraw(casters_[m],static_cast<MeshKind>(m));
    for(unsigned c=0;c<crowdCount;++c) uploadAndDraw(lodCasters_[c],crowdKind(c),true);
    glBindFramebuffer(GL_FRAMEBUFFER,scaled?sceneFbo_:0);
    glViewport(0,0,scaled?sceneWidth_:f.width,scaled?sceneHeight_:f.height);
    glClearColor(0.66f,0.77f,0.83f,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glUseProgram(sky_); glBindVertexArray(vao_);
    Vec3 forward=normalized(f.target-f.eye), right=normalized(cross(forward,{0,1,0})), up=cross(right,forward);
    auto uniformVec=[&](const char* name,Vec3 v) {
        glUniform3f(glGetUniformLocation(sky_,name),v.x,v.y,v.z);
    };
    uniformVec("uForward",forward); uniformVec("uRight",right); uniformVec("uUp",up);
    uniformVec("uSun",sun); uniformVec("uHorizon",horizon);
    glUniform1f(glGetUniformLocation(sky_,"uDaylight"),daylight);
    glUniform1f(glGetUniformLocation(sky_,"uWet"),wet);
    glUniform1f(glGetUniformLocation(sky_,"uAspect"),static_cast<float>(f.width)/f.height);
    glDrawArrays(GL_TRIANGLES,0,3);
    glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE);
    glUseProgram(scene_); matrix(scene_,"uViewProjection",vp); matrix(scene_,"uLightProjection",light);
    uniformVec("uSun",sun); uniformVec("uHorizon",horizon);
    glUniform1f(glGetUniformLocation(scene_,"uDaylight"),daylight);
    glUniform1f(glGetUniformLocation(scene_,"uWet"),wet);
    glUniform3f(glGetUniformLocation(scene_,"uEye"),f.eye.x,f.eye.y,f.eye.z);
    Vec3 lamp={std::floor(f.player.x/32)*32+6.8f,4.15f,std::floor(f.player.z/32)*32+8};
    glUniform3f(glGetUniformLocation(scene_,"uLamp"),lamp.x,lamp.y,lamp.z);
    glUniform1i(glGetUniformLocation(scene_,"uTexture"),0);
    glUniform1i(glGetUniformLocation(scene_,"uShadow"),1);
    glUniform1i(glGetUniformLocation(scene_,"uNormal"),2);
    glUniform1i(glGetUniformLocation(scene_,"uSurfaceMap"),3);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,shadowDepth_);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D,surfaceTexture_);
    glActiveTexture(GL_TEXTURE0);
    for(unsigned i=0;i<materialCount;++i) {
        float uvScale=(i==0)?0.25f:((i==1 || i==3 || i==4)?0.5f:0.0f);
        glUniform1f(glGetUniformLocation(scene_,"uWorldUvScale"),uvScale);
        glUniform1f(glGetUniformLocation(scene_,"uEmission"),i==static_cast<unsigned>(Material::Emissive)?1.0f:0.0f);
        glBindTexture(GL_TEXTURE_2D,textures_[i]);
        for(unsigned m=0;m<meshCount;++m) {
            bool crowd=isCrowd(static_cast<MeshKind>(m));
            unsigned c=crowd?m-static_cast<unsigned>(MeshKind::Crowd0):0;
            bool low=crowd && i==static_cast<unsigned>(Material::Solid) && !lodBatches_[c].empty();
            if(batches_[m][i].empty() && !low) continue;
            glBindTexture(GL_TEXTURE_2D,modelTextures_[m]?modelTextures_[m]:textures_[i]);
            glUniform1f(glGetUniformLocation(scene_,"uCrowd"),crowd?1.0f:0.0f);
            glUniform1f(glGetUniformLocation(scene_,"uPaint"),isTrafficModel(static_cast<MeshKind>(m))?1.0f:0.0f);
            if(crowd) {
                glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D,crowdNormals_[c]);
                glActiveTexture(GL_TEXTURE0);
            }
            bool car=m>=static_cast<unsigned>(MeshKind::CarA) && m<=static_cast<unsigned>(MeshKind::CarF);
            float roughness=car?0.28f:(i==static_cast<unsigned>(Material::Glass)?0.24f:0.78f);
            glUniform1f(glGetUniformLocation(scene_,"uRoughness"),roughness);
            uploadAndDraw(batches_[m][i],static_cast<MeshKind>(m));
            if(low) uploadAndDraw(lodBatches_[c],static_cast<MeshKind>(m),true);
        }
    }
    if(scaled) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,sceneFbo_); glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
        glBlitFramebuffer(0,0,sceneWidth_,sceneHeight_,0,0,f.width,f.height,GL_COLOR_BUFFER_BIT,GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER,0); glViewport(0,0,f.width,f.height);
    }
    drawUi(f);
}
void Renderer::uiShape(const std::vector<float>& points,GLenum mode,Vec3 color,float alpha) {
    glUniform4f(glGetUniformLocation(ui_,"uColor"),color.x,color.y,color.z,alpha);
    glBindBuffer(GL_ARRAY_BUFFER,uiBuffer_);
    glBufferData(GL_ARRAY_BUFFER,points.size()*sizeof(float),points.data(),GL_STREAM_DRAW);
    glDrawArrays(mode,0,static_cast<GLsizei>(points.size()/2));
}
void Renderer::uiCircle(float x,float y,float r,Vec3 color,float alpha) {
    std::vector<float> p={x,y};
    for(int i=0;i<=40;++i) {
        float a=2*pi*i/40; p.push_back(x+std::cos(a)*r); p.push_back(y+std::sin(a)*r);
    }
    uiShape(p,GL_TRIANGLE_FAN,color,alpha);
}
void Renderer::uiText(const char* text,float x,float y,float scale,Vec3 color) {
    // Five-column uppercase bitmap glyphs, one integer per row.
    static constexpr unsigned char glyphs[26][7]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    static constexpr unsigned char digits[10][7]={
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
    };
    std::vector<float> points;
    for(const char* c=text;*c;++c,x+=6*scale) {
        const unsigned char* glyph=(*c>='A' && *c<='Z')?glyphs[*c-'A']:
                                   ((*c>='0' && *c<='9')?digits[*c-'0']:nullptr);
        if(!glyph) continue;
        for(int row=0;row<7;++row) for(int col=0;col<5;++col) {
            if(!(glyph[row] & (1<<(4-col)))) continue;
            float l=x+col*scale,t=y+row*scale,r=l+scale,b=t+scale;
            points.insert(points.end(),{l,t,r,t,l,b,l,b,r,t,r,b});
        }
    }
    if(!points.empty()) uiShape(points,GL_TRIANGLES,color,1);
}
void Renderer::drawUi(const Frame& f) {
    ScreenControls c(f.width,f.height);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(ui_); glBindVertexArray(uiVao_);
    glUniform2f(glGetUniformLocation(ui_,"uViewport"),f.width,f.height);
    if(!f.paused && !f.indoors) {
        float rain=std::clamp((std::sin(f.time*(2*pi/180.0f)-1.3f)-0.58f)*3,0.0f,1.0f);
        if(rain>0.01f) {
            std::vector<float> streaks;
            for(int i=0;i<180;++i) {
                float x=std::fmod(i*0.6180339f+f.time*0.06f,1.0f)*f.width;
                float y=std::fmod(i*0.4142136f+f.time*(0.7f+(i%5)*0.04f),1.0f)*f.height;
                streaks.insert(streaks.end(),{x,y,x-f.height*0.008f,y+f.height*0.025f});
            }
            uiShape(streaks,GL_LINES,{0.76f,0.84f,0.91f},rain*0.24f);
        }
    }
    if(f.paused) {
        uiShape({0,0,static_cast<float>(f.width),0,0,static_cast<float>(f.height),
                 static_cast<float>(f.width),static_cast<float>(f.height)},GL_TRIANGLE_STRIP,{0.04f,0.07f,0.10f},0.48f);
        float titleScale=std::min(f.width/100.0f,f.height/55.0f);
        uiText("TRAVEL TO REGION",f.width*0.06f,f.height*0.15f,titleScale,{0.95f,0.98f,1});
        for(int i=0;i<static_cast<int>(destinations.size());++i) {
            auto b=travelButton(i,f.width,f.height);
            uiShape({b.x,b.y,b.x+b.w,b.y,b.x,b.y+b.h,b.x+b.w,b.y+b.h},
                    GL_TRIANGLE_STRIP,{0.10f,0.24f,0.30f},0.94f);
            const char* label=destinations[i].label;
            float n=static_cast<float>(std::strlen(label));
            float s=std::min(b.w/(n*7),b.h/11);
            uiText(label,b.x+(b.w-(n*6-1)*s)/2,b.y+(b.h-7*s)/2,s,{0.94f,0.98f,1});
        }
    } else {
        if(!f.driving) {
            for(int i=0;i<4;++i) {
                if(f.indoors && i==3) continue;
                if(!f.indoors && ((i==2 && !f.canTalk) || (i==3 && !f.canEnter))) continue;
                auto b=movementButton(i,f.width,f.height);
                uiShape({b.x,b.y,b.x+b.w,b.y,b.x,b.y+b.h,b.x+b.w,b.y+b.h},GL_TRIANGLE_STRIP,
                        i==0 && f.sprinting?Vec3{0.12f,0.48f,0.34f}:Vec3{0.08f,0.18f,0.23f},0.85f);
                const char* label=f.indoors?(i==0?"WORK":(i==1?"BUY":"EXIT")):
                                  (i==0?"RUN":(i==1?"JUMP":(i==2?"TALK":"ENTER")));
                float s=std::min(b.w/28,b.h/11), n=static_cast<float>(std::strlen(label));
                uiText(label,b.x+(b.w-(n*6-1)*s)/2,b.y+(b.h-7*s)/2,s,{1,1,1});
            }
            float x=f.width*0.025f,y=f.height*0.14f,w=f.width*0.20f,h=std::max(2.0f,f.height*0.009f);
            uiShape({x,y,x+w,y,x,y+h,x+w,y+h},GL_TRIANGLE_STRIP,{0.05f,0.08f,0.10f},0.9f);
            uiShape({x,y,x+w*f.stamina/100,y,x,y+h,x+w*f.stamina/100,y+h},
                    GL_TRIANGLE_STRIP,{0.32f,0.87f,0.57f},1);
        }
        std::string status="CREDITS "+std::to_string(f.credits)+" FOOD "+
            std::to_string(static_cast<int>(f.food))+" WATER "+std::to_string(static_cast<int>(f.water));
        float statusScale=std::min(f.width/260.0f,f.height/130.0f);
        uiText(status.c_str(),f.width*0.49f,f.height*0.15f,statusScale,{0.93f,0.97f,1});
        if(f.citations>0) {
            std::string label="CITATIONS "+std::to_string(f.citations);
            float s=std::min(f.width/230.0f,f.height/110.0f);
            uiText(label.c_str(),f.width*0.43f,f.height*0.045f,s,{1,0.86f,0.53f});
        }
        if(!f.dialogue.empty()) {
            float x=f.width*0.24f,y=f.height*0.76f,w=f.width*0.52f,h=f.height*0.10f;
            uiShape({x,y,x+w,y,x,y+h,x+w,y+h},GL_TRIANGLE_STRIP,{0.04f,0.10f,0.14f},0.92f);
            float s=std::min(w/(f.dialogue.size()*7.0f),h/11);
            uiText(f.dialogue.c_str(),x+(w-(f.dialogue.size()*6-1)*s)/2,y+(h-7*s)/2,s,{1,1,1});
        }
        uiCircle(c.stickX,c.stickY,c.radius,{0.85f,0.94f,1},0.27f);
        uiCircle(c.stickX,c.stickY,c.radius*0.93f,{0.08f,0.15f,0.20f},0.35f);
        uiCircle(c.stickX+f.stickX*c.radius*0.63f,c.stickY+f.stickY*c.radius*0.63f,
                 c.radius*0.36f,{0.70f,0.86f,0.90f},0.60f);
        if(f.canInteract) {
            float x=c.actionX,y=c.actionY,r=c.actionRadius;
            uiCircle(x,y,r,{0.10f,0.23f,0.27f},0.80f);
            // A steering wheel marks vehicle entry and exit.
            uiCircle(x,y,r*0.62f,{0.78f,0.91f,0.94f},0.95f);
            uiCircle(x,y,r*0.47f,{0.10f,0.23f,0.27f},0.95f);
            uiShape({x-r*0.45f,y-r*0.14f,x+r*0.45f,y-r*0.14f,x,y+r*0.43f},
                    GL_TRIANGLES,{0.78f,0.91f,0.94f},0.95f);
        }
    }
    uiCircle(c.pauseX,c.pauseY,c.pauseRadius,{0.08f,0.15f,0.20f},0.65f);
    float r=c.pauseRadius, x=c.pauseX,y=c.pauseY;
    if(f.paused) uiShape({x-r*0.3f,y-r*0.5f,x-r*0.3f,y+r*0.5f,x+r*0.5f,y},GL_TRIANGLES,{1,1,1},1);
    else {
        for(float dx:{-0.37f,0.12f})
            uiShape({x+dx*r,y-r*0.45f,x+(dx+0.25f)*r,y-r*0.45f,
                     x+dx*r,y+r*0.45f,x+(dx+0.25f)*r,y+r*0.45f},GL_TRIANGLE_STRIP,{1,1,1},1);
    }
    const char* credit="MAP DATA OPENSTREETMAP CONTRIBUTORS";
    float s=std::min(f.width/270.0f,f.height/160.0f);
    float textWidth=(std::strlen(credit)*6-1)*s, tx=(f.width-textWidth)/2, ty=f.height-9*s;
    uiShape({tx-s,ty-s,tx+textWidth+s,ty-s,tx-s,ty+8*s,tx+textWidth+s,ty+8*s},
            GL_TRIANGLE_STRIP,{0.03f,0.06f,0.08f},0.80f);
    uiText(credit,tx,ty,s,{1,1,1});
    glDisable(GL_BLEND);
}
}
