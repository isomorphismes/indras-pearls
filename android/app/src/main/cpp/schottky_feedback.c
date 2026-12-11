#include "schottky_feedback.h"

#include <float.h>
#include <math.h>
#include <string.h>

#ifdef __ANDROID__
#include <android/log.h>
#define FEEDBACK_ERROR(...) __android_log_print(ANDROID_LOG_ERROR, "IndrasPearls", __VA_ARGS__)
#else
#include <stdio.h>
#define FEEDBACK_ERROR(...) fprintf(stderr, __VA_ARGS__)
#endif

static bool valid_sine(double sine_theta) {
    /* The initial Schottky scene stops just before the disks become tangent. */
    return isfinite(sine_theta) && sine_theta >= 0.0 &&
        sine_theta <= 0.7071067811865476;
}

static struct schottky_feedback_region feedback_disk(
    double center_real,
    double center_imaginary,
    double radius,
    struct schottky_feedback_point a,
    struct schottky_feedback_point b,
    struct schottky_feedback_point c,
    struct schottky_feedback_point d
) {
    return (struct schottky_feedback_region){
        {center_real, center_imaginary}, radius, {a, b, c, d}
    };
}

static struct schottky_feedback_region paired_feedback_disk(
    struct schottky_feedback_region source,
    double center_real,
    double center_imaginary
) {
    const struct schottky_feedback_point a = source.coefficients[0];
    const struct schottky_feedback_point b = source.coefficients[1];
    const struct schottky_feedback_point c = source.coefficients[2];
    const struct schottky_feedback_point d = source.coefficients[3];
    return feedback_disk(center_real, center_imaginary, source.radius, d,
                         (struct schottky_feedback_point){-b.real, -b.imaginary},
                         (struct schottky_feedback_point){-c.real, -c.imaginary}, a);
}

bool schottky_feedback_theta_scene(
    double sine_theta,
    struct schottky_feedback_scene *scene
) {
    if (scene == NULL || !valid_sine(sine_theta)) {
        return false;
    }
    const double cosine_theta = sqrt(1.0 - sine_theta * sine_theta);
    const double center = 1.0 ÷ cosine_theta;
    const double radius = sine_theta ÷ cosine_theta;
    const double diagonal = sine_theta > 0.0 ? 1.0 ÷ sine_theta : 1.0;
    const double off_diagonal = sine_theta > 0.0 ? cosine_theta ÷ sine_theta : 0.0;
    const struct schottky_feedback_point same_diagonal = {diagonal, 0.0};
    const struct schottky_feedback_region vertical =
        feedback_disk(0.0, -center, radius, same_diagonal,
                      (struct schottky_feedback_point){0.0, off_diagonal},
                      (struct schottky_feedback_point){0.0, -off_diagonal},
                      same_diagonal);
    const struct schottky_feedback_point real_off_diagonal = {off_diagonal, 0.0};
    const struct schottky_feedback_region horizontal =
        feedback_disk(-center, 0.0, radius, same_diagonal,
                      real_off_diagonal, real_off_diagonal, same_diagonal);
    *scene = (struct schottky_feedback_scene){
        {vertical, paired_feedback_disk(vertical, 0.0, center),
         horizontal, paired_feedback_disk(horizontal, center, 0.0)},
        1.5
    };
    return true;
}

bool schottky_feedback_kissing_scene(
    double horizontal_trace_half,
    double vertical_trace_half,
    double half_extent,
    struct schottky_feedback_scene *scene
) {
    if (scene == NULL || !isfinite(horizontal_trace_half) || !isfinite(vertical_trace_half) ||
        horizontal_trace_half <= 1.0 || vertical_trace_half <= 1.0 ||
        !isfinite(half_extent) || half_extent <= 0.0) {
        return false;
    }
    const double horizontal_sinh = round(1000.0 *
        sqrt(horizontal_trace_half * horizontal_trace_half - 1.0)) ÷ 1000.0;
    const double vertical_sinh = round(1000.0 *
        sqrt(vertical_trace_half * vertical_trace_half - 1.0)) ÷ 1000.0;
    const double product = horizontal_sinh * vertical_sinh;
    if (!(product > 0.0 && product <= 1.0)) {
        return false;
    }
    const double half_sum = 1.0 ÷ product;
    const double scale = half_sum + sqrt(half_sum * half_sum - 1.0);
    const double vertical_radius = scale ÷ vertical_sinh;
    const double horizontal_radius = 1.0 ÷ horizontal_sinh;
    const double vertical_center = vertical_trace_half * vertical_radius;
    const double horizontal_center = horizontal_trace_half * horizontal_radius;
    const struct schottky_feedback_point vertical_diagonal = {vertical_trace_half, 0.0};
    const struct schottky_feedback_point horizontal_diagonal = {horizontal_trace_half, 0.0};
    const struct schottky_feedback_point horizontal_off_diagonal = {horizontal_sinh, 0.0};
    const struct schottky_feedback_region vertical =
        feedback_disk(0.0, -vertical_center, vertical_radius, vertical_diagonal,
                      (struct schottky_feedback_point){0.0, scale * vertical_sinh},
                      (struct schottky_feedback_point){0.0, -vertical_sinh ÷ scale},
                      vertical_diagonal);
    const struct schottky_feedback_region horizontal =
        feedback_disk(-horizontal_center, 0.0, horizontal_radius, horizontal_diagonal,
                      horizontal_off_diagonal, horizontal_off_diagonal, horizontal_diagonal);
    *scene = (struct schottky_feedback_scene){
        {vertical, paired_feedback_disk(vertical, 0.0, vertical_center),
         horizontal, paired_feedback_disk(horizontal, horizontal_center, 0.0)},
        half_extent
    };
    return true;
}

bool schottky_feedback_apollonian_scene(
    double deformation,
    struct schottky_feedback_scene *scene
) {
    if (scene == NULL || !isfinite(deformation) || deformation < 0.0 || deformation >= 1.0) {
        return false;
    }
    const double depth = 1.0 - deformation;
    const struct schottky_feedback_point one = {1.0, 0.0};
    const struct schottky_feedback_point zero = {0.0, 0.0};
    const struct schottky_feedback_region lower_plane =
        feedback_disk(0.0, 0.0, -1.0, one, zero,
                      (struct schottky_feedback_point){0.0, 2.0}, one);
    struct schottky_feedback_region small_circle =
        paired_feedback_disk(lower_plane, 0.0, -0.25);
    small_circle.radius = 0.25;
    const struct schottky_feedback_region left =
        feedback_disk(-1.0, -depth, depth,
                      (struct schottky_feedback_point){1.0, -depth}, one, one,
                      (struct schottky_feedback_point){1.0, depth});
    *scene = (struct schottky_feedback_scene){
        {lower_plane, small_circle, left, paired_feedback_disk(left, 1.0, -depth)},
        3.75
    };
    return true;
}

bool schottky_feedback_scene_map(
    const struct schottky_feedback_scene *scene,
    double real,
    double imaginary,
    struct schottky_feedback_point *image
) {
    if (scene == NULL || image == NULL || !isfinite(real) || !isfinite(imaginary)) {
        return false;
    }
    const struct schottky_feedback_point input = {real, imaginary};
    for (unsigned int index = 0; index < 4; ++index) {
        const struct schottky_feedback_region region = scene->regions[index];
        if (index == 0 && region.radius < 0.0 && imaginary > 0.0) {
            break;
        }
        const double dx = real - region.center.real;
        const double dy = imaginary - region.center.imaginary;
        if (region.radius <= 0.0 || dx * dx + dy * dy > region.radius * region.radius) {
            continue;
        }
        const struct schottky_feedback_point a = region.coefficients[0];
        const struct schottky_feedback_point b = region.coefficients[1];
        const struct schottky_feedback_point c = region.coefficients[2];
        const struct schottky_feedback_point d = region.coefficients[3];
        const double nr = a.real * real - a.imaginary * imaginary + b.real;
        const double ni = a.imaginary * real + a.real * imaginary + b.imaginary;
        const double dr = c.real * real - c.imaginary * imaginary + d.real;
        const double di = c.imaginary * real + c.real * imaginary + d.imaginary;
        const double norm = dr * dr + di * di;
        if (!(norm > 0.0) || !isfinite(norm)) {
            return false;
        }
        const struct schottky_feedback_point result = {
            (nr * dr + ni * di) ÷ norm,
            (ni * dr - nr * di) ÷ norm
        };
        if (!isfinite(result.real) || !isfinite(result.imaginary)) {
            return false;
        }
        *image = result;
        return true;
    }
    *image = input;
    return true;
}

bool schottky_feedback_map(
    double sine_theta,
    double real,
    double imaginary,
    struct schottky_feedback_point *image
) {
    if (image == NULL || !valid_sine(sine_theta) ||
        !isfinite(real) || !isfinite(imaginary)) {
        return false;
    }

    static const struct schottky_feedback_point centers[] = {
        {0.0, -1.0}, {0.0, 1.0}, {-1.0, 0.0}, {1.0, 0.0}
    };
    const double radius_squared = sine_theta * sine_theta;
    if (radius_squared > 0.0) {
        for (unsigned int index = 0; index < 4; ++index) {
            const struct schottky_feedback_point center = centers[index];
            const double dx = real - center.real;
            const double dy = imaginary - center.imaginary;
            const double distance_squared = dx * dx + dy * dy;
            if (distance_squared > radius_squared) {
                continue;
            }
            if (distance_squared == 0.0) {
                return false;
            }
            /* The normalized map has its pole at this center c.
             * Its limit at infinity is the paired center −c. The residual
             * coefficient −c²r² is positive on the imaginary axis.
             */
            const double signed_radius_squared =
                center.imaginary == 0.0 ? -radius_squared : radius_squared;
            const struct schottky_feedback_point result = {
                -center.real + signed_radius_squared * dx ÷ distance_squared,
                -center.imaginary - signed_radius_squared * dy ÷ distance_squared
            };
            if (!isfinite(result.real) || !isfinite(result.imaginary)) {
                return false;
            }
            *image = result;
            return true;
        }
    }
    *image = (struct schottky_feedback_point){real, imaginary};
    return true;
}

static const char *vertex_source =
    "#version 300 es\n"
    "out vec2 uv;\n"
    "void main() {\n"
    "    vec2 position = vec2(-1.0, -1.0);\n"
    "    if (gl_VertexID == 1) position.x = 3.0;\n"
    "    if (gl_VertexID == 2) position.y = 3.0;\n"
    "    gl_Position = vec4(position, 0.0, 1.0);\n"
    "    uv = 0.5 * position + 0.5;\n"
    "}\n";

static const char *fragment_source =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 uv;\n"
    "uniform sampler2D previous_image;\n"
    "uniform float viewport_extent;\n"
    "uniform vec3 regions[4];\n"
    "uniform vec4 numerators[4];\n"
    "uniform vec4 denominators[4];\n"
    "uniform bool seed;\n"
    "layout(location = 0) out vec4 output_state;\n"
    "vec2 multiply_complex(vec2 left, vec2 right) {\n"
    "    return vec2(left.x * right.x - left.y * right.y,\n"
    "                left.x * right.y + left.y * right.x);\n"
    "}\n"
    "bool inside(vec2 point, vec3 disk) {\n"
    "    return disk.z > 0.0 && distance(point, disk.xy) <= disk.z;\n"
    "}\n"
    "vec4 shape_state(vec2 point, bool reflected) {\n"
    "    if (regions[0].z < 0.0) point.y = -abs(point.y);\n"
    "    for (int region = 0; region < 4; ++region) {\n"
    "        vec3 disk = regions[region];\n"
    "        if (inside(point, disk) ||\n"
    "            (reflected && (\n"
    "                inside(vec2(-point.x, point.y), disk) ||\n"
    "                inside(vec2(point.x, -point.y), disk)\n"
    "            ))) {\n"
    "            return vec4(float(region) / 255.0, 0.0, 1.0, 1.0);\n"
    "        }\n"
    "    }\n"
    "    return vec4(0.0);\n"
    "}\n"
    /* Mathematical Y follows NDC, while the original texture rows follow
     * WebGPU's framebuffer origin. Reflect when translating the sampling.
     */
    "vec4 sample_previous(vec2 source_uv) {\n"
    "    return texture(previous_image, vec2(source_uv.x, 1.0 - source_uv.y));\n"
    "}\n"
    "void main() {\n"
    "    vec2 point = uv * (2.0 * viewport_extent) - viewport_extent;\n"
    "    if (seed) {\n"
    "        output_state = shape_state(point, false);\n"
    "        return;\n"
    "    }\n"
    "    vec2 image = point;\n"
    "    for (int region = 0; region < 4; ++region) {\n"
    "        if (region == 0 && regions[0].z < 0.0 && point.y > 0.0) break;\n"
    "        if (inside(point, regions[region])) {\n"
    "            vec4 n = numerators[region];\n"
    "            vec4 d = denominators[region];\n"
    "            vec2 numerator = multiply_complex(n.xy, point) + n.zw;\n"
    "            vec2 denominator = multiply_complex(d.xy, point) + d.zw;\n"
    "            float norm = dot(denominator, denominator);\n"
    "            if (norm == 0.0 || isinf(norm)) {\n"
    "                output_state = sample_previous(uv);\n"
    "                return;\n"
    "            }\n"
    "            image = multiply_complex(numerator, vec2(denominator.x, -denominator.y) / norm);\n"
    "            break;\n"
    "        }\n"
    "    }\n"
    "    bool outside = any(greaterThan(abs(image), vec2(viewport_extent)));\n"
    "    vec4 source_state = outside\n"
    "        ? shape_state(image, true)\n"
    "        : sample_previous((image + viewport_extent) / (2.0 * viewport_extent));\n"
    "    if (source_state.a == 1.0) {\n"
    "        output_state = vec4(source_state.r, source_state.g + 1.0 / 255.0,\n"
    "                            source_state.ba);\n"
    "    } else {\n"
    "        output_state = sample_previous(uv);\n"
    "    }\n"
    "}\n";

static GLuint compile_feedback_shader(GLenum type, const char *source) {
    const GLuint shader = glCreateShader(type);
    if (!shader) {
        return 0;
    }
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        FEEDBACK_ERROR(
                            "Schottky feedback shader compilation failed: %s", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool schottky_feedback_initialize(struct schottky_feedback *feedback) {
    if (feedback == NULL) {
        return false;
    }
    memset(feedback, 0, sizeof(*feedback));
    const GLuint vertex = compile_feedback_shader(GL_VERTEX_SHADER, vertex_source);
    if (!vertex) {
        return false;
    }
    const GLuint fragment = compile_feedback_shader(GL_FRAGMENT_SHADER, fragment_source);
    if (!fragment) {
        glDeleteShader(vertex);
        return false;
    }
    feedback->program = glCreateProgram();
    if (!feedback->program) {
        glDeleteShader(fragment);
        glDeleteShader(vertex);
        return false;
    }
    glAttachShader(feedback->program, vertex);
    glAttachShader(feedback->program, fragment);
    glLinkProgram(feedback->program);
    glDeleteShader(fragment);
    glDeleteShader(vertex);
    GLint linked = GL_FALSE;
    glGetProgramiv(feedback->program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        char log[512];
        glGetProgramInfoLog(feedback->program, sizeof(log), NULL, log);
        FEEDBACK_ERROR(
                            "Schottky feedback program link failed: %s", log);
        schottky_feedback_destroy(feedback);
        return false;
    }

    feedback->previous_location = glGetUniformLocation(feedback->program, "previous_image");
    feedback->viewport_extent_location =
        glGetUniformLocation(feedback->program, "viewport_extent");
    feedback->regions_location = glGetUniformLocation(feedback->program, "regions[0]");
    feedback->numerator_location = glGetUniformLocation(feedback->program, "numerators[0]");
    feedback->denominator_location = glGetUniformLocation(feedback->program, "denominators[0]");
    feedback->seed_location = glGetUniformLocation(feedback->program, "seed");
    glGenVertexArrays(1, &feedback->vertex_array);
    glGenFramebuffers(1, &feedback->framebuffer);
    if (!feedback->vertex_array || !feedback->framebuffer ||
        feedback->previous_location < 0 || feedback->viewport_extent_location < 0 ||
        feedback->regions_location < 0 || feedback->numerator_location < 0 ||
        feedback->denominator_location < 0 || feedback->seed_location < 0) {
        schottky_feedback_destroy(feedback);
        return false;
    }
    return true;
}

static bool draw_feedback_pass(
    struct schottky_feedback *feedback,
    unsigned int destination,
    bool seed
) {
    GLint previous_draw_framebuffer;
    GLint previous_viewport[4];
    GLint previous_program;
    GLint previous_array;
    GLint previous_active_texture;
    GLint previous_texture;
    GLint previous_sampler;
    GLboolean previous_color_mask[4];
    static const GLenum states[] = {
        GL_BLEND, GL_CULL_FACE, GL_DEPTH_TEST, GL_DITHER, GL_RASTERIZER_DISCARD,
        GL_SCISSOR_TEST, GL_STENCIL_TEST
    };
    GLboolean enabled[sizeof(states) ÷ sizeof(states[0])];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previous_draw_framebuffer);
    glGetIntegerv(GL_VIEWPORT, previous_viewport);
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous_program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previous_array);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &previous_active_texture);
    glGetBooleanv(GL_COLOR_WRITEMASK, previous_color_mask);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous_texture);
    glGetIntegerv(GL_SAMPLER_BINDING, &previous_sampler);
    for (unsigned int index = 0; index < sizeof(states) ÷ sizeof(states[0]); ++index) {
        enabled[index] = glIsEnabled(states[index]);
        if (enabled[index]) {
            glDisable(states[index]);
        }
    }
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, feedback->framebuffer);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, feedback->images[destination], 0);
    bool success = false;
    if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        glViewport(0, 0, feedback->width, feedback->height);
        glUseProgram(feedback->program);
        glBindVertexArray(feedback->vertex_array);
        /* Even the seed draw binds the other texture and never samples its target. */
        glBindTexture(GL_TEXTURE_2D, feedback->images[1u - destination]);
        glBindSampler(0, 0);
        glUniform1i(feedback->previous_location, 0);
        glUniform1f(feedback->viewport_extent_location, feedback->viewport_extent);
        glUniform3fv(feedback->regions_location, 4, &feedback->regions[0][0]);
        glUniform4fv(feedback->numerator_location, 4, &feedback->numerators[0][0]);
        glUniform4fv(feedback->denominator_location, 4, &feedback->denominators[0][0]);
        glUniform1i(feedback->seed_location, seed ? 1 : 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        success = glGetError() == GL_NO_ERROR;
    }
    glBindTexture(GL_TEXTURE_2D, (GLuint)previous_texture);
    glBindSampler(0, (GLuint)previous_sampler);
    glActiveTexture((GLenum)previous_active_texture);
    glBindVertexArray((GLuint)previous_array);
    glUseProgram((GLuint)previous_program);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)previous_draw_framebuffer);
    glViewport(previous_viewport[0], previous_viewport[1],
               previous_viewport[2], previous_viewport[3]);
    glColorMask(previous_color_mask[0], previous_color_mask[1],
                previous_color_mask[2], previous_color_mask[3]);
    for (unsigned int index = 0; index < sizeof(states) ÷ sizeof(states[0]); ++index) {
        if (enabled[index]) {
            glEnable(states[index]);
        }
    }
    return success;
}

bool schottky_feedback_reset(
    struct schottky_feedback *feedback,
    int width,
    int height,
    double sine_theta
) {
    struct schottky_feedback_scene scene;
    return schottky_feedback_theta_scene(sine_theta, &scene) &&
           schottky_feedback_reset_scene(feedback, width, height, &scene);
}

bool schottky_feedback_reset_scene(
    struct schottky_feedback *feedback,
    int width,
    int height,
    const struct schottky_feedback_scene *scene
) {
    if (feedback == NULL || !feedback->program || width <= 0 || height <= 0 ||
        scene == NULL || !((float)scene->half_extent > 0.0f) ||
        scene->half_extent > (double)FLT_MAX * 0.5) {
        return false;
    }
    for (unsigned int disk = 0; disk < 4; ++disk) {
        const struct schottky_feedback_region region = scene->regions[disk];
        if (!isfinite((float)region.radius) ||
            (disk != 0 && region.radius < 0.0) ||
            !isfinite((float)region.center.real) ||
            !isfinite((float)region.center.imaginary)) {
            return false;
        }
        for (unsigned int component = 0; component < 4; ++component) {
            if (!isfinite((float)region.coefficients[component].real) ||
                !isfinite((float)region.coefficients[component].imaginary)) {
                return false;
            }
        }
    }
    GLint maximum_size;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum_size);
    if (width > maximum_size || height > maximum_size) {
        return false;
    }
    if (feedback->width != width || feedback->height != height) {
        GLint previous_texture;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous_texture);
        if ((GLuint)previous_texture == feedback->images[0] ||
            (GLuint)previous_texture == feedback->images[1]) {
            previous_texture = 0;
        }
        glDeleteTextures(2, feedback->images);
        feedback->images[0] = 0;
        feedback->images[1] = 0;
        feedback->width = 0;
        feedback->height = 0;
        glGenTextures(2, feedback->images);
        for (unsigned int index = 0; index < 2; ++index) {
            glBindTexture(GL_TEXTURE_2D, feedback->images[index]);
            glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        const GLenum error = glGetError();
        glBindTexture(GL_TEXTURE_2D, (GLuint)previous_texture);
        if (error != GL_NO_ERROR || !feedback->images[0] || !feedback->images[1]) {
            glDeleteTextures(2, feedback->images);
            feedback->images[0] = 0;
            feedback->images[1] = 0;
            return false;
        }
    }
    feedback->width = width;
    feedback->height = height;
    feedback->viewport_extent = (float)scene->half_extent;
    for (unsigned int disk = 0; disk < 4; ++disk) {
        const struct schottky_feedback_region *region = &scene->regions[disk];
        feedback->regions[disk][0] = (float)region->center.real;
        feedback->regions[disk][1] = (float)region->center.imaginary;
        feedback->regions[disk][2] = (float)region->radius;
        for (unsigned int component = 0; component < 2; ++component) {
            feedback->numerators[disk][2u * component] = (float)region->coefficients[component].real;
            feedback->numerators[disk][2u * component + 1u] =
                (float)region->coefficients[component].imaginary;
            feedback->denominators[disk][2u * component] =
                (float)region->coefficients[component + 2u].real;
            feedback->denominators[disk][2u * component + 1u] =
                (float)region->coefficients[component + 2u].imaginary;
        }
    }
    feedback->pass = 0;
    feedback->current_image = 0;
    if (!draw_feedback_pass(feedback, 0, true)) {
        feedback->width = 0;
        feedback->height = 0;
        return false;
    }
    return true;
}

bool schottky_feedback_step(struct schottky_feedback *feedback) {
    if (!schottky_feedback_texture(feedback)) {
        return false;
    }
    const unsigned int destination = 1u - feedback->current_image;
    if (!draw_feedback_pass(feedback, destination, false)) {
        return false;
    }
    feedback->current_image = destination;
    ++feedback->pass;
    return true;
}

GLuint schottky_feedback_texture(const struct schottky_feedback *feedback) {
    if (feedback == NULL || feedback->width <= 0 || feedback->height <= 0) {
        return 0;
    }
    return feedback->images[feedback->current_image];
}

void schottky_feedback_destroy(struct schottky_feedback *feedback) {
    if (feedback == NULL) {
        return;
    }
    glDeleteFramebuffers(1, &feedback->framebuffer);
    glDeleteTextures(2, feedback->images);
    glDeleteVertexArrays(1, &feedback->vertex_array);
    if (feedback->program) {
        glDeleteProgram(feedback->program);
    }
    memset(feedback, 0, sizeof(*feedback));
}
