// PocketGames — OpenGL ES 3.0 backend. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "gles_backend.h"
#include <cstddef>
#ifdef __ANDROID__
#include <android/log.h>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "PocketGames", __VA_ARGS__)
#else
#include <cstdio>  // PC check build (tools/gles_check.cpp, Mesa)
#define LOGE(...) (std::fprintf(stderr, __VA_ARGS__), std::fprintf(stderr, "\n"))
#endif

namespace pg {

static const char* kVS = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;
uniform vec2 uScreen;
out vec2 vUv;
out vec4 vColor;
void main() {
    vUv = aUv;
    vColor = aColor;
    gl_Position = vec4(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

static const char* kFS = R"(#version 300 es
precision highp float; // mediump (fp16) can't address a 1024-px atlas precisely on Mali/Adreno
in vec2 vUv;
in vec4 vColor;
uniform sampler2D uTex;
uniform float uRgba;   // 0: font atlas (alpha in .r), 1: RGBA image
out vec4 frag;
void main() {
    vec4 t = texture(uTex, vUv);
    frag = mix(vec4(vColor.rgb, vColor.a * t.r), t * vColor, uRgba);
}
)";

static GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024]; glGetShaderInfoLog(s, sizeof log, nullptr, log);
        LOGE("shader compile failed: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool GlesRenderer::init() {
    GLuint vs = compile(GL_VERTEX_SHADER, kVS), fs = compile(GL_FRAGMENT_SHADER, kFS);
    if (!vs || !fs) return false;
    prog_ = glCreateProgram();
    glAttachShader(prog_, vs); glAttachShader(prog_, fs);
    glLinkProgram(prog_);
    glDeleteShader(vs); glDeleteShader(fs);
    GLint ok = 0; glGetProgramiv(prog_, GL_LINK_STATUS, &ok);
    if (!ok) { LOGE("program link failed"); return false; }
    uScreen_ = glGetUniformLocation(prog_, "uScreen");
    uTex_ = glGetUniformLocation(prog_, "uTex");
    uRgba_ = glGetUniformLocation(prog_, "uRgba");

    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, u));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)offsetof(Vertex, c));
    glBindVertexArray(0);

    const FontAtlas& A = FontAtlas::get();
    glGenTextures(1, &atlas_);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, A.w, A.h, 0, GL_RED, GL_UNSIGNED_BYTE, A.alpha.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

void GlesRenderer::abandon() {
    images_.clear();
    atlas_ = vbo_ = vao_ = prog_ = 0;
}

void GlesRenderer::shutdown() {
    for (auto& kv : images_) glDeleteTextures(1, &kv.second.id);
    images_.clear();
    if (atlas_) glDeleteTextures(1, &atlas_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (prog_) glDeleteProgram(prog_);
    atlas_ = vbo_ = vao_ = prog_ = 0;
}

GLuint GlesRenderer::textureFor(const Image& img) {
    auto it = images_.find(img.uid);
    if (it == images_.end()) {
        Tex t{0, img.version - 1, 0, 0, frame_};
        glGenTextures(1, &t.id);
        glBindTexture(GL_TEXTURE_2D, t.id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        it = images_.emplace(img.uid, t).first;
    }
    Tex& t = it->second;
    t.lastFrame = frame_;
    glBindTexture(GL_TEXTURE_2D, t.id);
    if (t.version != img.version) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        if (t.w != img.w || t.h != img.h) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.w, img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.px.data());
            t.w = img.w; t.h = img.h;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, img.w, img.h, GL_RGBA, GL_UNSIGNED_BYTE, img.px.data());
        }
        t.version = img.version;
    }
    return t.id;
}

void GlesRenderer::draw(const DrawList& dl, int fbW, int fbH, Color clear) {
    glViewport(0, 0, fbW, fbH);
    glClearColor((clear & 0xFF) / 255.f, ((clear >> 8) & 0xFF) / 255.f, ((clear >> 16) & 0xFF) / 255.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(prog_);
    glUniform2f(uScreen_, dl.width, dl.height);
    glUniform1i(uTex_, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(dl.verts.size() * sizeof(Vertex)), dl.verts.data(), GL_STREAM_DRAW);
    for (const DrawCmd& c : dl.cmds) {
        if (c.kind == DrawCmd::Tris) {
            if (!c.count) continue;
            glBindTexture(GL_TEXTURE_2D, atlas_);
            glUniform1f(uRgba_, 0.f);
            glDrawArrays(GL_TRIANGLES, GLint(c.first), GLsizei(c.count));
        } else if (c.img) {
            // blit: a quad with its own small vertex buffer upload
            textureFor(*c.img);
            glUniform1f(uRgba_, 1.f);
            Color w = 0xFFFFFFFFu;
            Vertex q[6] = {{c.dst.x, c.dst.y, 0, 0, w}, {c.dst.x + c.dst.w, c.dst.y, 1, 0, w}, {c.dst.x + c.dst.w, c.dst.y + c.dst.h, 1, 1, w},
                           {c.dst.x, c.dst.y, 0, 0, w}, {c.dst.x + c.dst.w, c.dst.y + c.dst.h, 1, 1, w}, {c.dst.x, c.dst.y + c.dst.h, 0, 1, w}};
            GLuint tmp; glGenBuffers(1, &tmp);
            glBindBuffer(GL_ARRAY_BUFFER, tmp);
            glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, x));
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, u));
            glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)offsetof(Vertex, c));
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDeleteBuffers(1, &tmp);
            // restore the main buffer bindings for the following triangle batches
            glBindBuffer(GL_ARRAY_BUFFER, vbo_);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, x));
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, u));
            glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)offsetof(Vertex, c));
        }
    }
    glBindVertexArray(0);
    // free textures of images that were not drawn for a while (e.g. the game was closed)
    ++frame_;
    for (auto it = images_.begin(); it != images_.end();) {
        if (frame_ - it->second.lastFrame > 120) { glDeleteTextures(1, &it->second.id); it = images_.erase(it); }
        else ++it;
    }
}

} // namespace pg
