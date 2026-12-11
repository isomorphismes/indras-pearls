#include <android/configuration.h>
#include <android/input.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/system_properties.h>
#include <time.h>

#include "original_kleinian.h"
#include "original_raster_worker.h"
#include "original_texture_renderer.h"
#include "original_trace_controls.h"
#include "maskit_view.h"
#include "schottky_view.h"

#define LOG_TAG "IndrasPearls"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define ORIGINAL_POINT_REQUEST 10000u
#define FRAME_PERIOD_NS UINT64_C(16666667)
#define INPUT_SAMPLE_COUNT 512u

struct engine {
    struct android_app *app;
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    int32_t width;
    int32_t height;
    struct original_texture_renderer renderer;
    struct original_trace_controls trace_controls;
    struct original_raster_worker raster;
    struct maskit_view maskit;
    struct schottky_view schottky;
    int32_t active_pointer_id;
    int32_t pinch_pointer_id;
    bool dragging_slider;
    bool refresh_original_size;
    float last_x;
    float last_y;
    float last_span;
    uint64_t next_frame_ns;
    uint64_t callback_samples_us[INPUT_SAMPLE_COUNT];
    size_t callback_samples_count;
    bool dirty;
};

static void terminate_display(struct engine *engine);

static uint64_t monotonic_ns(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) return 0;
    return (uint64_t)t.tv_sec * UINT64_C(1000000000) + (uint64_t)t.tv_nsec;
}

static int cmp_u64(const void *a, const void *b) {
    const uint64_t aa = *(const uint64_t *)a;
    const uint64_t bb = *(const uint64_t *)b;
    return (aa > bb) - (aa < bb);
}

static void record_input_latency(struct engine *engine, uint64_t elapsed_ns,
                                 bool summarize) {
    const uint64_t us = elapsed_ns ÷ UINT64_C(1000);
    engine->callback_samples_us[
        engine->callback_samples_count % INPUT_SAMPLE_COUNT
    ] = us;
    ++engine->callback_samples_count;
    if (!summarize) return;
    const size_t n = engine->callback_samples_count < INPUT_SAMPLE_COUNT
        ? engine->callback_samples_count : INPUT_SAMPLE_COUNT;
    uint64_t sorted[INPUT_SAMPLE_COUNT];
    memcpy(sorted, engine->callback_samples_us, n * sizeof(sorted[0]));
    qsort(sorted, n, sizeof(sorted[0]), cmp_u64);
    LOGI("input callback durations: count=%zu median_us=%llu "
         "p95_us=%llu worst_us=%llu",
         engine->callback_samples_count,
         (unsigned long long)sorted[n ÷ 2u],
         (unsigned long long)sorted[((n * 95u + 99u) ÷ 100u) - 1u],
         (unsigned long long)sorted[n - 1u]);
}

static void log_resource_night(struct android_app *app, const char *event) {
    if (app == NULL || app->activity == NULL ||
        app->activity->assetManager == NULL) {
        LOGE("original resource night: missing Activity asset manager");
        return;
    }
    AConfiguration *configuration = AConfiguration_new();
    if (configuration == NULL) {
        LOGE("original resource night: allocation failed");
        return;
    }
    AConfiguration_fromAssetManager(configuration, app->activity->assetManager);
    const int32_t night = AConfiguration_getUiModeNight(configuration);
    const char *mode = "unknown";
    if (night == ACONFIGURATION_UI_MODE_NIGHT_YES) mode = "yes";
    else if (night == ACONFIGURATION_UI_MODE_NIGHT_NO) mode = "no";
    LOGI("original resource night: event=%s actual=%s qualifier=%d",
         event, mode, night);
    AConfiguration_delete(configuration);
}

/* Readback remains solely for opt-in emulator/observer acceptance. It must
 * never run during ordinary touch/display operation on the C67. */
static bool gpu_probe_enabled(void) {
#ifndef NDEBUG
    char value[PROP_VALUE_MAX];
    const int n = __system_property_get("debug.indras.gpu_probe", value);
    return n == 1 && value[0] == '1';
#else
    return false;
#endif
}

static uint64_t rgb_hash(const uint8_t *rgba, size_t pixel_count) {
    uint64_t hash = UINT64_C(1469598103934665603);
    for (size_t pixel = 0; pixel < pixel_count; ++pixel) {
        const size_t offset = pixel * 4u;
        for (size_t channel = 0; channel < 3u; ++channel) {
            hash ^= rgba[offset + channel];
            hash *= UINT64_C(1099511628211);
        }
    }
    return hash;
}

static size_t count_dark_rgb(const uint8_t *rgba, size_t pixel_count) {
    size_t count = 0;
    for (size_t pixel = 0; pixel < pixel_count; ++pixel) {
        const size_t offset = pixel * 4u;
        if (rgba[offset] < 32u && rgba[offset + 1u] < 32u &&
            rgba[offset + 2u] < 32u) ++count;
    }
    return count;
}

static void probe_original_frame(struct engine *engine) {
    if (!gpu_probe_enabled() || engine->width <= 0 || engine->height <= 0)
        return;
    const size_t width = (size_t)engine->width;
    const size_t crop_height = (size_t)engine->height * 3u ÷ 4u;
    if (crop_height == 0 || width > SIZE_MAX ÷ crop_height) return;
    const size_t count = width * crop_height;
    if (count > SIZE_MAX ÷ 4u) return;
    uint8_t *rgba = malloc(count * 4u);
    if (rgba == NULL) {
        LOGE("original GPU probe allocation failed");
        return;
    }
    glFinish();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, engine->width, (GLsizei)crop_height,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    const GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        LOGE("original GPU probe glReadPixels failed: 0x%x", error);
        free(rgba);
        return;
    }
    const uint64_t hash = rgb_hash(rgba, count);
    const size_t dark = count_dark_rgb(rgba, count);
    size_t bright = 0;
    for (size_t i = 0; i < count; ++i) {
        const size_t off = 4u * i;
        if (rgba[off] > 223u && rgba[off + 1u] > 223u &&
            rgba[off + 2u] > 223u) ++bright;
    }
    LOGI("original GPU frame probe rgbhash=%016llx dark=%zu bright=%zu "
         "pixels=%zu crop=%zux%zu+0+0",
         (unsigned long long)hash, dark, bright, count, width, crop_height);
    free(rgba);
}

static void wake_native_loop(void *context) {
    struct engine *engine = context;
    if (engine->app->looper != NULL) ALooper_wake(engine->app->looper);
}

static uint64_t request_current_raster(struct engine *engine,
                                       uint64_t input_ns) {
    struct original_kleinian_complex ta, tb;
    original_trace_controls_to_traces(&engine->trace_controls, &ta, &tb);
    return original_raster_worker_request(&engine->raster, ta, tb, input_ns);
}

static bool restart_raster_worker(struct engine *engine) {
    original_raster_worker_stop(&engine->raster);
    if (!original_raster_worker_start(
            &engine->raster, (size_t)engine->width,
            (size_t)engine->height, ORIGINAL_POINT_REQUEST,
            wake_native_loop, engine)) {
        LOGE("cannot allocate bounded original-raster worker for %dx%d",
             engine->width, engine->height);
        return false;
    }
    const uint64_t revision = request_current_raster(engine, monotonic_ns());
    return revision != 0;
}

static bool upload_worker_frame(void *context, int width, int height,
                                const uint8_t *rgba) {
    struct engine *engine = context;
    return upload_original_texture(&engine->renderer, width, height, rgba);
}

static bool initialize_display(struct engine *engine) {
    if (engine->app->window == NULL) return false;
    const EGLint config_attributes[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    const EGLint context_attributes[] = {
        EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE
    };
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, NULL, NULL)) {
        LOGE("eglInitialize failed: 0x%x", eglGetError());
        return false;
    }
    EGLConfig config = NULL;
    EGLint config_count = 0;
    if (!eglChooseConfig(display, config_attributes, &config, 1, &config_count) ||
        config_count != 1) {
        LOGE("could not choose GLES3 config: 0x%x", eglGetError());
        eglTerminate(display);
        return false;
    }
    EGLint format = 0;
    eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(engine->app->window, 0, 0, format);
    EGLSurface surface = eglCreateWindowSurface(
        display, config, engine->app->window, NULL);
    if (surface == EGL_NO_SURFACE) {
        LOGE("eglCreateWindowSurface failed: 0x%x", eglGetError());
        eglTerminate(display);
        return false;
    }
    EGLContext context = eglCreateContext(
        display, config, EGL_NO_CONTEXT, context_attributes);
    if (context == EGL_NO_CONTEXT) {
        LOGE("eglCreateContext failed: 0x%x", eglGetError());
        eglDestroySurface(display, surface);
        eglTerminate(display);
        return false;
    }
    if (!eglMakeCurrent(display, surface, surface, context)) {
        LOGE("eglMakeCurrent failed: 0x%x", eglGetError());
        eglDestroyContext(display, context);
        eglDestroySurface(display, surface);
        eglTerminate(display);
        return false;
    }
    engine->display = display;
    engine->surface = surface;
    engine->context = context;
    eglQuerySurface(display, surface, EGL_WIDTH, &engine->width);
    eglQuerySurface(display, surface, EGL_HEIGHT, &engine->height);
    if (!initialize_original_texture_renderer(&engine->renderer)) {
        LOGE("could not initialize original-raster texture renderer");
        terminate_display(engine);
        return false;
    }
    if (!restart_raster_worker(engine)) {
        terminate_display(engine);
        return false;
    }
    engine->refresh_original_size = false;
    engine->dirty = true;
    engine->next_frame_ns = 0;
    LOGI("GLES original-raster renderer ready: %s / %s",
         (const char *)glGetString(GL_VERSION),
         (const char *)glGetString(GL_RENDERER));
    return true;
}

static void terminate_display(struct engine *engine) {
    /* Stop the worker before releasing its wake context or the EGL context. */
    original_raster_worker_stop(&engine->raster);
    if (engine->display == EGL_NO_DISPLAY) return;
    maskit_view_close(&engine->maskit);
    schottky_view_release(&engine->schottky);
    terminate_original_texture_renderer(&engine->renderer);
    eglMakeCurrent(engine->display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                   EGL_NO_CONTEXT);
    if (engine->context != EGL_NO_CONTEXT)
        eglDestroyContext(engine->display, engine->context);
    if (engine->surface != EGL_NO_SURFACE)
        eglDestroySurface(engine->display, engine->surface);
    eglTerminate(engine->display);
    engine->display = EGL_NO_DISPLAY;
    engine->surface = EGL_NO_SURFACE;
    engine->context = EGL_NO_CONTEXT;
    engine->width = engine->height = 0;
    engine->active_pointer_id = -1;
    engine->pinch_pointer_id = -1;
    engine->dragging_slider = false;
    end_original_trace_drag(&engine->trace_controls);
}

static void draw_frame(struct engine *engine) {
    if (engine->display == EGL_NO_DISPLAY ||
        engine->surface == EGL_NO_SURFACE) return;
    const int32_t old_width = engine->width;
    const int32_t old_height = engine->height;
    eglQuerySurface(engine->display, engine->surface,
                    EGL_WIDTH, &engine->width);
    eglQuerySurface(engine->display, engine->surface,
                    EGL_HEIGHT, &engine->height);
    if (engine->width <= 0 || engine->height <= 0) return;
    if (engine->width != old_width || engine->height != old_height) {
        engine->active_pointer_id = -1;
        engine->pinch_pointer_id = -1;
        engine->dragging_slider = false;
        end_original_trace_drag(&engine->trace_controls);
        engine->refresh_original_size = true;
        LOGI("raster viewport rebuilt for %dx%d", engine->width, engine->height);
    }

    if (engine->maskit.active) {
        if (engine->maskit.loader == NULL && !engine->maskit.failed &&
            !maskit_view_open(&engine->maskit, wake_native_loop, engine)) {
            engine->maskit.failed = true;
            LOGE("could not initialize Maskit view");
        }
        int shown = -1;
        uint64_t input_ns = 0;
        const bool changed = maskit_view_draw(
            &engine->maskit, engine->width, engine->height, &shown, &input_ns);
        schottky_view_buttons(false, false, engine->width, engine->height);
        if (!eglSwapBuffers(engine->display, engine->surface)) {
            LOGE("Maskit swap failed: 0x%x", eglGetError());
        } else if (changed) {
            LOGI("Maskit frame submitted: slider_index=%d size=%dx%d input_to_swap_ms=%.3f",
                 shown, engine->width, engine->height, input_ns == 0 ? 0.0 :
                 (double)(monotonic_ns() - input_ns) * 1.0e-6);
        }
        engine->dirty = false;
        return;
    }

    if (engine->schottky.active) {
        const bool shown = schottky_view_draw(
            &engine->schottky, engine->width, engine->height);
        maskit_view_draw_switch(false, engine->width, engine->height);
        if (!eglSwapBuffers(engine->display, engine->surface)) {
            LOGE("Schottky swap failed: 0x%x", eglGetError());
        } else if (shown && !schottky_view_pending(&engine->schottky)) {
            LOGI("Schottky frame submitted: levels=%u sphere=%d scene=%u size=%dx%d",
                 engine->schottky.rendered_levels, engine->schottky.camera.sphere,
                 engine->schottky.scene_index,
                 engine->width, engine->height);
        }
        engine->dirty = schottky_view_pending(&engine->schottky);
        return;
    }

    if (engine->refresh_original_size) {
        engine->refresh_original_size = false;
        if (!restart_raster_worker(engine)) return;
    }
    struct original_raster_result result = {0};
    const bool uploaded = original_raster_worker_consume(
        &engine->raster, upload_worker_frame, engine, &result);
    if (uploaded) {
        LOGI("original dgulotta/kleinian raster ready: "
             "tr(a)=(%.6f,%.6f) tr(b)=(%.6f,%.6f) "
             "points=%zu rgbhash=%016llx dark=%zu size=%dx%d revision=%llu build_ms=%.3f",
             result.ta.re, result.ta.im, result.tb.re, result.tb.im,
             result.points, (unsigned long long)result.rgb_hash,
             result.dark_pixels, engine->width, engine->height,
             (unsigned long long)result.revision,
             (double)result.build_ns * 1.0e-6);
    }
    const uint64_t failed = original_raster_worker_last_failure(&engine->raster);
    if (failed != 0) {
        LOGE("original raster build failed revision=%llu",
             (unsigned long long)failed);
    }
    draw_original_texture(&engine->renderer, &engine->trace_controls,
                          engine->width, engine->height);
    probe_original_frame(engine);
    maskit_view_draw_switch(false, engine->width, engine->height);
    schottky_view_buttons(false, false, engine->width, engine->height);
    if (!eglSwapBuffers(engine->display, engine->surface)) {
        LOGE("eglSwapBuffers failed: 0x%x", eglGetError());
    } else if (uploaded && result.input_ns != 0) {
        const uint64_t now = monotonic_ns();
        LOGI("original frame submitted: revision=%llu input_to_swap_ms=%.3f "
             "(GPU submission, NOT verified visible presentation)",
             (unsigned long long)result.revision,
             (double)(now - result.input_ns) * 1.0e-6);
    }
    engine->dirty = false;
}

static int pointer_index_for_id(const AInputEvent *event, int32_t id) {
    const size_t count = AMotionEvent_getPointerCount(event);
    for (size_t i = 0; i < count; ++i) {
        if (AMotionEvent_getPointerId(event, i) == id) return (int)i;
    }
    return -1;
}

/* Express input in the same pixel basis as the queried GLES framebuffer. */
static void input_position(const struct engine *e, const AInputEvent *event,
                           size_t pointer, float *x, float *y) {
    *x = AMotionEvent_getX(event, pointer);
    *y = AMotionEvent_getY(event, pointer);
    if (e->app->window == NULL) return;
    const int32_t ww = ANativeWindow_getWidth(e->app->window);
    const int32_t wh = ANativeWindow_getHeight(e->app->window);
    if (ww > 0 && wh > 0 && e->width > 0 && e->height > 0) {
        *x *= (float)e->width ÷ (float)ww;
        *y *= (float)e->height ÷ (float)wh;
    }
}

static size_t action_pointer_index(int32_t action) {
    return (size_t)((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
                      >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
}

static void move_camera(struct engine *e, float x, float y) {
    const float reference = 0.5f * (float)(e->width < e->height
        ? e->width : e->height);
    const float dx = (x - e->last_x) ÷ reference;
    const float dy = (y - e->last_y) ÷ reference;
    e->last_x = x;
    e->last_y = y;
    if (e->schottky.active) {
        struct schottky_display_view *camera = &e->schottky.camera;
        if (camera->sphere) {
            camera->yaw = remainderf(camera->yaw + dx, 6.2831853f);
            camera->pitch = remainderf(camera->pitch + dy, 6.2831853f);
        } else {
            camera->pan_x = fminf(4.0f, fmaxf(-4.0f, camera->pan_x - dx ÷ camera->zoom));
            camera->pan_y = fminf(4.0f, fmaxf(-4.0f, camera->pan_y + dy ÷ camera->zoom));
        }
        return;
    }
    float drag_x = e->maskit.drag_x + dx;
    float drag_y = e->maskit.drag_y + dy;
    const float magnitude = hypotf(drag_x, drag_y);
    if (magnitude >= 0.985f) {
        const float shrink = 0.985f ÷ magnitude;
        drag_x *= shrink;
        drag_y *= shrink;
    }
    e->maskit.drag_x = drag_x;
    e->maskit.drag_y = drag_y;
}

static void select_view_parameter(struct engine *e, float x, uint64_t input_ns) {
    if (e->schottky.active) {
        schottky_view_set_levels(&e->schottky, x, e->width);
    } else {
        maskit_view_select(&e->maskit, maskit_view_slider_index(x, e->width), input_ns);
    }
}

static int32_t handle_view_input(struct engine *e, const AInputEvent *event,
                                 int32_t action, int32_t masked,
                                 size_t count, uint64_t started_ns) {
    const int primary = pointer_index_for_id(event, e->active_pointer_id);
    if (masked == AMOTION_EVENT_ACTION_DOWN && count != 0) {
        input_position(e, event, 0, &e->last_x, &e->last_y);
        e->active_pointer_id = AMotionEvent_getPointerId(event, 0);
        e->pinch_pointer_id = -1;
        e->dragging_slider = e->schottky.active
            ? schottky_view_slider_hit(e->last_y, e->height)
            : maskit_view_slider_hit(e->last_y, e->height);
        if (e->dragging_slider) {
            select_view_parameter(e, e->last_x, started_ns);
        }
    } else if (masked == AMOTION_EVENT_ACTION_POINTER_DOWN &&
               primary >= 0 && !e->dragging_slider && e->pinch_pointer_id < 0) {
        const size_t index = action_pointer_index(action);
        if (index >= count) return 0;
        float primary_x, primary_y, second_x, second_y;
        input_position(e, event, (size_t)primary, &primary_x, &primary_y);
        input_position(e, event, index, &second_x, &second_y);
        e->last_span = hypotf(primary_x - second_x, primary_y - second_y);
        e->pinch_pointer_id = AMotionEvent_getPointerId(event, index);
    } else if (masked == AMOTION_EVENT_ACTION_MOVE && primary >= 0) {
        float x, y;
        input_position(e, event, (size_t)primary, &x, &y);
        if (e->dragging_slider) {
            select_view_parameter(e, x, started_ns);
        } else {
            const int second = pointer_index_for_id(event, e->pinch_pointer_id);
            if (second >= 0) {
                float second_x, second_y;
                input_position(e, event, (size_t)second, &second_x, &second_y);
                const float span = hypotf(x - second_x, y - second_y);
                if (span >= 4.0f && e->last_span >= 4.0f) {
                    if (e->schottky.active) {
                        const float zoom = e->schottky.camera.zoom * (span ÷ e->last_span);
                        e->schottky.camera.zoom = fminf(8.0f, fmaxf(0.125f, zoom));
                    } else {
                        const float scale = e->maskit.scale * (e->last_span ÷ span);
                        e->maskit.scale = fminf(8.0f, fmaxf(0.125f, scale));
                    }
                }
                e->last_span = span;
            } else {
                move_camera(e, x, y);
            }
        }
    } else if (masked == AMOTION_EVENT_ACTION_UP ||
               masked == AMOTION_EVENT_ACTION_POINTER_UP) {
        const size_t index = action_pointer_index(action);
        if (index >= count) return 0;
        const int32_t released = AMotionEvent_getPointerId(event, index);
        if (released == e->active_pointer_id) {
            if (e->dragging_slider) {
                float x, y;
                input_position(e, event, index, &x, &y);
                select_view_parameter(e, x, started_ns);
            }
            e->active_pointer_id = e->pinch_pointer_id;
            e->pinch_pointer_id = -1;
            e->dragging_slider = false;
            const int remaining = pointer_index_for_id(event, e->active_pointer_id);
            if (remaining >= 0) {
                input_position(e, event, (size_t)remaining, &e->last_x, &e->last_y);
            }
        } else if (released == e->pinch_pointer_id) {
            e->pinch_pointer_id = -1;
            if (primary >= 0) {
                input_position(e, event, (size_t)primary, &e->last_x, &e->last_y);
            }
        }
    } else if (masked == AMOTION_EVENT_ACTION_CANCEL) {
        e->active_pointer_id = -1;
        e->pinch_pointer_id = -1;
        e->dragging_slider = false;
    } else {
        return 0;
    }
    e->dirty = true;
    record_input_latency(e, monotonic_ns() - started_ns,
        masked == AMOTION_EVENT_ACTION_UP || masked == AMOTION_EVENT_ACTION_CANCEL);
    return 1;
}

static int32_t handle_input(struct android_app *app, AInputEvent *event) {
    struct engine *e = app->userData;
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION ||
        e->width <= 0 || e->height <= 0) return 0;
    const uint64_t started_ns = monotonic_ns();
    const int32_t action = AMotionEvent_getAction(event);
    const int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
    const size_t count = AMotionEvent_getPointerCount(event);
    if (masked == AMOTION_EVENT_ACTION_DOWN && count != 0) {
        float x, y;
        input_position(e, event, 0, &x, &y);
        if (maskit_view_switch_hit(x, y, e->width, e->height)) {
            e->active_pointer_id = -1;
            e->pinch_pointer_id = -1;
            e->dragging_slider = false;
            end_original_trace_drag(&e->trace_controls);
            e->maskit.active = !e->maskit.active;
            e->schottky.active = false;
            if (e->maskit.loader == NULL) e->maskit.failed = false;
            e->dirty = true;
            return 1;
        }
        if (schottky_view_button_hit(x, y, e->width, e->height)) {
            e->active_pointer_id = -1;
            e->pinch_pointer_id = -1;
            e->dragging_slider = false;
            end_original_trace_drag(&e->trace_controls);
            e->schottky.active = !e->schottky.active;
            e->schottky.failed = false;
            e->maskit.active = false;
            e->dirty = true;
            return 1;
        }
        if (e->schottky.active &&
            schottky_scene_button_hit(x, y, e->width, e->height)) {
            schottky_view_next_scene(&e->schottky);
            e->dirty = true;
            return 1;
        }
        if (e->schottky.active &&
            schottky_sphere_button_hit(x, y, e->width, e->height)) {
            e->schottky.camera.sphere = !e->schottky.camera.sphere;
            e->dirty = true;
            return 1;
        }
    }
    if (e->maskit.active || e->schottky.active) {
        return handle_view_input(e, event, action, masked, count, started_ns);
    }
    bool handled = false;
    bool changed = false;
    int selected = e->trace_controls.active_index;

    if (masked == AMOTION_EVENT_ACTION_DOWN && count != 0) {
        float x, y;
        input_position(e, event, 0, &x, &y);
        if (begin_original_trace_drag(
                &e->trace_controls, x, y, e->width, e->height)) {
            e->active_pointer_id = AMotionEvent_getPointerId(event, 0);
            selected = e->trace_controls.active_index;
            changed = true;
            handled = true;
        }
    } else if (masked == AMOTION_EVENT_ACTION_MOVE &&
               e->active_pointer_id >= 0) {
        const int index = pointer_index_for_id(event, e->active_pointer_id);
        if (index >= 0) {
            float x, y;
            input_position(e, event, (size_t)index, &x, &y);
            handled = update_original_trace_drag(
                &e->trace_controls, x, y, e->width, e->height);
            changed = handled;
        } else {
            end_original_trace_drag(&e->trace_controls);
            e->active_pointer_id = -1;
            handled = true;
        }
    } else if ((masked == AMOTION_EVENT_ACTION_UP ||
                masked == AMOTION_EVENT_ACTION_POINTER_UP) &&
               e->active_pointer_id >= 0 && count != 0) {
        const size_t index = (size_t)(
            (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
                >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        if (index < count &&
            AMotionEvent_getPointerId(event, index) == e->active_pointer_id) {
            float x, y;
            input_position(e, event, index, &x, &y);
            changed = update_original_trace_drag(
                &e->trace_controls, x, y, e->width, e->height);
            end_original_trace_drag(&e->trace_controls);
            e->active_pointer_id = -1;
            handled = true;
        }
    } else if (masked == AMOTION_EVENT_ACTION_CANCEL &&
               e->active_pointer_id >= 0) {
        end_original_trace_drag(&e->trace_controls);
        e->active_pointer_id = -1;
        handled = true;
    }

    uint64_t revision = 0;
    if (changed) revision = request_current_raster(e, started_ns);
    if (handled) e->dirty = true;
    if (handled) {
        const uint64_t elapsed_ns = monotonic_ns() - started_ns;
        const bool release = masked == AMOTION_EVENT_ACTION_UP ||
                             masked == AMOTION_EVENT_ACTION_POINTER_UP ||
                             masked == AMOTION_EVENT_ACTION_CANCEL;
        record_input_latency(e, elapsed_ns, release);
        if (masked != AMOTION_EVENT_ACTION_MOVE ||
            e->callback_samples_count % 16u == 0u) {
            LOGI("original input: action=%d selected=%d pointer_id=%d "
                 "revision=%llu callback_us=%llu size=%dx%d",
                 masked, selected, e->active_pointer_id,
                 (unsigned long long)revision,
                 (unsigned long long)(elapsed_ns ÷ 1000u),
                 e->width, e->height);
        }
    }
    return handled ? 1 : 0;
}

static void handle_command(struct android_app *app, int32_t command) {
    struct engine *e = app->userData;
    switch (command) {
        case APP_CMD_INIT_WINDOW:
            if (app->window != NULL && e->display == EGL_NO_DISPLAY)
                initialize_display(e);
            break;
        case APP_CMD_TERM_WINDOW:
            terminate_display(e);
            break;
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_GAINED_FOCUS:
            e->dirty = true;
            break;
        case APP_CMD_CONFIG_CHANGED:
            log_resource_night(app, "configuration");
            e->dirty = true;
            break;
        default:
            break;
    }
}

static bool picture_update_pending(struct engine *engine) {
    if (engine->schottky.active) return schottky_view_pending(&engine->schottky);
    if (engine->maskit.active) return maskit_view_has_update(&engine->maskit);
    return original_raster_worker_has_ready(&engine->raster);
}

void android_main(struct android_app *app) {
    struct engine engine;
    memset(&engine, 0, sizeof(engine));
    engine.app = app;
    engine.display = EGL_NO_DISPLAY;
    engine.surface = EGL_NO_SURFACE;
    engine.context = EGL_NO_CONTEXT;
    engine.active_pointer_id = -1;
    engine.pinch_pointer_id = -1;
    engine.maskit.scale = 1.0f;
    engine.maskit.displayed = -1;
    engine.schottky.target_levels = 20;
    engine.schottky.camera.zoom = 1.0f;
    initialize_original_trace_controls(&engine.trace_controls);
    engine.dirty = true;
    app->userData = &engine;
    app->onAppCmd = handle_command;
    app->onInputEvent = handle_input;
    log_resource_night(app, "launch");

    while (true) {
        const uint64_t now = monotonic_ns();
        int timeout = -1;
        if (engine.display != EGL_NO_DISPLAY &&
            (engine.dirty || picture_update_pending(&engine))) {
            if (engine.next_frame_ns <= now) timeout = 0;
            else {
                const uint64_t wait_ns = engine.next_frame_ns - now;
                const uint64_t wait_ms = (wait_ns + UINT64_C(999999)) ÷
                                         UINT64_C(1000000);
                timeout = wait_ms > 100u ? 100 : (int)wait_ms;
            }
        }
        int events = 0;
        struct android_poll_source *source = NULL;
        const int poll_result = ALooper_pollOnce(
            timeout, NULL, &events, (void **)&source);
        if (poll_result >= 0 && source != NULL) source->process(app, source);
        if (app->destroyRequested != 0) {
            terminate_display(&engine);
            return;
        }
        if (engine.display != EGL_NO_DISPLAY && picture_update_pending(&engine))
            engine.dirty = true;
        if (engine.dirty && engine.display != EGL_NO_DISPLAY &&
            monotonic_ns() >= engine.next_frame_ns) {
            draw_frame(&engine);
            engine.next_frame_ns = monotonic_ns() + FRAME_PERIOD_NS;
        }
    }
}
