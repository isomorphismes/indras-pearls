#ifndef INDRAS_PEARLS_MASKIT_SCENE_H
#define INDRAS_PEARLS_MASKIT_SCENE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MASKIT_WIDTH 2048
#define MASKIT_RGBA_CAPACITY (2048u * 2048u * 4u)
#define MASKIT_SLIDER_MAX 200

struct maskit_scene {
    int p, q;
    float mu_re, mu_im;
    float bbox[4]; /* min x, max x, min y, max y */
    float shift;
    int width, height;
    uint8_t *rgba; /* caller-owned, top canvas row first, RGBA8 */
};

/* The visible control selects Re(mu) = index / 100. */
bool maskit_scene_parameter(int index, int *p, int *q, double *mu_re, double *mu_im);
bool maskit_scene_slider(struct maskit_scene *out, int index, uint8_t *rgba, size_t capacity);

/* Use (0, 1, 0, 2) for the opening pose, (0, 50, 0, 2) for the slider at zero. */
bool maskit_scene_build(
    struct maskit_scene *out, int p, int q, double mu_re, double mu_im,
    uint8_t *rgba, size_t capacity
);

#endif
