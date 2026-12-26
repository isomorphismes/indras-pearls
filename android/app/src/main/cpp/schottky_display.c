#include "schottky_display.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static const char *vertex_source =
    "#version 300 es\n"
    "out vec2 clip_point;\n"
    "void main() {\n"
    "    vec2 corner = vec2(-1.0, -1.0);\n"
    "    if (gl_VertexID == 1) corner.x = 3.0;\n"
    "    if (gl_VertexID == 2) corner.y = 3.0;\n"
    "    gl_Position = vec4(corner, 0.0, 1.0);\n"
    "    clip_point = corner;\n"
    "}\n";

static const char *fragment_source =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 clip_point;\n"
    "uniform sampler2D feedback_image;\n"
    "uniform vec2 viewport_size;\n"
    "uniform vec3 plane_view;\n"
    "uniform vec2 sphere_angles;\n"
    "uniform float level_count;\n"
    "uniform float atlas_half_extent;\n"
    "uniform bool show_sphere;\n"
    "layout(location = 0) out vec4 pixel;\n"
    "const vec3 background = vec3(0.055, 0.068, 0.09);\n"
    "const vec3 colors[4] = vec3[4](\n"
    "    vec3(0.23, 0.82, 0.94), vec3(1.0, 0.43, 0.24),\n"
    "    vec3(0.69, 0.57, 1.0), vec3(0.79, 0.91, 0.35)\n"
    ");\n"
    "\n"
    "vec3 rotate_sample(vec3 normal) {\n"
    "    float cp = cos(sphere_angles.y);\n"
    "    float sp = sin(sphere_angles.y);\n"
    "    float cy = cos(sphere_angles.x);\n"
    "    float sy = sin(sphere_angles.x);\n"
    "    vec3 tilted = vec3(normal.x, cp * normal.y - sp * normal.z,\n"
    "                        sp * normal.y + cp * normal.z);\n"
    "    return vec3(cy * tilted.x - sy * tilted.y,\n"
    "                sy * tilted.x + cy * tilted.y, tilted.z);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec2 screen = clip_point * viewport_size / min(viewport_size.x, viewport_size.y);\n"
    "    vec2 position = screen / plane_view.z;\n"
    "    float shade = 1.0;\n"
    "    vec3 base = background;\n"
    "    if (show_sphere) {\n"
    "        vec2 disk = position / 0.90;\n"
    "        float radius_squared = dot(disk, disk);\n"
    "        if (radius_squared > 1.0) {\n"
    "            pixel = vec4(background, 1.0);\n"
    "            return;\n"
    "        }\n"
    "        float toward_viewer = sqrt(max(0.0, 1.0 - radius_squared));\n"
    "        vec3 normal = vec3(disk.x, -toward_viewer, disk.y);\n"
    "        vec3 rotated = rotate_sample(normal);\n"
    "        float distance_from_north = 1.0 - rotated.z;\n"
    "        shade = 0.58 + 0.42 * toward_viewer;\n"
    "        base += shade * vec3(0.08, 0.09, 0.10);\n"
    "        if (distance_from_north <= 0.000001) {\n"
    "            pixel = vec4(base, 1.0);\n"
    "            return;\n"
    "        }\n"
    "        position = rotated.xy / (atlas_half_extent * distance_from_north);\n"
    "    } else {\n"
    "        position += plane_view.xy;\n"
    "    }\n"
    "    if (any(greaterThan(abs(position), vec2(1.0)))) {\n"
    "        pixel = vec4(base, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    // Preserve the original feedback texture's top-down sample coordinates.\n"
    "    vec2 sample_point = vec2(0.5 + 0.5 * position.x, 0.5 - 0.5 * position.y);\n"
    "    vec4 state = texture(feedback_image, sample_point);\n"
    "    int region = int(clamp(round(state.r * 255.0), 0.0, 3.0));\n"
    "    float depth = clamp(255.0 * state.g / level_count, 0.0, 1.0);\n"
    "    vec3 foreground = colors[region] * shade * mix(0.50, 1.0, depth);\n"
    "    pixel = vec4(mix(base, foreground, state.a), 1.0);\n"
    "}\n";

static GLuint compile_shader(GLenum type, const char *source) {
    const GLuint shader = glCreateShader(type);
    if (!shader) {
        return 0;
    }
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool schottky_display_initialize(struct schottky_display *display) {
    if (display == NULL) {
        return false;
    }
    memset(display, 0, sizeof(*display));
    const GLuint vertex = compile_shader(GL_VERTEX_SHADER, vertex_source);
    const GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, fragment_source);
    if (!vertex || !fragment) {
        if (vertex) {
            glDeleteShader(vertex);
        }
        if (fragment) {
            glDeleteShader(fragment);
        }
        return false;
    }
    display->program = glCreateProgram();
    if (display->program) {
        glAttachShader(display->program, vertex);
        glAttachShader(display->program, fragment);
        glLinkProgram(display->program);
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    if (!display->program) {
        return false;
    }
    GLint linked = 0;
    glGetProgramiv(display->program, GL_LINK_STATUS, &linked);
    if (!linked) {
        schottky_display_destroy(display);
        return false;
    }
    glGenVertexArrays(1, &display->vertex_array);
    display->image_location = glGetUniformLocation(display->program, "feedback_image");
    display->viewport_location = glGetUniformLocation(display->program, "viewport_size");
    display->plane_location = glGetUniformLocation(display->program, "plane_view");
    display->angles_location = glGetUniformLocation(display->program, "sphere_angles");
    display->level_location = glGetUniformLocation(display->program, "level_count");
    display->atlas_extent_location = glGetUniformLocation(display->program, "atlas_half_extent");
    display->sphere_location = glGetUniformLocation(display->program, "show_sphere");
    if (!display->vertex_array || display->image_location < 0 ||
        display->viewport_location < 0 || display->plane_location < 0 ||
        display->angles_location < 0 || display->level_location < 0 ||
        display->sphere_location < 0 || display->atlas_extent_location < 0) {
        schottky_display_destroy(display);
        return false;
    }
    return true;
}

bool schottky_display_draw(struct schottky_display *display, GLuint feedback_texture,
                          int width, int height, unsigned int level_count,
                          float atlas_half_extent,
                          const struct schottky_display_view *view) {
    if (display == NULL || !display->program || !feedback_texture || width <= 0 ||
        height <= 0 || view == NULL || !isfinite(view->zoom) || view->zoom <= 0.0f ||
        !isfinite(view->pan_x) || !isfinite(view->pan_y) ||
        !isfinite(view->yaw) || !isfinite(view->pitch) ||
        !isfinite(atlas_half_extent) || atlas_half_extent <= 0.0f) {
        return false;
    }
    GLint previous_program;
    GLint previous_array;
    GLint previous_active_texture;
    GLint previous_texture;
    GLint previous_sampler;
    GLint previous_viewport[4];
    GLboolean color_mask[4];
    glGetIntegerv(GL_CURRENT_PROGRAM, &previous_program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previous_array);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &previous_active_texture);
    glGetIntegerv(GL_VIEWPORT, previous_viewport);
    glGetBooleanv(GL_COLOR_WRITEMASK, color_mask);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous_texture);
    glGetIntegerv(GL_SAMPLER_BINDING, &previous_sampler);

    const GLenum states[] = {GL_BLEND, GL_CULL_FACE, GL_DEPTH_TEST, GL_DITHER,
                             GL_SCISSOR_TEST, GL_STENCIL_TEST, GL_RASTERIZER_DISCARD};
    GLboolean enabled[sizeof(states) ÷ sizeof(states[0])];
    for (size_t index = 0; index < sizeof(enabled) ÷ sizeof(enabled[0]); ++index) {
        enabled[index] = glIsEnabled(states[index]);
        if (enabled[index]) {
            glDisable(states[index]);
        }
    }
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, width, height);
    glUseProgram(display->program);
    glBindVertexArray(display->vertex_array);
    glBindTexture(GL_TEXTURE_2D, feedback_texture);
    glBindSampler(0, 0);
    glUniform1i(display->image_location, 0);
    glUniform2f(display->viewport_location, (float)width, (float)height);
    glUniform3f(display->plane_location, view->pan_x, view->pan_y, view->zoom);
    glUniform2f(display->angles_location, view->yaw, view->pitch);
    glUniform1f(display->level_location, level_count ? (float)level_count : 1.0f);
    glUniform1f(display->atlas_extent_location, atlas_half_extent);
    glUniform1i(display->sphere_location, view->sphere ? 1 : 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    const GLenum error = glGetError();

    glBindSampler(0, (GLuint)previous_sampler);
    glBindTexture(GL_TEXTURE_2D, (GLuint)previous_texture);
    glActiveTexture((GLenum)previous_active_texture);
    glUseProgram((GLuint)previous_program);
    glBindVertexArray((GLuint)previous_array);
    glViewport(previous_viewport[0], previous_viewport[1],
               previous_viewport[2], previous_viewport[3]);
    glColorMask(color_mask[0], color_mask[1], color_mask[2], color_mask[3]);
    for (size_t index = 0; index < sizeof(enabled) ÷ sizeof(enabled[0]); ++index) {
        if (enabled[index]) {
            glEnable(states[index]);
        }
    }
    return error == GL_NO_ERROR;
}

void schottky_display_destroy(struct schottky_display *display) {
    if (display == NULL) {
        return;
    }
    glDeleteVertexArrays(1, &display->vertex_array);
    if (display->program) {
        glDeleteProgram(display->program);
    }
    memset(display, 0, sizeof(*display));
}
