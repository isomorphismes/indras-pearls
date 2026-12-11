#ifndef INDRAS_PEARLS_SCHOTTKY_FEEDBACK_H
#define INDRAS_PEARLS_SCHOTTKY_FEEDBACK_H

#include <stdbool.h>
#include <GLES3/gl3.h>

struct schottky_feedback_point {
    double real;
    double imaginary;
};

struct schottky_feedback_region {
    struct schottky_feedback_point center;
    double radius;
    struct schottky_feedback_point coefficients[4];
};

struct schottky_feedback_scene {
    struct schottky_feedback_region regions[4];
    double half_extent;
};

/* Centers and matrices follow the source order a, a⁻¹, b, b⁻¹. A negative
 * radius for the first region selects the Apollonian half-plane.
 */
bool schottky_feedback_theta_scene(
    double sine_theta,
    struct schottky_feedback_scene *scene
);
bool schottky_feedback_kissing_scene(
    double horizontal_trace_half,
    double vertical_trace_half,
    double half_extent,
    struct schottky_feedback_scene *scene
);
bool schottky_feedback_apollonian_scene(
    double deformation,
    struct schottky_feedback_scene *scene
);
bool schottky_feedback_scene_map(
    const struct schottky_feedback_scene *scene,
    double real,
    double imaginary,
    struct schottky_feedback_point *image
);

/* Coordinates are normalized so the four centers are −i, +i, −1, +1.
 * A point outside all disks is fixed for this pass. A pole has no finite image.
 */
bool schottky_feedback_map(
    double sine_theta,
    double real,
    double imaginary,
    struct schottky_feedback_point *image
);

struct schottky_feedback {
    GLuint program;
    GLuint vertex_array;
    GLuint framebuffer;
    GLuint images[2];
    GLint previous_location;
    GLint viewport_extent_location;
    GLint regions_location;
    GLint numerator_location;
    GLint denominator_location;
    GLint seed_location;
    int width;
    int height;
    unsigned int current_image;
    unsigned int pass;
    float viewport_extent;
    float regions[4][3];
    float numerators[4][4];
    float denominators[4][4];
};

/* Call on the owning GLES 3 context. A failed step leaves the last complete
 * texture current. Allocation or drawing failure during a reset invalidates
 * the texture. An initialized object may be reset for a new scene or size.
 * Presentation samples the current texture with geometric y reflected.
 */
bool schottky_feedback_initialize(struct schottky_feedback *feedback);
bool schottky_feedback_reset(
    struct schottky_feedback *feedback,
    int width,
    int height,
    double sine_theta
);
bool schottky_feedback_reset_scene(
    struct schottky_feedback *feedback,
    int width,
    int height,
    const struct schottky_feedback_scene *scene
);
bool schottky_feedback_step(struct schottky_feedback *feedback);
GLuint schottky_feedback_texture(const struct schottky_feedback *feedback);
void schottky_feedback_destroy(struct schottky_feedback *feedback);

#endif
