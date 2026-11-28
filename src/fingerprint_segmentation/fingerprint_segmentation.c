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

static void gaussian_blur_cv(const double *src, double *dst, size_t w, size_t h, double sigma) {
    int radius = (int)ceil(3.0 * sigma);
    int ksize = 2 * radius + 1;
    double *kernel = (double *)malloc((size_t)ksize * sizeof(double));
    double *temp = (double *)malloc(w * h * sizeof(double));
    if (!kernel || !temp) { free(kernel); free(temp); memcpy(dst, src, w * h * sizeof(double)); return; }
    double sum = 0.0;
    for (int k = -radius; k <= radius; k++) { double v = exp(-(k * k) / (2.0 * sigma * sigma)); kernel[k + radius] = v; sum += v; }
    for (int k = 0; k < ksize; k++) kernel[k] /= sum;
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            double acc = 0.0;
            for (int k = -radius; k <= radius; k++) acc += src[y * w + reflect101_idx((int)x + k, w)] * kernel[k + radius];
            temp[y * w + x] = acc;
        }
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            double acc = 0.0;
            for (int k = -radius; k <= radius; k++) acc += temp[reflect101_idx((int)y + k, h) * w + x] * kernel[k + radius];
            dst[y * w + x] = acc;
        }
    free(kernel); free(temp);
}

static void dilate_ellipse3x3(const uint8_t *src, uint8_t *dst, size_t w, size_t h) {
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

static void erode_ellipse3x3(const uint8_t *src, uint8_t *dst, size_t w, size_t h, uint8_t bv) {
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
    int32_t *labels = (int32_t *)calloc(n, sizeof(int32_t));
    size_t *queue = (size_t *)malloc(n * sizeof(size_t));
    if (!labels || !queue) { free(labels); free(queue); return; }
    int32_t best_label = 0, cur_label = 0;
    size_t best_size = 0;
    const int dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    for (size_t idx = 0; idx < n; idx++) {
        if (mask[idx] && labels[idx] == 0) {
            cur_label++; size_t head = 0, tail = 0; labels[idx] = cur_label; queue[tail++] = idx;
            while (head < tail) {
                size_t cur = queue[head++]; int cx = (int)(cur % w), cy = (int)(cur / w);
                for (int d = 0; d < 8; d++) {
                    int nx = cx + dx[d], ny = cy + dy[d];
                    if (nx >= 0 && nx < (int)w && ny >= 0 && ny < (int)h) {
                        size_t nidx = (size_t)ny * w + (size_t)nx;
                        if (mask[nidx] && labels[nidx] == 0) { labels[nidx] = cur_label; queue[tail++] = nidx; }
                    }
                }
            }
            if (tail > best_size) { best_size = tail; best_label = cur_label; }
        }
    }
    for (size_t idx = 0; idx < n; idx++) mask[idx] = (labels[idx] == best_label && best_label > 0) ? 255 : 0;
    free(labels); free(queue);
}

static void fill_interior_holes(uint8_t *mask, size_t w, size_t h) {
    size_t n = w * h;
    int32_t *labels = (int32_t *)calloc(n, sizeof(int32_t));
    size_t *queue = (size_t *)malloc(n * sizeof(size_t));
    if (!labels || !queue) { free(labels); free(queue); return; }
    int32_t cur_label = 0;
    const int dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    for (size_t idx = 0; idx < n; idx++) {
        if (mask[idx] == 0 && labels[idx] == 0) {
            cur_label++; size_t head = 0, tail = 0; labels[idx] = cur_label; queue[tail++] = idx;
            int min_x = (int)(idx % w), max_x = min_x, min_y = (int)(idx / w), max_y = min_y;
            while (head < tail) {
                size_t cur = queue[head++]; int cx = (int)(cur % w), cy = (int)(cur / w);
                if (cx < min_x) min_x = cx;
                if (cx > max_x) max_x = cx;
                if (cy < min_y) min_y = cy;
                if (cy > max_y) max_y = cy;
                for (int d = 0; d < 8; d++) {
                    int nx = cx + dx[d], ny = cy + dy[d];
                    if (nx >= 0 && nx < (int)w && ny >= 0 && ny < (int)h) {
                        size_t nidx = (size_t)ny * w + (size_t)nx;
                        if (mask[nidx] == 0 && labels[nidx] == 0) { labels[nidx] = cur_label; queue[tail++] = nidx; }
                    }
                }
            }
            if (min_x > 0 && (max_x + 1) < (int)w - 1 && min_y > 0 && (max_y + 1) < (int)h - 1)
                for (size_t q = 0; q < tail; q++) mask[queue[q]] = 255;
        }
    }
    free(labels); free(queue);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    uint32_t width = 0, height = 0;
    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-w") == 0 || strcmp(argv[i], "--width") == 0) && i + 1 < argc) { if (!parse_dim(argv[++i], &width)) return 1; }
        else if (strncmp(argv[i], "--width=", 8) == 0) { if (!parse_dim(argv[i] + 8, &width)) return 1; }
        else if ((strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--height") == 0) && i + 1 < argc) { if (!parse_dim(argv[++i], &height)) return 1; }
        else if (strncmp(argv[i], "--height=", 9) == 0) { if (!parse_dim(argv[i] + 9, &height)) return 1; }
        else return 1;
    }
    if (width == 0 || height == 0) return 1;
    size_t n = (size_t)width * (size_t)height;
    uint8_t *img = (uint8_t *)malloc(n), *mask = (uint8_t *)calloc(n, 1), *tmp = (uint8_t *)calloc(n, 1);
    double *m = (double *)malloc(n * sizeof(double)), *m_a = (double *)malloc(n * sizeof(double)), *sorted = (double *)malloc(n * sizeof(double));
    size_t tr = 0;
    while (tr < n) { size_t r = fread(img + tr, 1, n - tr, stdin); if (r == 0) break; tr += r; }
    if (tr != n) return 1;
    for (size_t y = 0; y < height; y++) {
        size_t ym1 = reflect101_idx((int)y - 1, height), yp1 = reflect101_idx((int)y + 1, height);
        for (size_t x = 0; x < width; x++) {
            size_t xm1 = reflect101_idx((int)x - 1, width), xp1 = reflect101_idx((int)x + 1, width);
            double gx = -1.0*img[ym1*width+xm1]+1.0*img[ym1*width+xp1]-2.0*img[y*width+xm1]+2.0*img[y*width+xp1]-1.0*img[yp1*width+xm1]+1.0*img[yp1*width+xp1];
            double gy = -1.0*img[ym1*width+xm1]-2.0*img[ym1*width+x]-1.0*img[ym1*width+xp1]+1.0*img[yp1*width+xm1]+2.0*img[yp1*width+x]+1.0*img[yp1*width+xp1];
            m[y * width + x] = hypot(gx, gy);
        }
    }
    gaussian_blur_cv(m, m_a, width, height, 13.0 / 3.0);
    memcpy(sorted, m, n * sizeof(double));
    qsort(sorted, n, sizeof(double), cmp_double);
    double pos = 0.95 * (double)(n - 1);
    size_t i0 = (size_t)floor(pos), i1 = (i0 + 1 < n) ? i0 + 1 : i0;
    double p95 = sorted[i0] * (1.0 - (pos - (double)i0)) + sorted[i1] * (pos - (double)i0);
    double norm_t = p95 * 0.2;
    for (size_t k = 0; k < n; k++) mask[k] = (m_a[k] > norm_t) ? 255 : 0;
    for (int it = 0; it < 6; it++) { dilate_ellipse3x3(mask, tmp, width, height); memcpy(mask, tmp, n); }
    for (int it = 0; it < 6; it++) { erode_ellipse3x3(mask, tmp, width, height, 255); memcpy(mask, tmp, n); }
    remove_other_cc(mask, width, height);
    fill_interior_holes(mask, width, height);
    for (int it = 0; it < 12; it++) { erode_ellipse3x3(mask, tmp, width, height, 0); memcpy(mask, tmp, n); }
    for (int it = 0; it < 12; it++) { dilate_ellipse3x3(mask, tmp, width, height); memcpy(mask, tmp, n); }
    remove_other_cc(mask, width, height);
    fwrite(mask, 1, n, stdout); fflush(stdout);
    free(img); free(m); free(m_a); free(sorted); free(mask); free(tmp);
    return 0;
}
