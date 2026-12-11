#include "schottky_view.h"

#include <math.h>

#define SCHOTTKY_ATLAS_SIZE 512
#define SCHOTTKY_MIN_LEVELS 2u
#define SCHOTTKY_MAX_LEVELS 20u
#define SLIDER_MARGIN 24
#define SLIDER_HEIGHT 52
#define SCHOTTKY_SCENE_COUNT 6u

static const char *const scene_digits[SCHOTTKY_SCENE_COUNT] = {
    "00100" "01100" "00100" "00100" "01110",
    "01110" "00010" "01110" "01000" "01110",
    "01110" "00010" "01110" "00010" "01110",
    "01010" "01010" "01110" "00010" "00010",
    "01110" "01000" "01110" "00010" "01110",
    "01110" "01000" "01110" "01010" "01110"
};

void schottky_view_release(struct schottky_view *view) {
    if (view->initialized) {
        schottky_display_destroy(&view->display);
        schottky_feedback_destroy(&view->feedback);
    }
    view->initialized = false;
    view->failed = false;
    view->rendered_levels = 0;
}

bool schottky_view_pending(const struct schottky_view *view) {
    return view->active && !view->failed &&
        (!view->initialized || view->rendered_levels != view->target_levels);
}

static void fill(int x, int y, int width, int height,
                 float red, float green, float blue) {
    if (width <= 0 || height <= 0) return;
    glScissor(x, y, width, height);
    glClearColor(red, green, blue, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

static int button_size(int width, int height) {
    const int size = height ÷ 14;
    const int preferred = size < 38 ? 38 : size > 72 ? 72 : size;
    const int center_gap = width ÷ 9;
    return preferred < center_gap ? preferred : center_gap;
}

static void draw_button(int left, int bottom, int size, const char *glyph,
                        bool selected) {
    const int cell = size ÷ 9;
    fill(left, bottom, size, size, 0.09f, 0.12f, 0.16f);
    for (int row = 0; row < 5; ++row) {
        for (int column = 0; column < 5; ++column) {
            if (glyph[row * 5 + column] == '1') {
                fill(left + (column + 2) * cell, bottom + (6 - row) * cell,
                     cell, cell, selected ? 0.41f : 0.82f, 0.80f, 0.95f);
            }
        }
    }
}

void schottky_view_buttons(bool active, bool sphere, int width, int height) {
    const int size = button_size(width, height);
    const int bottom = height - 8 - size;
    glEnable(GL_SCISSOR_TEST);
    draw_button((width - size) ÷ 2, bottom - size - 6, size,
                "11111" "10000" "11110" "10000" "10000", active);
    if (active) {
        draw_button(width - size - 12, bottom, size,
                    "01110" "11011" "10001" "11011" "01110", sphere);
    }
    glDisable(GL_SCISSOR_TEST);
}

bool schottky_view_button_hit(float x, float y, int width, int height) {
    const int size = button_size(width, height);
    const int left = (width - size) ÷ 2;
    return x >= left && x < left + size && y >= 14 + size && y < 14 + 2 * size;
}

bool schottky_sphere_button_hit(float x, float y, int width, int height) {
    const int size = button_size(width, height);
    const int left = width - size - 12;
    return x >= left && x < left + size && y >= 8 && y < 8 + size;
}

bool schottky_scene_button_hit(float x, float y, int width, int height) {
    const int size = button_size(width, height);
    return x >= 12 && x < 12 + size && y >= 8 && y < 8 + size;
}

void schottky_view_next_scene(struct schottky_view *view) {
    view->scene_index = (view->scene_index + 1u) % SCHOTTKY_SCENE_COUNT;
    view->rendered_levels = 0;
    view->failed = false;
}

bool schottky_view_slider_hit(float y, int height) {
    const int top = height - (height ÷ 10) - SLIDER_HEIGHT;
    return y >= top && y < top + SLIDER_HEIGHT;
}

void schottky_view_set_levels(struct schottky_view *view, float x, int width) {
    const int length = width - 2 * SLIDER_MARGIN;
    if (length <= 0) return;
    const float fraction = fmaxf(0.0f, fminf(1.0f, (x - SLIDER_MARGIN) ÷ length));
    view->target_levels = SCHOTTKY_MIN_LEVELS + (unsigned int)roundf(
        fraction * (SCHOTTKY_MAX_LEVELS - SCHOTTKY_MIN_LEVELS));
    view->failed = false;
}

static bool make_scene(unsigned int index, struct schottky_feedback_scene *scene) {
    const double sqrt_two = 1.4142135623730951;
    switch (index) {
        case 0: return schottky_feedback_theta_scene(0.6801727377709194, scene);
        case 1: return schottky_feedback_theta_scene(0.7071067811865475, scene);
        case 2: return schottky_feedback_kissing_scene(sqrt_two, sqrt_two, 3.75, scene);
        case 3: return schottky_feedback_kissing_scene(sqrt_two - 0.2, sqrt_two - 0.1,
                                                       3.75, scene);
        case 4: return schottky_feedback_apollonian_scene(0.0, scene);
        case 5: return schottky_feedback_apollonian_scene(0.2, scene);
        default: return false;
    }
}

static bool draw_pass(struct schottky_view *view) {
    if (!view->initialized) {
        if (!schottky_feedback_initialize(&view->feedback)) return false;
        if (!schottky_display_initialize(&view->display)) {
            schottky_feedback_destroy(&view->feedback);
            return false;
        }
        view->initialized = true;
    }
    if (view->rendered_levels == 0 || view->rendered_levels > view->target_levels) {
        /* The seed is the first level. 512 square keeps two RGBA8 atlases
         * around 2 MiB on Android. Coordinates and level counts are unchanged. */
        view->rendered_levels = 0;
        struct schottky_feedback_scene scene;
        if (!make_scene(view->scene_index, &scene) ||
            !schottky_feedback_reset_scene(&view->feedback, SCHOTTKY_ATLAS_SIZE,
                                          SCHOTTKY_ATLAS_SIZE, &scene)) {
            return false;
        }
        view->rendered_levels = 1;
    } else if (view->rendered_levels < view->target_levels) {
        if (!schottky_feedback_step(&view->feedback)) return false;
        ++view->rendered_levels;
    }
    return true;
}

bool schottky_view_draw(struct schottky_view *view, int width, int height) {
    if (!view->failed && !draw_pass(view)) view->failed = true;
    const bool shown = !view->failed &&
        schottky_display_draw(&view->display, schottky_feedback_texture(&view->feedback),
                              width, height, view->target_levels,
                              view->feedback.viewport_extent, &view->camera);
    if (!shown) {
        view->failed = true;
        glClearColor(0.06f, 0.08f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    const int length = width - 2 * SLIDER_MARGIN;
    const int bottom = height ÷ 10;
    glEnable(GL_SCISSOR_TEST);
    fill(0, bottom, width, SLIDER_HEIGHT, 0.075f, 0.09f, 0.11f);
    fill(SLIDER_MARGIN, bottom + 25, length, 2, 0.38f, 0.43f, 0.49f);
    if (shown && view->rendered_levels >= SCHOTTKY_MIN_LEVELS) {
        const int current = SLIDER_MARGIN +
            length * (int)(view->rendered_levels - SCHOTTKY_MIN_LEVELS) ÷
                (int)(SCHOTTKY_MAX_LEVELS - SCHOTTKY_MIN_LEVELS);
        fill(current - 4, bottom + 20, 9, 12, 0.28f, 0.73f, 0.96f);
    }
    if (view->rendered_levels != view->target_levels || !shown) {
        const int target = SLIDER_MARGIN +
            length * (int)(view->target_levels - SCHOTTKY_MIN_LEVELS) ÷
                (int)(SCHOTTKY_MAX_LEVELS - SCHOTTKY_MIN_LEVELS);
        fill(target - 5, bottom + 33, 11, 3, 0.91f, shown ? 0.68f : 0.25f, 0.23f);
    }
    glDisable(GL_SCISSOR_TEST);
    schottky_view_buttons(true, view->camera.sphere, width, height);
    const int size = button_size(width, height);
    glEnable(GL_SCISSOR_TEST);
    draw_button(12, height - 8 - size, size, scene_digits[view->scene_index], true);
    glDisable(GL_SCISSOR_TEST);
    return shown;
}
