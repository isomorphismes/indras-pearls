#ifndef INDRAS_PEARLS_SCHOTTKY_DISPLAY_H
#define INDRAS_PEARLS_SCHOTTKY_DISPLAY_H

#include <stdbool.h>
#include <GLES3/gl3.h>

struct schottky_display_view {
    float pan_x;
    float pan_y;
    float zoom;
    float yaw;
    float pitch;
    bool sphere;
};

struct schottky_display {
    GLuint program;
    GLuint vertex_array;
    GLint image_location;
    GLint viewport_location;
    GLint plane_location;
    GLint angles_location;
    GLint level_location;
    GLint sphere_location;
    GLint atlas_extent_location;
};

/* The viewport is centered on (pan_x, pan_y) in units of its half-width,
 * with zoom=1 covering the original square. The sphere uses the same
 * feedback texture and zoom. It ignores the saved plane offsets and
 * rotates its stereographic coordinates in radians.
 * All calls require the current GLES 3 context. */
bool schottky_display_initialize(struct schottky_display *display);
bool schottky_display_draw(struct schottky_display *display, GLuint feedback_texture,
                          int width, int height, unsigned int level_count,
                          float atlas_half_extent,
                          const struct schottky_display_view *view);
void schottky_display_destroy(struct schottky_display *display);

#endif
