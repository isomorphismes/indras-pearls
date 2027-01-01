#ifndef INDRAS_PEARLS_MASKIT_RENDERER_H
#define INDRAS_PEARLS_MASKIT_RENDERER_H

#include <GLES3/gl3.h>
#include <stddef.h>
#include <stdint.h>

struct maskit_scene;

typedef struct maskit_renderer {
    GLuint program;
    GLuint vertex_array;
    GLuint texture;
    GLint camera_location;
    GLint diagnostic_location;
    GLint frame_location;
    GLint group_location;
    GLint bounds_location;
    GLint map_location;
    int ready;
} MaskitRenderer;

enum maskit_output {
    MASKIT_COLOR = 0,
    /* RGBA8: zero-based escape step (250 if unresolved), side (0 unresolved,
       1 below, 2 above), initial branch bits (R=1 G=2 B=4), opaque alpha. */
    MASKIT_ORBIT = 1,
    /* Show the uploaded branch map with the first canvas row at the top. */
    MASKIT_MAP = 2
};

/* One renderer per current GLES 3 context. All operations return 1 on success.
   The caller owns the scene bytes and may reuse them after upload. */
int maskit_renderer_init(MaskitRenderer *r);
void maskit_renderer_destroy(MaskitRenderer *r);
int maskit_renderer_upload(MaskitRenderer *r, const struct maskit_scene *scene);

/* The default view is (0,0,1). Drag increases to the right and down, with
   magnitude below one. A smaller positive scale zooms in. */
int maskit_renderer_draw(const MaskitRenderer *r, int width, int height,
                         float drag_x, float drag_y, float scale, int diagnostic);

/* Opt-in probe for tests. Renders to the current RGBA8 framebuffer and reads
   bottom row first. Never called from the interactive drawing path. */
int maskit_renderer_readback(const MaskitRenderer *r, int width, int height,
                             float drag_x, float drag_y, float scale, int diagnostic,
                             uint8_t *rgba, size_t capacity);

#endif
