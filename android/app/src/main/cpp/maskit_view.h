#ifndef INDRAS_MASKIT_VIEW_H
#define INDRAS_MASKIT_VIEW_H

#include "maskit_renderer.h"

#include <stdbool.h>
#include <stdint.h>

struct maskit_loader;

/* Touch and GLES calls are confined to the NativeActivity thread. */
struct maskit_view {
    struct maskit_loader *loader;
    MaskitRenderer renderer;
    bool active;
    bool texture_ready;
    bool failed;
    int requested;
    int displayed;
    uint64_t requested_input_ns;
    float drag_x;
    float drag_y;
    float scale;
};

bool maskit_view_open(struct maskit_view *view, void (*wake)(void *), void *context);
void maskit_view_close(struct maskit_view *view);
bool maskit_view_has_update(struct maskit_view *view);
void maskit_view_select(struct maskit_view *view, int index, uint64_t input_ns);
bool maskit_view_draw(struct maskit_view *view, int width, int height,
                      int *displayed_index, uint64_t *input_ns);
void maskit_view_draw_switch(bool maskit_active, int width, int height);
bool maskit_view_switch_hit(float x, float y, int width, int height);
bool maskit_view_slider_hit(float y, int height);
int maskit_view_slider_index(float x, int width);

#endif
