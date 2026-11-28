#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int parse_dim(const char *s, uint32_t *out) {
    if (!s || *s == 0) return 0;
    char *end = NULL;
    long val = strtol(s, &end, 10);
    if (*end != 0 || val <= 0 || val > 65535) return 0;
    *out = (uint32_t)val;
    return 1;
}

static int cmp_u8(const void *a, const void *b) {
    return (int)(*(const uint8_t *)a) - (int)(*(const uint8_t *)b);
}

static size_t reflect101_idx(int i, size_t n) {
    if (n <= 1) return 0;
    while (i < 0 || i >= (int)n) {
        if (i < 0) i = -i;
        if (i >= (int)n) i = 2 * (int)n - i - 2;
    }
    return (size_t)i;
}

static void gaussian_blur_f32(const float *src, float *dst, size_t w, size_t h, double sigma) {
    int radius = (int)ceil(3.0 * sigma);
    if (radius < 1) { memcpy(dst, src, w * h * sizeof(float)); return; }
    int ksize = 2 * radius + 1;
    double *kernel = (double *)malloc((size_t)ksize * sizeof(double));
    float *temp = (float *)malloc(w * h * sizeof(float));
    if (!kernel || !temp) { free(kernel); free(temp); memcpy(dst, src, w * h * sizeof(float)); return; }
    double sum = 0.0;
    for (int k = -radius; k <= radius; k++) {
        double v = exp(-(k * k) / (2.0 * sigma * sigma));
        kernel[k + radius] = v;
        sum += v;
    }
    for (int k = 0; k < ksize; k++) kernel[k] /= sum;
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            double acc = 0.0;
            for (int k = -radius; k <= radius; k++) acc += (double)src[y * w + reflect101_idx((int)x + k, w)] * kernel[k + radius];
            temp[y * w + x] = (float)acc;
        }
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            double acc = 0.0;
            for (int k = -radius; k <= radius; k++) acc += (double)temp[reflect101_idx((int)y + k, h) * w + x] * kernel[k + radius];
            dst[y * w + x] = (float)acc;
        }
    free(kernel); free(temp);
}

static void gaussian_blur_u8(uint8_t *img, size_t w, size_t h, double sigma) {
    size_t n = w * h;
    float *fsrc = (float *)malloc(n * sizeof(float)), *fdst = (float *)malloc(n * sizeof(float));
    if (!fsrc || !fdst) { free(fsrc); free(fdst); return; }
    for (size_t i = 0; i < n; i++) fsrc[i] = (float)img[i];
    gaussian_blur_f32(fsrc, fdst, w, h, sigma);
    for (size_t i = 0; i < n; i++) {
        int v = (int)lroundf(fdst[i]);
        img[i] = (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
    }
    free(fsrc); free(fdst);
}

static void median_blur_u8(uint8_t *img, size_t w, size_t h, int ksize) {
    int r = ksize / 2;
    uint8_t *copy = (uint8_t *)malloc(w * h), win[81];
    if (!copy) return;
    memcpy(copy, img, w * h);
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            int cnt = 0;
            for (int dy = -r; dy <= r; dy++) {
                size_t yy = reflect101_idx((int)y + dy, h);
                for (int dx = -r; dx <= r; dx++) win[cnt++] = copy[yy * w + reflect101_idx((int)x + dx, w)];
            }
            qsort(win, (size_t)cnt, 1, cmp_u8);
            img[y * w + x] = win[cnt / 2];
        }
    free(copy);
}
