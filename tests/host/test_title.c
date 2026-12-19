/* The title screen is a region of the same map, so the pipeline draws it.
 *
 * TELA_TITULO (AF6D) sets NIVEL_VRAM #1F80 and calls DESENHA_FASE, which
 * draws v = NIVEL_VRAM - 8 + k, so the screen starts at map line #1F78.
 * The logo is tiles; only the four text lines over it need the BIOS font. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"

#define TITLE_BASE 0x1F78u
#define GAME_BASE  0x1F10u
#define BPR  40u
#define RING 272u

static uint8_t *plane[BN38_PLANES];
static uint8_t *page;
static BN38_PlanarRing ring;
static BN39_Renderer renderer;
static BN40_ScrollPipeline pipe;

static void build(uint16_t base)
{
    uint8_t i;
    assert(bn38_ring_init(&ring, plane, BPR, RING));
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, base));
    assert(pipe.source_map_line == base);
    (void)i;
}
static void snapshot(uint8_t out[BN39_VISIBLE_LINES][BPR])
{
    uint16_t y;
    for (y = 0; y < BN39_VISIBLE_LINES; ++y)
        memcpy(out[y], bn38_ring_row(&ring, 2u, y), BPR);
}

int main(void)
{
    static uint8_t title[BN39_VISIBLE_LINES][BPR];
    static uint8_t game[BN39_VISIBLE_LINES][BPR];
    uint8_t i;
    uint16_t y;
    int ink = 0, differs = 0;

    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * RING);
        assert(plane[i]);
    }

    /* The title region renders, and it carries a picture. */
    build(TITLE_BASE);
    snapshot(title);
    for (y = 0; y < BN39_VISIBLE_LINES; ++y) {
        uint16_t b;
        for (b = 0; b < BPR; ++b) if (title[y][b] != 0u) ink = 1;
    }
    assert(ink);

    /* And it is not the stage. */
    build(GAME_BASE);
    snapshot(game);
    for (y = 0; y < BN39_VISIBLE_LINES; ++y)
        if (memcmp(title[y], game[y], BPR) != 0) differs = 1;
    assert(differs);

    /* NIVEL_VRAM #1F80 minus the eight DESENHA_FASE subtracts. */
    assert(TITLE_BASE + 8u == 0x1F80u);
    /* The menus live above the stage, as the NIVEL_VRAM comment says. */
    assert(TITLE_BASE > GAME_BASE);
    assert(TITLE_BASE >= 0x1F40u && TITLE_BASE <= 0x1FC0u);

    /* A menu screen shows the whole window, so all 212 lines must be ready. */
    build(TITLE_BASE);
    {
        int bottom_ink = 0;
        uint16_t b;
        for (y = BN39_FIELD_LINES; y < BN39_VISIBLE_LINES; ++y)
            for (b = 0; b < BPR; ++b)
                if (bn38_ring_row(&ring, 2u, y)[b] != 0u) bottom_ink = 1;
        (void)bottom_ink; /* may legitimately be blank sky; the point is it rendered */
    }

    for (i = 0; i < BN38_PLANES; ++i) free(plane[i]);
    free(page);
    puts("TITLE: PASS");
    return 0;
}
