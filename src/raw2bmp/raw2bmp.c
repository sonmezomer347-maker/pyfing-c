#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
static void write_u16_le(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF); }
static void write_u32_le(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF); p[2] = (uint8_t)((v >> 16) & 0xFF); p[3] = (uint8_t)((v >> 24) & 0xFF); }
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
            if (!parse_dim(argv[++i], &width)) { fprintf(stderr, "raw2bmp: gecersiz width\n"); return 1; }
        } else if (strncmp(argv[i], "--width=", 8) == 0) {
            if (!parse_dim(argv[i] + 8, &width)) { fprintf(stderr, "raw2bmp: gecersiz width\n"); return 1; }
        } else if ((strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--height") == 0) && i + 1 < argc) {
            if (!parse_dim(argv[++i], &height)) { fprintf(stderr, "raw2bmp: gecersiz height\n"); return 1; }
        } else if (strncmp(argv[i], "--height=", 9) == 0) {
            if (!parse_dim(argv[i] + 9, &height)) { fprintf(stderr, "raw2bmp: gecersiz height\n"); return 1; }
        } else {
            fprintf(stderr, "Kullanim: raw2bmp -w <genislik> -h <yukseklik>\n");
            return 1;
        }
    }
    if (width == 0 || height == 0) {
        fprintf(stderr, "raw2bmp: --width (-w) ve --height (-h) zorunludur\n");
        return 1;
    }
    size_t raw_size = (size_t)width * (size_t)height;
    uint8_t *raw = (uint8_t *)malloc(raw_size);
    if (!raw) { fprintf(stderr, "raw2bmp: bellek hatasi\n"); return 1; }
    size_t total_read = 0;
    while (total_read < raw_size) {
        size_t n = fread(raw + total_read, 1, raw_size - total_read, stdin);
        if (n == 0) break;
        total_read += n;
    }
    if (total_read != raw_size) {
        fprintf(stderr, "raw2bmp: beklenen %zu bayt, okunan %zu bayt\n", raw_size, total_read);
        free(raw);
        return 1;
    }
    uint32_t stride = (width + 3u) & ~3u;
    uint32_t pixel_bytes = stride * height;
    uint32_t header_offset = 14u + 40u + 1024u;
    uint32_t file_size = header_offset + pixel_bytes;
    uint8_t file_hdr[14] = {0};
    file_hdr[0] = 'B'; file_hdr[1] = 'M';
    write_u32_le(file_hdr + 2, file_size);
    write_u32_le(file_hdr + 10, header_offset);
    uint8_t info_hdr[40] = {0};
    write_u32_le(info_hdr + 0, 40u);
    write_u32_le(info_hdr + 4, width);
    write_u32_le(info_hdr + 8, height);
    write_u16_le(info_hdr + 12, 1u);
    write_u16_le(info_hdr + 14, 8u);
    write_u32_le(info_hdr + 16, 0u);
    write_u32_le(info_hdr + 20, pixel_bytes);
    write_u32_le(info_hdr + 24, 19685u);
    write_u32_le(info_hdr + 28, 19685u);
    write_u32_le(info_hdr + 32, 256u);
    write_u32_le(info_hdr + 36, 256u);
    uint8_t palette[1024];
    for (int i = 0; i < 256; i++) {
        palette[i * 4 + 0] = (uint8_t)i;
        palette[i * 4 + 1] = (uint8_t)i;
        palette[i * 4 + 2] = (uint8_t)i;
        palette[i * 4 + 3] = 0;
    }
    if (fwrite(file_hdr, 1, 14, stdout) != 14 || fwrite(info_hdr, 1, 40, stdout) != 40 || fwrite(palette, 1, 1024, stdout) != 1024) {
        free(raw); return 1;
    }
    uint8_t pad[4] = {0, 0, 0, 0};
    uint32_t pad_len = stride - width;
    for (uint32_t y = 0; y < height; y++) {
        uint32_t src_row = height - 1u - y;
        if (fwrite(raw + (size_t)src_row * width, 1, width, stdout) != width) { free(raw); return 1; }
        if (pad_len > 0 && fwrite(pad, 1, pad_len, stdout) != pad_len) { free(raw); return 1; }
    }
    fflush(stdout);
    free(raw);
    return 0;
}
