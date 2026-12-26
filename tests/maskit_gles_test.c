#include "maskit_renderer.h"
#include "maskit_scene.h"
#include "maskit_view.h"

#include <EGL/egl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define REQUIRE(expr) do { if (!(expr)) { \
    fprintf(stderr, "Check failed on line %d (%s)\n", __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while (0)

static EGLContext context;
static EGLDisplay display;
static EGLSurface surface;

static void open_context(int width, int height) {
    const EGLint attributes[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    const EGLint size[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLint n = 0;
    EGLConfig config;
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    REQUIRE(display != EGL_NO_DISPLAY);
    REQUIRE(eglInitialize(display, NULL, NULL));
    REQUIRE(eglBindAPI(EGL_OPENGL_ES_API));
    REQUIRE(eglChooseConfig(display, attributes, &config, 1, &n) && n == 1);
    surface = eglCreatePbufferSurface(display, config, size);
    REQUIRE(surface != EGL_NO_SURFACE);
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
    REQUIRE(context != EGL_NO_CONTEXT);
    REQUIRE(eglMakeCurrent(display, surface, surface, context));
    printf("%s on %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
}

static void close_context(void) {
    REQUIRE(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
    REQUIRE(eglDestroyContext(display, context));
    REQUIRE(eglDestroySurface(display, surface));
    REQUIRE(eglTerminate(display));
}

/* The square probes are stable interior pixels from the pinned WGSL render.
   GL readback is bottom-first. Public probe coordinates start at top left. */
enum { N = 385, STRIDE = 4 * N, TALL = N + 80 };
static uint8_t texture[MASKIT_RGBA_CAPACITY];
static uint8_t result[STRIDE * TALL];
static uint8_t square[STRIDE * N];

static void probe(int x, int y, int step, int side, int bits) {
    const uint8_t *p = result + (N - 1 - y) * STRIDE + x * 4;
    if (p[0] != step || p[1] != side || p[2] != bits || p[3] != 255) {
        fprintf(stderr, "(%d,%d) got %u %u %u %u, expected %d %d %d 255\n",
                x, y, p[0], p[1], p[2], p[3], step, side, bits);
        exit(EXIT_FAILURE);
    }
}

static void save(const char *directory, const char *name) {
    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/%s.rgba", directory, name);
    REQUIRE(n > 0 && (size_t)n < sizeof(path));
    FILE *file = fopen(path, "wbx");
    REQUIRE(file);
    REQUIRE(fwrite(result, 1, sizeof(square), file) == sizeof(square));
    REQUIRE(fclose(file) == 0);
}

static void wake_test_loop(void *ignored) {
    (void)ignored;
}

static void wait_for_classifier(struct maskit_view *view) {
    const struct timespec delay = {0, 5000000};
    for (int attempt = 0; attempt < 400; ++attempt) {
        if (maskit_view_has_update(view)) return;
        (void)nanosleep(&delay, NULL);
    }
    REQUIRE(maskit_view_has_update(view));
}

static void check_view_updates(void) {
    struct maskit_view view = {.active = true, .scale = 1.0f};
    maskit_view_select(&view, 50, 501);
    REQUIRE(maskit_view_open(&view, wake_test_loop, NULL));
    wait_for_classifier(&view);
    int displayed = -1;
    uint64_t input_ns = 0;
    REQUIRE(maskit_view_draw(&view, N, TALL, &displayed, &input_ns));
    REQUIRE(displayed == 50 && input_ns == 501);

    /* Force a completed but not yet uploaded buffer, then supersede it.
     * The very next upload must be the final selection and timestamp. */
    maskit_view_select(&view, 100, 1001);
    wait_for_classifier(&view);
    maskit_view_select(&view, 150, 1501);
    maskit_view_select(&view, 200, 2001);
    REQUIRE(view.displayed == 50 && view.texture_ready);
    wait_for_classifier(&view);
    REQUIRE(maskit_view_draw(&view, N, TALL, &displayed, &input_ns));
    REQUIRE(displayed == 200 && input_ns == 2001);

    maskit_view_close(&view);
    REQUIRE(maskit_view_open(&view, wake_test_loop, NULL));
    wait_for_classifier(&view);
    REQUIRE(maskit_view_draw(&view, N, TALL, &displayed, &input_ns));
    REQUIRE(displayed == 200 && input_ns == 0);
    maskit_view_close(&view);
}

int main(int argc, char **argv) {
    REQUIRE(argc == 1 || argc == 2);
    MaskitRenderer r;
    struct maskit_scene scene;
    open_context(N, TALL);
    REQUIRE(maskit_renderer_init(&r));
    REQUIRE(!maskit_renderer_draw(&r, N, N, 0, 0, 1, MASKIT_COLOR));
    const int states[] = {-1, 0, 50, 100, 150, 200, 150};
    const char *names[] = {"opening", "zero", "half", "one", "shift", "two", "camera"};
    for (int i = 0; i < 7; ++i) {
        if (states[i] < 0) {
            REQUIRE(maskit_scene_build(&scene, 0, 1, 0, 2, texture, sizeof(texture)));
        } else {
            REQUIRE(maskit_scene_slider(&scene, states[i], texture, sizeof(texture)));
        }
        REQUIRE(maskit_renderer_upload(&r, &scene));
        float x = i == 6 ? 0.15f : 0;
        float y = i == 6 ? 0.10f : 0;
        float scale = i == 6 ? 0.90f : 1;
        REQUIRE(maskit_renderer_readback(&r, N, N, x, y, scale, MASKIT_ORBIT,
                                         result, sizeof(result)));
        if (argc == 2) save(argv[1], names[i]);
        if (i == 0) {
            probe(192, 23, 1, 1, 0);
            probe(192, 335, 0, 2, 1);
            memcpy(square, result, sizeof(square));
        }
        if (i == 1) REQUIRE(!memcmp(square, result, sizeof(square)));
        if (i == 3) probe(264, 58, 2, 1, 0);
        if (i == 4) {
            /* Green +2 followed by the inverse, blue -2 followed by the
               forward map. Reversing the shifts traps both orbits. */
            probe(204, 204, 7, 2, 3);
            probe(106, 160, 5, 1, 4);
            probe(297, 171, 10, 1, 0);
            probe(87, 213, 9, 2, 1);
            memcpy(square, result, sizeof(square));
            REQUIRE(maskit_renderer_readback(&r, N, TALL, 0, 0, 1, MASKIT_ORBIT,
                                             result, sizeof(result)));
            REQUIRE(!memcmp(square, result + STRIDE * 40, sizeof(square)));
            REQUIRE(maskit_renderer_readback(&r, N, N, 0, 0, 1, MASKIT_COLOR,
                                             result, sizeof(result)));
            const uint8_t *warm = result + STRIDE * (N - 1 - 23) + 192 * 4;
            const uint8_t *cool = result + STRIDE * (N - 1 - 335) + 192 * 4;
            REQUIRE(warm[0] > warm[2] && cool[2] > cool[0]);
        }
        if (i == 6) REQUIRE(memcmp(square, result, sizeof(square)));
    }
    REQUIRE(!maskit_renderer_readback(&r, N, N, 0, 0, 1, MASKIT_ORBIT,
                                      result, sizeof(square) - 1));
    REQUIRE(!maskit_renderer_draw(&r, N, N, 1, 0, 1, MASKIT_COLOR));
    REQUIRE(!maskit_renderer_draw(&r, N, N, 0, 0, 0, MASKIT_COLOR));
    REQUIRE(!maskit_renderer_draw(&r, N, N, 0, 0, 1, 3));
    scene.mu_im = NAN;
    REQUIRE(!maskit_renderer_upload(&r, &scene));
    maskit_renderer_destroy(&r);
    REQUIRE(!maskit_renderer_draw(&r, N, N, 0, 0, 1, MASKIT_COLOR));
    check_view_updates();
    close_context();
    puts("PASS Maskit GLES projection, shift signs, escape, portrait crop and live classifier updates");
    return 0;
}
