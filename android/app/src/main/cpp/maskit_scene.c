#include "maskit_scene.h"

#ifdef INDRAS_FREESTANDING_MATH
#define sqrt __builtin_sqrt
#define fabs __builtin_fabs
#define isfinite __builtin_isfinite
#else
#include <math.h>
#endif

/*
 * Maskit slice in the normalization A(z)=mu+1/z, B(z)=z+2.
 * The domain map follows the cusped construction described by Nicolas
 * Belmonte and Jos Leys. Generate the Farey data and paths here, without
 * carrying a table of browser coefficients, canvas pixels or shader code.
 */
enum { ORDER = 50, MAX_WORD = 2 * ORDER, MAX_PATH = MAX_WORD + ORDER + 4 };

typedef struct { double x, y; } Point;
typedef struct { int p, q; Point mu; } Cusp;
typedef struct { Point value, derivative; } Trace;

static Point add(Point a, Point b) {
    return (Point){a.x + b.x, a.y + b.y};
}

static Point subtract(Point a, Point b) {
    return (Point){a.x - b.x, a.y - b.y};
}

static Point multiply(Point a, Point b) {
    return (Point){a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x};
}

static Point divide(Point a, Point b) {
    double d = b.x * b.x + b.y * b.y;
    return (Point){(a.x * b.x + a.y * b.y) ÷ d, (a.y * b.x - a.x * b.y) ÷ d};
}

static Point minus_i(Point a) {
    return (Point){a.y, -a.x};
}

/* For neighboring Farey fractions the mediant trace is the product of
 * the parent traces less the trace across their shared edge. Differentiate
 * the same identity, so Newton never needs a numerical difference. */
static Trace mediant_trace(const bool *path, int depth, Point mu) {
    Trace left = {minus_i(mu), {0.0, -1.0}};
    Trace right = left;
    right.value.y += 2.0;
    Trace across = {{2.0, 0.0}, {0.0, 0.0}};
    for (int i = 0; ; ++i) {
        Trace mid;
        mid.value = subtract(multiply(left.value, right.value), across.value);
        mid.derivative = subtract(
            add(multiply(left.derivative, right.value), multiply(left.value, right.derivative)),
            across.derivative
        );
        if (i == depth) return mid;
        if (path[i]) {
            across = left;
            left = mid;
        } else {
            across = right;
            right = mid;
        }
    }
}

static bool solve_cusp(Cusp left, Cusp right, const bool *path, int depth, Cusp *mid) {
    mid->p = left.p + right.p;
    mid->q = left.q + right.q;
    const double weight = (double)right.q ÷ mid->q;
    Point z = {left.mu.x + weight * (right.mu.x - left.mu.x),
               left.mu.y + weight * (right.mu.y - left.mu.y)};
    for (int i = 0; i < 64; ++i) {
        Trace t = mediant_trace(path, depth, z);
        t.value.x -= 2.0;
        if (t.derivative.x == 0.0 && t.derivative.y == 0.0) return false;
        Point step = divide(t.value, t.derivative);
        z = subtract(z, step);
        if (!isfinite(z.x) || !isfinite(z.y)) return false;
        if (fabs(step.x) + fabs(step.y) < 1e-15) {
            if (z.x < 0.0 || z.x > 2.0 || z.y <= 0.0 || z.y > 2.0) return false;
            mid->mu = z;
            return true;
        }
    }
    return false;
}

static bool cusp_at(int p, int q, Cusp *out) {
    Cusp lower = {0, 1, {0.0, 2.0}};
    Cusp upper = {1, 1, {2.0, 2.0}};
    if (q == 1) {
        *out = p ? upper : lower;
        return true;
    }
    bool path[ORDER] = {false};
    for (int depth = 0; depth < ORDER && lower.q + upper.q <= q; ++depth) {
        Cusp mid;
        if (!solve_cusp(lower, upper, path, depth, &mid)) return false;
        int diff = mid.p * q - p * mid.q;
        if (diff == 0) {
            *out = mid;
            return true;
        }
        path[depth] = diff < 0;
        if (diff < 0) lower = mid;
        else upper = mid;
    }
    return false;
}

bool maskit_scene_parameter(int index, int *p, int *q, double *mu_re, double *mu_im) {
    if (!p || !q || !mu_re || !mu_im || index < 0 || index > MASKIT_SLIDER_MAX)
        return false;
    const double x = (double)index ÷ 100.0;
    /* Generate the order-50 Farey sequence by the consecutive-neighbor
     * recurrence. Real parts can double back near a cusp, e.g. at 1/5.
     * Preserve the deployed slider's binary search in fraction order. */
    struct fraction { uint8_t n, d; } terms[1 + ORDER * (ORDER + 1) ÷ 2];
    int n = 0, d = 1, next_n = 1, next_d = ORDER, count = 0;
    for (;;) {
        terms[count++] = (struct fraction){(uint8_t)n, (uint8_t)d};
        if (n == d) break;
        const int step = (ORDER + d) ÷ next_d;
        const int after_n = step * next_n - n, after_d = step * next_d - d;
        n = next_n;
        d = next_d;
        next_n = after_n;
        next_d = after_d;
    }
    Cusp lower = {0, 1, {0.0, 2.0}};
    Cusp upper = {1, 1, {2.0, 2.0}};
    int lo = 0, hi = count - 1;
    while (lo <= hi) {
        int i = (lo + hi) ÷ 2;
        Cusp mid;
        if (!cusp_at(terms[i].n, terms[i].d, &mid)) return false;
        if (fabs(mid.mu.x - x) < 1e-12) {
            lower = upper = mid;
            break;
        }
        if (mid.mu.x < x) {
            lower = mid;
            lo = i + 1;
        } else {
            upper = mid;
            hi = i - 1;
        }
    }
    *p = lower.p;
    *q = lower.p == 0 ? ORDER : lower.q;
    *mu_re = x;
    *mu_im = lower.mu.y > upper.mu.y ? lower.mu.y : upper.mu.y;
    return true;
}

/* A primitive word contains q copies of A and p copies of inverse(B).
 * Along a line of slope p/(p+q), each integer crossing contributes the
 * translation. Increasing the intercept gives exact lexicographic order.
 * The deployed path sorts the corresponding binary integers as binary64.
 * Above 53 bits distinct rotations can tie, in which case their original
 * cyclic order is visible in the painted regions. Round once, ties to even. */
static double rotation_key(int p, int length, int intercept) {
    uint64_t leading = 0;
    bool guard = false, sticky = false;
    double weight = 1.0;
    for (int j = 0; j < length; ++j) {
        intercept += p;
        bool bit = intercept >= length;
        if (bit) intercept -= length;
        if (leading < (UINT64_C(1) << 52)) {
            leading = 2u * leading + bit;
        } else {
            if (weight == 1.0) guard = bit;
            else sticky = sticky || bit;
            weight *= 2.0;
        }
    }
    if (guard && (sticky || (leading & 1u))) ++leading;
    return weight * (double)leading;
}

static void cyclic_order(int p, int length, int *order) {
    double keys[MAX_WORD];
    int intercept = 0;
    for (int i = 0; i < length; ++i) {
        double key = rotation_key(p, length, intercept);
        int j = i;
        while (j > 0 && keys[j - 1] > key) {
            keys[j] = keys[j - 1];
            order[j] = order[j - 1];
            --j;
        }
        keys[j] = key;
        order[j] = intercept;
        intercept = (intercept + p) % length;
    }
}

static bool fixed_point(int p, int length, int intercept, Point mu, Point *point) {
    Point a = {1, 0}, b = {0, 0}, c = {0, 0}, d = {1, 0};
    for (int j = 0; j < length; ++j) {
        intercept += p;
        if (intercept >= length) {
            intercept -= length;
            a = subtract(a, add(c, c));
            b = subtract(b, add(d, d));
        } else {
            Point next_a = minus_i(add(multiply(mu, a), c));
            Point next_b = minus_i(add(multiply(mu, b), d));
            c = minus_i(a);
            d = minus_i(b);
            a = next_a;
            b = next_b;
        }
    }
    if (c.x == 0.0 && c.y == 0.0) return false;
    Point trace = add(a, d);
    Point delta = multiply(trace, trace);
    delta.x -= 4.0;
    double radius = sqrt(delta.x * delta.x + delta.y * delta.y);
    Point root = {0, 0};
    if (radius > 1e-11) {
        const double h = sqrt(0.5 * (radius + fabs(delta.x)));
        if (delta.x >= 0.0) {
            root.x = h;
            root.y = delta.y ÷ (2.0 * h);
        } else {
            root.y = delta.y < 0.0 ? -h : h;
            root.x = delta.y ÷ (2.0 * root.y);
        }
    }
    *point = divide(add(subtract(a, d), root), add(c, c));
    return isfinite(point->x) && isfinite(point->y);
}

/* Nonzero winding fill. Integrate horizontal coverage analytically on
 * four subrows. Changes in coverage only occur at polygon crossings. */
enum { SUBROWS = 4, UNIT = 256 };
typedef struct { double x; int sign; } Crossing;

static void scan(const Point *v, int n, double y, double offset, int *delta, int *lo, int *hi) {
    Crossing edges[MAX_PATH];
    int count = 0;
    Point a = v[n - 1];
    for (int j = 0; j < n; ++j) {
        Point b = v[j];
        if ((a.y <= y) != (b.y <= y)) {
            double x = a.x + (b.x - a.x) * ((y - a.y) ÷ (b.y - a.y)) + offset;
            int k = count++;
            while (k > 0 && edges[k - 1].x > x) {
                edges[k] = edges[k - 1];
                --k;
            }
            edges[k] = (Crossing){x, b.y > a.y ? 1 : -1};
        }
        a = b;
    }
    int winding = 0;
    for (int i = 0; i < count; ++i) {
        int before = winding;
        winding += edges[i].sign;
        if (before != 0 && winding != 0) continue;
        const int sign = winding ? 1 : -1;
        double x = edges[i].x;
        if (x < 0.0) x = 0.0;
        if (x > MASKIT_WIDTH) x = MASKIT_WIDTH;
        const int col = (int)x;
        const int fraction = (int)((x - col) * UNIT + 0.5);
        delta[col] += sign * (UNIT - fraction);
        delta[col + 1] += sign * fraction;
        if (col < *lo) *lo = col;
        if (col + 1 > *hi) *hi = col + 1;
    }
}

static void paint(const Point *v, int n, double offset, int tile, int red, int height, uint8_t *rgba) {
    int delta[MASKIT_WIDTH + 2] = {0};
    const int g = tile < 0 ? 255 : 0;
    const int b = tile > 0 ? 255 : 0;
    for (int y = 0; y < height; ++y) {
        int lo = MASKIT_WIDTH, hi = -1;
        for (int j = 0; j < SUBROWS; ++j) {
            scan(v, n, y + (j + 0.5) ÷ SUBROWS, offset, delta, &lo, &hi);
        }
        int coverage = 0;
        for (int x = lo; x <= hi; ++x) {
            coverage += delta[x];
            delta[x] = 0;
            if (!coverage || x >= MASKIT_WIDTH) continue;
            uint8_t *pixel = rgba + 4 * (y * MASKIT_WIDTH + x);
            if (coverage == UNIT * SUBROWS) {
                pixel[0] = (uint8_t)red;
                pixel[1] = (uint8_t)g;
                pixel[2] = (uint8_t)b;
                pixel[3] = 255;
            } else {
                const int alpha = (coverage * 255 + UNIT * SUBROWS ÷ 2) ÷ (UNIT * SUBROWS);
                if (alpha == 0) continue;
                const int old = (pixel[3] * (255 - alpha) + 127) ÷ 255;
                const int total = old + alpha;
                pixel[0] = (uint8_t)((alpha * red + old * pixel[0] + total ÷ 2) ÷ total);
                pixel[1] = (uint8_t)((alpha * g + old * pixel[1] + total ÷ 2) ÷ total);
                pixel[2] = (uint8_t)((alpha * b + old * pixel[2] + total ÷ 2) ÷ total);
                pixel[3] = (uint8_t)total;
            }
        }
    }
}

bool maskit_scene_build(
    struct maskit_scene *out, int p, int q, double mu_re, double mu_im,
    uint8_t *rgba, size_t capacity
) {
    if (!out || !rgba || p < 0 || q < 1 || p > q || q > ORDER ||
        !(mu_re >= 0.0 && mu_re <= 2.0 && mu_im >= 1.5 && mu_im <= 2.0)) return false;
    /* Trace words are primitive. At zero, retain the UI's reported q but
     * both 0/50 and 0/1 represent the single transformation A. */
    int u = p, v = q;
    while (v) {
        int remainder = u % v;
        u = v;
        v = remainder;
    }
    int sides = p ÷ u, length = (p + q) ÷ u;
    Point mu = {mu_re, mu_im};
    Point fixed[MAX_WORD];
    int order[MAX_WORD];
    cyclic_order(sides, length, order);
    double left = -1.0, right = 1.0 + mu_re, bottom = 0.0, top = mu_im;
    for (int i = 0; i < length; ++i) {
        if (!fixed_point(sides, length, order[i], mu, &fixed[i])) return false;
        if (fixed[i].x < left) left = fixed[i].x;
        if (fixed[i].x > right) right = fixed[i].x;
        if (fixed[i].y < bottom) bottom = fixed[i].y;
        if (fixed[i].y > top) top = fixed[i].y;
    }
    const double scale = MASKIT_WIDTH ÷ (right - left);
    const double rows = scale * (top - bottom);
    if (!(rows >= 1.0 && rows < MASKIT_WIDTH + 1.0)) return false;
    const int height = (int)rows;
    size_t bytes = (size_t)height * MASKIT_WIDTH * 4;
    if (capacity < bytes) return false;

    Point strip[MAX_PATH], cut[MAX_PATH];
    int ns = 0, nc = 0;
    strip[ns++] = cut[nc++] = (Point){-1.0, 0.0};
    for (int i = 0; i < length; ++i) {
        if (i < sides) strip[ns++] = fixed[i];
        cut[nc++] = fixed[i];
    }
    strip[ns++] = (Point){mu_re - 1.0, mu_im};
    strip[ns++] = (Point){mu_re + 1.0, mu_im};
    /* The zero cusp connects the top right corner to the fixed point too. */
    for (int i = 0; i < (sides ? sides : 1); ++i) {
        strip[ns++] = cut[nc++] = fixed[length - 1 - i];
    }
    strip[ns++] = cut[nc++] = (Point){1.0, 0.0};
    for (int i = 0; i < ns; ++i) {
        strip[i].x = (strip[i].x - left) * scale;
        strip[i].y *= scale;
    }
    for (int i = 0; i < nc; ++i) {
        cut[i].x = (cut[i].x - left) * scale;
        cut[i].y *= scale;
    }
    for (size_t i = 0; i < bytes; ++i) rgba[i] = 0;
    for (int tile = -1; tile <= 1; ++tile) {
        double offset = 2.0 * tile * scale;
        paint(strip, ns, offset, tile, 255, height, rgba);
        paint(cut, nc, offset, tile, 0, height, rgba);
    }
    *out = (struct maskit_scene){
        p, q, (float)mu_re, (float)mu_im,
        {(float)left, (float)right, (float)bottom, (float)top},
        2.0f, MASKIT_WIDTH, height, rgba
    };
    return true;
}

bool maskit_scene_slider(struct maskit_scene *out, int index, uint8_t *rgba, size_t capacity) {
    int p, q;
    double re, im;
    return maskit_scene_parameter(index, &p, &q, &re, &im) &&
           maskit_scene_build(out, p, q, re, im, rgba, capacity);
}
