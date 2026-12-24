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
    float stickX=0, stickY=0;
    Vec3 vehicle;
    float vehicleHeading=0;
    bool paused=false,driving=false,canInteract=false;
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
    struct Instance { Mat4 model; Vec3 tint; float phase,walking; };
    struct GpuMesh { GLuint vao=0,vertices=0,indices=0; GLsizei count=0; };
    static constexpr unsigned meshCount=static_cast<unsigned>(MeshKind::Count);
    static constexpr unsigned materialCount=static_cast<unsigned>(Material::Count);
    GLuint scene_=0, shadow_=0, ui_=0, sky_=0, vao_=0, vertices_=0, indices_=0, instances_=0;
    GLuint shadowFbo_=0, shadowDepth_=0, uiVao_=0, uiBuffer_=0;
    std::array<GpuMesh,meshCount> meshes_;
    std::array<GLuint,meshCount> modelTextures_{};
    std::array<GLuint,static_cast<unsigned>(Material::Count)> textures_{};
    GLint indexCount_=0;
    std::array<std::array<std::vector<Instance>,materialCount>,meshCount> batches_;
    std::array<std::vector<Instance>,meshCount> casters_;
    void uploadAndDraw(const std::vector<Instance>& instances,MeshKind mesh);
    void drawUi(const Frame& frame);
    void uiCircle(float x,float y,float r,Vec3 color,float alpha);
    void uiShape(const std::vector<float>& points,GLenum mode,Vec3 color,float alpha);
    void uiText(const char* text,float x,float y,float scale,Vec3 color);
};
}
