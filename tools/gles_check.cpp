// PC check of the GLES backend: renders scenes offscreen through Mesa (EGL pbuffer + GLES3) and saves PNGs,
// so the phone renderer can be compared with the software rasterizer without a phone.
#include "app/app.h"
#include "core/raster_cpu.h"
#include "games/td/td_game.h"
#include "games/td/td_autoplay.h"
#include "platform/android/gles_backend.h"
#include <EGL/egl.h>
#include <cstdio>
#include <cstdlib>

using namespace pg;

int main(int argc, char** argv) {
    int W = 1280, H = 720;
    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(dpy, nullptr, nullptr)) { std::puts("no EGL"); return 1; }
    const EGLint cfgAttr[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                              EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE}; // no MSAA here: glReadPixels can't read a multisampled buffer
    EGLConfig cfg; EGLint n = 0;
    if (!eglChooseConfig(dpy, cfgAttr, &cfg, 1, &n) || !n) { std::puts("no config"); return 1; }
    const EGLint pb[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE};
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pb);
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttr);
    if (!eglMakeCurrent(dpy, surf, surf, ctx)) { std::puts("makeCurrent failed"); return 1; }
    GlesRenderer r;
    if (!r.init()) { std::puts("renderer init failed"); return 1; }

    App app; app.init("/tmp/pg_gles_saves"); app.resize(float(W), float(H));
    auto dump = [&](const char* path) {
        DrawList dl; app.render(dl);
        r.draw(dl, W, H, pal::bg);
        GLenum drawErr = glGetError();
        if (drawErr) std::printf("renderer glError=0x%x\n", drawErr);
        Image img; img.resize(W, H);
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, img.px.data());
        // flip vertically (GL origin is bottom-left)
        for (int y = 0; y < H / 2; ++y) for (int x = 0; x < W; ++x) std::swap(img.px[size_t(y) * W + x], img.px[size_t(H - 1 - y) * W + x]);
        GLenum err = glGetError();
        writePng(path, img);
        std::printf("%s glError=0x%x\n", path, err);
    };
    dump("shots/gles_launcher.png");
    app.launch("td", true);
    auto* g = dynamic_cast<td::TdGame*>(app.current());
    g->setStyle(td::Style::Iso); g->startMap(0);
    td::AutoPlayer bot;
    for (int i = 0; i < 30 * 90; ++i) { bot.step(g->sim()); g->sim().tick(); }
    g->selectTower(0);
    dump("shots/gles_td.png");
    app.onBack(); app.launch("sandbox", true);
    for (int i = 0; i < 120; ++i) app.update(1 / 60.f);
    dump("shots/gles_sandbox.png");
    app.onBack();
    for (int i = 0; i < 200; ++i) dump("/tmp/gles_loop.png"), app.update(1 / 60.f); // texture prune path
    r.shutdown();
    return 0;
}
