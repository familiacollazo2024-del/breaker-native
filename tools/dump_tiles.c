#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"
static uint8_t page_[BN39_PAGE_BYTES];
int main(int argc, char **argv)
{
    FILE *f; unsigned t, row, x;
    uint8_t img[128 * 128];
    if (argc < 2) return 2;
    if (!bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page_, BN39_PAGE_BYTES)) return 3;
    memset(img, 0, sizeof img);
    for (t = 0; t < 256u; ++t) {
        unsigned gx = (t % 16u) * 8u, gy = (t / 16u) * 8u;
        for (row = 0; row < 8u; ++row) {
            uint16_t off = (uint16_t)((uint16_t)(t >> 5) * 2048u +
                                      (uint16_t)row * 256u +
                                      (uint16_t)(t & 31u) * 8u);
            for (x = 0; x < 8u; ++x)
                img[(gy + row) * 128u + gx + x] = page_[off + x];
        }
    }
    f = fopen(argv[1], "wb");
    if (!f) return 4;
    fprintf(f, "P6\n128 128\n255\n");
    for (t = 0; t < 128u * 128u; ++t) {
        uint8_t b = img[t];
        unsigned g = (b >> 5) & 7u, r = (b >> 2) & 7u, bl = b & 3u;
        fputc((int)(r * 255u / 7u), f); fputc((int)(g * 255u / 7u), f);
        fputc((int)(bl * 255u / 3u), f);
    }
    fclose(f);
    return 0;
}
