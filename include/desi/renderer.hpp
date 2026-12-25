#pragma once
#include "desi/world.hpp"
#include "desi/mesh.hpp"
#include <array>
#include <vector>
#include <GLES3/gl3.h>
#include <android/asset_manager.h>

namespace desi {
struct Frame {
    Vec3 eye, target, player;
    float yaw=0, walkPhase=0, walking=0;
    float time=0;
    float frameSeconds=0;
    float playerHeading=0;
    Pose pose=Pose::Walk;
    float poseTime=0;
    float stamina=100;
    float food=100,water=100;
    int credits=0;
    int citations=0;
    bool canTalk=false;
    std::string dialogue;
    float stickX=0, stickY=0;
    Vec3 vehicle;
    std::vector<Box> ownedVehicles;
    float vehicleHeading=0;
    bool paused=false,driving=false,canInteract=false,sprinting=false,indoors=false,canEnter=false;
    int width=1,height=1;
};
struct ScreenControls {
    float radius, stickX, stickY, pauseX, pauseY, pauseRadius, actionX, actionY, actionRadius;
    ScreenControls(int width,int height);
};
class Renderer {
public:
    bool initialize(AAssetManager* assets);
    void shutdown();
    void draw(const World& world,const Frame& frame);
private:
    using Vertex=MeshVertex;
    struct Instance { Mat4 model; Vec3 tint; float phase,walking,pose,poseTime; };
    struct GpuMesh { GLuint vao=0,vertices=0,indices=0; GLsizei count=0; };
    static constexpr unsigned meshCount=static_cast<unsigned>(MeshKind::Count);
    static constexpr unsigned materialCount=static_cast<unsigned>(Material::Count);
    GLuint scene_=0, shadow_=0, ui_=0, sky_=0, vao_=0, vertices_=0, indices_=0, instances_=0;
    GLuint shadowFbo_=0, shadowDepth_=0, uiVao_=0, uiBuffer_=0;
    GLuint sceneFbo_=0, sceneColor_=0, sceneDepth_=0;
    GLuint surfaceTexture_=0;
    int sceneWidth_=0, sceneHeight_=0;
    float renderScale_=0.70f, slowTime_=0, fastTime_=0;
    AAssetManager* assets_=nullptr;
    static constexpr int shadowSize_=512;
    std::array<GpuMesh,meshCount> meshes_;
    static constexpr unsigned crowdCount=24;
    std::array<GpuMesh,crowdCount> crowdLod_;
    std::array<GLuint,crowdCount> crowdNormals_{};
    std::array<bool,crowdCount> crowdLoaded_{};
    std::array<bool,crowdCount> crowdFailed_{};
    std::array<GLuint,meshCount> modelTextures_{};
    std::array<GLuint,static_cast<unsigned>(Material::Count)> textures_{};
    GLint indexCount_=0;
    std::array<std::array<std::vector<Instance>,materialCount>,meshCount> batches_;
    std::array<std::vector<Instance>,meshCount> casters_;
    std::array<std::vector<Instance>,crowdCount> lodBatches_,lodCasters_;
    void uploadAndDraw(const std::vector<Instance>& instances,MeshKind mesh,bool low=false);
    void uploadMesh(GpuMesh& gpu,const MeshData& model);
    void instanceLayout();
    bool loadCrowd(unsigned index);
    void unloadCrowd(unsigned index);
    bool resizeScene(int width,int height);
    void drawUi(const Frame& frame);
    void uiCircle(float x,float y,float r,Vec3 color,float alpha);
    void uiShape(const std::vector<float>& points,GLenum mode,Vec3 color,float alpha);
    void uiText(const char* text,float x,float y,float scale,Vec3 color);
};
}
