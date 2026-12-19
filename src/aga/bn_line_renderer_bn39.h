#ifndef BN_LINE_RENDERER_BN39_H
#define BN_LINE_RENDERER_BN39_H
#include <stdint.h>
#include "bn_scroll_ring_bn38.h"

#define BN39_PAGE_BYTES 65536UL
#define BN39_WIDTH 256u
#define BN39_SCREEN_X_BYTE 4u
#define BN39_PALETTE_SIZE 64u

/* What pen_of[] holds for a byte that is not one of the page's colours. */
#define BN39_PEN_NONE 0xFFu

typedef struct BN39_Renderer {
    uint8_t color_value[BN39_PALETTE_SIZE];
    uint16_t palette_rgb12[BN39_PALETTE_SIZE];
    /* The other way round: byte of the original page to pen, or
     * BN39_PEN_NONE. render_scanline() needs this for all 256 pixels of
     * every scanline it draws, and it used to walk color_value[]
     * comparing - up to 64 comparisons a pixel, 16 000 a line. */
    uint8_t pen_of[256];
    uint8_t color_count;
    /* The checker that the hardware sprites now draw. When
     * `bg_transparent` is set, a cell whose tile is one of these is
     * written as colour 0 instead of its pattern, so the sprites behind
     * the bitplanes show through. Measured 2026-12-15: the field's
     * background is four tiles, and 167 of the map's 170 screens
     * contain it. */
    uint8_t bg_tile[256];
    uint8_t bg_tile_count;
    uint8_t bg_transparent;
    uint8_t initialized;
} BN39_Renderer;

/* Interleave the 32 KiB payloads from the original BLOAD files. Headers are
 * deliberately excluded: vd1/vd2 point to the payload after their 7 bytes. */
int bn39_reconstruct_page(const uint8_t *vd1, const uint8_t *vd2,
                          uint8_t *page, uint32_t page_size);
/* Build a stable palette from the original 8x8 tile pattern area (0x0000..3fff). */
int bn39_palette_init(BN39_Renderer *renderer, const uint8_t *page);
/* SCREEN 8 shows 212 lines, not 256. VDP_INIT (A75D) never touches R#9, so
 * the LN bit keeps the BIOS SCREEN 8 default. The layout confirms it: the
 * scoreboard sprites sit at Y #C3 = 195 and are 16 tall, ending at 211.
 * The map page is 256 lines and the display is a 212-line window onto it,
 * moved by R#23 - which is what the scroll ring reproduces. */
#define BN39_VISIBLE_LINES 212u

/* The map only fills the top 192 of those lines - 24 tile rows. Below it the
 * original shows a plain band in the border colour TELA_INIT sets with
 * COR_BORDA(#49), and the scoreboard sprites sit in that band, not over the
 * stage. The paddle geometry agrees exactly: RAQ2 is fixed at Y #B6 = 182 and
 * its sprites run Y-6 .. Y+9, ending at 191, the last field line. */
#define BN39_FIELD_LINES 192u

/* The SCREEN 8 colour byte COR_BORDA receives in TELA_INIT (A806). */
#define BN39_BORDER_COLOR 0x49u

/* Sprite pattern table inside the reconstructed page (BN-20). Pattern p of a
 * 16x16 sprite occupies 32 bytes at #C000 + p*8: the first 16 are the left
 * half, the next 16 the right half. MOSTRA_PLACAR writing the level digits to
 * VRAM #C640 is exactly #C000 + #C8*8, which anchors this. */
#define BN39_SPRITE_TABLE 0xC000u

/* One row of a 16x16 sprite pattern, left half in the high byte. */
uint16_t bn39_sprite_row(const uint8_t *page, uint8_t pattern, uint8_t row);

/* Resolve one background tile index, exactly as the original DESENHA_LINHA
 * (A673) does: map_line indexes a 4-byte record at #8000 + ((v & #7FF8) >> 1),
 * one byte per 64-pixel block, and (v & 7) selects the row inside the block
 * definition. tile_x is a screen tile column, 0..31.
 * This is the addressing the logical collision map was extracted with, so it
 * is the single definition of "which tile is at this cell". */
uint8_t bn39_tile_at(const uint8_t *page, uint16_t map_line, uint8_t tile_x);

/* Map lines hold 13 bits: records #000-#3FF cover lines 0-#1FFF. */
#define BN39_MAP_LINE_MASK 0x1FFFu

/* Map one original SCREEN 8 colour byte to its AGA pen, or -1 when the
 * byte is outside the palette derived from the tile pattern area. */
int bn39_pen_for_color(const BN39_Renderer *renderer, uint8_t color);

/* The pen whose palette entry is exactly this RGB4 value, or -1. Most of the
 * original's sprite colours turn out to be in the map palette already, so
 * looking them up here costs no extra pen. */
int bn39_pen_for_rgb4(const BN39_Renderer *renderer, uint16_t rgb4);

/* Learns which tiles make up the field's background, from the map line
 * that shows nothing else, and turns the hole in the bitplanes on or
 * off. Returns 0 if the page gives no such tiles. */
int bn39_set_bg_transparent(BN39_Renderer *renderer, const uint8_t *page,
                            uint16_t map_line, uint8_t on);

/* Moves colours onto the pens the hardware sprites are wired to.
 *
 * A sprite pair reads a fixed four of the first 32 pens - 2/3 read
 * 20..23, 4/5 read 24..27 - and AGA's SPRBANK, which would point them
 * somewhere else, did not take on the A1200: the colours came out as
 * the game's own, and writing them through BPLCON3's bank landed in
 * the game's palette instead. So the colours are brought to the pens
 * rather than the pens to the colours.
 *
 * Each colour is put on two pens, one per pair, both showing the same
 * pattern. Whoever was on those pens moves to a fresh one, so nothing
 * on screen changes colour - the palette only grows, by as many pens
 * as there are duplicates.
 *
 * `pens` are the target pens, `colors` the page colours they must
 * take, one per pen; a colour may repeat. Returns 0 if the palette has
 * no room or a colour is not in it. */
int bn39_reserve_pens(BN39_Renderer *renderer, const uint8_t *colors,
                      const uint8_t *pens, uint8_t count);
/* Render one original scanline: map line vram_y (the v of DESENHA_LINHA),
 * pixel row 0..7 inside it,
 * into one 320-pixel AGA planar row. The 256-pixel game field is centered at x=32.
 * Returns 1 on success. This is CPU-side row generation, not DMA/Copper setup. */
int bn39_render_map_scanline(const BN39_Renderer *renderer, const uint8_t *page,
                             uint16_t vram_y, uint8_t pixel_row,
                             BN38_PlanarRing *ring, uint16_t screen_y);

/* The same, from 32 tile indices given outright instead of resolved from
 * the map line. The original never needs this: its whole stage is in VRAM
 * and the VDP window merely moves over it, so a brick blanked by
 * APAGAR_TIJOLO stays blanked. This port draws each scanline on demand
 * from the pristine page, so a line that scrolls in after a brick on it
 * was destroyed would bring the brick back. Passing the live collision
 * row - which is the original's MAPA_TIJOLOS - is what keeps the two in
 * step. */
int bn39_render_map_scanline_tiles(const BN39_Renderer *renderer,
                                   const uint8_t *page,
                                   const uint8_t tiles[32], uint8_t pixel_row,
                                   BN38_PlanarRing *ring, uint16_t screen_y);
#endif
