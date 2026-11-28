#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

static int parse_dim(const char *s, uint32_t *out) {
    if (!s || *s == 0) return 0;
    char *end = NULL;
    long val = strtol(s, &end, 10);
    if (*end != 0 || val <= 0 || val > 65535) return 0;
    *out = (uint32_t)val;
    return 1;
}

static int cmp_double(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}

static size_t reflect101_idx(int i, size_t n) {
    if (n <= 1) return 0;
    while (i < 0 || i >= (int)n) {
        if (i < 0) i = -i;
        if (i >= (int)n) i = 2 * (int)n - i - 2;
    }
    return (size_t)i;
}

static void gaussian_blur(const double *src, double *dst, size_t w, size_t h, double sigma) {
    int r = (int)ceil(3.0 * sigma);
    int ks = 2 * r + 1;
    double *ker = (double *)malloc((size_t)ks * sizeof(double));
    double *tmp = (double *)malloc(w * h * sizeof(double));
    double sum = 0.0;
    for (int k = -r; k <= r; k++) { double v = exp(-(k * k) / (2.0 * sigma * sigma)); ker[k + r] = v; sum += v; }
    for (int k = 0; k < ks; k++) ker[k] /= sum;
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            double a = 0.0;
            for (int k = -r; k <= r; k++) a += src[y * w + reflect101_idx((int)x + k, w)] * ker[k + r];
            tmp[y * w + x] = a;
        }
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            double a = 0.0;
            for (int k = -r; k <= r; k++) a += tmp[reflect101_idx((int)y + k, h) * w + x] * ker[k + r];
            dst[y * w + x] = a;
        }
    free(ker); free(tmp);
}
static void dilate3x3(const uint8_t *src, uint8_t *dst, size_t w, size_t h) {
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            uint8_t v = src[y * w + x];
            if (!v && x > 0 && src[y * w + (x - 1)]) v = 255;
            if (!v && x + 1 < w && src[y * w + (x + 1)]) v = 255;
            if (!v && y > 0 && src[(y - 1) * w + x]) v = 255;
            if (!v && y + 1 < h && src[(y + 1) * w + x]) v = 255;
            dst[y * w + x] = v;
        }
}

static void erode3x3(const uint8_t *src, uint8_t *dst, size_t w, size_t h, uint8_t bv) {
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            uint8_t c = src[y * w + x];
            uint8_t l = (x > 0) ? src[y * w + (x - 1)] : bv;
            uint8_t r = (x + 1 < w) ? src[y * w + (x + 1)] : bv;
            uint8_t u = (y > 0) ? src[(y - 1) * w + x] : bv;
            uint8_t d = (y + 1 < h) ? src[(y + 1) * w + x] : bv;
            dst[y * w + x] = (c && l && r && u && d) ? 255 : 0;
        }
}

static void remove_other_cc(uint8_t *mask, size_t w, size_t h) {
    size_t n = w * h;
    int32_t *lbl = (int32_t *)calloc(n, sizeof(int32_t));
    size_t *q = (size_t *)malloc(n * sizeof(size_t));
    int32_t best = 0, cur = 0; size_t best_sz = 0;
    const int dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    for (size_t i = 0; i < n; i++) {
        if (mask[i] && !lbl[i]) {
            cur++; size_t hd = 0, tl = 0; lbl[i] = cur; q[tl++] = i;
            while (hd < tl) {
                size_t c = q[hd++]; int cx = (int)(c % w), cy = (int)(c / w);
                for (int d = 0; d < 8; d++) {
                    int nx = cx + dx[d], ny = cy + dy[d];
                    if (nx >= 0 && nx < (int)w && ny >= 0 && ny < (int)h) {
                        size_t ni = (size_t)ny * w + (size_t)nx;
                        if (mask[ni] && !lbl[ni]) { lbl[ni] = cur; q[tl++] = ni; }
                    }
                }
            }
            if (tl > best_sz) { best_sz = tl; best = cur; }
        }
    }
    for (size_t i = 0; i < n; i++) mask[i] = (lbl[i] == best && best > 0) ? 255 : 0;
    free(lbl); free(q);
}
static void fill_holes(uint8_t *mask, size_t w, size_t h) {
    size_t n = w * h;
    int32_t *lbl = (int32_t *)calloc(n, sizeof(int32_t));
    size_t *q = (size_t *)malloc(n * sizeof(size_t));
    int32_t cur = 0;
    const int dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    for (size_t i = 0; i < n; i++) {
        if (!mask[i] && !lbl[i]) {
            cur++; size_t hd = 0, tl = 0; lbl[i] = cur; q[tl++] = i;
            int minx = (int)(i % w), maxx = minx, miny = (int)(i / w), maxy = miny;
            while (hd < tl) {
                size_t c = q[hd++]; int cx = (int)(c % w), cy = (int)(c / w);
                if (cx < minx) minx = cx; if (cx > maxx) maxx = cx;
                if (cy < miny) miny = cy; if (cy > maxy) maxy = cy;
                for (int d = 0; d < 8; d++) {
                    int nx = cx + dx[d], ny = cy + dy[d];
                    if (nx >= 0 && nx < (int)w && ny >= 0 && ny < (int)h) {
                        size_t ni = (size_t)ny * w + (size_t)nx;
                        if (!mask[ni] && !lbl[ni]) { lbl[ni] = cur; q[tl++] = ni; }
                    }
                }
            }
            if (minx > 0 && (maxx + 1) < (int)w - 1 && miny > 0 && (maxy + 1) < (int)h - 1)
                for (size_t k = 0; k < tl; k++) mask[q[k]] = 255;
        }
    }
    free(lbl); free(q);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    uint32_t width = 0, height = 0;
    for (int i = 1; i < argc; i++) {
        if ((!strcmp(argv[i], "-w") || !strcmp(argv[i], "--width")) && i + 1 < argc) { if (!parse_dim(argv[++i], &width)) return 1; }
        else if (!strncmp(argv[i], "--width=", 8)) { if (!parse_dim(argv[i] + 8, &width)) return 1; }
        else if ((!strcmp(argv[i], "-h") || !strcmp(argv[i], "--height")) && i + 1 < argc) { if (!parse_dim(argv[++i], &height)) return 1; }
        else if (!strncmp(argv[i], "--height=", 9)) { if (!parse_dim(argv[i] + 9, &height)) return 1; }
        else return 1;
    }
    if (width == 0 || height == 0) {
        uint32_t hdr[2] = {0, 0};
        if (fread(hdr, sizeof(uint32_t), 2, stdin) != 2) return 1;
        if (width == 0) width = hdr[0];
        if (height == 0) height = hdr[1];
    }
    if (width == 0 || height == 0 || width > 65535 || height > 65535) return 1;
    size_t n = (size_t)width * (size_t)height, tr = 0;
    uint8_t *img = (uint8_t *)malloc(n), *mask = (uint8_t *)calloc(n, 1), *tmp = (uint8_t *)calloc(n, 1);
    double *m = (double *)malloc(n * sizeof(double)), *ma = (double *)malloc(n * sizeof(double)), *srt = (double *)malloc(n * sizeof(double));
    while (tr < n) { size_t r = fread(img + tr, 1, n - tr, stdin); if (!r) break; tr += r; }
    if (tr != n) return 1;
    for (size_t y = 0; y < height; y++) {
        size_t ym1 = reflect101_idx((int)y - 1, height), yp1 = reflect101_idx((int)y + 1, height);
        for (size_t x = 0; x < width; x++) {
            size_t xm1 = reflect101_idx((int)x - 1, width), xp1 = reflect101_idx((int)x + 1, width);
            double gx = -img[ym1*width+xm1]+img[ym1*width+xp1]-2.0*img[y*width+xm1]+2.0*img[y*width+xp1]-img[yp1*width+xm1]+img[yp1*width+xp1];
            double gy = -img[ym1*width+xm1]-2.0*img[ym1*width+x]-img[ym1*width+xp1]+img[yp1*width+xm1]+2.0*img[yp1*width+x]+img[yp1*width+xp1];
            m[y * width + x] = hypot(gx, gy);
        }
    }
    gaussian_blur(m, ma, width, height, 13.0 / 3.0);
    memcpy(srt, m, n * sizeof(double));
    qsort(srt, n, sizeof(double), cmp_double);
    double pos = 0.95 * (double)(n - 1);
    size_t i0 = (size_t)floor(pos), i1 = (i0 + 1 < n) ? i0 + 1 : i0;
    double p95 = srt[i0] * (1.0 - (pos - (double)i0)) + srt[i1] * (pos - (double)i0);
    double norm_t = p95 * 0.2;
    for (size_t k = 0; k < n; k++) mask[k] = (ma[k] > norm_t) ? 255 : 0;
    for (int it = 0; it < 6; it++) { dilate3x3(mask, tmp, width, height); memcpy(mask, tmp, n); }
    for (int it = 0; it < 6; it++) { erode3x3(mask, tmp, width, height, 255); memcpy(mask, tmp, n); }
    remove_other_cc(mask, width, height);
    fill_holes(mask, width, height);
    for (int it = 0; it < 12; it++) { erode3x3(mask, tmp, width, height, 0); memcpy(mask, tmp, n); }
    for (int it = 0; it < 12; it++) { dilate3x3(mask, tmp, width, height); memcpy(mask, tmp, n); }
    remove_other_cc(mask, width, height);
    fwrite(mask, 1, n, stdout); fflush(stdout);
    free(img); free(mask); free(tmp); free(m); free(ma); free(srt); return 0;
}
