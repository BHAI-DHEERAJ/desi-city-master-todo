#include "desi/renderer.hpp"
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
}
ScreenControls::ScreenControls(int w,int h) {
    radius=std::min(w,h)*0.115f;
    stickX=radius*1.55f; stickY=h-radius*1.55f;
    pauseX=w-radius*0.75f; pauseY=radius*0.75f; pauseRadius=radius*0.52f;
}
bool Renderer::initialize(AAssetManager* assets) {
    scene_=program(assets,"shaders/scene.vert","shaders/scene.frag");
    shadow_=program(assets,"shaders/shadow.vert","shaders/shadow.frag");
    ui_=program(assets,"shaders/ui.vert","shaders/ui.frag");
    if(!scene_ || !shadow_ || !ui_) return false;
    glGenTextures(static_cast<GLsizei>(textures_.size()),textures_.data());
    const char* files[]={"textures/ground.ppm","textures/road.ppm","textures/facade.ppm",
                         "textures/concrete.ppm","textures/glass.ppm"};
    for(unsigned i=0;i<5;++i) if(!texture(assets,files[i],textures_[i])) return false;
    glBindTexture(GL_TEXTURE_2D,textures_[5]);
    const unsigned char white[]={255,255,255};
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,1,1,0,GL_RGB,GL_UNSIGNED_BYTE,white);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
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
    for(unsigned i=0;i<3;++i) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,p)));
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,n)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));
    glGenBuffers(1,&indices_); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,indices_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,inds.size()*sizeof(unsigned short),inds.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&instances_); glBindBuffer(GL_ARRAY_BUFFER,instances_);
    for(unsigned i=0;i<4;++i) {
        glEnableVertexAttribArray(3+i);
        glVertexAttribPointer(3+i,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(i*4*sizeof(float)));
        glVertexAttribDivisor(3+i,1);
    }
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7,3,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,tint)));
    glVertexAttribDivisor(7,1);
    auto modelBytes=readAsset(assets,"models/bollard.obj");
    MeshData model; std::string error;
    if(!loadObj(std::string(modelBytes.begin(),modelBytes.end()),model,error)) {
        __android_log_print(ANDROID_LOG_ERROR,tag,"Model: %s",error.c_str()); return false;
    }
    modelIndexCount_=static_cast<GLsizei>(model.indices.size());
    glGenVertexArrays(1,&modelVao_); glBindVertexArray(modelVao_);
    glGenBuffers(1,&modelVertices_); glBindBuffer(GL_ARRAY_BUFFER,modelVertices_);
    glBufferData(GL_ARRAY_BUFFER,model.vertices.size()*sizeof(Vertex),model.vertices.data(),GL_STATIC_DRAW);
    for(unsigned i=0;i<3;++i) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,p)));
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,n)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));
    glGenBuffers(1,&modelIndices_); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,modelIndices_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,model.indices.size()*sizeof(uint32_t),model.indices.data(),GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER,instances_);
    for(unsigned i=0;i<4;++i) {
        glEnableVertexAttribArray(3+i);
        glVertexAttribPointer(3+i,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(i*4*sizeof(float)));
        glVertexAttribDivisor(3+i,1);
    }
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7,3,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,tint)));
    glVertexAttribDivisor(7,1);
    glGenFramebuffers(1,&shadowFbo_); glGenTextures(1,&shadowDepth_);
    glBindTexture(GL_TEXTURE_2D,shadowDepth_);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,1024,1024,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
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
void Renderer::shutdown() {
    glDeleteProgram(scene_); glDeleteProgram(shadow_); glDeleteProgram(ui_);
    glDeleteVertexArrays(1,&vao_); glDeleteVertexArrays(1,&uiVao_);
    glDeleteBuffers(1,&vertices_); glDeleteBuffers(1,&indices_); glDeleteBuffers(1,&instances_);
    glDeleteBuffers(1,&uiBuffer_); glDeleteTextures(static_cast<GLsizei>(textures_.size()),textures_.data());
    glDeleteTextures(1,&shadowDepth_); glDeleteFramebuffers(1,&shadowFbo_);
    glDeleteVertexArrays(1,&modelVao_);
    glDeleteBuffers(1,&modelVertices_); glDeleteBuffers(1,&modelIndices_);
    *this=Renderer{};
}
void Renderer::uploadAndDraw(const std::vector<Instance>& list,bool model) {
    if(list.empty()) return;
    glBindVertexArray(model?modelVao_:vao_); glBindBuffer(GL_ARRAY_BUFFER,instances_);
    glBufferData(GL_ARRAY_BUFFER,list.size()*sizeof(Instance),list.data(),GL_STREAM_DRAW);
    glDrawElementsInstanced(GL_TRIANGLES,model?modelIndexCount_:indexCount_,model?GL_UNSIGNED_INT:GL_UNSIGNED_SHORT,
                            nullptr,static_cast<GLsizei>(list.size()));
}
void Renderer::draw(const World& world,const Frame& f) {
    if(f.width<=0 || f.height<=0) return;
    Mat4 vp=perspective(pi/3,static_cast<float>(f.width)/f.height,0.1f,160)*lookAt(f.eye,f.target);
    Vec3 sun=normalized({0.45f,0.85f,0.30f});
    Vec3 focus={f.player.x,0,f.player.z};
    Mat4 light=ortho(-30,30,-30,30,1,110)*lookAt(focus+sun*50,focus);
    Frustum frustum(vp);
    for(auto& batch:batches_) batch.clear();
    for(auto& batch:modelBatches_) batch.clear();
    casters_.clear(); modelCasters_.clear();
    auto submit=[&](Vec3 p,Vec3 size,Vec3 tint,Material mat,bool cast,float yaw=0,MeshKind mesh=MeshKind::Box) {
        Instance item{transform(p,size,yaw),tint};
        float radius=std::sqrt(dot(size,size))*0.5f;
        bool model=mesh==MeshKind::Bollard;
        if(frustum.sphere(p,radius)) (model?modelBatches_:batches_)[static_cast<unsigned>(mat)].push_back(item);
        if(cast && dot(p-focus,p-focus)<55*55) (model?modelCasters_:casters_).push_back(item);
    };
    for(const auto& entry:world.chunks()) for(const Box& b:entry.second.boxes)
        submit(b.center,b.size,b.tint,b.material,b.castsShadow,0,b.mesh);
    // An articulated prototype character, with legs driven by the movement phase.
    float c=std::cos(-f.yaw), s=std::sin(-f.yaw);
    auto body=[&](Vec3 local,Vec3 size,Vec3 color) {
        Vec3 p=f.player+Vec3{c*local.x+s*local.z,local.y,-s*local.x+c*local.z};
        submit(p,size,color,Material::Solid,true,-f.yaw);
    };
    float swing=std::sin(f.walkPhase)*0.19f*f.walking;
    body({0,1.16f,0},{0.52f,0.64f,0.28f},{0.12f,0.49f,0.52f});
    body({0,1.65f,0},{0.32f,0.34f,0.32f},{0.68f,0.43f,0.28f});
    body({0,1.84f,0.015f},{0.34f,0.12f,0.34f},{0.10f,0.08f,0.07f});
    body({-0.17f,0.48f,swing},{0.20f,0.75f,0.22f},{0.15f,0.20f,0.29f});
    body({0.17f,0.48f,-swing},{0.20f,0.75f,0.22f},{0.15f,0.20f,0.29f});
    body({-0.36f,1.12f,-swing},{0.18f,0.57f,0.20f},{0.68f,0.43f,0.28f});
    body({0.36f,1.12f,swing},{0.18f,0.57f,0.20f},{0.68f,0.43f,0.28f});
    glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    glBindFramebuffer(GL_FRAMEBUFFER,shadowFbo_); glViewport(0,0,1024,1024);
    glClear(GL_DEPTH_BUFFER_BIT); glUseProgram(shadow_);
    matrix(shadow_,"uLightProjection",light); uploadAndDraw(casters_); uploadAndDraw(modelCasters_,true);
    glBindFramebuffer(GL_FRAMEBUFFER,0); glViewport(0,0,f.width,f.height);
    glClearColor(0.66f,0.77f,0.83f,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glUseProgram(scene_); matrix(scene_,"uViewProjection",vp); matrix(scene_,"uLightProjection",light);
    glUniform3f(glGetUniformLocation(scene_,"uEye"),f.eye.x,f.eye.y,f.eye.z);
    Vec3 lamp={std::floor(f.player.x/32)*32+6.8f,4.15f,std::floor(f.player.z/32)*32+8};
    glUniform3f(glGetUniformLocation(scene_,"uLamp"),lamp.x,lamp.y,lamp.z);
    glUniform1i(glGetUniformLocation(scene_,"uTexture"),0);
    glUniform1i(glGetUniformLocation(scene_,"uShadow"),1);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,shadowDepth_);
    glActiveTexture(GL_TEXTURE0);
    for(unsigned i=0;i<batches_.size();++i) {
        float uvScale=(i==0)?0.25f:((i==1 || i==3)?0.5f:0.0f);
        glUniform1f(glGetUniformLocation(scene_,"uWorldUvScale"),uvScale);
        glBindTexture(GL_TEXTURE_2D,textures_[i]); uploadAndDraw(batches_[i]); uploadAndDraw(modelBatches_[i],true);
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
void Renderer::drawUi(const Frame& f) {
    ScreenControls c(f.width,f.height);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(ui_); glBindVertexArray(uiVao_);
    glUniform2f(glGetUniformLocation(ui_,"uViewport"),f.width,f.height);
    if(f.paused) {
        uiShape({0,0,static_cast<float>(f.width),0,0,static_cast<float>(f.height),
                 static_cast<float>(f.width),static_cast<float>(f.height)},GL_TRIANGLE_STRIP,{0.04f,0.07f,0.10f},0.48f);
    } else {
        uiCircle(c.stickX,c.stickY,c.radius,{0.85f,0.94f,1},0.27f);
        uiCircle(c.stickX,c.stickY,c.radius*0.93f,{0.08f,0.15f,0.20f},0.35f);
        uiCircle(c.stickX+f.stickX*c.radius*0.63f,c.stickY+f.stickY*c.radius*0.63f,
                 c.radius*0.36f,{0.70f,0.86f,0.90f},0.60f);
    }
    uiCircle(c.pauseX,c.pauseY,c.pauseRadius,{0.08f,0.15f,0.20f},0.65f);
    float r=c.pauseRadius, x=c.pauseX,y=c.pauseY;
    if(f.paused) uiShape({x-r*0.3f,y-r*0.5f,x-r*0.3f,y+r*0.5f,x+r*0.5f,y},GL_TRIANGLES,{1,1,1},1);
    else {
        for(float dx:{-0.37f,0.12f})
            uiShape({x+dx*r,y-r*0.45f,x+(dx+0.25f)*r,y-r*0.45f,
                     x+dx*r,y+r*0.45f,x+(dx+0.25f)*r,y+r*0.45f},GL_TRIANGLE_STRIP,{1,1,1},1);
    }
    glDisable(GL_BLEND);
}
}
