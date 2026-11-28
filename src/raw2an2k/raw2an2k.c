#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#define FS 0x1C
#define GS 0x1D
#define RS 0x1E
#define US 0x1F
static int parse_dim(const char *s, uint32_t *out) {
    if (!s || *s == '\0') return 0;
    char *end = NULL;
    long val = strtol(s, &end, 10);
    if (*end != '\0' || val <= 0 || val > 65535) return 0;
    *out = (uint32_t)val;
    return 1;
}
int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    uint32_t width = 0, height = 0;
    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-w") == 0 || strcmp(argv[i], "--width") == 0) && i + 1 < argc) {
            if (!parse_dim(argv[++i], &width)) { fprintf(stderr, "raw2an2k: gecersiz width\n"); return 1; }
        } else if (strncmp(argv[i], "--width=", 8) == 0) {
            if (!parse_dim(argv[i] + 8, &width)) { fprintf(stderr, "raw2an2k: gecersiz width\n"); return 1; }
        } else if ((strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--height") == 0) && i + 1 < argc) {
            if (!parse_dim(argv[++i], &height)) { fprintf(stderr, "raw2an2k: gecersiz height\n"); return 1; }
        } else if (strncmp(argv[i], "--height=", 9) == 0) {
            if (!parse_dim(argv[i] + 9, &height)) { fprintf(stderr, "raw2an2k: gecersiz height\n"); return 1; }
        } else {
            fprintf(stderr, "Kullanim: raw2an2k -w <genislik> -h <yukseklik>\n");
            return 1;
        }
    }
    if (width == 0 || height == 0) {
        fprintf(stderr, "raw2an2k: --width (-w) ve --height (-h) zorunludur\n");
        return 1;
    }
    size_t raw_size = (size_t)width * (size_t)height;
    uint8_t *raw = (uint8_t *)malloc(raw_size);
    if (!raw) { fprintf(stderr, "raw2an2k: bellek hatasi\n"); return 1; }
    size_t total_read = 0;
    while (total_read < raw_size) {
        size_t n = fread(raw + total_read, 1, raw_size - total_read, stdin);
        if (n == 0) break;
        total_read += n;
    }
    if (total_read != raw_size) {
        fprintf(stderr, "raw2an2k: beklenen %zu bayt, okunan %zu bayt\n", raw_size, total_read);
        free(raw);
        return 1;
    }
    char t1_body[512];
    int t1_body_len = snprintf(t1_body, sizeof(t1_body),
        "1.002:0400%c1.003:1%c0%c14%c00%c1.004:FING%c1.005:20260101%c1.007:DEST%c1.008:ORIG%c1.009:1%c1.011:19.69%c1.012:19.69%c",
        GS, US, RS, US, GS, GS, GS, GS, GS, GS, GS, FS);
    char t1_full[576];
    int t1_len = 0;
    for (int digits = 2; digits <= 6; digits++) {
        int total = 6 + digits + 1 + t1_body_len;
        int actual_digits = snprintf(NULL, 0, "%d", total);
        if (actual_digits == digits) {
            t1_len = snprintf(t1_full, sizeof(t1_full), "1.001:%d%c%s", total, GS, t1_body);
            break;
        }
    }
    char t14_body[512];
    int t14_body_len = snprintf(t14_body, sizeof(t14_body),
        "14.002:00%c14.003:0%c14.004:ORIG%c14.005:20260101%c14.006:%u%c14.007:%u%c14.008:1%c14.009:500%c14.010:500%c14.011:NONE%c14.012:8%c14.013:0%c14.999:",
        GS, GS, GS, GS, width, GS, height, GS, GS, GS, GS, GS, GS, GS);
    char t14_hdr[576];
    int t14_hdr_len = 0;
    for (int digits = 4; digits <= 10; digits++) {
        size_t total = 7 + (size_t)digits + 1 + (size_t)t14_body_len + raw_size + 1;
        int actual_digits = snprintf(NULL, 0, "%zu", total);
        if (actual_digits == digits) {
            t14_hdr_len = snprintf(t14_hdr, sizeof(t14_hdr), "14.001:%zu%c%s", total, GS, t14_body);
            break;
        }
    }
    uint8_t fs_byte = FS;
    if (fwrite(t1_full, 1, (size_t)t1_len, stdout) != (size_t)t1_len ||
        fwrite(t14_hdr, 1, (size_t)t14_hdr_len, stdout) != (size_t)t14_hdr_len ||
        fwrite(raw, 1, raw_size, stdout) != raw_size ||
        fwrite(&fs_byte, 1, 1, stdout) != 1) {
        free(raw);
        return 1;
    }
    fflush(stdout);
    free(raw);
    return 0;
}
