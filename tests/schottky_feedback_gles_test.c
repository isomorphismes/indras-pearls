/* Desktop software GLES can exercise the same shaders and draw path. */
#define EGL_NO_X11 1

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "schottky_feedback.h"

/* Route the renderer's Android logging call to this test's stderr. */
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
        fprintf(stderr, "Schottky feedback test failed: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

static void require_image(
    double real,
    double imaginary,
    double image_real,
    double image_imaginary
) {
    struct schottky_feedback_point image;
    require(schottky_feedback_map(0.7, real, imaginary, &image), "finite image");
    require(fabs(image.real - image_real) < 1e-12, "Möbius image real coordinate");
    require(fabs(image.imaginary - image_imaginary) < 1e-12,
            "Möbius image imaginary coordinate");
}

static void require_pixel(
    GLuint read_framebuffer,
    GLuint texture,
    int x,
    int y,
    uint8_t disk,
    uint8_t pass_count,
    bool valid
) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, read_framebuffer);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           texture, 0);
    require(glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE,
            "read framebuffer complete");
    uint8_t rgba[4] = {0, 0, 0, 0};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    require(glGetError() == GL_NO_ERROR, "read feedback texel");
    const uint8_t expected_coverage = valid ? 255u : 0u;
    if (rgba[0] != disk || rgba[1] != pass_count ||
        rgba[2] != expected_coverage || rgba[3] != expected_coverage) {
        fprintf(stderr, "Texel (%d,%d): expected %u,%u,%u,%u, observed %u,%u,%u,%u\n",
                x, y, (unsigned int)disk, (unsigned int)pass_count,
                (unsigned int)expected_coverage, (unsigned int)expected_coverage,
                (unsigned int)rgba[0], (unsigned int)rgba[1],
                (unsigned int)rgba[2], (unsigned int)rgba[3]);
        exit(EXIT_FAILURE);
    }
}

static void save_feedback_plane(
    GLuint read_framebuffer,
    const struct schottky_feedback *feedback,
    const char *prefix
) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, read_framebuffer);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           schottky_feedback_texture(feedback), 0);
    require(glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE,
            "capture framebuffer complete");
    const size_t byte_count = (size_t)feedback->width * (size_t)feedback->height * 4u;
    uint8_t *rgba = malloc(byte_count);
    require(rgba != NULL, "allocate capture buffer");
    glReadPixels(0, 0, feedback->width, feedback->height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    require(glGetError() == GL_NO_ERROR, "read feedback capture");
    char path[512];
    const int path_length = snprintf(path, sizeof(path), "%s-%u.rgba", prefix, feedback->pass);
    require(path_length >= 0 && (size_t)path_length < sizeof(path), "capture path length");
    FILE *output = fopen(path, "wb");
    require(output != NULL, "open capture file");
    require(fwrite(rgba, 1, byte_count, output) == byte_count, "write capture file");
    require(fclose(output) == 0, "close capture file");
    free(rgba);
}

int main(int argc, char **argv) {
    require(argc == 1 || argc == 3, "optional arguments are capture prefix and pose");
    require_image(0.0, -0.75, 0.0, -0.96);
    require_image(0.0, 0.75, 0.0, 0.96);
    require_image(-0.75, 0.0, -0.96, 0.0);
    require_image(0.75, 0.0, 0.96, 0.0);
    require_image(0.25, -0.75, 0.98, 0.02);
    require_image(0.0, 0.0, 0.0, 0.0);
    struct schottky_feedback_point image;
    require(!schottky_feedback_map(0.7, 0.0, -1.0, &image), "pole is nonfinite");
    require(!schottky_feedback_map(1.0, 0.0, 0.0, &image), "out of scene domain");
    struct schottky_feedback_scene apollonian;
    require(schottky_feedback_apollonian_scene(0.2, &apollonian), "Apollonian scene");
    require(schottky_feedback_scene_map(&apollonian, -0.75, -0.8, &image) &&
            fabs(image.real + 1.56) < 1e-12 && fabs(image.imaginary + 0.8) < 1e-12,
            "Apollonian deformed left disk");
    require(schottky_feedback_scene_map(&apollonian, -0.75, 0.05, &image) &&
            image.real == -0.75 && image.imaginary == 0.05,
            "Apollonian upper half-plane preserves point");
    struct schottky_feedback_scene kissing;
    const double root_two = sqrt(2.0);
    require(schottky_feedback_kissing_scene(root_two, root_two, 3.75, &kissing),
            "construct symmetric tangent scene");
    require(fabs(kissing.regions[0].center.imaginary + root_two) < 1e-12 &&
            kissing.regions[0].radius == 1.0 && kissing.regions[2].radius == 1.0,
            "symmetric tangent circles");
    require(schottky_feedback_kissing_scene(root_two - 0.2, root_two - 0.1, 3.75, &kissing),
            "construct asymmetric tangent family");
    require(kissing.regions[0].radius > 2.0 * kissing.regions[2].radius,
            "asymmetric scene separates the radii");

    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    require(display != EGL_NO_DISPLAY && eglInitialize(display, NULL, NULL),
            "initialize EGL display (use EGL_PLATFORM=surfaceless on Mesa)");
    require(eglBindAPI(EGL_OPENGL_ES_API), "bind GLES");
    const EGLint requested_config[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig config;
    EGLint num_config = 0;
    require(eglChooseConfig(display, requested_config, &config, 1, &num_config) &&
            num_config == 1, "choose pbuffer config");
    const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT,
                                          context_attributes);
    const EGLint pbuffer_attributes[] = {EGL_WIDTH, 2, EGL_HEIGHT, 2, EGL_NONE};
    EGLSurface pbuffer = eglCreatePbufferSurface(display, config, pbuffer_attributes);
    require(context != EGL_NO_CONTEXT && pbuffer != EGL_NO_SURFACE &&
            eglMakeCurrent(display, pbuffer, pbuffer, context), "make GLES context current");
    printf("GLES renderer %s\n", (const char *)glGetString(GL_RENDERER));

    struct schottky_feedback feedback;
    GLuint read_framebuffer = 0;
    glGenFramebuffers(1, &read_framebuffer);
    require(read_framebuffer != 0, "allocate read framebuffer");
    require(schottky_feedback_initialize(&feedback), "compile and link renderer");
    require(!schottky_feedback_step(&feedback), "unseeded feedback fails");
    require(schottky_feedback_reset(&feedback, 257, 243, 0.7), "draw seed");
    const GLuint seed = schottky_feedback_texture(&feedback);
    require(seed != 0 && feedback.pass == 0, "seed identity");

    /* For the declared viewport ±(1.5 cos θ), these exact pixel centers land
     * at the normalized fixed points ±i cos θ when sin θ = 0.7.
     * A frame-to-frame y reflection exchanges the disk labels each time.
     */
    require_pixel(read_framebuffer, seed, 128, 40, 0, 0, true);
    require_pixel(read_framebuffer, seed, 128, 202, 1, 0, true);
    require_pixel(read_framebuffer, seed, 128, 121, 0, 0, false);
    require(schottky_feedback_step(&feedback), "draw feedback pass 1");
    const GLuint pass_one = schottky_feedback_texture(&feedback);
    require(pass_one != 0 && pass_one != seed && feedback.pass == 1,
            "pass 1 writes the other texture");
    require_pixel(read_framebuffer, pass_one, 128, 40, 1, 1, true);
    require_pixel(read_framebuffer, pass_one, 128, 202, 0, 1, true);
    require(schottky_feedback_step(&feedback), "draw feedback pass 2");
    const GLuint pass_two = schottky_feedback_texture(&feedback);
    require(pass_two == seed && feedback.pass == 2, "pass 2 reuses the first texture");
    require_pixel(read_framebuffer, pass_two, 128, 40, 0, 2, true);
    require_pixel(read_framebuffer, pass_two, 128, 202, 1, 2, true);
    require(schottky_feedback_reset(&feedback, 257, 243, 0.7), "reseed same size");
    require_pixel(read_framebuffer, schottky_feedback_texture(&feedback),
                  128, 40, 0, 0, true);
    require(schottky_feedback_reset(&feedback, 77, 51, 0.0), "resize and reseed");
    require_pixel(read_framebuffer, schottky_feedback_texture(&feedback),
                  38, 25, 0, 0, false);
    if (argc == 3) {
        const char *pose = argv[2];
        struct schottky_feedback_scene scene;
        if (strcmp(pose, "kissing") == 0) {
            require(schottky_feedback_kissing_scene(root_two, root_two, 3.75, &scene),
                    "kissing capture scene");
        } else if (strcmp(pose, "kissing-end") == 0) {
            scene = kissing;
        } else if (strcmp(pose, "apollonian") == 0) {
            require(schottky_feedback_apollonian_scene(0.0, &scene),
                    "Apollonian capture scene");
        } else if (strcmp(pose, "apollonian-mid") == 0) {
            scene = apollonian;
        } else {
            char *last = NULL;
            double sine_theta = strtod(pose, &last);
            require(last != pose && *last == '\0', "parse sin(theta)");
            require(schottky_feedback_theta_scene(sine_theta, &scene), "theta capture scene");
        }
        require(schottky_feedback_reset_scene(&feedback, 257, 243, &scene), "capture seed");
        save_feedback_plane(read_framebuffer, &feedback, argv[1]);
        for (unsigned int pass = 1; pass < 20; ++pass) {
            require(schottky_feedback_step(&feedback), "capture step");
            if (pass <= 2 || pass == 19) {
                save_feedback_plane(read_framebuffer, &feedback, argv[1]);
            }
        }
    }
    schottky_feedback_destroy(&feedback);
    require(!schottky_feedback_texture(&feedback), "destroy resets texture");
    glDeleteFramebuffers(1, &read_framebuffer);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(display, pbuffer);
    eglDestroyContext(display, context);
    eglTerminate(display);
    puts("Schottky feedback map, seed, two passes and reseed passed");
    return EXIT_SUCCESS;
}
