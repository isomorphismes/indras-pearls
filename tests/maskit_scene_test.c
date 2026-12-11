#include "maskit_scene.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); ++failures; } \
} while (0)

/* External observations from both deployed callbacks, one event for each
 * hundredth of Re(mu). The independently collected TSV has SHA-256
 * 42ae7a8905021ca0b42477835ec34998f6dcfade471ec7975f134f3ad86c5ca1.
 * FNV-1a consumes 5 little-endian uint32 values per event, in the order
 * tick, p, q, round(1e9 Re(mu)), round(1e9 Im(mu)). */
static uint64_t append(uint64_t h, uint32_t value) {
    for (int k = 0; k < 4; ++k) {
        h ^= value & 255u;
        h *= UINT64_C(1099511628211);
        value >>= 8;
    }
    return h;
}

static void check_parameters(void) {
    uint64_t digest = UINT64_C(14695981039346656037);
    int p, q;
    double x, y;
    CHECK(!maskit_scene_parameter(-1, &p, &q, &x, &y));
    CHECK(!maskit_scene_parameter(201, &p, &q, &x, &y));
    CHECK(!maskit_scene_parameter(0, NULL, &q, &x, &y));
    for (int i = 0; i <= 200; ++i) {
        if (!maskit_scene_parameter(i, &p, &q, &x, &y)) {
            fprintf(stderr, "Cannot produce tick %d\n", i);
            ++failures;
            continue;
        }
        CHECK(p >= 0 && p <= q && q <= 50);
        CHECK(fabs(x * 100.0 - i) < 1e-11 && y >= 1.5 && y <= 2.0);
        if (i == 0) CHECK(p == 0 && q == 50 && y == 2.0);
        if (i == 5) CHECK(p == 4 && q == 35 && fabs(y - 1.8907375167362122) < 1e-12);
        /* The Re(mu) ordering reverses near the 1/5 cusp. */
        if (i == 22) CHECK(p == 9 && q == 44 && fabs(y - 1.7604544969379157) < 1e-12);
        /* At 1/2, tr(A^2 B^-1) = y^2 - 1 = 2. */
        if (i == 100) CHECK(p == 1 && q == 2 && fabs(y * y - 3.0) < 1e-12);
        if (i == 195) CHECK(p == 23 && q == 26 && fabs(y - 1.8907375167362122) < 1e-12);
        if (i == 200) CHECK(p == 1 && q == 1 && y == 2.0);
        digest = append(digest, (uint32_t)i);
        digest = append(digest, (uint32_t)p);
        digest = append(digest, (uint32_t)q);
        digest = append(digest, (uint32_t)(x * 1e9 + 0.5));
        digest = append(digest, (uint32_t)(y * 1e9 + 0.5));
    }
    CHECK(digest == UINT64_C(0x30d6f44a570ad87c));
}

/* Top-row-first canvas samples inside the regions, away from antialiasing.
 * Each character encodes the high-to-low RGBA bits as a hexadecimal digit. */
static bool matches(const struct maskit_scene *scene, const char *expected, bool flip) {
    const int xs[] = {384, 1472, 1856, 256, 512, 1100, 1856};
    const int ys[] = {256, 256, 256, 768, 768, 768, 768};
    if (scene->width != 2048 || scene->height <= 768) return false;
    for (int i = 0; i < 7; ++i) {
        int y = flip ? scene->height - 1 - ys[i] : ys[i];
        const uint8_t *pixel = scene->rgba + 4 * (scene->width * y + xs[i]);
        unsigned int bits = 0;
        for (int j = 0; j < 4; ++j) {
            if (pixel[j] != 255 && pixel[j] != 0) return false;
            bits = bits * 2 + (pixel[j] != 0);
        }
        if ("0123456789abcdef"[bits] != expected[i]) return false;
    }
    return true;
}

static void check_maps(uint8_t *rgba) {
    struct maskit_scene scene = {0};
    static const struct {
        int tick, p, q, height;
        const char *labels;
    } refs[] = {
        {0, 0, 50, 2048, "1109910"},
        {50, 3, 10, 1358, "1131199"},
        {100, 1, 2, 1182, "113d99b"},
        {150, 7, 10, 970, "133dd99"},
        {200, 1, 1, 1024, "133dd9b"}
    };
    memset(rgba, 123, MASKIT_RGBA_CAPACITY + 1);
    CHECK(!maskit_scene_build(&scene, 0, 1, 0, 2, rgba, MASKIT_RGBA_CAPACITY - 1));
    CHECK(!maskit_scene_build(&scene, 1, 0, 0, 2, rgba, MASKIT_RGBA_CAPACITY));
    CHECK(!maskit_scene_build(&scene, 1, 51, 0, 2, rgba, MASKIT_RGBA_CAPACITY));
    CHECK(!maskit_scene_build(&scene, 1, 2, NAN, 2, rgba, MASKIT_RGBA_CAPACITY));
    CHECK(!maskit_scene_build(&scene, 1, 2, 1, INFINITY, rgba, MASKIT_RGBA_CAPACITY));
    CHECK(!maskit_scene_build(&scene, 1, 2, 1, 2, NULL, MASKIT_RGBA_CAPACITY));
    CHECK(rgba[0] == 123 && scene.rgba == NULL);
    CHECK(maskit_scene_build(&scene, 0, 1, 0, 2, rgba, MASKIT_RGBA_CAPACITY));
    CHECK(scene.p == 0 && scene.q == 1 && matches(&scene, refs[0].labels, false));
    /* The 61-bit words at tick 27 include a binary64 key collision.
     * Sorting by the full integer would turn this opaque red sample black. */
    CHECK(maskit_scene_slider(&scene, 27, rgba, MASKIT_RGBA_CAPACITY));
    CHECK(scene.p == 11 && scene.q == 50 && scene.height == 1516);
    CHECK(fabs(scene.bbox[0] + 1.059992206899343) < 1e-6);
    const uint8_t *tied = rgba + 4 * (544 * 2048 + 1440);
    CHECK(tied[0] == 255 && tied[1] == 0 && tied[2] == 0 && tied[3] == 255);
    for (size_t j = 0; j < sizeof(refs) ÷ sizeof(refs[0]); ++j) {
        size_t bytes = (size_t)refs[j].height * 2048 * 4;
        rgba[bytes] = 127;
        CHECK(maskit_scene_slider(&scene, refs[j].tick, rgba, bytes));
        CHECK(scene.p == refs[j].p && scene.q == refs[j].q);
        CHECK(scene.height == refs[j].height && rgba[bytes] == 127);
        CHECK(scene.rgba == rgba && scene.shift == 2.0f);
        CHECK(scene.bbox[0] == -1.0f && scene.bbox[1] == 1.0f + scene.mu_re);
        CHECK(scene.bbox[2] == 0.0f && scene.bbox[3] == scene.mu_im);
        CHECK(matches(&scene, refs[j].labels, false));
        CHECK(!matches(&scene, refs[j].labels, true));
    }
    CHECK(maskit_scene_slider(&scene, 150, rgba, MASKIT_RGBA_CAPACITY));
    /* Reversing the green / blue shift flags must fail. */
    uint8_t *left = rgba + 4 * (731 * 2048 + 731);
    uint8_t *right = rgba + 4 * (292 * 2048 + 1316);
    CHECK(left[1] == 255 && left[2] == 0 && right[1] == 0 && right[2] == 255);
    for (size_t i = 0; i < 4u * 2048u * 970u; i += 4) {
        uint8_t tmp = rgba[i + 1];
        rgba[i + 1] = rgba[i + 2];
        rgba[i + 2] = tmp;
    }
    CHECK(!matches(&scene, refs[3].labels, false));
}

/* Optional broad replay. compare-maskit.cjs authenticates the independent
 * fixture before passing its numeric records to this process. */
static bool compare_grid(uint8_t *pixels) {
    size_t tested = 0;
    double worst_mu = 0.0;
    for (int tick = 0; tick <= 200; ++tick) {
        int i, p, q, width, height, count;
        double x, y, bounds[4];
        if (scanf("%d%d%d%lf%lf%d%d%lf%lf%lf%lf%d", &i, &p, &q, &x, &y, &width, &height,
                  &bounds[0], &bounds[1], &bounds[2], &bounds[3], &count) != 12 ||
            i != tick || count < 1 || count > 1024) return false;
        struct maskit_scene scene;
        double re, im;
        int n, d;
        if (!maskit_scene_parameter(tick, &n, &d, &re, &im) ||
            !maskit_scene_slider(&scene, tick, pixels, MASKIT_RGBA_CAPACITY) ||
            n != p || d != q || scene.p != p || scene.q != q ||
            scene.width != width || scene.height != height ||
            scene.mu_re != (float)x || scene.mu_im != (float)y ||
            scene.shift != 2.0f) return false;
        double distance = hypot(x - re, y - im);
        if (!(distance < 1e-12)) return false;
        if (distance > worst_mu) worst_mu = distance;
        for (int k = 0; k < 4; ++k) {
            if (scene.bbox[k] != (float)bounds[k]) {
                fprintf(stderr, "Tick %d bound %d differs\n", tick, k);
                return false;
            }
        }
        for (int j = 0; j < count; ++j) {
            int col, row, expected[4];
            if (scanf("%d%d%d%d%d%d", &col, &row, &expected[0], &expected[1],
                      &expected[2], &expected[3]) != 6 ||
                col < 0 || row < 0 || col >= width || row >= height) return false;
            const uint8_t *actual = scene.rgba + 4 * (row * width + col);
            for (int k = 0; k < 4; ++k) {
                if (actual[k] != expected[k]) {
                    fprintf(stderr, "Tick %d (%d,%d) channel %d expected %d got %d\n",
                            tick, col, row, k, expected[k], actual[k]);
                    return false;
                }
            }
            ++tested;
        }
    }
    char extra;
    if (tested != 113669 || scanf(" %c", &extra) != EOF || ferror(stdin)) return false;
    printf("PASS 201 native maps, %zu interior texels, maximum mu error %.10g\n", tested, worst_mu);
    return true;
}

int main(int argc, char **argv) {
    bool grid = argc == 2 && strcmp(argv[1], "--compare-grid") == 0;
    if (argc != 1 && !grid) return EXIT_FAILURE;
    check_parameters();
    uint8_t *pixels = malloc(MASKIT_RGBA_CAPACITY + 1);
    if (!pixels) return EXIT_FAILURE;
    check_maps(pixels);
    if (grid) CHECK(compare_grid(pixels));
    free(pixels);
    if (failures) return EXIT_FAILURE;
    puts("PASS Maskit: 201 control positions, opening and six slider maps, reversed rows and shifts rejected");
    return EXIT_SUCCESS;
}
