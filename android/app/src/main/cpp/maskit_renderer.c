#include "maskit_renderer.h"
#include "maskit_scene.h"

#include <math.h>
#include <string.h>
#ifdef __ANDROID__
#include <android/log.h>
#define MASKIT_ERROR(...) __android_log_print(ANDROID_LOG_ERROR, "IndrasPearls", __VA_ARGS__)
#else
#include <stdio.h>
#define MASKIT_ERROR(...) fprintf(stderr, __VA_ARGS__)
#endif

/* Independently implemented Maskit limit sets following Jos Leys' algorithm
   and Nico Belmonte's 2024 description (see philogb.md). The branch map is
   data, not a palette. A nonzero interpolated channel changes the orbit. */
static const char maskit_vertex[] =
    "#version 300 es\n"
    "void main() {\n"
    "    float x = gl_VertexID == 1 ? 3.0 : -1.0;\n"
    "    float y = gl_VertexID == 2 ? 3.0 : -1.0;\n"
    "    gl_Position = vec4(x, y, 0.0, 1.0);\n"
    "}\n";

static const char maskit_fragment[] =
    "#version 300 es\n"
    "precision highp float;\n"
    "precision highp int;\n"
    "uniform highp sampler2D regions;\n"
    "uniform vec4 bounds;\n"
    "uniform vec3 groupData;\n"
    "uniform vec3 camera;\n"
    "uniform vec2 frame;\n"
    "uniform int diagnostic;\n"
    "layout(location = 0) out vec4 pixel;\n"
    "\n"
    "vec2 timesI(vec2 z) { return vec2(-z.y, z.x); }\n"
    "\n"
    "// Apply the disk translation then a quarter-turn of the Riemann sphere.\n"
    "// Keep the projection stages separate to preserve intermediate float rounding.\n"
    "bool projectDisk(vec2 p, out vec2 z) {\n"
    "    vec2 d = camera.xy;\n"
    "    vec2 a = p + d;\n"
    "    vec2 b = vec2(1.0 + dot(d, p), dot(timesI(d), p));\n"
    "    float norm = length(b);\n"
    "    if (norm == 0.0) return false;\n"
    "    vec2 u = vec2(dot(a, b), dot(a, timesI(b))) / (norm * norm);\n"
    "    float radius = dot(u, u);\n"
    "    vec3 v = vec3(u, radius) / (radius + 1.0);\n"
    "    float den = 1.0 - (v.y + 0.5);\n"
    "    if (den == 0.0) return false;\n"
    "    z = vec2(v.x, 0.5 - v.z) / den;\n"
    "    return true;\n"
    "}\n"
    "\n"
    "vec3 ink(int side, int stepIndex, float excess) {\n"
    "    if (side == 0) return vec3(0.025, 0.048, 0.081);\n"
    "    float u = min(1.0, float(stepIndex * stepIndex) / 175.0);\n"
    "    vec3 water = mix(vec3(0.064,0.172,0.323), vec3(0.28,0.88,0.84), sqrt(u));\n"
    "    vec3 fire = mix(vec3(1.00,0.856,0.62), vec3(0.83,0.22,0.12), sqrt(u));\n"
    "    vec3 paint = side == 2 ? water : fire;\n"
    "    return paint / (1.0 + 0.1 * round(excess));\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec2 xy = vec2(gl_FragCoord.x, frame.y - gl_FragCoord.y);\n"
    "    if (diagnostic == 2) {\n"
    "        pixel = textureLod(regions, xy / frame, 0.0);\n"
    "        return;\n"
    "    }\n"
    "    vec2 p = (2.0 * xy - frame) * (camera.z / min(frame.x, frame.y));\n"
    "    vec2 mu = groupData.xy;\n"
    "    vec2 z;\n"
    "    int count = 250, side = 0, first = 0;\n"
    "    float excess = 0.0;\n"
    "    if (projectDisk(p, z)) {\n"
    "        for (int k = 0; k < 250; ++k) {\n"
    "            // Reduce modulo the period 2 in the strip parallel to mu.\n"
    "            float center = mu.x * z.y / mu.y;\n"
    "            // Shift by 100 periods before reduction. In float this changes\n"
    "            // which side of a texel boundary later iterations land on.\n"
    "            z.x = mod((z.x + 200.0) - 1.0 - center, 2.0) - 1.0 + center;\n"
    "            vec2 uv = (z - bounds.xz) / (bounds.yw - bounds.xz);\n"
    "            if (bounds.x == 0.0) uv = vec2(0.5 * (z.x + 1.0), z.y / mu.y);\n"
    "            vec3 branch = textureLod(regions, uv, 0.0).rgb;\n"
    "            bool reverseMap = branch.r > 0.0;\n"
    "            int plus = int(branch.g > 0.0);\n"
    "            int minus = int(branch.b > 0.0);\n"
    "            if (k == 0) first = int(reverseMap) + 2 * plus + 4 * minus;\n"
    "            z.x += float(plus - minus) * groupData.z;\n"
    "            if (z.y < 0.0 || z.y > mu.y) {\n"
    "                count = k;\n"
    "                side = z.y < 0.0 ? 1 : 2;\n"
    "                excess = max(-z.y, z.y - mu.y);\n"
    "                break;\n"
    "            }\n"
    "            // The two branches are mu + 1/z and 1/(z - mu).\n"
    "            vec2 q = reverseMap ? z - mu : z;\n"
    "            float norm = dot(q, q);\n"
    "            if (norm == 0.0) break;\n"
    "            vec2 top = vec2(1.0, 0.0);\n"
    "            if (!reverseMap) top += mat2(mu, timesI(mu)) * q;\n"
    "            vec2 reciprocal = vec2(q.x, -q.y) / norm;\n"
    "            z = mat2(reciprocal, timesI(reciprocal)) * top;\n"
    "        }\n"
    "    }\n"
    "    if (diagnostic == 1)\n"
    "        pixel = vec4(vec3(count, side, first) / 255.0, 1.0);\n"
    "    else\n"
    "        pixel = vec4(ink(side, count, excess), 1.0);\n"
    "}\n";

static GLuint compile_stage(GLenum stage, const char *source) {
    GLuint id = glCreateShader(stage);
    if (!id) return 0;
    glShaderSource(id, 1, &source, NULL);
    glCompileShader(id);
    GLint success = GL_FALSE;
    glGetShaderiv(id, GL_COMPILE_STATUS, &success);
    if (!success) {
        char message[2048] = {0};
        glGetShaderInfoLog(id, sizeof(message), NULL, message);
        MASKIT_ERROR("Could not compile Maskit %s shader. %s\n",
                     stage == GL_VERTEX_SHADER ? "vertex" : "fragment", message);
        glDeleteShader(id);
        return 0;
    }
    return id;
}

void maskit_renderer_destroy(MaskitRenderer *r) {
    if (!r) return;
    if (r->texture) glDeleteTextures(1, &r->texture);
    if (r->vertex_array) glDeleteVertexArrays(1, &r->vertex_array);
    if (r->program) glDeleteProgram(r->program);
    memset(r, 0, sizeof(*r));
}

int maskit_renderer_init(MaskitRenderer *r) {
    if (!r) return 0;
    memset(r, 0, sizeof(*r));
    GLuint v = compile_stage(GL_VERTEX_SHADER, maskit_vertex);
    if (!v) return 0;
    GLuint f = compile_stage(GL_FRAGMENT_SHADER, maskit_fragment);
    if (f) {
        r->program = glCreateProgram();
        if (r->program) {
            glAttachShader(r->program, v);
            glAttachShader(r->program, f);
            glLinkProgram(r->program);
        }
        glDeleteShader(f);
    }
    glDeleteShader(v);
    if (!r->program) return 0;

    GLint linked = GL_FALSE;
    glGetProgramiv(r->program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char message[2048] = {0};
        glGetProgramInfoLog(r->program, sizeof(message), NULL, message);
        MASKIT_ERROR("Could not link Maskit shaders. %s\n", message);
        maskit_renderer_destroy(r);
        return 0;
    }

    r->camera_location = glGetUniformLocation(r->program, "camera");
    r->diagnostic_location = glGetUniformLocation(r->program, "diagnostic");
    r->frame_location = glGetUniformLocation(r->program, "frame");
    r->group_location = glGetUniformLocation(r->program, "groupData");
    r->bounds_location = glGetUniformLocation(r->program, "bounds");
    r->map_location = glGetUniformLocation(r->program, "regions");
    glGenVertexArrays(1, &r->vertex_array);
    glGenTextures(1, &r->texture);
    if (r->camera_location < 0 || r->diagnostic_location < 0 ||
        r->frame_location < 0 || r->group_location < 0 ||
        r->bounds_location < 0 || r->map_location < 0 ||
        !r->vertex_array || !r->texture) {
        maskit_renderer_destroy(r);
        return 0;
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (glGetError() != GL_NO_ERROR) {
        maskit_renderer_destroy(r);
        return 0;
    }
    return 1;
}

int maskit_renderer_upload(MaskitRenderer *r, const struct maskit_scene *scene) {
    if (!r || !r->program || !r->texture || !scene || !scene->rgba ||
        scene->width <= 0 || scene->height <= 0 ||
        (uint64_t)scene->width * scene->height * 4 > MASKIT_RGBA_CAPACITY ||
        !isfinite(scene->mu_re) || !isfinite(scene->mu_im) || scene->mu_im <= 0 ||
        !isfinite(scene->shift) || scene->shift < 0 ||
        !(scene->bbox[1] > scene->bbox[0]) || !(scene->bbox[3] > scene->bbox[2])) {
        return 0;
    }
    for (int i = 0; i < 4; ++i) {
        if (!isfinite(scene->bbox[i])) return 0;
    }

    r->ready = 0;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, scene->width, scene->height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, scene->rgba);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(r->program);
    glUniform1i(r->map_location, 0);
    glUniform4fv(r->bounds_location, 1, scene->bbox);
    glUniform3f(r->group_location, scene->mu_re, scene->mu_im, scene->shift);
    glUseProgram(0);
    r->ready = glGetError() == GL_NO_ERROR;
    return r->ready;
}

int maskit_renderer_draw(const MaskitRenderer *r, int width, int height,
                         float drag_x, float drag_y, float scale, int diagnostic) {
    if (!r || !r->ready || width <= 0 || height <= 0 ||
        !isfinite(scale) || scale <= 0 ||
        !(drag_x * drag_x + drag_y * drag_y < 1.0f) ||
        diagnostic < MASKIT_COLOR || diagnostic > MASKIT_MAP) return 0;
    glViewport(0, 0, width, height);
    glUseProgram(r->program);
    glUniform3f(r->camera_location, drag_x, drag_y, scale);
    glUniform2f(r->frame_location, (GLfloat)width, (GLfloat)height);
    glUniform1i(r->diagnostic_location, diagnostic);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->texture);
    glBindVertexArray(r->vertex_array);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    return glGetError() == GL_NO_ERROR;
}

int maskit_renderer_readback(const MaskitRenderer *r, int width, int height,
                             float drag_x, float drag_y, float scale, int diagnostic,
                             uint8_t *rgba, size_t capacity) {
    if (!rgba || width <= 0 || height <= 0 ||
        (uint64_t)width * height * 4 > capacity) return 0;
    GLboolean dither = glIsEnabled(GL_DITHER);
    glDisable(GL_DITHER);
    int ok = maskit_renderer_draw(r, width, height, drag_x, drag_y, scale, diagnostic);
    if (ok) {
        GLint alignment = 4;
        glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glPixelStorei(GL_PACK_ALIGNMENT, alignment);
    }
    if (dither) glEnable(GL_DITHER);
    return ok && glGetError() == GL_NO_ERROR;
}
