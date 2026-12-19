#include <stdio.h>
#include <string.h>
#include "bn_planar_copy.h"

static uint8_t storage[BN38_PLANES][8u * 4u];
static BN_PlanarTarget target;

static void set_pixel(unsigned x, unsigned y, unsigned pen)
{
    unsigned p;
    for (p = 0; p < BN38_PLANES; ++p) {
        uint8_t mask = (uint8_t)(0x80u >> (x & 7u));
        uint8_t *b = &storage[p][y * 4u + (x >> 3)];
        if (pen & (1u << p)) *b |= mask;
        else *b &= (uint8_t)~mask;
    }
}

static unsigned get_pixel(unsigned x, unsigned y)
{
    unsigned p, pen = 0;
    for (p = 0; p < BN38_PLANES; ++p)
        if ((storage[p][y * 4u + (x >> 3)] >> (7u - (x & 7u))) & 1u)
            pen |= 1u << p;
    return pen;
}

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
    unsigned x, y;
    for (x = 0; x < BN38_PLANES; ++x) target.plane[x] = storage[x];
    target.row_bytes = 4;
    target.rows = 8;

    for (y = 0; y < 8; ++y)
        for (x = 0; x < 32; ++x) set_pixel(x, y, (x + y * 3u) & 63u);

    /* Rightward overlap must copy as if through a temporary buffer. */
    {
        unsigned expected[8];
        for (x = 0; x < 8; ++x) expected[x] = get_pixel(x, 0);
        CHECK(bn_planar_copy_rect(&target, 0, 0, 3, 0, 8, 1));
        for (x = 0; x < 8; ++x) CHECK(get_pixel(x + 3u, 0) == expected[x]);
    }

    /* Downward overlap must traverse rows bottom-up. */
    {
        unsigned expected[3][5];
        for (y = 0; y < 3; ++y)
            for (x = 0; x < 5; ++x) expected[y][x] = get_pixel(x + 4u, y + 1u);
        CHECK(bn_planar_copy_rect(&target, 4, 1, 4, 3, 5, 3));
        for (y = 0; y < 3; ++y)
            for (x = 0; x < 5; ++x) CHECK(get_pixel(x + 4u, y + 3u) == expected[y][x]);
    }

    /* The byte-aligned fast path must agree with the bit path. A strip of
     * two whole bytes moved down one row, checked pixel by pixel. */
    {
        unsigned expected[16];
        for (y = 0; y < 8; ++y)
            for (x = 0; x < 32; ++x) set_pixel(x, y, (x * 5u + y * 7u) & 63u);
        for (x = 0; x < 16; ++x) expected[x] = get_pixel(x + 8u, 2);
        CHECK(bn_planar_copy_rect(&target, 8, 2, 8, 5, 16, 1));
        for (x = 0; x < 16; ++x) CHECK(get_pixel(x + 8u, 5) == expected[x]);
        for (x = 0; x < 16; ++x) CHECK(get_pixel(x + 8u, 2) == expected[x]);
    }

    /* A column pair must land exactly where two separate copies would,
     * both when the destinations share a byte and when they straddle two. */
    {
        unsigned src[8], d0, d1;
        unsigned cases[2][3] = { {3u, 10u, 11u}, {3u, 7u, 8u} };
        unsigned c;
        for (c = 0; c < 2u; ++c) {
            for (y = 0; y < 8; ++y)
                for (x = 0; x < 32; ++x) set_pixel(x, y, (x * 11u + y * 5u) & 63u);
            for (y = 0; y < 8; ++y) src[y] = get_pixel(cases[c][0], y);
            d0 = cases[c][1]; d1 = cases[c][2];
            CHECK(bn_planar_copy_column_pair(&target, (int)cases[c][0],
                                             (int)d0, (int)d1, 0, 8u));
            for (y = 0; y < 8; ++y) {
                CHECK(get_pixel(d0, y) == src[y]);
                CHECK(get_pixel(d1, y) == src[y]);
                CHECK(get_pixel(cases[c][0], y) == src[y]);
            }
        }
        /* A destination may be the source column itself. */
        for (y = 0; y < 8; ++y)
            for (x = 0; x < 32; ++x) set_pixel(x, y, (x + y) & 63u);
        for (y = 0; y < 8; ++y) src[y] = get_pixel(5u, y);
        CHECK(bn_planar_copy_column_pair(&target, 5, 6, 5, 0, 8u));
        for (y = 0; y < 8; ++y) {
            CHECK(get_pixel(5u, y) == src[y]);
            CHECK(get_pixel(6u, y) == src[y]);
        }
        CHECK(!bn_planar_copy_column_pair(&target, 32, 0, 1, 0, 8u));
        CHECK(!bn_planar_copy_column_pair(&target, 0, 1, 2, 0, 9u));
    }

    CHECK(!bn_planar_copy_rect(&target, -1, 0, 0, 0, 2, 2));
    CHECK(!bn_planar_copy_rect(&target, 0, 0, 31, 0, 2, 1));
    puts("planar rectangle copy: overlap and bounds ok");
    return 0;
}
