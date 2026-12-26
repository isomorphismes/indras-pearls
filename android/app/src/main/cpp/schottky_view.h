#ifndef INDRAS_PEARLS_SCHOTTKY_VIEW_H
#define INDRAS_PEARLS_SCHOTTKY_VIEW_H

#include "schottky_display.h"
#include "schottky_feedback.h"

struct schottky_view {
    struct schottky_feedback feedback;
    struct schottky_display display;
    struct schottky_display_view camera;
    unsigned int target_levels;
    unsigned int rendered_levels;
    unsigned int scene_index;
    bool active;
    bool initialized;
    bool failed;
};

void schottky_view_release(struct schottky_view *view);
bool schottky_view_pending(const struct schottky_view *view);
bool schottky_view_draw(struct schottky_view *view, int width, int height);
void schottky_view_buttons(bool is_active, bool on_sphere, int width, int height);
bool schottky_view_button_hit(float x, float y, int width, int height);
bool schottky_sphere_button_hit(float x, float y, int width, int height);
bool schottky_scene_button_hit(float x, float y, int width, int height);
void schottky_view_next_scene(struct schottky_view *view);
bool schottky_view_slider_hit(float y, int height);
void schottky_view_set_levels(struct schottky_view *view, float x, int width);

#endif
