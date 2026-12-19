/* The Blitter plan for a sprite draws exactly what the CPU draws.
 *
 * bn_sprite_draw() writes three bytes per row per plane. The Amiga build
 * now hands the same sprite to the Blitter as six two-word, sixteen-row
 * blits - one per plane, the barrel shifter putting the pattern on its
 * pixel boundary. The hardware cannot run here, so this test runs the
 * plan through a model of the Blitter's A, C and D path and holds the
 * result against the CPU renderer, byte for byte, in all six planes.
 *
 * The model is the whole argument, so it is worth being plain about what
 * it assumes:
 *
 *   - The A shifter feeds (prev << (16 - shift)) | (cur >> shift), and
 *     carries from one word to the next within the blit. Every pattern
 *     cell's second word is zero, so the carry into each row's first
 *     word is zero; for the first row the Blitter starts from a cleared
 *     shifter.
 *   - BLTAFWM and BLTALWM are $FFFF: both words come through whole.
 *   - D = A + C where the pen bit is set, D = (NOT A) . C where it is
 *     clear. A zero in A leaves C alone either way, which is what keeps
 *     the parts of the two words outside the sprite untouched.
 *
 * If any of those is wrong on real hardware the picture is wrong there
 * and right here; what the test does settle is that the addresses, the
 * shift, the row count and the clipping agree with the CPU path. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_hud.h"
#include "bn_line_renderer_bn39.h"
#include "bn_sprite_blit_plan.h"
#include "bn_sprites.h"

#define BPR  40u
#define ROWS 212u

static uint8_t *cpu_plane[BN38_PLANES];
static uint8_t *blt_plane[BN38_PLANES];
static BN_PlanarTarget cpu_target, blt_target;
static uint8_t *page;

/* A page whose sprite table is filled with something that exercises every
 * bit position, including rows that are empty and rows that are solid. */
static void build_page(void)
{
    uint32_t seed = 0x1234ABCDul;
    uint16_t i;
    page = (uint8_t *)calloc(1, BN39_PAGE_BYTES);
    assert(page);
    for (i = 0; i < 0x800u; ++i) {
        seed = seed * 1103515245ul + 12345ul;
        page[BN39_SPRITE_TABLE + i] = (uint8_t)(seed >> 16);
    }
    /* Pattern #10: one empty row, one solid row, one lone bit. */
    for (i = 0; i < 32u; ++i) page[BN39_SPRITE_TABLE + 0x10u * 8u + i] = 0u;
    page[BN39_SPRITE_TABLE + 0x10u * 8u + 3u] = 0xFFu;
    page[BN39_SPRITE_TABLE + 0x10u * 8u + 16u + 3u] = 0xFFu;
    page[BN39_SPRITE_TABLE + 0x10u * 8u + 16u + 7u] = 0x01u;
}

static void alloc_planes(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) {
        cpu_plane[i] = (uint8_t *)malloc((size_t)BPR * ROWS);
        blt_plane[i] = (uint8_t *)malloc((size_t)BPR * ROWS);
        assert(cpu_plane[i] && blt_plane[i]);
        cpu_target.plane[i] = cpu_plane[i];
        blt_target.plane[i] = blt_plane[i];
    }
    cpu_target.row_bytes = BPR;
    cpu_target.rows = ROWS;
    blt_target.row_bytes = BPR;
    blt_target.rows = ROWS;
}

/* The same starting picture in both, so a byte either path leaves alone
 * has to come out the same. */
static void seed_background(uint32_t seed)
{
    uint8_t i;
    uint32_t j;
    for (i = 0; i < BN38_PLANES; ++i) {
        for (j = 0; j < (uint32_t)BPR * ROWS; ++j) {
            seed = seed * 1103515245ul + 12345ul;
            cpu_plane[i][j] = (uint8_t)(seed >> 16);
            blt_plane[i][j] = cpu_plane[i][j];
        }
    }
}

/* The A, C and D path of one two-word, `rows`-row blit, once per plane. */
static void run_plan(const BN_SpriteBlitPlan *plan, const uint8_t *cell,
                     uint8_t pen)
{
    uint8_t p;
    uint16_t r;
    for (p = 0; p < BN38_PLANES; ++p) {
        int set = (pen & (uint8_t)(1u << p)) != 0;
        uint8_t *d = blt_plane[p] + plan->dest_offset;
        uint16_t prev = 0u;       /* the shifter, cleared when a blit starts */
        for (r = 0; r < plan->rows; ++r) {
            const uint8_t *src = cell + plan->src_offset +
                                 (uint32_t)r * BN_SPRBLIT_ROW_BYTES;
            uint16_t w[2];
            uint8_t k;
            w[0] = (uint16_t)(((uint16_t)src[0] << 8) | src[1]);
            w[1] = (uint16_t)(((uint16_t)src[2] << 8) | src[3]);
            w[0] = (uint16_t)(w[0] & BN_SPRBLIT_FWM);
            w[1] = (uint16_t)(w[1] & BN_SPRBLIT_LWM);
            for (k = 0; k < 2u; ++k) {
                uint16_t out;
                uint8_t hi, lo;
                if (plan->shift == 0u) out = w[k];
                else out = (uint16_t)(((uint32_t)prev << (16u - plan->shift)) |
                                      ((uint32_t)w[k] >> plan->shift));
                prev = w[k];
                hi = (uint8_t)(out >> 8);
                lo = (uint8_t)out;
                if (set) { d[k * 2u] |= hi; d[k * 2u + 1u] |= lo; }
                else     { d[k * 2u] &= (uint8_t)~hi;
                           d[k * 2u + 1u] &= (uint8_t)~lo; }
            }
            d += (uint32_t)plan->dest_modulo + BN_SPRBLIT_ROW_BYTES;
        }
    }
}

static void compare(uint8_t pattern, int x, int y, uint8_t pen)
{
    uint8_t p;
    for (p = 0; p < BN38_PLANES; ++p) {
        if (memcmp(cpu_plane[p], blt_plane[p], (size_t)BPR * ROWS) == 0)
            continue;
        {
            uint32_t j;
            for (j = 0; j < (uint32_t)BPR * ROWS; ++j) {
                if (cpu_plane[p][j] == blt_plane[p][j]) continue;
                fprintf(stderr,
                        "pattern %02X at (%d,%d) pen %02X: plane %u byte %lu "
                        "row %lu col %lu, cpu %02X blitter %02X\n",
                        pattern, x, y, pen, p, (unsigned long)j,
                        (unsigned long)(j / BPR), (unsigned long)(j % BPR),
                        cpu_plane[p][j], blt_plane[p][j]);
                break;
            }
        }
        assert(0 && "the blitter plan does not draw what the CPU draws");
    }
}

static void one(uint8_t pattern, int x, int y, uint8_t pen, int *planned)
{
    BN_SpriteBlitPlan plan;
    uint8_t cell[BN_SPRBLIT_CELL_BYTES];

    seed_background((uint32_t)(pattern * 7919u + x * 131u + y * 17u + 1u));
    if (!bn_sprite_blit_plan(&blt_target, pattern, x, y, &plan)) return;
    *planned += 1;

    (void)bn_sprite_draw(&cpu_target, page, pattern, x, y, pen);
    bn_sprite_blit_cell(cell, page, pattern);
    run_plan(&plan, cell, pen);
    compare(pattern, x, y, pen);
}

int main(void)
{
    static const uint8_t patterns[] = {
        0x00u, 0x04u, 0x08u, 0x10u, 0x20u, 0x24u, 0x40u,
        0x48u, 0x4Cu, 0x50u, 0x58u, 0x60u, 0x64u, 0x74u, 0x7Fu
    };
    static const uint8_t pens[] = { 0x00u, 0x01u, 0x09u, 0x0Du, 0x0Eu, 0x3Fu, 0x2Au };
    BN_SpriteBlitPlan plan;
    int planned = 0;
    size_t pi, qi;
    int x, y;

    build_page();
    alloc_planes();

    /* Every x the two-word window fits in, every eighth y, and the whole
     * run of y at the two edges where rows get clipped away. */
    for (pi = 0; pi < sizeof patterns; ++pi) {
        uint8_t pattern = patterns[pi];
        uint8_t pen = pens[pi % (sizeof pens)];
        for (x = 0; x <= 303; ++x)
            one(pattern, x, 100, pen, &planned);
        for (y = -20; y <= 20; ++y)
            one(pattern, 160, y, pen, &planned);
        for (y = (int)ROWS - 20; y <= (int)ROWS + 20; ++y)
            one(pattern, 161, y, pen, &planned);
    }
    assert(planned > 4000);

    /* Every pen, over the bit positions that matter, on a pattern with an
     * empty row, a solid row and a lone bit. */
    for (qi = 0; qi < sizeof pens; ++qi)
        for (x = 24; x < 56; ++x)
            one(0x10u, x, 7, pens[qi], &planned);

    /* The game's own corners: the field is 256 wide at x 32, the trail and
     * the ball sit at -6 from their position, the paddles at -6 and +16. */
    for (x = 32 - 6; x <= 32 + 256 + 16; ++x) {
        one(0x40u, x, 0, 0x0Eu, &planned);
        one(0x08u, x, (int)ROWS - 1, 0x09u, &planned);
    }

    /* What the Blitter is not given. A window that runs off the right of
     * the row, a window off the left, and a pattern past the cache. */
    assert(!bn_sprite_blit_plan(&blt_target, 0x40u, 304, 50, &plan));
    assert(!bn_sprite_blit_plan(&blt_target, 0x40u, 319, 50, &plan));
    assert(!bn_sprite_blit_plan(&blt_target, 0x40u, -1, 50, &plan));
    assert(!bn_sprite_blit_plan(&blt_target, 0x80u, 100, 50, &plan));
    assert(!bn_sprite_blit_plan(&blt_target, 0xFFu, 100, 50, &plan));

    /* A sprite entirely off the top or the bottom is planned, with nothing
     * to blit. */
    assert(bn_sprite_blit_plan(&blt_target, 0x40u, 100, -16, &plan));
    assert(plan.rows == 0u);
    assert(bn_sprite_blit_plan(&blt_target, 0x40u, 100, (int)ROWS, &plan));
    assert(plan.rows == 0u);

    /* The shift and the destination are the pixel position itself. */
    assert(bn_sprite_blit_plan(&blt_target, 0x40u, 37, 9, &plan));
    assert(plan.shift == 5u);
    assert(plan.dest_offset == 9ul * BPR + 4ul);
    assert(plan.rows == 16u);
    assert(plan.src_offset == 0u);
    assert(plan.dest_modulo == BPR - 4u);

    /* Clipped at the top: the first rows of the cell are skipped and the
     * destination starts at row 0. */
    assert(bn_sprite_blit_plan(&blt_target, 0x40u, 48, -5, &plan));
    assert(plan.rows == 11u);
    assert(plan.src_offset == 5u * BN_SPRBLIT_ROW_BYTES);
    assert(plan.dest_offset == 6ul);

    printf("sprite blit plan: the blitter draws what the CPU draws (%d cases)\n",
           planned);
    return 0;
}
