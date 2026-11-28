#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
typedef struct {
    uint32_t width;
    uint32_t height;
    uint8_t *pixels;
} GrayBmp;
static uint16_t read_u16_le(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t read_u32_le(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static int load_bmp8(const char *path, GrayBmp *out) {
    FILE *fp = fopen(path, "rb");
    if (!fp) { fprintf(stderr, "comp_img: dosya acilamadi: %s\n", path); return 0; }
    uint8_t hdr[54];
    if (fread(hdr, 1, 54, fp) != 54 || hdr[0] != 'B' || hdr[1] != 'M') {
        fprintf(stderr, "comp_img: gecersiz BMP basligi: %s\n", path);
        fclose(fp); return 0;
    }
    uint32_t data_offset = read_u32_le(hdr + 10);
    uint32_t info_size   = read_u32_le(hdr + 14);
    int32_t  raw_w       = (int32_t)read_u32_le(hdr + 18);
    int32_t  raw_h       = (int32_t)read_u32_le(hdr + 22);
    uint16_t planes      = read_u16_le(hdr + 26);
    uint16_t bpp         = read_u16_le(hdr + 28);
    uint32_t comp        = read_u32_le(hdr + 30);
    if (info_size < 40 || planes != 1 || bpp != 8 || comp != 0 || raw_w <= 0 || raw_h == 0) {
        fprintf(stderr, "comp_img: desteklenmeyen BMP formati (8-bit sikistirmasiz gerekli): %s\n", path);
        fclose(fp); return 0;
    }
    uint32_t w = (uint32_t)raw_w;
    uint32_t h = (raw_h < 0) ? (uint32_t)(-raw_h) : (uint32_t)raw_h;
    int top_down = (raw_h < 0);
    uint32_t stride = (w + 3u) & ~3u;
    uint8_t *px = (uint8_t *)malloc((size_t)w * (size_t)h);
    uint8_t *row_buf = (uint8_t *)malloc(stride);
    if (!px || !row_buf) {
        fprintf(stderr, "comp_img: bellek hatasi\n");
        free(px); free(row_buf); fclose(fp); return 0;
    }
    if (fseek(fp, (long)data_offset, SEEK_SET) != 0) {
        fprintf(stderr, "comp_img: piksel konumuna gidilemedi: %s\n", path);
        free(px); free(row_buf); fclose(fp); return 0;
    }
    for (uint32_t r = 0; r < h; r++) {
        if (fread(row_buf, 1, stride, fp) != stride) {
            fprintf(stderr, "comp_img: eksik piksel verisi: %s\n", path);
            free(px); free(row_buf); fclose(fp); return 0;
        }
        uint32_t dst_y = top_down ? r : (h - 1u - r);
        memcpy(px + (size_t)dst_y * w, row_buf, w);
    }
    free(row_buf);
    fclose(fp);
    out->width = w;
    out->height = h;
    out->pixels = px;
    return 1;
}
int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Kullanim: comp_img <g1.bmp> <g2.bmp>\n");
        return 1;
    }
    GrayBmp g1 = {0}, g2 = {0};
    if (!load_bmp8(argv[1], &g1)) return 1;
    if (!load_bmp8(argv[2], &g2)) { free(g1.pixels); return 1; }
    if (g1.width != g2.width || g1.height != g2.height) {
        fprintf(stderr, "comp_img: goruntu boyutlari eslesmiyor (%ux%u != %ux%u)\n",
                g1.width, g1.height, g2.width, g2.height);
        free(g1.pixels); free(g2.pixels);
        return 1;
    }
    size_t total_px = (size_t)g1.width * (size_t)g1.height;
    uint64_t sum_diff = 0;
    uint8_t max_diff = 0;
    for (size_t k = 0; k < total_px; k++) {
        int d = (int)g1.pixels[k] - (int)g2.pixels[k];
        uint8_t ad = (uint8_t)(d < 0 ? -d : d);
        sum_diff += ad;
        if (ad > max_diff) max_diff = ad;
    }
    printf("Total difference: %llu\n", (unsigned long long)sum_diff);
    printf("Maximum difference: %u\n", (unsigned int)max_diff);
    free(g1.pixels);
    free(g2.pixels);
    return 0;
}
