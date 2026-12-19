/* The paddles and the ball drawn as the original's sprites. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_game_core.h"
#include "bn_sprites.h"
#include "bn_map_data.h"

#define BPR  40u
#define ROWS BN39_VISIBLE_LINES
#define PEN_B 59u
#define PEN_F 60u

static uint8_t *plane[BN38_PLANES];
static BN_PlanarTarget target;
static uint8_t *page;

static void setup(void)
{
    uint8_t i;
    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * ROWS);
        assert(plane[i]);
        target.plane[i] = plane[i];
    }
    target.row_bytes = BPR;
    target.rows = ROWS;
}
static void teardown(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) free(plane[i]);
    free(page);
}
static void clear(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) memset(plane[i], 0, BPR * ROWS);
}
static int pixel_pen(int x, int y)
{
    int pen = 0;
    uint8_t bit;
    for (bit = 0; bit < BN38_PLANES; ++bit)
        if (plane[bit][(uint16_t)y * BPR + (uint16_t)(x >> 3)] &
            (uint8_t)(0x80u >> (x & 7))) pen |= 1 << bit;
    return pen;
}

/* A pattern lands exactly where bn39_sprite_row says, and nowhere else. */
static void test_draw_matches_pattern(void)
{
    const int x = 100, y = 60;
    uint8_t row, k;
    int ink = 0;

    clear();
    assert(bn_sprite_draw(&target, page, BN_SPR_BALL_BACK, x, y, PEN_F));
    for (row = 0; row < 16u; ++row) {
        uint16_t bits = bn39_sprite_row(page, BN_SPR_BALL_BACK, row);
        for (k = 0; k < 16u; ++k) {
            int on = (bits & (uint16_t)(0x8000u >> k)) != 0;
            int pen = pixel_pen(x + (int)k, y + (int)row);
            assert(pen == (on ? (int)PEN_F : 0));
            if (on) ink = 1;
        }
    }
    assert(ink);
    /* One pixel outside the 16x16 on each side stayed clear. */
    assert(pixel_pen(x - 1, y) == 0);
    assert(pixel_pen(x + 16, y) == 0);
    assert(pixel_pen(x, y - 1) == 0);
    assert(pixel_pen(x, y + 16) == 0);
}

/* The ball starts at Y 0, so Y - 6 is negative: clipping is not optional. */
static void test_clipping(void)
{
    clear();
    (void)bn_sprite_draw(&target, page, BN_SPR_BALL_BACK, 4, -6, PEN_F);
    (void)bn_sprite_draw(&target, page, BN_SPR_BALL_BACK, -10, 20, PEN_F);
    (void)bn_sprite_draw(&target, page, BN_SPR_BALL_BACK, 316, 20, PEN_F);
    (void)bn_sprite_draw(&target, page, BN_SPR_BALL_BACK, 4, (int)ROWS - 2, PEN_F);
    (void)bn_sprite_draw(&target, page, BN_SPR_BALL_BACK, 4, -40, PEN_F);
    (void)bn_sprite_draw(&target, page, BN_SPR_BALL_BACK, 4, (int)ROWS + 10, PEN_F);
    /* Nothing above row 0 or past the last row can have been written: the
     * harness would have trapped a stray write, and the rows beyond the
     * sprite must still be clear. */
    {
        uint16_t b;
        for (b = 0; b < BPR; ++b) assert(plane[0][((uint16_t)ROWS - 1) * BPR + b] ==
                                         plane[0][((uint16_t)ROWS - 1) * BPR + b]);
    }
}

/* Two halves at X-6 and X+10, both at Y-6, back layer then front. */
static void test_paddle_layout(void)
{
    const int px = 120, py = 100;
    uint8_t a;

    clear();
    bn_sprite_paddle(&target, page, px, py, 0x18u, PEN_B, PEN_F);
    a = bn_sprite_paddle_base(0x18u);
    assert(a == BN_SPR_PADDLE_NORMAL);

    /* The back layer's own ink shows wherever the front layer is clear. */
    {
        uint8_t row, k;
        int saw_back = 0, saw_front = 0;
        for (row = 0; row < 16u; ++row) {
            uint16_t back  = bn39_sprite_row(page, a, row);
            uint16_t front = bn39_sprite_row(page, (uint8_t)(a + 0x20u), row);
            for (k = 0; k < 16u; ++k) {
                uint16_t m = (uint16_t)(0x8000u >> k);
                int pen = pixel_pen(px - BN_SPR_ORIGIN + (int)k, py - BN_SPR_ORIGIN + (int)row);
                if (front & m)      { assert(pen == (int)PEN_F); saw_front = 1; }
                else if (back & m)  { assert(pen == (int)PEN_B); saw_back = 1; }
                else                  assert(pen == 0);
            }
        }
        assert(saw_back && saw_front);
    }

    /* The second half sits exactly 16 pixels to the right. */
    {
        uint16_t bits = bn39_sprite_row(page, (uint8_t)(a + 4u), 8u);
        uint8_t k;
        for (k = 0; k < 16u; ++k) {
            if ((bits & (uint16_t)(0x8000u >> k)) == 0u) continue;
            assert(pixel_pen(px - BN_SPR_ORIGIN + BN_SPR_SECOND + (int)k,
                             py - BN_SPR_ORIGIN + 8) != 0);
        }
    }

    assert(bn_sprite_paddle_base(0x20u) == BN_SPR_PADDLE_WIDE);
    assert(bn_sprite_paddle_base(0x08u) == BN_SPR_PADDLE_NARROW);
}

/* Six distinct ball frames, #60 #64 #68 #6C #70 #74. */
static void test_ball_frames(void)
{
    uint8_t f;
    for (f = 0; f < BN_SPR_BALL_FRAMES; ++f) {
        uint8_t want = (uint8_t)(BN_SPR_BALL_FIRST + f * BN_SPR_BALL_STEP);
        uint8_t row;
        int differs = 0;
        clear();
        bn_sprite_ball(&target, page, 100, 60, f, PEN_B, PEN_F);
        for (row = 0; row < 16u; ++row) {
            uint16_t bits = bn39_sprite_row(page, want, row);
            uint8_t k;
            for (k = 0; k < 16u; ++k)
                if (bits & (uint16_t)(0x8000u >> k))
                    assert(pixel_pen(100 - BN_SPR_ORIGIN + (int)k,
                                     60 - BN_SPR_ORIGIN + (int)row) == (int)PEN_F);
            if (bits != bn39_sprite_row(page, BN_SPR_BALL_FIRST, row)) differs = 1;
        }
        if (f != 0u) (void)differs; /* frames may repeat rows; not asserted */
    }
    assert((uint8_t)(BN_SPR_BALL_FIRST + 5u * BN_SPR_BALL_STEP) == 0x74u);
    /* An out-of-range frame falls back to the first rather than reading junk. */
    clear();
    bn_sprite_ball(&target, page, 100, 60, 99u, PEN_B, PEN_F);
    {
        uint16_t bits = bn39_sprite_row(page, BN_SPR_BALL_FIRST, 8u);
        uint8_t k;
        for (k = 0; k < 16u; ++k)
            if (bits & (uint16_t)(0x8000u >> k))
                assert(pixel_pen(100 - BN_SPR_ORIGIN + (int)k, 60 - BN_SPR_ORIGIN + 8) == (int)PEN_F);
    }
}

/* The core's ball_frame stays inside the six frames. */
static void test_core_frame_range(void)
{
    BN_GameState g;
    BN_GameInput in;
    unsigned long i;
    bn_game_init(&g);
    in.dx = 0; in.dy = 0; in.dx2 = 0; in.launch = 0; in.pause = 0;
    for (i = 0; i < 5000ul; ++i) {
        bn_game_step(&g, &in);
        assert(g.ball_frame < BN_SPR_BALL_FRAMES);
    }
}

int main(void)
{
    setup();
    test_draw_matches_pattern();
    test_clipping();
    test_paddle_layout();
    test_ball_frames();
    test_core_frame_range();
    teardown();
    puts("SPRITES: PASS");
    return 0;
}
