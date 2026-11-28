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
    if (!s || *s == '\0') return 0;
    char *end = NULL;
    long val = strtol(s, &end, 10);
    if (*end != '\0' || val <= 0 || val > 65535) return 0;
    *out = (uint32_t)val;
    return 1;
}

static size_t reflect_idx(int i, size_t n) {
    if (n <= 1) return 0;
    while (i < 0 || i >= (int)n) {
        if (i < 0) i = -i - 1;
        if (i >= (int)n) i = 2 * (int)n - i - 1;
    }
    return (size_t)i;
}

static double bilinear_sample(const uint8_t *img, size_t w, size_t h, double x, double y) {
    if (x < 0.0 || y < 0.0 || x > (double)(w - 1) || y > (double)(h - 1)) return -1.0;
    size_t x0 = (size_t)floor(x);
    size_t y0 = (size_t)floor(y);
    size_t x1 = (x0 + 1 < w) ? x0 + 1 : x0;
    size_t y1 = (y0 + 1 < h) ? y0 + 1 : y0;
    double dx = x - (double)x0;
    double dy = y - (double)y0;
    return (1.0 - dy) * ((1.0 - dx) * img[y0 * w + x0] + dx * img[y0 * w + x1]) +
           dy * ((1.0 - dx) * img[y1 * w + x0] + dx * img[y1 * w + x1]);
}

static void gaussian_blur_masked(const double *src, const double *valid_w, double *dst,
                                 size_t w, size_t h, double sigma) {
    int radius = (int)ceil(3.0 * sigma);
    int ksize = 2 * radius + 1;
    double *kernel = (double *)malloc((size_t)ksize * sizeof(double));
    double *tmp_v = (double *)malloc(w * h * sizeof(double));
    double *tmp_w = (double *)malloc(w * h * sizeof(double));
    if (!kernel || !tmp_v || !tmp_w) {
        free(kernel); free(tmp_v); free(tmp_w);
        memcpy(dst, src, w * h * sizeof(double));
        return;
    }
    double sum = 0.0;
    for (int k = -radius; k <= radius; k++) {
        double v = exp(-(k * k) / (2.0 * sigma * sigma));
        kernel[k + radius] = v;
        sum += v;
    }
    for (int k = 0; k < ksize; k++) kernel[k] /= sum;

    for (size_t y = 0; y < h; y++) {
        for (size_t x = 0; x < w; x++) {
            double av = 0.0, aw = 0.0;
            for (int k = -radius; k <= radius; k++) {
                size_t sx = reflect_idx((int)x + k, w);
                double kv = kernel[k + radius];
                av += src[y * w + sx] * valid_w[y * w + sx] * kv;
                aw += valid_w[y * w + sx] * kv;
            }
            tmp_v[y * w + x] = av;
            tmp_w[y * w + x] = aw;
        }
    }
    for (size_t y = 0; y < h; y++) {
        for (size_t x = 0; x < w; x++) {
            double av = 0.0, aw = 0.0;
            for (int k = -radius; k <= radius; k++) {
                size_t sy = reflect_idx((int)y + k, h);
                double kv = kernel[k + radius];
                av += tmp_v[sy * w + x] * kv;
                aw += tmp_w[sy * w + x] * kv;
            }
            dst[y * w + x] = (aw > 1e-12) ? (av / aw) : 0.0;
        }
    }
    free(kernel); free(tmp_v); free(tmp_w);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    uint32_t width = 0, height = 0;
    const char *seg_path = NULL;
    const char *ori_path = NULL;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-w") == 0 || strcmp(argv[i], "--width") == 0) && i + 1 < argc) {
            if (!parse_dim(argv[++i], &width)) return 1;
        } else if (strncmp(argv[i], "--width=", 8) == 0) {
            if (!parse_dim(argv[i] + 8, &width)) return 1;
        } else if ((strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--height") == 0) && i + 1 < argc) {
            if (!parse_dim(argv[++i], &height)) return 1;
        } else if (strncmp(argv[i], "--height=", 9) == 0) {
            if (!parse_dim(argv[i] + 9, &height)) return 1;
        } else if ((strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--segmentation") == 0) && i + 1 < argc) {
            seg_path = argv[++i];
        } else if (strncmp(argv[i], "--segmentation=", 15) == 0) {
            seg_path = argv[i] + 15;
        } else if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--orientation") == 0) && i + 1 < argc) {
            ori_path = argv[++i];
        } else if (strncmp(argv[i], "--orientation=", 14) == 0) {
            ori_path = argv[i] + 14;
        } else {
            return 1;
        }
    }
    if (width == 0 || height == 0 || ori_path == NULL) return 1;

    size_t n = (size_t)width * (size_t)height;
    uint8_t *img = (uint8_t *)malloc(n);
    uint8_t *mask = (uint8_t *)malloc(n);
    uint8_t *ori = (uint8_t *)malloc(n);
    double *freq_raw = (double *)calloc(n, sizeof(double));
    double *freq_valid = (double *)calloc(n, sizeof(double));
    double *freq_smooth = (double *)calloc(n, sizeof(double));
    uint8_t *out = (uint8_t *)calloc(n, 1);

    size_t total_read = 0;
    while (total_read < n) {
        size_t r = fread(img + total_read, 1, n - total_read, stdin);
        if (r == 0) break;
        total_read += r;
    }
    if (total_read != n) return 1;

    FILE *ofp = fopen(ori_path, "rb");
    if (!ofp || fread(ori, 1, n, ofp) != n) return 1;
    fclose(ofp);

    if (seg_path != NULL) {
        FILE *sfp = fopen(seg_path, "rb");
        if (!sfp || fread(mask, 1, n, sfp) != n) return 1;
        fclose(sfp);
    } else {
        memset(mask, 255, n);
    }

    const int L = 32;
    const int W = 16;
    const double min_period = 4.0;
    const double max_period = 20.0;
    double xsig[32];

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            size_t idx = y * width + x;
            if (mask[idx] == 0) continue;

            double theta = ((double)ori[idx] / 255.0) * M_PI;
            /* Ekran koordinatlarinda sirt teget vektoru: (cos_t, -sin_t) */
            /* Sirt yonune dik normal vektor: (sin_t, cos_t) */
            double tx = cos(theta), ty = -sin(theta);
            double nx = sin(theta), ny = cos(theta);

            int valid_window = 1;
            for (int k = 0; k < L; k++) {
                double u = (double)k - (double)(L - 1) * 0.5;
                double sum_v = 0.0;
                for (int d = 0; d < W; d++) {
                    double v = (double)d - (double)(W - 1) * 0.5;
                    double sx = (double)x + v * tx + u * nx;
                    double sy = (double)y + v * ty + u * ny;
                    double val = bilinear_sample(img, width, height, sx, sy);
                    if (val < 0.0) { valid_window = 0; break; }
                    sum_v += val;
                }
                if (!valid_window) break;
                xsig[k] = sum_v / (double)W;
            }
            if (!valid_window) continue;

            double mean_sig = 0.0;
            for (int k = 0; k < L; k++) mean_sig += xsig[k];
            mean_sig /= (double)L;

            /* Vadiler (yuksek gri deger) yerel maksimumdur */
            int peaks[32];
            int peak_count = 0;
            for (int k = 1; k < L - 1; k++) {
                if (xsig[k] > mean_sig && xsig[k] > xsig[k - 1] && xsig[k] >= xsig[k + 1]) {
                    if (peak_count == 0 || (k - peaks[peak_count - 1]) >= 4) {
                        peaks[peak_count++] = k;
                    } else if (xsig[k] > xsig[peaks[peak_count - 1]]) {
                        peaks[peak_count - 1] = k;
                    }
                }
            }

            if (peak_count >= 2) {
                double period = (double)(peaks[peak_count - 1] - peaks[0]) / (double)(peak_count - 1);
                if (period >= min_period && period <= max_period) {
                    freq_raw[idx] = 1.0 / period;
                    freq_valid[idx] = 1.0;
                }
            }
        }
    }

    double valid_sum = 0.0, valid_cnt = 0.0;
    for (size_t k = 0; k < n; k++) {
        if (freq_valid[k] > 0.5) { valid_sum += freq_raw[k]; valid_cnt += 1.0; }
    }
    double fallback_freq = (valid_cnt > 0.0) ? (valid_sum / valid_cnt) : (1.0 / 9.0);

    gaussian_blur_masked(freq_raw, freq_valid, freq_smooth, width, height, 6.0);

    for (size_t k = 0; k < n; k++) {
        if (mask[k] == 0) { out[k] = 0; continue; }
        double f = (freq_smooth[k] > 0.0) ? freq_smooth[k] : fallback_freq;
        if (f < 0.05) f = 0.05;
        if (f > 0.25) f = 0.25;
        /* f in [0, 0.25] -> [0, 255] */
        long q = lround((f * 4.0) * 255.0);
        if (q < 0) q = 0;
        if (q > 255) q = 255;
        out[k] = (uint8_t)q;
    }

    fwrite(out, 1, n, stdout);
    fflush(stdout);
    free(img); free(mask); free(ori); free(freq_raw); free(freq_valid); free(freq_smooth); free(out);
    return 0;
}
