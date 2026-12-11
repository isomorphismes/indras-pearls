#include "maskit_view.h"

#include "maskit_scene.h"

#include <GLES3/gl3.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>

#define SLIDER_MARGIN 24
#define SLIDER_HEIGHT 52

struct maskit_loader {
    pthread_t thread;
    pthread_mutex_t mutex;
    pthread_cond_t changed;
    void (*wake)(void *);
    void *wake_context;
    uint8_t *storage;
    struct maskit_scene scene;
    uint64_t serial;
    uint64_t processed;
    uint64_t input_ns;
    int requested;
    bool ready;
    bool built;
    bool stop;
};

static void *build_classifier(void *argument) {
    struct maskit_loader *loader = argument;
    unsigned char *pixels = malloc(MASKIT_RGBA_CAPACITY);
    pthread_mutex_lock(&loader->mutex);
    loader->storage = pixels;
    while (!loader->stop) {
        if (loader->serial == loader->processed || loader->ready) {
            pthread_cond_wait(&loader->changed, &loader->mutex);
            continue;
        }
        const uint64_t serial = loader->serial;
        const int requested = loader->requested;
        pthread_mutex_unlock(&loader->mutex);

        struct maskit_scene scene = {0};
        const bool built = pixels != NULL &&
            maskit_scene_slider(&scene, requested, pixels, MASKIT_RGBA_CAPACITY);

        pthread_mutex_lock(&loader->mutex);
        loader->processed = serial;
        if (!loader->stop && serial == loader->serial) {
            loader->scene = scene;
            loader->built = built;
            loader->ready = true;
            loader->wake(loader->wake_context);
        }
    }
    pthread_mutex_unlock(&loader->mutex);
    return NULL;
}

bool maskit_view_open(struct maskit_view *view, void (*wake)(void *), void *context) {
    if (view->loader != NULL) return true;
    if (!maskit_renderer_init(&view->renderer)) return false;
    struct maskit_loader *loader = calloc(1, sizeof(*loader));
    if (loader == NULL) {
        maskit_renderer_destroy(&view->renderer);
        return false;
    }
    loader->wake = wake;
    loader->wake_context = context;
    if (pthread_mutex_init(&loader->mutex, NULL) != 0) {
        free(loader);
        maskit_renderer_destroy(&view->renderer);
        return false;
    }
    if (pthread_cond_init(&loader->changed, NULL) != 0) {
        pthread_mutex_destroy(&loader->mutex);
        free(loader);
        maskit_renderer_destroy(&view->renderer);
        return false;
    }
    if (pthread_create(&loader->thread, NULL, build_classifier, loader) != 0) {
        pthread_cond_destroy(&loader->changed);
        pthread_mutex_destroy(&loader->mutex);
        free(loader);
        maskit_renderer_destroy(&view->renderer);
        return false;
    }
    view->loader = loader;
    const int initial = view->requested;
    view->requested = -1;
    view->displayed = -1;
    view->failed = false;
    maskit_view_select(view, initial, 0);
    return true;
}

void maskit_view_close(struct maskit_view *view) {
    struct maskit_loader *loader = view->loader;
    if (loader != NULL) {
        pthread_mutex_lock(&loader->mutex);
        loader->stop = true;
        pthread_cond_signal(&loader->changed);
        pthread_mutex_unlock(&loader->mutex);
        pthread_join(loader->thread, NULL);
        pthread_cond_destroy(&loader->changed);
        pthread_mutex_destroy(&loader->mutex);
        free(loader->storage);
        free(loader);
        view->loader = NULL;
        maskit_renderer_destroy(&view->renderer);
    }
    view->texture_ready = false;
    view->displayed = -1;
}

bool maskit_view_has_update(struct maskit_view *view) {
    struct maskit_loader *loader = view->loader;
    if (!view->active || loader == NULL) return false;
    pthread_mutex_lock(&loader->mutex);
    const bool ready = loader->ready;
    pthread_mutex_unlock(&loader->mutex);
    return ready;
}

void maskit_view_select(struct maskit_view *view, int index, uint64_t input_ns) {
    struct maskit_loader *loader = view->loader;
    if (loader == NULL || index < 0 || index > MASKIT_SLIDER_MAX ||
        (view->requested == index && !view->failed)) return;
    view->requested = index;
    view->failed = false;
    pthread_mutex_lock(&loader->mutex);
    loader->requested = index;
    loader->input_ns = input_ns;
    ++loader->serial;
    loader->ready = false;
    pthread_cond_signal(&loader->changed);
    pthread_mutex_unlock(&loader->mutex);
}

static void fill(int x, int y, int width, int height,
                 float red, float green, float blue) {
    if (width <= 0 || height <= 0) return;
    glScissor(x, y, width, height);
    glClearColor(red, green, blue, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

static int switch_size(int height) {
    const int pixels = height ÷ 14;
    return pixels < 38 ? 38 : pixels > 72 ? 72 : pixels;
}

bool maskit_view_switch_hit(float x, float y, int width, int height) {
    const int size = switch_size(height);
    return x >= width - 12 - size && x < width - 12 && y >= 8 && y < 8 + size;
}

void maskit_view_draw_switch(bool maskit_active, int width, int height) {
    const int size = switch_size(height);
    const int left = width - 12 - size;
    const int bottom = height - 8 - size;
    const int cell = size ÷ 9;
    const char *letter[5] = {"10001", "11011", "10101", "10001", "10001"};
    glEnable(GL_SCISSOR_TEST);
    fill(left, bottom, size, size, 0.09f, 0.12f, 0.16f);
    for (int row = 0; row < 5; ++row) {
        for (int column = 0; column < 5; ++column) {
            if (letter[row][column] == '1') {
                fill(left + (column + 2) * cell, bottom + (6 - row) * cell,
                     cell, cell, maskit_active ? 0.41f : 0.82f, 0.80f, 0.95f);
            }
        }
    }
    glDisable(GL_SCISSOR_TEST);
}

bool maskit_view_slider_hit(float y, int height) {
    return y >= height - SLIDER_HEIGHT;
}

int maskit_view_slider_index(float x, int width) {
    if (width <= 2 * SLIDER_MARGIN) return 0;
    const float fraction = (x - SLIDER_MARGIN) ÷ (width - 2 * SLIDER_MARGIN);
    return (int)roundf(fminf(1.0f, fmaxf(0.0f, fraction)) * MASKIT_SLIDER_MAX);
}

static void draw_slider(const struct maskit_view *view, int width) {
    static const unsigned char numbers[10][5] = {
        {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7},
        {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7},
        {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1}, {7, 5, 7, 5, 7},
        {7, 5, 7, 1, 7},
    };
    const int track = width - 2 * SLIDER_MARGIN;
    const int requested_position =
        SLIDER_MARGIN + track * view->requested ÷ MASKIT_SLIDER_MAX;
    glEnable(GL_SCISSOR_TEST);
    fill(0, 0, width, SLIDER_HEIGHT, 0.075f, 0.09f, 0.11f);
    fill(SLIDER_MARGIN, 25, track, 2, 0.38f, 0.43f, 0.49f);
    for (int tick = 0; tick <= 2; ++tick) {
        fill(SLIDER_MARGIN + track * tick ÷ 2, 18, 1, 14, 0.48f, 0.54f, 0.61f);
    }
    if (view->displayed >= 0) {
        const int shown_position =
            SLIDER_MARGIN + track * view->displayed ÷ MASKIT_SLIDER_MAX;
        fill(shown_position - 4, 20, 9, 12, 0.28f, 0.73f, 0.96f);
    }
    if (view->displayed != view->requested || view->failed) {
        fill(requested_position - 5, 33, 11, 3,
             view->failed ? 0.95f : 0.91f, view->failed ? 0.25f : 0.68f, 0.23f);
    }
    const int digits[] = {
        view->requested ÷ 100, (view->requested ÷ 10) % 10, view->requested % 10,
    };
    const int label_x = width ÷ 2 - 14;
    for (int digit = 0; digit < 3; ++digit) {
        const int digit_x = label_x + 8 * digit + (digit > 0 ? 4 : 0);
        for (int row = 0; row < 5; ++row) {
            unsigned char bits = numbers[digits[digit]][row];
            for (int column = 0; column < 3; ++column) {
                if (bits & (4u >> column)) {
                    fill(digit_x + 2 * column, 4 + 2 * (4 - row),
                         2, 2, 0.81f, 0.88f, 0.94f);
                }
            }
        }
    }
    fill(label_x + 8, 4, 2, 2, 0.81f, 0.88f, 0.94f);
    glDisable(GL_SCISSOR_TEST);
}

bool maskit_view_draw(struct maskit_view *view, int width, int height,
                      int *displayed_index, uint64_t *input_ns) {
    bool uploaded = false;
    struct maskit_loader *loader = view->loader;
    if (loader != NULL) {
        pthread_mutex_lock(&loader->mutex);
        if (loader->ready) {
            /* Keep the buffer owned by the uploader until glTexSubImage2D returns. */
            uploaded = loader->built &&
                maskit_renderer_upload(&view->renderer, &loader->scene);
            if (uploaded) {
                view->displayed = loader->requested;
                *input_ns = loader->input_ns;
                *displayed_index = view->displayed;
            }
            view->texture_ready = uploaded;
            view->failed = !uploaded;
            loader->ready = false;
            pthread_cond_signal(&loader->changed);
        }
        pthread_mutex_unlock(&loader->mutex);
    }
    if (!view->texture_ready ||
        !maskit_renderer_draw(&view->renderer, width, height,
            view->drag_x, view->drag_y, view->scale, MASKIT_COLOR)) {
        glClearColor(0.06f, 0.08f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (view->texture_ready) {
            view->failed = true;
            view->texture_ready = false;
            uploaded = false;
        }
    }
    draw_slider(view, width);
    maskit_view_draw_switch(true, width, height);
    return uploaded;
}
