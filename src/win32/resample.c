// The window's "lanczos" scaling: the frame enlarged by a Lanczos-3 filter with a small unsharp mask folded into
// it, so that the steps between the game's pixels are smoothed away without the picture going soft. SDL2's renderer
// has no shaders, so this runs on the CPU: the filter is separable (a pass along the rows into a 16-bit middle
// picture, then one down the columns), its weights are worked out once per size, both passes are shared among a
// few worker threads (SSE2's pmaddwd takes two of the filter's taps at a time), and only the part of the window that the frame's changed pixels reach is redrawn (most
// frames change a blinking cursor or a line of text). This file is built with -O3 whatever the build type.
//
// The sharpening is applied along each axis on its own, so its kernel is the product of two 1-D unsharp masks
// rather than a round one: diagonal steps get a little more of it than straight ones, which cannot be seen at
// these amounts.
#include "resample.h"

#include <emmintrin.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The unsharp mask's blur, in source pixels: under one pixel, so that it lifts the steps between neighbouring
// pixels rather than larger shapes.
#define SHARPEN_SIGMA 0.7

static double lanczos3(double x) {
    if (x == 0) return 1;
    if (x <= -3 || x >= 3) return 0;
    double px = M_PI * x;
    return 3 * sin(px) * sin(px / 3) / (px * px);
}

void resample_axis_free(struct resample_axis *a) {
    free(a->start);
    free(a->taps);
    free(a->w);
    memset(a, 0, sizeof(*a));
}

// Output pixel o's centre lies at (o + 0.5) / s - 0.5 in source pixels. Its weights are the Lanczos filter's at the
// output pixels the unsharp mask reaches around it, summed under that mask's weights; source indices past the edge
// count as the edge pixel.
void resample_axis_build(struct resample_axis *a, int n_in, int n_out, double sharpen) {
    resample_axis_free(a);
    a->n_in = n_in, a->n_out = n_out;
    a->start = calloc(n_out, sizeof(int));
    a->taps = calloc(n_out, sizeof(int));
    a->w = calloc((size_t)n_out * RESAMPLE_MAX_TAPS, sizeof(int16_t));
    double s = (double)n_out / n_in, sigma = SHARPEN_SIGMA * s;
    int r = sharpen > 0 ? (int)ceil(3 * sigma) : 0;
    double mask[2 * r + 1], total = 0;
    for (int d = -r; d <= r; d++) total += mask[d + r] = exp(-d * d / (2 * sigma * sigma));
    for (int d = -r; d <= r; d++) mask[d + r] = -sharpen * mask[d + r] / total;
    mask[r] += 1 + sharpen;
    for (int o = 0; o < n_out; o++) {
        int lo = (int)floor((o - r + 0.5) / s - 0.5) - 3, hi = (int)ceil((o + r + 0.5) / s - 0.5) + 3;
        int first = lo < 0 ? 0 : lo, last = hi > n_in - 1 ? n_in - 1 : hi;
        double w[64] = {0};
        if (last - first >= 64) last = first + 63;
        for (int d = -r; d <= r; d++) {
            double c = (o + d + 0.5) / s - 0.5;
            for (int j = lo; j <= hi; j++) {
                int k = (j < 0 ? 0 : j > n_in - 1 ? n_in - 1 : j) - first;
                if (k >= 0 && k < 64) w[k] += mask[d + r] * lanczos3(c - j);
            }
        }
        // Trim weights too small to count, then make them sum to exactly 1 in Q12.
        int n = last - first + 1, b = 0, e = n;
        while (b < e && fabs(w[b]) < 1e-5) b++;
        while (e > b && fabs(w[e - 1]) < 1e-5) e--;
        if (e - b > RESAMPLE_MAX_TAPS - 1) {
            int cut = e - b - (RESAMPLE_MAX_TAPS - 1);
            b += cut / 2, e -= cut - cut / 2;
        }
        double sum = 0;
        for (int k = b; k < e; k++) sum += w[k];
        // The passes take taps in pairs: an odd count gets a zero weight at whichever end stays inside the source.
        int pad_front = (e - b) % 2 && first + e >= n_in;
        int16_t *q = a->w + (size_t)o * RESAMPLE_MAX_TAPS + pad_front;
        int qsum = 0, big = 0;
        for (int k = b; k < e; k++) {
            q[k - b] = (int16_t)lround(w[k] / sum * RESAMPLE_ONE);
            qsum += q[k - b];
            if (abs(q[k - b]) > abs(q[big])) big = k - b;
        }
        q[big] += RESAMPLE_ONE - qsum;
        a->start[o] = first + b - pad_front;
        a->taps[o] = (e - b + 1) & ~1;
    }
}

// ---- A small pool of workers -----------------------------------------------------------------------------------
static pthread_mutex_t pool_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t pool_go = PTHREAD_COND_INITIALIZER, pool_done = PTHREAD_COND_INITIALIZER;
static int workers = -1, generation, busy;
static void (*job)(int lo, int hi);
static int job_n, job_next;
enum { CHUNK = 8 };

static void run_items(void) {
    for (;;) {
        int lo = __atomic_fetch_add(&job_next, CHUNK, __ATOMIC_RELAXED);
        if (lo >= job_n) return;
        job(lo, lo + CHUNK < job_n ? lo + CHUNK : job_n);
    }
}

static void *worker(void *arg) {
    int seen = 0;
    pthread_mutex_lock(&pool_mu);
    for (;;) {
        while (generation == seen) pthread_cond_wait(&pool_go, &pool_mu);
        seen = generation;
        pthread_mutex_unlock(&pool_mu);
        run_items();
        pthread_mutex_lock(&pool_mu);
        if (--busy == 0) pthread_cond_signal(&pool_done);
    }
    return NULL;
}

// Runs fn over items 0..n-1 in chunks, on the workers and the calling thread, and returns when all are done.
static void parallel(void (*fn)(int lo, int hi), int n) {
    if (n <= 0) return;
    if (workers < 0) {
        // Half the cores, the caller among them: enough for a frame's work, while the game keeps its own.
        long cores = sysconf(_SC_NPROCESSORS_ONLN);
        int want = cores > 2 ? (int)(cores / 2) - 1 : 0;
        if (want > 7) want = 7;
        workers = 0;
        for (int i = 0; i < want; i++) {
            pthread_t t;
            if (pthread_create(&t, NULL, worker, NULL)) break;
            pthread_detach(t);
            workers++;
        }
    }
    job = fn, job_n = n, job_next = 0;
    pthread_mutex_lock(&pool_mu);
    busy = workers;
    generation++;
    pthread_cond_broadcast(&pool_go);
    pthread_mutex_unlock(&pool_mu);
    run_items();
    pthread_mutex_lock(&pool_mu);
    while (busy) pthread_cond_wait(&pool_done, &pool_mu);
    pthread_mutex_unlock(&pool_mu);
}

// ---- The two passes ----------------------------------------------------------------------------------------------
static struct resample_axis hx, vy;
static const uint8_t *src_bytes;
static int src_stride, dst_w;
static uint32_t *dst_px;
static int16_t *mid;  // sh rows of dst_w pixels, 4 channels each, in Q6, and a pixel to spare
static int sy0, ox0, ox1, oy0;

// A pair of taps' weights, as pmaddwd takes them: the first in the low half.
static inline __m128i pair(const int16_t *w) {
    uint32_t v;
    memcpy(&v, w, 4);
    return _mm_set1_epi32((int)v);
}

static void pass_rows(int lo, int hi) {
    const __m128i zero = _mm_setzero_si128(), round = _mm_set1_epi32(1 << 5);
    for (int i = lo; i < hi; i++) {
        int y = sy0 + i;
        const uint8_t *row = src_bytes + (size_t)y * src_stride;
        int16_t *m = mid + (size_t)y * dst_w * 4;
        for (int o = ox0; o < ox1; o++) {
            const int16_t *w = hx.w + (size_t)o * RESAMPLE_MAX_TAPS;
            const uint8_t *p = row + hx.start[o] * 4;
            __m128i acc = zero;
            for (int k = 0, n = hx.taps[o]; k < n; k += 2, p += 8) {
                // Two pixels' channels interleaved (b0 b1 g0 g1 r0 r1 x0 x1) as 16-bit, against the pair of weights.
                __m128i px = _mm_loadl_epi64((const __m128i *)p);
                __m128i v = _mm_unpacklo_epi8(_mm_unpacklo_epi8(px, _mm_srli_epi64(px, 32)), zero);
                acc = _mm_add_epi32(acc, _mm_madd_epi16(v, pair(w + k)));
            }
            acc = _mm_srai_epi32(_mm_add_epi32(acc, round), 6);  // Q12 to Q6
            _mm_storel_epi64((__m128i *)(m + o * 4), _mm_packs_epi32(acc, acc));
        }
    }
}

static void pass_columns(int lo, int hi) {
    const __m128i round = _mm_set1_epi32(1 << 17);
    int n4 = (ox1 - ox0) * 4;
    for (int i = lo; i < hi; i++) {
        int oy = oy0 + i, n = vy.taps[oy];
        const int16_t *w = vy.w + (size_t)oy * RESAMPLE_MAX_TAPS;
        const int16_t *m = mid + ((size_t)vy.start[oy] * dst_w + ox0) * 4;
        size_t rs = (size_t)dst_w * 4;
        uint8_t *out = (uint8_t *)(dst_px + (size_t)oy * dst_w + ox0);
        int t = 0;
        for (; t + 8 <= n4; t += 8) {
            // Two output pixels: rows k and k+1 interleaved against their pair of weights.
            __m128i a0 = _mm_setzero_si128(), a1 = _mm_setzero_si128();
            for (int k = 0; k < n; k += 2) {
                __m128i r0 = _mm_loadu_si128((const __m128i *)(m + k * rs + t));
                __m128i r1 = _mm_loadu_si128((const __m128i *)(m + (k + 1) * rs + t));
                __m128i wk = pair(w + k);
                a0 = _mm_add_epi32(a0, _mm_madd_epi16(_mm_unpacklo_epi16(r0, r1), wk));
                a1 = _mm_add_epi32(a1, _mm_madd_epi16(_mm_unpackhi_epi16(r0, r1), wk));
            }
            a0 = _mm_srai_epi32(_mm_add_epi32(a0, round), 18);  // Q18 to 8 bits, then clamped by the packs
            a1 = _mm_srai_epi32(_mm_add_epi32(a1, round), 18);
            __m128i s16 = _mm_packs_epi32(a0, a1);
            _mm_storel_epi64((__m128i *)(out + t), _mm_packus_epi16(s16, s16));
        }
        for (; t < n4; t++) {  // an odd pixel at the end
            int32_t acc = 0;
            for (int k = 0; k < n; k++) acc += w[k] * m[k * rs + t];
            int32_t v = (acc + (1 << 17)) >> 18;
            out[t] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
    }
}

// The outputs whose taps reach source indices [s0, s1).
static void reach(const struct resample_axis *a, int s0, int s1, int *o0, int *o1) {
    *o0 = a->n_out, *o1 = 0;
    for (int o = 0; o < a->n_out; o++)
        if (a->start[o] < s1 && a->start[o] + a->taps[o] > s0) {
            if (o < *o0) *o0 = o;
            *o1 = o + 1;
        }
    if (*o1 < *o0) *o1 = *o0;
}

void resample_frame(const uint32_t *src, int sw, int sh, int stride, uint32_t *dst, int dw, int dh, double sharpen,
                    struct resample_rect *changed) {
    static uint32_t *prev;
    static int psw, psh, pdw, pdh;
    static uint32_t *pdst;
    static double psharpen = -1;
    int full = !prev || sw != psw || sh != psh || dw != pdw || dh != pdh || dst != pdst || sharpen != psharpen;
    if (full) {
        resample_axis_build(&hx, sw, dw, sharpen);
        resample_axis_build(&vy, sh, dh, sharpen);
        free(prev);
        free(mid);
        prev = malloc((size_t)sw * sh * 4);
        mid = calloc((size_t)sh * dw * 4 + 4, sizeof(int16_t));
        psw = sw, psh = sh, pdw = dw, pdh = dh, pdst = dst, psharpen = sharpen;
    }
    // The source rectangle that changed since the last call.
    int sx0 = sw, sx1 = 0, y0 = sh, y1 = 0;
    for (int y = 0; y < sh; y++) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)src + (size_t)y * stride);
        uint32_t *old = prev + (size_t)y * sw;
        if (!full && !memcmp(row, old, (size_t)sw * 4)) continue;
        int a = 0, b = sw;
        if (!full) {
            while (row[a] == old[a]) a++;
            while (row[b - 1] == old[b - 1]) b--;
        }
        if (a < sx0) sx0 = a;
        if (b > sx1) sx1 = b;
        if (y < y0) y0 = y;
        y1 = y + 1;
        memcpy(old, row, (size_t)sw * 4);
    }
    changed->x = changed->y = changed->w = changed->h = 0;
    if (y1 <= y0) return;
    int oy1;
    reach(&hx, sx0, sx1, &ox0, &ox1);
    reach(&vy, y0, y1, &oy0, &oy1);
    src_bytes = (const uint8_t *)src, src_stride = stride, dst_px = dst, dst_w = dw, sy0 = y0;
    parallel(pass_rows, y1 - y0);
    parallel(pass_columns, oy1 - oy0);
    changed->x = ox0, changed->y = oy0, changed->w = ox1 - ox0, changed->h = oy1 - oy0;
}
