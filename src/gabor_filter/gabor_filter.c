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

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    uint32_t width = 0, height = 0;
    const char *seg_path = NULL;
    const char *ori_path = NULL;
    const char *freq_path = NULL;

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
        } else if ((strcmp(argv[i], "-f") == 0 || strcmp(argv[i], "--frequency") == 0) && i + 1 < argc) {
            freq_path = argv[++i];
        } else if (strncmp(argv[i], "--frequency=", 12) == 0) {
            freq_path = argv[i] + 12;
        } else {
            return 1;
        }
    }
    if (width == 0 || height == 0 || ori_path == NULL || freq_path == NULL) return 1;

    size_t n = (size_t)width * (size_t)height;
    uint8_t *img = (uint8_t *)malloc(n);
    uint8_t *mask = (uint8_t *)malloc(n);
    uint8_t *ori = (uint8_t *)malloc(n);
    uint8_t *freq = (uint8_t *)malloc(n);
    double *norm_img = (double *)calloc(n, sizeof(double));
    double *resp = (double *)calloc(n, sizeof(double));
    uint8_t *out = (uint8_t *)malloc(n);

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

    FILE *ffp = fopen(freq_path, "rb");
    if (!ffp || fread(freq, 1, n, ffp) != n) return 1;
    fclose(ffp);

    if (seg_path != NULL) {
        FILE *sfp = fopen(seg_path, "rb");
        if (!sfp || fread(mask, 1, n, sfp) != n) return 1;
        fclose(sfp);
    } else {
        memset(mask, 255, n);
    }

    double fg_sum = 0.0, fg_sq = 0.0;
    size_t fg_cnt = 0;
    for (size_t k = 0; k < n; k++) {
        if (mask[k] > 0) {
            double v = (double)img[k];
            fg_sum += v;
            fg_sq += v * v;
            fg_cnt++;
        }
    }
    double fg_mean = (fg_cnt > 0) ? (fg_sum / (double)fg_cnt) : 128.0;
    double fg_var = (fg_cnt > 0) ? (fg_sq / (double)fg_cnt - fg_mean * fg_mean) : 1.0;
    double fg_std = (fg_var > 1e-6) ? sqrt(fg_var) : 1.0;

    for (size_t k = 0; k < n; k++) {
        norm_img[k] = ((double)img[k] - fg_mean) / fg_std;
    }

    /* pyfing GBFEN 500 DPI: sabit pencere yaricapi r=8 (17x17), sigma_x=4.0, sigma_y=4.0 */
    const int r = 8;
    const int kside = 2 * r + 1;
    const double inv_2sx2 = -0.5 / (4.0 * 4.0);
    const double inv_2sy2 = -0.5 / (4.0 * 4.0);
    double kbuf[17 * 17];

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            size_t idx = y * width + x;
            if (mask[idx] == 0) continue;

            double theta = ((double)ori[idx] / 255.0) * M_PI;
            double f = ((double)freq[idx] / 255.0) * 0.25;
            if (f < 0.05) f = 0.05;
            if (f > 0.25) f = 0.25;

            /* Ekran koordinatlarinda (dx saga, dy asagi):
               sirt teget ekseni xt = dx*cos(theta) - dy*sin(theta)
               sirt normal ekseni yt = dx*sin(theta) + dy*cos(theta) */
            double cos_t = cos(theta);
            double sin_t = sin(theta);
            double two_pi_f = 2.0 * M_PI * f;

            double ksum = 0.0;
            int ki = 0;
            for (int dy = -r; dy <= r; dy++) {
                for (int dx = -r; dx <= r; dx++) {
                    double xt = (double)dx * cos_t - (double)dy * sin_t;
                    double yt = (double)dx * sin_t + (double)dy * cos_t;
                    double g = exp((xt * xt) * inv_2sx2 + (yt * yt) * inv_2sy2) * cos(two_pi_f * yt);
                    kbuf[ki++] = g;
                    ksum += g;
                }
            }
            double kmean = ksum / (double)(kside * kside);

            double acc = 0.0;
            ki = 0;
            for (int dy = -r; dy <= r; dy++) {
                size_t sy_idx = reflect_idx((int)y + dy, height);
                for (int dx = -r; dx <= r; dx++) {
                    size_t sx_idx = reflect_idx((int)x + dx, width);
                    acc += norm_img[sy_idx * width + sx_idx] * (kbuf[ki++] - kmean);
                }
            }
            resp[idx] = acc;
        }
    }

    double r_sum = 0.0, r_sq = 0.0;
    for (size_t k = 0; k < n; k++) {
        if (mask[k] > 0) {
            r_sum += resp[k];
            r_sq += resp[k] * resp[k];
        }
    }
    double r_mean = (fg_cnt > 0) ? (r_sum / (double)fg_cnt) : 0.0;
    double r_var = (fg_cnt > 0) ? (r_sq / (double)fg_cnt - r_mean * r_mean) : 1.0;
    double r_std = (r_var > 1e-8) ? sqrt(r_var) : 1.0;

    for (size_t k = 0; k < n; k++) {
        if (mask[k] == 0) {
            out[k] = 255;
            continue;
        }
        double z = (resp[k] - r_mean) / r_std;
        double mapped = 127.5 + 127.5 * tanh(0.9 * z);
        long q = lround(mapped);
        if (q < 0) q = 0;
        if (q > 255) q = 255;
        out[k] = (uint8_t)q;
    }

    fwrite(out, 1, n, stdout);
    fflush(stdout);
    free(img); free(mask); free(ori); free(freq); free(norm_img); free(resp); free(out);
    return 0;
}
