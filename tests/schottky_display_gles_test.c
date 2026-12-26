/* Desktop EGL exercises the same GLES drawing path as the Android scene. */
#define EGL_NO_X11 1

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "schottky_display.h"
#include "schottky_feedback.h"

int __android_log_print(int priority, const char *tag, const char *format, ...) {
    (void)priority;
    fprintf(stderr, "%s: ", tag);
    va_list arguments;
    va_start(arguments, format);
    const int written = vfprintf(stderr, format, arguments);
    va_end(arguments);
    fputc('\n', stderr);
    return written;
}

static void require(bool condition, const char *description) {
    if (!condition) {
        fprintf(stderr, "Schottky display test failed: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

static void check_pixel(int x, int y, int red, int green, int blue) {
    unsigned char pixel[4] = {0};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    require(glGetError() == GL_NO_ERROR, "read RGBA8 framebuffer");
    if (abs(pixel[0] - red) > 1 || abs(pixel[1] - green) > 1 ||
        abs(pixel[2] - blue) > 1 || pixel[3] != 255u) {
        fprintf(stderr, "%d,%d: expected %d,%d,%d,255, got %u,%u,%u,%u\n",
                x, y, red, green, blue, (unsigned int)pixel[0],
                (unsigned int)pixel[1], (unsigned int)pixel[2], (unsigned int)pixel[3]);
        exit(EXIT_FAILURE);
    }
}

int main(void) {
    enum { WIDTH = 257, HEIGHT = 243, CENTER_X = 128, CENTER_Y = 121,
           LOWER_FIXED_POINT_Y = 40, UPPER_FIXED_POINT_Y = 202 };
    const EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    require(display != EGL_NO_DISPLAY && eglInitialize(display, NULL, NULL),
            "initialize EGL (on Mesa set EGL_PLATFORM=surfaceless)");
    require(eglBindAPI(EGL_OPENGL_ES_API), "bind GLES");
    const EGLint config_request[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE,
    };
    EGLConfig config;
    EGLint count;
    require(eglChooseConfig(display, config_request, &config, 1, &count) &&
            count == 1, "choose RGBA8 GLES config");
    const EGLint context_request[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    const EGLint surface_request[] = {EGL_WIDTH, WIDTH, EGL_HEIGHT, HEIGHT, EGL_NONE};
    const EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT,
                                                context_request);
    const EGLSurface surface = eglCreatePbufferSurface(display, config, surface_request);
    require(context != EGL_NO_CONTEXT && surface != EGL_NO_SURFACE &&
            eglMakeCurrent(display, surface, surface, context), "make GLES context current");
    printf("GLES renderer %s\n", (const char *)glGetString(GL_RENDERER));

    struct schottky_feedback feedback;
    struct schottky_display presentation;
    struct schottky_display_view view = {.zoom = 1.0f};
    require(schottky_feedback_initialize(&feedback), "initialize feedback");
    require(schottky_display_initialize(&presentation), "initialize presentation");
    require(schottky_feedback_reset(&feedback, WIDTH, HEIGHT, 0.7), "initial seed");
    GLuint texture = schottky_feedback_texture(&feedback);
    require(!schottky_display_draw(&presentation, 0, WIDTH, HEIGHT, 0, 1.5f, &view),
            "reject missing feedback");
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "draw initial plane");
    /* Raw z = +/-i are fixed points in the vertical Schottky disks. A
       viewport of +/-1.5 puts them at +/-2/3 of the half extent, exactly
       texel-centered at y = 40 and 202 for height 243. The top-down sample
       conversion makes the lower screen landmark read the upper disk ID. */
    check_pixel(CENTER_X, LOWER_FIXED_POINT_Y, 128, 55, 31);
    check_pixel(CENTER_X, UPPER_FIXED_POINT_Y, 29, 105, 120);
    check_pixel(CENTER_X, CENTER_Y, 14, 17, 23);
    view.pan_y = -2.0f ÷ 3.0f;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "pan the plane to the lower landmark");
    check_pixel(CENTER_X, CENTER_Y, 128, 55, 31);
    view.pan_y = 0.0f;

    view.sphere = true;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "draw sphere from the same feedback");
    check_pixel(CENTER_X, CENTER_Y, 128, 55, 31);
    check_pixel(0, 0, 14, 17, 23);
    /* Two half-width pans previously took the entire sphere off screen.
       Plane pan must survive the round trip without translating the disk. */
    view.sphere = false;
    view.pan_x = -2.0f;
    view.pan_y = 0.5f;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "pan beyond the plane atlas");
    check_pixel(CENTER_X, CENTER_Y, 14, 17, 23);
    view.sphere = true;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "sphere remains centered after a large plane pan");
    check_pixel(CENTER_X, CENTER_Y, 128, 55, 31);
    view.sphere = false;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "restore the panned plane");
    check_pixel(CENTER_X, CENTER_Y, 14, 17, 23);
    view.pan_x = 0.0f;
    view.pan_y = 0.0f;
    view.sphere = true;
    view.yaw = 1.5707963267948966f;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "rotate viewer-facing point from -i to +1");
    check_pixel(CENTER_X, CENTER_Y, 101, 116, 45);
    view.yaw = 0.0f;
    view.pitch = 1.5707963267948966f;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "rotate viewer-facing point to the stereographic origin");
    check_pixel(CENTER_X, CENTER_Y, 34, 40, 48);

    view.sphere = false;
    require(schottky_feedback_step(&feedback), "advance to the other feedback image");
    texture = schottky_feedback_texture(&feedback);
    glViewport(0, 1, 2, 3);
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, 1, 1);
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 1, 1.5f, &view),
            "draw updated region and iteration");
    check_pixel(CENTER_X, LOWER_FIXED_POINT_Y, 59, 209, 240);
    check_pixel(CENTER_X, UPPER_FIXED_POINT_Y, 255, 110, 61);
    view.sphere = true;
    view.pitch = 0.0f;
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 1, 1.5f, &view),
            "project the exact -i fixed point on the sphere after one feedback pass");
    check_pixel(CENTER_X, CENTER_Y, 59, 209, 240);
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    require(viewport[0] == 0 && viewport[1] == 1 && viewport[2] == 2 &&
            viewport[3] == 3 && glIsEnabled(GL_SCISSOR_TEST),
            "restore caller viewport and scissor state");

    struct schottky_feedback_scene wide_scene;
    require(schottky_feedback_theta_scene(0.7, &wide_scene), "construct wide comparison scene");
    wide_scene.half_extent = 3.75;
    require(schottky_feedback_reset_scene(&feedback, WIDTH, HEIGHT, &wide_scene),
            "seed the same geometry at a wider extent");
    texture = schottky_feedback_texture(&feedback);
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 3.75f, &view),
            "wide atlas preserves the world coordinate on the sphere");
    check_pixel(CENTER_X, CENTER_Y, 128, 55, 31);
    require(schottky_display_draw(&presentation, texture, WIDTH, HEIGHT, 0, 1.5f, &view),
            "intentionally wrong atlas extent moves the center to uncovered texture");
    check_pixel(CENTER_X, CENTER_Y, 34, 40, 48);

    schottky_display_destroy(&presentation);
    schottky_feedback_destroy(&feedback);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(display, surface);
    eglDestroyContext(display, context);
    eglTerminate(display);
    puts("Schottky plane orientation, pan, sphere rotation and live feedback passed");
    return EXIT_SUCCESS;
}
