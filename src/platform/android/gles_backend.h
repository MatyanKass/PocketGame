// PocketGames — OpenGL ES 3.0 backend for DrawList. Copyright (c) 2026 MatyanKass. Apache-2.0.
#pragma once
#include "core/draw.h"
#include <GLES3/gl3.h>
#include <unordered_map>

namespace pg {

class GlesRenderer {
public:
    bool init();          // call with a current EGL context
    void shutdown();      // call before the context is destroyed (context must be current)
    void abandon();       // context already gone: forget GL names without calling GL
    void draw(const DrawList& dl, int fbW, int fbH, Color clear);

private:
    GLuint prog_ = 0, vbo_ = 0, vao_ = 0, atlas_ = 0;
    GLint uScreen_ = -1, uTex_ = -1, uRgba_ = -1;
    struct Tex { GLuint id; uint32_t version; int w, h; uint32_t lastFrame; };
    std::unordered_map<uint64_t, Tex> images_;
    uint32_t frame_ = 0;
    GLuint textureFor(const Image& img);
};

} // namespace pg
