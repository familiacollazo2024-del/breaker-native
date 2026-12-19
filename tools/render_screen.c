/* Renders a stretch of the tile map to a PPM, on the host, through exactly
 * the same pipeline the Amiga uses: bn39_reconstruct_page, the line
 * renderer, and the planar ring. It exists so a screen can be looked at
 * without WinUAE - the project's standing blind spot is that the host suite
 * tests numbers while the thing the player sees is never seen at all.
 *
 *   render_screen <map_line_hex> <lines> <out.ppm>
 *
 * The map line is the value the original writes to NIVEL_VRAM, e.g. 1f60
 * for TELA_PONTOS or 1fb8 for TELA_OPCOES. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bn_line_renderer_bn39.h"
#include "bn_scroll_ring_bn38.h"
#include "bn_map_data.h"

#define W      320u
#define ROWS   272u
#define BPR    40u

static BN39_Renderer renderer;
static uint8_t      *page;
static uint8_t       planes[BN38_PLANES][BPR * ROWS];

int main(int argc, char **argv)
{
    uint8_t *plane_ptr[BN38_PLANES];
    BN38_PlanarRing ring;
    unsigned long line, lines;
    unsigned y, x, p;
    FILE *f;

    if (argc != 4) {
        fprintf(stderr, "usage: render_screen <map_line_hex> <lines> <out.ppm>\n");
        return 2;
    }
    line  = strtoul(argv[1], 0, 16);
    lines = strtoul(argv[2], 0, 10);
    if (lines == 0u || lines > ROWS) { fprintf(stderr, "lines 1..256\n"); return 2; }

    page = (uint8_t *)malloc(BN39_PAGE_BYTES);
    if (!page) return 1;
    if (!bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES)) {
        fprintf(stderr, "page reconstruction failed\n"); return 1;
    }
    if (!bn39_palette_init(&renderer, page)) {
        fprintf(stderr, "palette failed\n"); return 1;
    }
    for (p = 0; p < BN38_PLANES; ++p) plane_ptr[p] = planes[p];
    /* The ring wants a power-of-two row count; give it the full 256
     * and render only the lines asked for. */
    if (!bn38_ring_init(&ring, plane_ptr, BPR, ROWS)) {
        fprintf(stderr, "ring failed\n"); return 1;
    }
    for (y = 0; y < lines; ++y) {
        if (!bn39_render_map_scanline(&renderer, page,
                (uint16_t)(line + (y >> 3)), (uint8_t)(y & 7), &ring,
                (uint16_t)y)) {
            fprintf(stderr, "scanline %u failed\n", y); return 1;
        }
    }

    f = fopen(argv[3], "wb");
    if (!f) { perror("open"); return 1; }
    fprintf(f, "P6\n%u %lu\n255\n", W, lines);
    for (y = 0; y < lines; ++y) {
        for (x = 0; x < W; ++x) {
            unsigned pen = 0u, rgb;
            unsigned char px[3];
            for (p = 0; p < BN38_PLANES; ++p) {
                const uint8_t *row = bn38_ring_row(&ring, (uint8_t)p, (uint16_t)y);
                if (row[x >> 3] & (uint8_t)(0x80u >> (x & 7u))) pen |= 1u << p;
            }
            rgb = renderer.palette_rgb12[pen];
            px[0] = (unsigned char)(((rgb >> 8) & 0xFu) * 17u);
            px[1] = (unsigned char)(((rgb >> 4) & 0xFu) * 17u);
            px[2] = (unsigned char)((rgb & 0xFu) * 17u);
            fwrite(px, 1, 3, f);
        }
    }
    fclose(f);
    printf("wrote %s: %ux%lu from map line %04lx\n", argv[3], W, lines, line);
    return 0;
}
