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
    float stickX=0, stickY=0;
    bool paused=false;
    int width=1,height=1;
};
struct ScreenControls {
    float radius, stickX, stickY, pauseX, pauseY, pauseRadius;
    ScreenControls(int width,int height);
};
class Renderer {
public:
    bool initialize(AAssetManager* assets);
    void shutdown();
    void draw(const World& world,const Frame& frame);
private:
    using Vertex=MeshVertex;
    struct Instance { Mat4 model; Vec3 tint; };
    GLuint scene_=0, shadow_=0, ui_=0, vao_=0, vertices_=0, indices_=0, instances_=0;
    GLuint shadowFbo_=0, shadowDepth_=0, uiVao_=0, uiBuffer_=0;
    GLuint modelVao_=0, modelVertices_=0, modelIndices_=0;
    GLsizei modelIndexCount_=0;
    std::array<GLuint,static_cast<unsigned>(Material::Count)> textures_{};
    GLint indexCount_=0;
    std::array<std::vector<Instance>,static_cast<unsigned>(Material::Count)> batches_;
    std::vector<Instance> casters_;
    std::array<std::vector<Instance>,static_cast<unsigned>(Material::Count)> modelBatches_;
    std::vector<Instance> modelCasters_;
    void uploadAndDraw(const std::vector<Instance>& instances,bool model=false);
    void drawUi(const Frame& frame);
    void uiCircle(float x,float y,float r,Vec3 color,float alpha);
    void uiShape(const std::vector<float>& points,GLenum mode,Vec3 color,float alpha);
};
}
