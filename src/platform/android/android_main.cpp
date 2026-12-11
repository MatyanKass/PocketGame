// PocketGames — Android entry point (NativeActivity, no Java code). Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "app/app.h"
#include "gles_backend.h"
#include <EGL/egl.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <ctime>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "PocketGames", __VA_ARGS__)

namespace {

struct Engine {
    android_app* app = nullptr;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    EGLConfig config = nullptr;
    int w = 0, h = 0;
    bool focused = false, ready = false;
    pg::App game;
    pg::GlesRenderer renderer;
    pg::DrawList dl;
    double lastTime = 0;
};

double now() {
    timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

bool chooseConfig(Engine& e, bool msaa) {
    const EGLint attribs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                              EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 0,
                              EGL_SAMPLE_BUFFERS, msaa ? 1 : 0, EGL_SAMPLES, msaa ? 4 : 0, EGL_NONE};
    EGLint n = 0;
    return eglChooseConfig(e.display, attribs, &e.config, 1, &n) && n > 0;
}

bool initDisplay(Engine& e) {
    if (e.display == EGL_NO_DISPLAY) {
        e.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (e.display == EGL_NO_DISPLAY || !eglInitialize(e.display, nullptr, nullptr) ||
            (!chooseConfig(e, true) && !chooseConfig(e, false))) { // 4x MSAA = smooth edges
            if (e.display != EGL_NO_DISPLAY) eglTerminate(e.display);
            e.display = EGL_NO_DISPLAY;
            return false;
        }
    }
    e.surface = eglCreateWindowSurface(e.display, e.config, e.app->window, nullptr);
    if (e.surface == EGL_NO_SURFACE) return false;
    if (e.context == EGL_NO_CONTEXT) {
        const EGLint ctx[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        e.context = eglCreateContext(e.display, e.config, EGL_NO_CONTEXT, ctx);
        if (e.context == EGL_NO_CONTEXT || !eglMakeCurrent(e.display, e.surface, e.surface, e.context)) return false;
        if (!e.renderer.init()) return false;
    } else if (!eglMakeCurrent(e.display, e.surface, e.surface, e.context)) {
        return false;
    }
    eglQuerySurface(e.display, e.surface, EGL_WIDTH, &e.w);
    eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &e.h);
    e.game.resize(float(e.w), float(e.h));
    e.ready = true;
    e.lastTime = now();
    return true;
}

// The window goes away when the app is backgrounded: drop the surface, keep the GL context
// (most devices preserve it; if it is lost, termDisplay(full=true) rebuilds everything).
void termSurface(Engine& e) {
    if (e.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(e.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (e.surface != EGL_NO_SURFACE) eglDestroySurface(e.display, e.surface);
    }
    e.surface = EGL_NO_SURFACE;
    e.ready = false;
}

void termDisplay(Engine& e) {
    termSurface(e);
    if (e.display != EGL_NO_DISPLAY) {
        if (e.context != EGL_NO_CONTEXT) {
            eglMakeCurrent(e.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglDestroyContext(e.display, e.context);
        }
        eglTerminate(e.display);
    }
    e.display = EGL_NO_DISPLAY;
    e.context = EGL_NO_CONTEXT;
}

void drawFrame(Engine& e) {
    if (!e.ready) return;
    double t = now();
    float dt = float(t - e.lastTime);
    e.lastTime = t;
    EGLint w = 0, h = 0;
    eglQuerySurface(e.display, e.surface, EGL_WIDTH, &w);
    eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &h);
    if (w != e.w || h != e.h) { e.w = w; e.h = h; e.game.resize(float(w), float(h)); }
    e.game.update(e.focused ? dt : 0.f); // without focus (split screen, shade) keep drawing but freeze the game
    e.game.render(e.dl);
    e.renderer.draw(e.dl, e.w, e.h, pg::pal::bg);
    if (!eglSwapBuffers(e.display, e.surface)) {
        EGLint err = eglGetError();
        if (err == EGL_CONTEXT_LOST) { LOGI("context lost, rebuilding"); e.renderer.abandon(); termDisplay(e); initDisplay(e); }
    }
}

int32_t onInput(android_app* app, AInputEvent* ev) {
    Engine& e = *static_cast<Engine*>(app->userData);
    if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_KEY) {
        if (AKeyEvent_getKeyCode(ev) == AKEYCODE_BACK) {
            if (AKeyEvent_getAction(ev) == AKEY_EVENT_ACTION_UP && !e.game.onBack()) {
                e.game.pause();
                ANativeActivity_finish(app->activity);
            }
            return 1; // we handle back ourselves
        }
        return 0;
    }
    if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION) return 0;
    int32_t action = AMotionEvent_getAction(ev);
    int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
    size_t index = size_t((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    pg::InputEvent ie;
    auto fill = [&](size_t i) { ie.id = AMotionEvent_getPointerId(ev, i); ie.x = AMotionEvent_getX(ev, i); ie.y = AMotionEvent_getY(ev, i); };
    switch (masked) {
        case AMOTION_EVENT_ACTION_DOWN: case AMOTION_EVENT_ACTION_POINTER_DOWN:
            ie.type = pg::InputEvent::Down; fill(masked == AMOTION_EVENT_ACTION_DOWN ? 0 : index); e.game.input(ie); break;
        case AMOTION_EVENT_ACTION_MOVE:
            for (size_t i = 0; i < AMotionEvent_getPointerCount(ev); ++i) { ie.type = pg::InputEvent::Move; fill(i); e.game.input(ie); }
            break;
        case AMOTION_EVENT_ACTION_UP: case AMOTION_EVENT_ACTION_POINTER_UP:
            ie.type = pg::InputEvent::Up; fill(masked == AMOTION_EVENT_ACTION_POINTER_UP ? index : 0); e.game.input(ie); break;
        case AMOTION_EVENT_ACTION_CANCEL: // e.g. a system edge swipe took over: release every finger without clicking
            for (size_t i = 0; i < AMotionEvent_getPointerCount(ev); ++i) { ie.type = pg::InputEvent::Cancel; fill(i); e.game.input(ie); }
            break;
        default: break;
    }
    return 1;
}

void onCmd(android_app* app, int32_t cmd) {
    Engine& e = *static_cast<Engine*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW: if (app->window && !initDisplay(e)) LOGI("EGL init failed"); break;
        case APP_CMD_TERM_WINDOW: e.game.pause(); termSurface(e); break;
        case APP_CMD_GAINED_FOCUS: e.focused = true; e.lastTime = now(); break;
        case APP_CMD_LOST_FOCUS: e.focused = false; e.game.pause(); break;
        case APP_CMD_PAUSE: case APP_CMD_SAVE_STATE: case APP_CMD_STOP: e.game.pause(); break;
        case APP_CMD_DESTROY: e.game.pause(); break;
        default: break;
    }
}

} // namespace

void android_main(android_app* app) {
    Engine engine;
    engine.app = app;
    app->userData = &engine;
    app->onAppCmd = onCmd;
    app->onInputEvent = onInput;
    engine.game.init(app->activity->internalDataPath ? app->activity->internalDataPath : ".");
    while (true) {
        int events;
        android_poll_source* source = nullptr;
        // render continuously while visible & focused; otherwise block until something happens
        int timeout = engine.ready ? 0 : -1;
        while (ALooper_pollOnce(timeout, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) {
                engine.game.pause();
                if (engine.ready) engine.renderer.shutdown(); // context still current
                else engine.renderer.abandon();
                termDisplay(engine);
                return;
            }
            timeout = engine.ready ? 0 : -1;
        }
        if (engine.ready) drawFrame(engine);
    }
}
