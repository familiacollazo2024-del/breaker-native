/* Amiga AGA frontend implementation. Display and input only. */
#include <exec/types.h>
#include <exec/libraries.h>
#include <exec/memory.h>
#include <exec/interrupts.h>
#include <exec/nodes.h>
#include <hardware/intbits.h>
#include <intuition/intuition.h>
#include <graphics/gfx.h>
#include <graphics/gfxbase.h>
#include <proto/exec.h>
#include <inline/exec_protos.h>
#include <string.h>
#include <stdio.h>

#include "bn_frontend.h"
#include "bn_input.h"
#include "bn_brick_erase.h"
#include "bn_hud.h"
#include "bn_sprites.h"
#include "bn_sprite_blit.h"
#include "bn_text.h"
#include "bn_game_over_anim.h"
#include "bn_planar_copy.h"
#include "bn_scores.h"
#include "bn_scores_screen.h"
#include "bn_loading_screen.h"
#include "bn_rff_data.h"
#include "bn_music_data.h"
#include "bn_joystick.h"
#include "bn_map_data.h"

extern struct ExecBase *SysBase;

/* One bit per display buffer, for scene_dirty and hud_on_screen. */
#define BN_SCENE_ALL ((UBYTE)((1u << BN_DISP_PAGES) - 1u))
#define BN_PAGE_BIT(b) ((UBYTE)(1u << (b)))

static struct IntuitionBase *IntuitionBase = 0;
static struct GfxBase *GfxBase = 0;
/* The screen's own BitMap, and what it held before the display buffer
 * took its place. CloseScreen frees the planes it finds in there, so
 * the original contents go back before the screen does. */
static struct BitMap *bn_screen_bm = 0;
static struct BitMap  bn_screen_bm_saved;
/* What the display reads: the whole buffer, with the window named by
 * RasInfo's RyOffset. Kept apart from the screen's own BitMap, whose
 * Planes[] point straight at the window so that everything drawing
 * through RastPort lands in it without knowing any of this. The two
 * say the same thing two ways, and ScrollVPort is told the documented
 * one. */
static struct BitMap  bn_disp_bm;
static struct BitMap *bn_rasinfo_bm_saved = 0;
static int window_close_requested = 0;

/* The NDK in this toolchain has no inline stubs for these four calls, so they
 * are declared as direct library-vector jumps, which is what VBCC accepts. */
static struct Screen *__OpenScreen(__reg("a6") struct IntuitionBase *,
                                   __reg("a0") struct NewScreen *) = "\tjsr\t-198(a6)";
/* OpenScreenTagList is Intuition -612. The plain OpenScreen above is
 * the 1.3 call: it takes a NewScreen whose ViewModes field is all the
 * mode there is, so the screen's display mode comes from whatever the
 * system happens to be showing. Booting the floppy straight into the
 * game, with no Workbench ever started, that failed on an A1200 -
 * reported 2026-12-15 - while the same binary run from Workbench was
 * fine. The tag call takes SA_DisplayID, so the mode is asked for by
 * name rather than inherited, and SA_ErrorCode, so a refusal says
 * why. */
static struct Screen *__OpenScreenTagList(__reg("a6") struct IntuitionBase *,
                                          __reg("a0") struct NewScreen *,
                                          __reg("a1") struct TagItem *)
    = "\tjsr\t-612(a6)";
static void __CloseScreen(__reg("a6") struct IntuitionBase *,
                          __reg("a0") struct Screen *) = "\tjsr\t-66(a6)";
static void __WaitTOF(__reg("a6") struct GfxBase *) = "\tjsr\t-270(a6)";
static void __SetRGB4(__reg("a6") struct GfxBase *, __reg("a0") struct ViewPort *,
                      __reg("d0") ULONG, __reg("d1") ULONG,
                      __reg("d2") ULONG, __reg("d3") ULONG) = "\tjsr\t-288(a6)";
/* The keyboard belongs to input.device while the system is up, so it has to
 * be read as IDCMP_RAWKEY from a window, not by polling the CIA's shift
 * register behind the OS's back. A borderless backdrop window over the
 * whole screen gives the key events and draws nothing. */
static struct Window *__OpenWindow(__reg("a6") struct IntuitionBase *,
                                   __reg("a0") struct NewWindow *) = "\tjsr\t-204(a6)";
static void __CloseWindow(__reg("a6") struct IntuitionBase *,
                          __reg("a0") struct Window *) = "\tjsr\t-72(a6)";
/* SetPointer() is Intuition vector -270, counted from the library's base
 * of -30: ClearPointer is -60, OpenScreen -198, OpenWindow -204, SetPointer
 * the 41st entry. It was -552 here, which is AddClass - a BOOPSI call that
 * did nothing for the mouse, so the system pointer stayed on screen over
 * the whole game. A one-row, 16-pixel all-zero sprite hides it without
 * disabling the mouse-port reads gameplay uses. */
static void __SetPointer(__reg("a6") struct IntuitionBase *,
                         __reg("a0") struct Window *,
                         __reg("a1") UWORD *,
                         __reg("d0") ULONG, /* height */
                         __reg("d1") ULONG, /* width */
                         __reg("d2") LONG,  /* x offset */
                         __reg("d3") LONG) = "\tjsr\t-270(a6)";

/* The scroll: the six bitplane pointers in the viewport's copper list
 * are rebuilt from RasInfo's BitMap, so moving the window is moving
 * Planes[] and calling this. graphics.library counts ScrollVPort at
 * -588; MakeScreen (-378) and RethinkDisplay (-390) are Intuition's,
 * and are needed once, when the screen's BitMap is first pointed at
 * the display buffer. */
static void __ScrollVPort(__reg("a6") struct GfxBase *,
                          __reg("a0") struct ViewPort *) = "\tjsr\t-588(a6)";
/* SetChipRev is graphics.library -888, V39 and up: the NDK's pragma
 * gives the vector as 0x378. It is the call SetPatch makes to tell the
 * library which chipset is really in the machine. Without it the
 * library keeps the answer it booted with, and a lores screen tops out
 * at five bitplanes - which is why this game, at six, could not open a
 * screen when the floppy booted straight into it. */
static ULONG __SetChipRev(__reg("a6") struct GfxBase *,
                          __reg("d0") ULONG) = "\tjsr\t-888(a6)";
static LONG __MakeScreen(__reg("a6") struct IntuitionBase *,
                         __reg("a0") struct Screen *) = "\tjsr\t-378(a6)";
static LONG __RethinkDisplay(__reg("a6") struct IntuitionBase *) =
    "\tjsr\t-390(a6)";
/* Disable()/Enable() come from <inline/exec_protos.h>, already
 * included above: the music server runs between any two instructions
 * of the main program, so changing a song has to be one step as far
 * as it is concerned. */

#define OpenScreen(ns)      __OpenScreen(IntuitionBase, (ns))
#define OpenScreenTagList(ns,tl) __OpenScreenTagList(IntuitionBase, (ns), (tl))
#define CloseScreen(s)      __CloseScreen(IntuitionBase, (s))
#define OpenWindow(nw)      __OpenWindow(IntuitionBase, (nw))
#define CloseWindow(w)      __CloseWindow(IntuitionBase, (w))
#define WaitTOF()           __WaitTOF(GfxBase)
#define SetRGB4(v,p,r,g,b)  __SetRGB4(GfxBase, (v), (p), (r), (g), (b))
#define ScrollVPort(vp)     __ScrollVPort(GfxBase, (vp))
#define SetChipRev(w)       __SetChipRev(GfxBase, (w))
#define MakeScreen(s)       __MakeScreen(IntuitionBase, (s))
#define RethinkDisplay()    __RethinkDisplay(IntuitionBase)

#define JOY1DAT  (*(volatile UWORD *)0xDFF00Cu)  /* joystick port 2 */

/* The scoreboard's own 16 rows, one plane after another. */
#define BN_HUD_STRIP_BYTES ((ULONG)BN_HUD_HEIGHT * (ULONG)BN_SCREEN_BPR)

/* The scoreboard strip and the page are read and written by the CPU
 * alone, so they want Fast RAM. MEMF_PUBLIC does not ask for it - it
 * only says the memory may be shared - and on 2026-12-14 both were
 * coming out of Chip on the A1200: the strip's copy ran at 258 bytes a
 * raster line against the ring copy's 1 015, and rebuilding the strip
 * cost 308 lines, as much as drawing the scoreboard straight into the
 * screen used to. A machine with no Fast RAM at all gets what it has. */
static APTR alloc_fast(ULONG bytes)
{
    APTR p = AllocMem(bytes, MEMF_FAST | MEMF_CLEAR);
    if (!p) p = AllocMem(bytes, MEMF_PUBLIC | MEMF_CLEAR);
    return p;
}



/* THE MUSIC, FIFTY TIMES A SECOND, WHATEVER THE FRAME IS DOING.
 *
 * It used to be ticked once per bn_frontend_present(), so a frame
 * that ran past its field - 34,6% of them on 2026-12-14 - played the
 * music at 25 Hz for that frame. The score dragged, and that is what
 * was heard first.
 *
 * This is also what the original does. The comment in menu_frame()
 * had said so for versions: on the MSX the music is driven by the
 * interrupt and plays through anything the main program is doing.
 *
 * bn_music_tick() walks tables and bn_audio_music() writes Paula's
 * registers. Neither calls the system, allocates or waits, which is
 * what an interrupt server may not do. */

/* RETURNS ZERO, AND THE WHOLE METER DEPENDS ON IT.
 *
 * This went in at priority -50 in v0.53, ahead of the field counter
 * at -60, and it was declared void: it returned with whatever its
 * last expression had left in d0. Non-zero cuts exec's server chain,
 * so on those fields the counter below never ran. In v0.53 and v0.54
 * the tail of this function happened to leave zero often enough that
 * nobody noticed. v0.55 added the beam arithmetic below, the tail
 * changed, and the counter collapsed to 166 of 3477 fields on the
 * A1200 and 5 of 6460 on the 030 - taking every frame time in the
 * summary down with it, all of them reading 0,0.
 *
 * It was luck from the day it was written, and the luck ran out in
 * the one version whose whole purpose was to measure. */
static LONG __saveds bn_music_server(__reg("a1") BN_Frontend *fe)
{
    if (!fe || !fe->music_live) return 0l;
    bn_music_tick(&fe->music);
    bn_audio_music(&fe->audio, &fe->music);
    return 0l;   /* the rest of the chain still runs */
}


#define CIAA_PRA (*(volatile UBYTE *)0xBFE001u)  /* bit 6 LMB, bit 7 port-2 fire */

/* Most of the original's sprite colours are already in the map palette, so
 * they cost no pen at all; only the ones that are not get one of the pens
 * above the map's 59. Keeping them in one place makes the budget visible. */
static uint8_t take_pen(BN_Frontend *fe, uint16_t rgb4, uint8_t *next)
{
    int pen = bn39_pen_for_rgb4(&fe->renderer, rgb4);
    if (pen >= 0) return (uint8_t)pen;
    return (*next)++;
}

static int resolve_pens(BN_Frontend *fe)
{
    uint8_t next;
    int black, border;

    /* Before anything else takes a pen: the hardware sprites read a
     * fixed set of them, so the background's three colours are moved
     * onto those pens - once for each of the two sprite pairs. The
     * palette grows by the three duplicates and nothing on screen
     * changes colour. If the map gives no background, the sprites
     * stay off and this is skipped. */
    if (bn_bgsprite_mode) {
        uint8_t colors[BN_BGSPR_PEN_COUNT];
        if (bn_bgsprite_colors(fe->page, colors)) {
            if (!bn39_reserve_pens(&fe->renderer, colors,
                                   bn_bgsprite_pens, BN_BGSPR_PEN_COUNT)) {
                puts("bg: off (no room in the palette for the sprite pens)");
                fflush(stdout);
                bn_bgsprite_mode = 0u;
            }
        } else {
            puts("bg: off (the background pattern was not found)");
            fflush(stdout);
            bn_bgsprite_mode = 0u;
        }
    }
    next = fe->renderer.color_count;

    black  = bn39_pen_for_rgb4(&fe->renderer, 0x000u);
    border = bn39_pen_for_color(&fe->renderer, BN39_BORDER_COLOR);
    if (black < 0 || border < 0) {
        fe->error = "black or the border colour is missing from the palette";
        return 0;
    }
    fe->pen_black  = (uint8_t)black;
    fe->pen_border = (uint8_t)border;

    fe->pen_paddle_back  = take_pen(fe, 0x00Fu, &next); /* sprite colour  9 */
    fe->pen_paddle_front = take_pen(fe, 0x0FFu, &next); /* sprite colour 13 */
    fe->pen_ball_front   = take_pen(fe, 0xF00u, &next); /* sprite colour 10 */
    fe->pen_ball_back    = take_pen(fe, 0xFF0u, &next); /* sprite colour 14 */
    fe->pen_hud_white    = take_pen(fe, 0xFFFu, &next); /* sprite colour 15 */
    fe->pen_bonus[0]     = fe->pen_ball_front;          /* red    */
    fe->pen_bonus[1]     = take_pen(fe, 0x0F0u, &next); /* green, colour 12 */
    fe->pen_bonus[2]     = fe->pen_paddle_back;         /* blue   */
    fe->pen_bonus[3]     = fe->pen_ball_back;           /* yellow */

    if (next > 64u) {
        fe->error = "out of pens for the original sprite colours";
        return 0;
    }
    fe->pen_count = next;
    return 1;
}

static void apply_palette(BN_Frontend *fe)
{
    struct ViewPort *vp = &fe->screen->ViewPort;
    UBYTE i;
    UWORD c;

    for (i = 0; i < fe->renderer.color_count; ++i) {
        c = fe->renderer.palette_rgb12[i];
        SetRGB4(vp, i, (c >> 8) & 15, (c >> 4) & 15, c & 15);
    }
    /* PEN 0 IS THE BORDER COLOUR, NOT BLACK, WHENEVER THE COPPER IS UP.
     *
     * What shows above and below the picture is COLOR00, and the
     * system loads COLOR00 from this ColorMap at the top of the frame,
     * before the picture starts - so leaving black here paints the top
     * band black no matter what the Copper does later. The band is the
     * register's resting value; black is the exception, and the
     * Copper writes it for the 212 lines of the picture and takes it
     * away again at the foot. See bn_bgsprite_hw.h.
     *
     * Without the Copper (`Breaker nobg`) there is nothing to write
     * black back, so pen 0 stays what the map palette made it. */
    if (fe->bgspr.on) {
        c = fe->renderer.palette_rgb12[fe->pen_border];
        SetRGB4(vp, 0, (c >> 8) & 15, (c >> 4) & 15, c & 15);
    }

    /* Only the sprite colours the map palette did not already have. */
    SetRGB4(vp, fe->pen_ball_front, 15,  0,  0); /* colour 10, #F00 */
    SetRGB4(vp, fe->pen_bonus[1],    0, 15,  0); /* colour 12, #0F0 */
}

/* The whole window straight from the ring: what a menu screen wants. */
/* COR_BORDA fills everything around the picture. The original is 256 pixels
 * wide and this screen is 320, so the 32 pixels each side are exactly what
 * the MSX showed as border: a flat area of the border colour, with no black
 * gap and no rule between it and the stage. BN_FIELD_X 32 puts the picture
 * at bytes 4..35 of the 40-byte row, so the margins are bytes 0..3 and
 * 36..39. */
static void fill_margins(UBYTE *line, UBYTE fill)
{
    line[0] = fill; line[1] = fill; line[2] = fill; line[3] = fill;
    line[36] = fill; line[37] = fill; line[38] = fill; line[39] = fill;
}

/* The margins go into the ring, once, and stay there: the line renderer
 * only clears the 256 pixels of the stage, so nothing wipes them again.
 * They used to be written into the screen after every copy - 8 bytes on
 * each of 192 rows in six planes, 9 216 byte writes a frame - and that
 * also made the screen impossible to repair from the ring alone. */
static void fill_ring_margins(BN_Frontend *fe)
{
    UBYTE p;
    UWORD row;
    for (p = 0; p < BN38_PLANES; ++p) {
        UBYTE fill = ((fe->pen_border & (UBYTE)(1u << p)) != 0u) ? 0xFFu : 0x00u;
        for (row = 0; row < BN_RING_ROWS; ++row)
            fill_margins(fe->plane[p] + (ULONG)row * BN_SCREEN_BPR, fill);
    }
}

/* COR_BORDA's one-pixel rules along the top and the bottom of the
 * playfield. They belong to the screen and not to the ring, because
 * they stay at the same two rows while the stage slides past them. The
 * lower paddle reaches row 191, so a frame that repaired the screen
 * under the sprites has to put the bottom rule back. */
/* Every row of the display buffer, not just the 212 under the window:
 * the window walks over all of them, and a row it reaches for the
 * first time has to have its margins already. The field copy carries
 * them too, out of the ring. */
static void fill_screen_margins(BN_Frontend *fe)
{
    UBYTE b, p;
    UWORD y;
    for (b = 0; b < BN_DISP_PAGES; ++b)
        for (p = 0; p < BN38_PLANES; ++p) {
            UBYTE *dst = fe->disp[b][p];
            UBYTE fill =
                ((fe->pen_border & (UBYTE)(1u << p)) != 0u) ? 0xFFu : 0x00u;
            for (y = 0; y < BN_DISP_ROWS; ++y)
                fill_margins(dst + (ULONG)y * BN_SCREEN_BPR, fill);
        }
}

/* Where the 212 visible rows start inside the buffer. The screen's
 * BitMap carries this in its Planes[], so every writer in this file
 * goes on using RastPort.BitMap->Planes[] and lands in the window. */
static void set_window_planes(BN_Frontend *fe)
{
    struct BitMap *bm = fe->screen->RastPort.BitMap;
    ULONG at = (ULONG)fe->disp_origin * (ULONG)BN_SCREEN_BPR;
    UBYTE p;
    for (p = 0; p < BN38_PLANES; ++p) {
        /* What this file draws through: the window, in the buffer
         * being drawn. */
        bm->Planes[p] = (PLANEPTR)(fe->disp[fe->back][p] + at);
        /* What the display reads: the same buffer, with the window
         * named by RyOffset. */
        bn_disp_bm.Planes[p] = (PLANEPTR)fe->disp[fe->back][p];
    }
    fe->screen->ViewPort.RasInfo->RyOffset = (WORD)fe->disp_origin;
}

/* And this is the scroll: the copper list's bitplane pointers rebuilt
 * from them. It takes effect at the next vertical blank, which is why
 * it is called at the very end of a frame - everything the frame draws
 * is already in the new window by then, and a rebase, which fills a
 * window nowhere near the one on screen, is invisible until it is
 * whole. */
static void show_window(BN_Frontend *fe)
{
    ScrollVPort(&fe->screen->ViewPort);
}

static void paint_rules(BN_Frontend *fe)
{
    UBYTE p;
    for (p = 0; p < BN38_PLANES; ++p) {
        UBYTE *dst = (UBYTE *)fe->screen->RastPort.BitMap->Planes[p];
        UBYTE fill = ((fe->pen_border & (UBYTE)(1u << p)) != 0u) ? 0xFFu : 0x00u;
        memset(dst + 4, (int)fill, 32u);
        memset(dst + (ULONG)(BN39_FIELD_LINES - 1u) * BN_SCREEN_BPR + 4,
               (int)fill, 32u);
    }
}

/* Rows `top` to `top + count - 1` of one plane, in as few copies as the
 * ring allows. The window runs off the end of the ring at most once, so
 * this is one CopyMem or two - where it used to be one per row.
 *
 * The per row version measured 999,7 of the 1 265 lines of the frame on
 * a 14 MHz 020, and the 50 880 bytes it moves cannot account for that
 * on their own: 1 152 library calls a frame can. */
static void copy_rows(BN_Frontend *fe, UBYTE plane, UBYTE *dst, UWORD count)
{
    UWORD y = 0;
    while (y < count) {
        UWORD run = bn38_ring_run(&fe->ring, y, (UWORD)(count - y));
        if (run == 0u) break;          /* a ring that is not set up */
        CopyMem((APTR)bn38_ring_row(&fe->ring, plane, y),
                (APTR)(dst + (ULONG)y * BN_SCREEN_BPR),
                (LONG)run * (LONG)BN_SCREEN_BPR);
        y = (UWORD)(y + run);
    }
}

static void blit_full(BN_Frontend *fe)
{
    UBYTE p;

    /* The margins come along in the copy now: they live in the ring. */
    for (p = 0; p < BN38_PLANES; ++p)
        copy_rows(fe, p, (UBYTE *)fe->screen->RastPort.BitMap->Planes[p],
                  BN_SCREEN_H);
    /* Whatever a menu screen draws over this, the game's own picture is
     * gone from the screen: the next frame of play copies in full. */
    fe->scene_dirty = BN_SCENE_ALL;
    fe->hud_on_screen = 0u;
}

/* The stage fills the top BN39_FIELD_LINES; below it comes the plain band in
 * the border colour, where the scoreboard lives. The original COR_BORDA
 * colour also outlines the complete 256x192 playfield: two vertical edges
 * in the side margins and one-pixel top/bottom rules. */
/* The field out of the ring, by the Blitter, in as few blits as the
 * ring's wrap allows: two per plane at worst, twelve for the field.
 * Whole 40-byte rows, so the rows of a run are contiguous on both sides
 * and one blit covers all of them.
 *
 * Measured 2026-12-14: the CPU doing this with CopyMem costs 357 of the
 * 313 lines of a field, the Blitter 321. Ten per cent, where I had
 * estimated sixty-four. The estimate calibrated the free bus slots
 * against the CPU's own throughput and came out far too generous: the
 * bus is the wall, and the Blitter does not get through it much better
 * than the 020 does.
 *
 * It copied only the 32 bytes of the stage at first, stepping over the
 * margins with a modulo, which is another fifth of the traffic. That
 * was wrong: an object at the right-hand edge of the field writes a
 * two-word window at bytes 34..37, two bytes of it in the margin, and
 * only the full copy ever cleaned that up. Narrowing the copy left the
 * debris on the screen for good. The margins come along again.
 *
 * Returns 0 if the Blitter was not available, leaving the field
 * untouched for the caller to copy the slow way. */
static int blit_field_rows(BN_Frontend *fe, UWORD top, UWORD count)
{
    UBYTE p;
    int ok = 1;

    if (count == 0u) return 1;
    bn_sprite_blit_begin(&fe->sprite_blit);
    for (p = 0; p < BN38_PLANES && ok; ++p) {
        UBYTE *dst = (UBYTE *)fe->screen->RastPort.BitMap->Planes[p];
        UWORD y = top;
        UWORD end = (UWORD)(top + count);
        while (y < end) {
            UWORD run = bn38_ring_run(&fe->ring, y, (UWORD)(end - y));
            const UBYTE *src;
            if (run == 0u) { ok = 0; break; }
            src = bn38_ring_row(&fe->ring, p, y);
            if (!src) { ok = 0; break; }
            if (!bn_sprite_blit_rect(&fe->sprite_blit,
                                     src, 0u,
                                     dst + (ULONG)y * BN_SCREEN_BPR, 0u,
                                     (UWORD)(BN_SCREEN_BPR / 2u), run)) {
                ok = 0;
                break;
            }
            y = (UWORD)(y + run);
        }
    }
    /* Waits for the last blit before giving the Blitter back, so the
     * CPU writes that follow cannot race it. */
    bn_sprite_blit_end(&fe->sprite_blit);

    if (!ok) {
        /* No Blitter, or a ring that would not address: the CPU does
         * the same rows, which is slower and always right. */
        for (p = 0; p < BN38_PLANES; ++p) {
            UBYTE *dst = (UBYTE *)fe->screen->RastPort.BitMap->Planes[p];
            UWORD y = top;
            UWORD end = (UWORD)(top + count);
            while (y < end) {
                UWORD run = bn38_ring_run(&fe->ring, y, (UWORD)(end - y));
                UBYTE *src;
                if (run == 0u) break;
                src = bn38_ring_row(&fe->ring, p, y);
                if (!src) break;
                CopyMem((APTR)src, (APTR)(dst + (ULONG)y * BN_SCREEN_BPR),
                        (LONG)run * (LONG)BN_SCREEN_BPR);
                y = (UWORD)(y + run);
            }
        }
    }
    return 1;
}

static void blit_ring(BN_Frontend *fe)
{
    UBYTE p;

    (void)blit_field_rows(fe, 0u, (UWORD)BN39_FIELD_LINES);
    for (p = 0; p < BN38_PLANES; ++p) {
        UBYTE *dst = (UBYTE *)fe->screen->RastPort.BitMap->Planes[p];
        UBYTE fill = ((fe->pen_border & (UBYTE)(1u << p)) != 0u) ? 0xFFu : 0x00u;
        /* The band under the stage is whole rows of one colour and they
         * are consecutive on the screen, so it is one memset per plane
         * and not one per row. */
        memset(dst + (ULONG)BN39_FIELD_LINES * BN_SCREEN_BPR, (int)fill,
               (size_t)(BN_SCREEN_H - BN39_FIELD_LINES) * BN_SCREEN_BPR);
    }
    /* AGA bitplanes encode a pen as one bit per plane, so a rule in
     * COR_BORDA means setting this plane's bit along it and clearing it
     * where the colour has none. Testing the bit first and only writing
     * when it was set left the other planes showing the picture, which
     * is not the border colour at all. */
    paint_rules(fe);
}

/* PAL lores, which is what this game is drawn for: 320 by 212 in six
 * bitplanes. Asking for it by name is the whole point of the tag call.
 */
#define BN_SCREEN_MODE 0x00021000UL

/* The Intuition error codes SA_ErrorCode reports, in order from 1:
 * no monitor, no chips, no memory, no chip memory, public name not
 * unique, unknown mode, too deep, attach failed, not available. */
static const char * const bn_screen_errors[] = {
    "no error given", "no monitor", "no chips", "out of memory",
    "out of Chip RAM", "public name not unique", "unknown display mode",
    "too many bitplanes", "attach failed", "mode not available"
};

static char bn_screen_error_text[120];

static struct Screen *open_game_screen(BN_Frontend *fe, struct NewScreen *ns)
{
    struct TagItem tags[8];
    struct Screen *screen;
    ULONG err[2];
    int attempt;

    /* SetPatch is what normally tells graphics.library which chipset is
     * really there. Booting straight into the game there is no
     * SetPatch, the library keeps the conservative answer it came up
     * with, and Intuition refuses six bitplanes in lores with
     * OSERR_TOODEEP - which is exactly what an A1200 reported on
     * 2026-12-15, code 7 by both paths, with 1,6 MB of Chip free. So
     * make the same call SetPatch makes, where it exists. */
    fe->chip_rev_before = (uint8_t)GfxBase->ChipRevBits0;
    if (GfxBase->LibNode.lib_Version >= 39u)
        (void)SetChipRev((ULONG)SETCHIPREV_BEST);
    fe->chip_rev_after = (uint8_t)GfxBase->ChipRevBits0;

    err[0] = 0;
    err[1] = 0;
    /* Pass 0 names the display mode; pass 1 lets Intuition pick one, in
     * case this Kickstart does not know the id. */
    for (attempt = 0; attempt < 2; ++attempt) {
        int t = 0;
        tags[t].ti_Tag = SA_Width;      tags[t].ti_Data = BN_SCREEN_W;     ++t;
        tags[t].ti_Tag = SA_Height;     tags[t].ti_Data = BN_SCREEN_H;     ++t;
        tags[t].ti_Tag = SA_Depth;      tags[t].ti_Data = BN_SCREEN_DEPTH; ++t;
        tags[t].ti_Tag = SA_Type;       tags[t].ti_Data = CUSTOMSCREEN;    ++t;
        tags[t].ti_Tag = SA_Title;
        tags[t].ti_Data = (ULONG)"Breaker Native";                         ++t;
        tags[t].ti_Tag = SA_ErrorCode;
        tags[t].ti_Data = (ULONG)&err[attempt];                            ++t;
        if (attempt == 0) {
            tags[t].ti_Tag = SA_DisplayID;
            tags[t].ti_Data = BN_SCREEN_MODE;                              ++t;
        }
        tags[t].ti_Tag = TAG_DONE;      tags[t].ti_Data = 0;

        screen = OpenScreenTagList(0, tags);
        if (screen) {
            fe->screen_path = (uint8_t)(attempt + 1);
            return screen;
        }
    }

    /* Last resort: the 1.3 call the game used up to v0.66. If this is
     * the one that works, the tag call is being refused for a reason
     * the codes above will name. */
    screen = OpenScreen(ns);
    if (screen) {
        fe->screen_path = 3u;
        return screen;
    }

    {
        ULONG c0 = err[0] < 10ul ? err[0] : 0ul;
        ULONG c1 = err[1] < 10ul ? err[1] : 0ul;
        sprintf(bn_screen_error_text,
                "no screen: %lu by %lu deep %lu; by id %lu (%s), "
                "any id %lu (%s); chiprev %lu->%lu, gfx v%lu; "
                "chip %lu, largest %lu",
                (unsigned long)BN_SCREEN_W, (unsigned long)BN_SCREEN_H,
                (unsigned long)BN_SCREEN_DEPTH,
                (unsigned long)err[0], bn_screen_errors[c0],
                (unsigned long)err[1], bn_screen_errors[c1],
                (unsigned long)fe->chip_rev_before,
                (unsigned long)fe->chip_rev_after,
                (unsigned long)GfxBase->LibNode.lib_Version,
                (unsigned long)AvailMem(MEMF_CHIP),
                (unsigned long)AvailMem(MEMF_CHIP | MEMF_LARGEST));
        fe->error = bn_screen_error_text;
    }
    return 0;
}

int bn_frontend_open(BN_Frontend *fe)
{
    struct NewScreen ns;
    UBYTE i;

    memset(fe, 0, sizeof(*fe));

    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 0);
    GfxBase = (struct GfxBase *)OpenLibrary("graphics.library", 0);
    if (!IntuitionBase || !GfxBase) {
        fe->error = "intuition.library / graphics.library not available";
        return 0;
    }

    fe->page = (UBYTE *)alloc_fast(BN39_PAGE_BYTES);
    if (!fe->page) {
        fe->error = "out of memory for the 64 KiB map page";
        return 0;
    }
    fe->hud_strip =
        (UBYTE *)alloc_fast((ULONG)BN38_PLANES * BN_HUD_STRIP_BYTES);
    if (!fe->hud_strip) {
        fe->error = "out of memory for the scoreboard strip";
        return 0;
    }
    if (!bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, fe->page, BN39_PAGE_BYTES)) {
        fe->error = "could not rebuild the original SCREEN 8 page";
        return 0;
    }
    if (!bn39_palette_init(&fe->renderer, fe->page)) {
        fe->error = "could not derive the original palette";
        return 0;
    }
    if (!resolve_pens(fe)) return 0;

    /* Not fatal: without the Chip RAM table every sprite falls back to
     * bn_sprite_draw() and the game is only slower. */
    (void)bn_sprite_blit_open(&fe->sprite_blit, GfxBase, fe->page);


    for (i = 0; i < BN38_PLANES; ++i) {
        fe->plane[i] = (UBYTE *)AllocMem(BN_RING_BYTES, MEMF_CHIP | MEMF_CLEAR);
        if (!fe->plane[i]) {
            fe->error = "out of Chip RAM for the six bitplanes";
            return 0;
        }
    }
    /* The two buffers the display reads. Chip RAM like the ring, and
     * far larger: 724 rows each against the ring's 272. */
    {
        UBYTE b;
        for (b = 0; b < BN_DISP_PAGES; ++b)
            for (i = 0; i < BN38_PLANES; ++i) {
                fe->disp[b][i] =
                    (UBYTE *)AllocMem(BN_DISP_BYTES, MEMF_CHIP | MEMF_CLEAR);
                if (!fe->disp[b][i]) {
                    fe->error = "out of Chip RAM for the display buffers";
                    return 0;
                }
            }
    }
    /* The window starts at the bottom of the buffers and walks up. */
    fe->disp_origin = (uint16_t)(BN_DISP_ROWS - BN_SCREEN_H);
    fe->back = 0u;
    fill_screen_margins(fe);
    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS)) {
        fe->error = "scroll ring initialisation failed";
        return 0;
    }
    if (!bn_frontend_reset_scene(fe)) {
        fe->error = "scroll pipeline initialisation failed";
        return 0;
    }
    /* After the planes exist, and once only. */
    fill_ring_margins(fe);
    fe->scene_dirty = BN_SCENE_ALL;

    ns.LeftEdge = 0;
    ns.TopEdge = 0;
    ns.Width = BN_SCREEN_W;
    ns.Height = BN_SCREEN_H;
    ns.Depth = BN_SCREEN_DEPTH;
    ns.DetailPen = 0;
    ns.BlockPen = 1;
    ns.ViewModes = 0;
    ns.Type = CUSTOMSCREEN;
    ns.Font = 0;
    ns.DefaultTitle = (UBYTE *)"Breaker Native";
    ns.Gadgets = 0;
    ns.CustomBitMap = 0;

    fe->screen = open_game_screen(fe, &ns);
    if (!fe->screen) return 0;

    /* The screen stops owning its picture here. Its BitMap keeps its
     * shape - 320 by 212, six planes - but its Planes[] point into the
     * display buffer, at the window, and move with it. The planes
     * Intuition allocated stay allocated and untouched; the struct goes
     * back the way it was before CloseScreen, which is what frees
     * them. */
    bn_screen_bm = fe->screen->RastPort.BitMap;
    if (!bn_screen_bm) {
        fe->error = "the screen has no BitMap";
        return 0;
    }
    bn_screen_bm_saved = *bn_screen_bm;
    bn_rasinfo_bm_saved = fe->screen->ViewPort.RasInfo->BitMap;

    bn_disp_bm.BytesPerRow = (UWORD)BN_SCREEN_BPR;
    bn_disp_bm.Rows        = (UWORD)BN_DISP_ROWS;
    bn_disp_bm.Flags       = 0;
    bn_disp_bm.Depth       = (UBYTE)BN_SCREEN_DEPTH;
    bn_disp_bm.pad         = 0;
    for (i = 0; i < 8u; ++i) bn_disp_bm.Planes[i] = 0;
    for (i = 0; i < BN38_PLANES; ++i)
        bn_disp_bm.Planes[i] = (PLANEPTR)fe->disp[fe->back][i];

    fe->screen->ViewPort.RasInfo->BitMap = &bn_disp_bm;
    fe->screen->ViewPort.RasInfo->RxOffset = 0;
    set_window_planes(fe);
    MakeScreen(fe->screen);
    RethinkDisplay();

    /* The background moves to the sprites: the hole in the bitplanes
     * first, so nothing is ever drawn on top of them, and the sprites
     * after, because they need the ViewPort the screen has just been
     * given. If either refuses, the game simply keeps the background it
     * always had - this is an addition, not a dependency. */
    /* The band of border colour above and below the picture, which the
     * MSX gets for free from COR_BORDA and the port has to ask the
     * Copper for. See bn_bgsprite_hw.h. Pen 0 is what COLOR00 holds
     * inside the picture, whatever colour the map palette gave it. */
    bn_bgsprite_color0_in  = fe->renderer.palette_rgb12[0];
    bn_bgsprite_color0_out = fe->renderer.palette_rgb12[fe->pen_border];
    bn_bgsprite_last_line  = (uint16_t)BN_SCREEN_H;

    if (bn39_set_bg_transparent(&fe->renderer, fe->page, 0u, 1u)) {
        if (!bn_bgsprite_hw_open(&fe->bgspr, &fe->screen->ViewPort,
                                 fe->page, &fe->renderer, GfxBase)) {
            fe->renderer.bg_transparent = 0u;
        } else {
            /* Pen 0 only becomes the border colour once the Copper is
             * up to write black back over the picture. */
            apply_palette(fe);
            RethinkDisplay();
        }
    }

    {
        struct NewWindow nw;
        nw.LeftEdge = 0;
        nw.TopEdge = 0;
        nw.Width = BN_SCREEN_W;
        nw.Height = BN_SCREEN_H;
        nw.DetailPen = 0;
        nw.BlockPen = 1;
        nw.IDCMPFlags = IDCMP_RAWKEY | IDCMP_CLOSEWINDOW | IDCMP_ACTIVEWINDOW;
        nw.Flags = WFLG_BACKDROP | WFLG_BORDERLESS | WFLG_NOCAREREFRESH |
                   WFLG_ACTIVATE | WFLG_RMBTRAP;
        nw.FirstGadget = 0;
        nw.CheckMark = 0;
        nw.Title = 0;
        nw.Screen = fe->screen;
        nw.BitMap = 0;
        nw.MinWidth = 0; nw.MinHeight = 0;
        nw.MaxWidth = 0; nw.MaxHeight = 0;
        nw.Type = CUSTOMSCREEN;
        fe->window = OpenWindow(&nw);
        if (!fe->window) {
            fe->error = "OpenWindow failed";
            return 0;
        }
        /* SetPointer's sprite data is fetched by the custom-chip sprite DMA:
         * it MUST reside in Chip RAM. A static C array can land in Fast RAM,
         * in which case Intuition silently keeps displaying the old pointer. */
        fe->blank_pointer = (uint16_t *)AllocMem(12u, MEMF_CHIP | MEMF_CLEAR);
        if (!fe->blank_pointer) {
            fe->error = "blank pointer Chip RAM allocation failed";
            return 0;
        }
        /* Intuition's sprite data starts with the two control words, then
         * the two image words for the requested row, and finally the
         * two-word terminator. The previous four-word allocation omitted
         * the control-word pair, so Intuition was not given a valid sprite
         * stream and retained the default mouse pointer. All six words are
         * zero: a valid one-row sprite with no opaque pixels. */
        fe->blank_pointer[0] = 0u;
        fe->blank_pointer[1] = 0u;
        fe->blank_pointer[2] = 0u;
        fe->blank_pointer[3] = 0u;
        fe->blank_pointer[4] = 0u;
        fe->blank_pointer[5] = 0u;
        __SetPointer(IntuitionBase, fe->window, (UWORD *)fe->blank_pointer,
                     1u, 16u, 0, 0);
    }

    apply_palette(fe);

    /* Sound is not worth failing the whole game for. */
    bn_music_init(&fe->music);
    (void)bn_audio_open(&fe->audio);

    /* And only now, with a song in place and Paula open, does the
     * vertical blank start playing it. */
    fe->music_server.is_Node.ln_Type = NT_INTERRUPT;
    fe->music_server.is_Node.ln_Pri = -50;
    fe->music_server.is_Node.ln_Name = (char *)"breaker music";
    fe->music_server.is_Data = (APTR)fe;
    fe->music_server.is_Code = (void (*)())bn_music_server;
    fe->music_live = 1u;
    AddIntServer(INTB_VERTB, &fe->music_server);
    fe->music_server_on = 1u;
    return 1;
}

void bn_frontend_close(BN_Frontend *fe)
{
    UBYTE i;

    /* The server first, and the flag before the server: nothing may
     * be ticking the music while Paula is being closed. */
    fe->music_live = 0u;
    if (fe->music_server_on) {
        RemIntServer(INTB_VERTB, &fe->music_server);
        fe->music_server_on = 0u;
    }
    bn_audio_close(&fe->audio);
    /* The window sits on the screen, so it goes first. */
    if (fe->window) { CloseWindow(fe->window); fe->window = 0; }
    if (fe->blank_pointer) {
        FreeMem(fe->blank_pointer, 12u);
        fe->blank_pointer = 0;
    }
    bn_bgsprite_hw_close(&fe->bgspr);
    RethinkDisplay();
    bn_sprite_blit_close(&fe->sprite_blit);
    /* Hand the screen its own planes back before it is closed, or
     * CloseScreen frees the display buffer and leaks Intuition's. */
    if (fe->screen && bn_screen_bm) {
        *bn_screen_bm = bn_screen_bm_saved;
        fe->screen->ViewPort.RasInfo->BitMap =
            bn_rasinfo_bm_saved ? bn_rasinfo_bm_saved : bn_screen_bm;
        fe->screen->ViewPort.RasInfo->RyOffset = 0;
        MakeScreen(fe->screen);
        RethinkDisplay();
    }
    bn_screen_bm = 0;
    bn_rasinfo_bm_saved = 0;
    if (fe->screen) { CloseScreen(fe->screen); fe->screen = 0; }
    for (i = 0; i < BN38_PLANES; ++i) {
        if (fe->plane[i]) { FreeMem(fe->plane[i], BN_RING_BYTES); fe->plane[i] = 0; }
        {
            UBYTE b;
            for (b = 0; b < BN_DISP_PAGES; ++b)
                if (fe->disp[b][i]) {
                    FreeMem(fe->disp[b][i], BN_DISP_BYTES);
                    fe->disp[b][i] = 0;
                }
        }
    }
    if (fe->page) { FreeMem(fe->page, BN39_PAGE_BYTES); fe->page = 0; }
    if (fe->hud_strip) {
        FreeMem(fe->hud_strip, (ULONG)BN38_PLANES * BN_HUD_STRIP_BYTES);
        fe->hud_strip = 0;
        fe->hud_valid = 0u;
    }
    if (GfxBase) { CloseLibrary((struct Library *)GfxBase); GfxBase = 0; }
    if (IntuitionBase) { CloseLibrary((struct Library *)IntuitionBase); IntuitionBase = 0; }
}

void bn_frontend_read_input(BN_GameInput *in)
{
    uint16_t raw = (uint16_t)JOY1DAT;

    in->dx = 0;
    in->dy = 0;
    in->dx2 = 0;
    in->launch = 0;
    in->pause = 0;

    bn_decode_joy1dat(raw, &in->dx, &in->dy);

    /* One-player mode mirrors horizontal movement to the lower paddle,
     * as the original JOGO_LACO does. */
    in->dx2 = in->dx;

    if ((CIAA_PRA & 0x80u) == 0u) in->launch = 1u;
}

int bn_frontend_quit_requested(void)
{
    /* CIAA PRA bit 6 is the port-1 fire line (often the left mouse button),
     * never a quit signal. Only an Intuition close request may set this. */
    return window_close_requested;
}

int bn_frontend_reset_scene_at(BN_Frontend *fe, uint16_t nivel_vram)
{
    /* DESENHA_FASE redraws the 32 visible lines from NIVEL_VRAM - 8; the ring
     * phase goes back to its origin and the game core restarts at SCROLL_Y #FF,
     * which bn48_progression_frame() re-syncs on its first frame. */
    uint16_t top = (uint16_t)((nivel_vram - 8u) & BN39_MAP_LINE_MASK);
    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS))
        return 0;
    if (!bn40_pipeline_init(&fe->pipeline, &fe->renderer, fe->page, &fe->ring,
                            top))
        return 0;
    /* Every row of the ring was just redrawn, in both buffers. */
    {
        UBYTE b;
        fe->scene_dirty = BN_SCENE_ALL;
        for (b = 0; b < BN_DISP_PAGES; ++b) {
            fe->buf_origin[b] = fe->ring.origin_row;
            fe->dirty_rows[b] = 0u;
        }
    }
    fe->last_origin = fe->ring.origin_row;
    return 1;
}

int bn_frontend_reset_scene(BN_Frontend *fe)
{
    return bn_frontend_reset_scene_at(fe, BN_GAME_START_LINE);
}

/* The level MOSTRA_PLACAR shows follows the live position in the stage: the
 * top of the viewport is NIVEL_VRAM - 8, and NIVEL_VRAM climbs from #1F18
 * towards 0 as the stage scrolls past. One level is 64 map lines. */
static uint8_t current_level(const BN_Frontend *fe)
{
    uint16_t nivel_vram = (uint16_t)((fe->pipeline.source_map_line + 8u) &
                                     BN39_MAP_LINE_MASK);
    return bn_hud_level_for_map_line(nivel_vram);
}

static void hud_target(BN_Frontend *fe, BN_PlanarTarget *target)
{
    UBYTE i;
    for (i = 0; i < BN38_PLANES; ++i)
        target->plane[i] = (UBYTE *)fe->screen->RastPort.BitMap->Planes[i];
    target->row_bytes = BN_SCREEN_BPR;
    target->rows = BN_SCREEN_H;
}

static void hud_strip_target(BN_Frontend *fe, BN_PlanarTarget *target)
{
    UBYTE i;
    for (i = 0; i < BN38_PLANES; ++i)
        target->plane[i] = fe->hud_strip + (ULONG)i * BN_HUD_STRIP_BYTES;
    target->row_bytes = BN_SCREEN_BPR;
    target->rows = BN_HUD_HEIGHT;
}

/* Does the strip still show what the game says? The scoreboard holds the
 * level, the score, the lives and the four bonus ovals, and sits on the
 * border colour; nothing else of it can change. */
static int hud_strip_current(const BN_Frontend *fe, const BN_GameState *game,
                             int show_score)
{
    UBYTE i;

    if (!fe->hud_valid) return 0;
    if (fe->hud_level != current_level(fe)) return 0;
    if (fe->hud_score != game->score) return 0;
    if (fe->hud_lives != game->lives) return 0;
    if (fe->hud_show_score != (uint8_t)(show_score != 0)) return 0;
    if (fe->hud_border != fe->pen_border) return 0;
    for (i = 0; i < BN_BONUS_COUNT; ++i)
        if (fe->hud_bonus[i] != bn_game_bonus_lit(game, i)) return 0;
    return 1;
}

/* Draw the band exactly as the screen would have it: the border fill that
 * blit_ring puts under the scoreboard, and the scoreboard over it. The
 * glyphs mask themselves, so fill-then-draw here is the same picture as
 * fill-then-draw there. */
static void hud_strip_build(BN_Frontend *fe, const BN_GameState *game,
                            int show_score)
{
    BN_PlanarTarget strip;
    BN_HudPens pens;
    UBYTE i;

    hud_strip_target(fe, &strip);
    for (i = 0; i < BN38_PLANES; ++i) {
        UBYTE fill = ((fe->pen_border & (UBYTE)(1u << i)) != 0u) ? 0xFFu : 0x00u;
        memset(strip.plane[i], (int)fill, (size_t)BN_HUD_STRIP_BYTES);
    }

    pens.top_upper = fe->pen_ball_back;   /* colour 14 */
    pens.top_lower = fe->pen_hud_white;
    /* Colour 0, as the VDP colour table for slots 8-15 gives it and as
     * MOSTRA_PLACAR's comment says. It reads now: the band behind it is
     * the border colour #49, not the stage. */
    pens.bottom = fe->pen_black;
    for (i = 0; i < BN_BONUS_COUNT; ++i) pens.bonus[i] = fe->pen_bonus[i];

    (void)bn_hud_draw_at(&strip, fe->page, game, current_level(fe), &pens, 0);
    if (!show_score) (void)bn_hud_blank_score_at(&strip, 0);

    fe->hud_level = current_level(fe);
    fe->hud_score = game->score;
    fe->hud_lives = game->lives;
    for (i = 0; i < BN_BONUS_COUNT; ++i)
        fe->hud_bonus[i] = bn_game_bonus_lit(game, i);
    fe->hud_show_score = (uint8_t)(show_score != 0);
    fe->hud_border = fe->pen_border;
    fe->hud_valid = 1u;
}

/* The whole band under the stage - the three border rows above the
 * scoreboard, the scoreboard, the border row below it - written in one
 * pass of plain overwrites.
 *
 * It used to be the strip alone, because the field copy had just
 * painted the band in the border colour. Nothing paints it now: when
 * the window moves, the rows that were the top of the band become
 * stage and the rows that were stage become band, so the band has to
 * be whole again every time the window moves. Filling it first and
 * then dropping the scoreboard in would blank the scoreboard for part
 * of a field on every scrolling frame - the very thing this version
 * exists to stop - so each row is written once, with what belongs
 * there. */
static void hud_strip_blit(BN_Frontend *fe)
{
    UBYTE i;
    for (i = 0; i < BN38_PLANES; ++i) {
        UBYTE *base = (UBYTE *)fe->screen->RastPort.BitMap->Planes[i];
        UBYTE fill = ((fe->pen_border & (UBYTE)(1u << i)) != 0u) ? 0xFFu : 0x00u;
        memset(base + (ULONG)BN39_FIELD_LINES * BN_SCREEN_BPR, (int)fill,
               (size_t)(BN_HUD_Y - BN39_FIELD_LINES) * BN_SCREEN_BPR);
        CopyMem((APTR)(fe->hud_strip + (ULONG)i * BN_HUD_STRIP_BYTES),
                (APTR)(base + (ULONG)BN_HUD_Y * BN_SCREEN_BPR),
                (LONG)BN_HUD_STRIP_BYTES);
        memset(base + (ULONG)(BN_HUD_Y + BN_HUD_HEIGHT) * BN_SCREEN_BPR,
               (int)fill,
               (size_t)(BN_SCREEN_H - BN_HUD_Y - BN_HUD_HEIGHT) *
               BN_SCREEN_BPR);
    }
}

void bn_frontend_music_game(BN_Frontend *fe)
{
    /* MUS_TOCA_JOGO (926C) and MUS_TOCA_TITULO (9259) are the same four
     * instructions with different operands: SOM_DESLIGA, then MUS_INICIA.
     * SOM_DESLIGA (923F) writes zero into PSG registers 8, 9 and 10 - the
     * three channel volumes - before a note of the new song is read.
     *
     * This one used to swap the sequence pointers and nothing else, which
     * left the previous song's per-voice state standing: bn_music_start
     * is MUS_INICIA and so resets the position of voices A and B only
     * (the original skips C), and never touches the envelopes, the
     * durations or the effects of any of them. The score then took
     * seconds to be heard over what was still running.
     *
     * The original game song reserves PSG channel C for sound effects;
     * only voices A and B carry the in-game score. */
    Disable();
    bn_music_stop(&fe->music);
    bn_audio_silence_all(&fe->audio);
    bn_music_init(&fe->music);
    bn_music_start(&fe->music, BN_MUSIC_GAME, BN_MUSIC_GAME_TEMPO,
                   BN_MUSIC_GAME_CHANNELS);
    Enable();
}


/* MUS_TOCA_TITULO. JOGO_LACO ends with jp MUS_TOCA_TITULO (B9AF) and
 * DEMO_LACO with the same (BA60): leaving a match or the demonstration
 * switches to the title song, and it is that song which plays over the
 * game over screen and the high scores. Stopping Paula first matters -
 * replacing the sequence pointers alone can leave a voice sounding for a
 * DMA block, and an in-game sequence left to run past its end is noise. */
void bn_frontend_music_title(BN_Frontend *fe)
{
    Disable();
    bn_music_stop(&fe->music);
    bn_audio_silence_all(&fe->audio);
    bn_music_init(&fe->music);
    bn_music_start(&fe->music, BN_MUSIC_TITLE, BN_MUSIC_TITLE_TEMPO,
                   BN_MUSIC_TITLE_CHANNELS);
    Enable();
}


/* "PAUSE", in the original's own text encoding: bit 7 is what
 * bn_font_text_code turns into a capital (A36A-A391). */
static const char bn_pause_text[] = {
    (char)0xD0, (char)0xC1, (char)0xD5, (char)0xD3, (char)0xC5
};

/* NOT IN THE ORIGINAL.
 *
 * Breaker has no pause. JOGO_LACO (B934-B9AF) compares exactly one key
 * code, #1B, and INT_JOGO (9ED2) is eleven calls of physics, sprites,
 * scroll, timer, music and sound with no keyboard read in it. The game
 * hooks its own handler into H.KEYI (A09E-A0A4) and never consults
 * INTFLG (#FC9B), which is where the BIOS leaves the STOP key - so STOP
 * does nothing to it either.
 *
 * This is an addition of the port, on F1. It touches no game state: the
 * caller simply stops stepping, so the picture stands as it is and the
 * word goes on top of it, over the playfield that the next present will
 * paint back. Paula keeps being fed, so the score plays on.
 *
 * Returns 1 to carry on and 0 to leave, which is what ESC does in the
 * match loop anyway (B99B-B9AC). */
int bn_frontend_pause(BN_Frontend *fe, BN_Input *raw)
{
    BN_PlanarTarget target;

    if (!fe || !raw) return 0;

    hud_target(fe, &target);
    bn_text_draw(&target, bn_pause_text, (UWORD)sizeof bn_pause_text,
                 BN_FIELD_X + 0x6F, 0x5C,
                 fe->pen_hud_white, fe->pen_black);

    for (;;) {
        bn_frontend_wait_frame(fe);
        bn_frontend_drain_keys(fe, raw);
        if (bn_frontend_quit_requested()) return 0;
        if (bn_input_take(raw, BN_KEY_ESC)) return 0;
        if (bn_input_take(raw, BN_KEY_F1)) return 1;
    }
}


void bn_frontend_drain_keys(BN_Frontend *fe, BN_Input *in)
{
    struct IntuiMessage *msg;
    UBYTE guard;

    if (!fe || !fe->window || !in) return;
    /* A frame cannot hold many keystrokes, and the bound keeps a flooded
     * port from stalling the game. */
    for (guard = 0; guard < 32; ++guard) {
        msg = (struct IntuiMessage *)GetMsg(fe->window->UserPort);
        if (!msg) break;
        if (msg->Class == IDCMP_RAWKEY)
            bn_input_key_event(in, (uint8_t)msg->Code);
        else if (msg->Class == IDCMP_ACTIVEWINDOW) {
            /* SetPointer only takes effect for the active Intuition window.
             * OpenWindow may return before this backdrop receives activation,
             * so install the blank sprite again on the activation event. */
            if (fe->blank_pointer)
                __SetPointer(IntuitionBase, fe->window,
                             (UWORD *)fe->blank_pointer, 1u, 16u, 0, 0);
        }
        else if (msg->Class == IDCMP_CLOSEWINDOW)
            window_close_requested = 1;
        ReplyMsg((struct Message *)msg);
    }
}

/* ------------------------------------------------------------------ */
/* TELA_OPCOES (B3F2)                                                  */
/* ------------------------------------------------------------------ */

/* TEMPORIZADOR_TICK (9658) counts one tick every #26 vblanks, and the menu
 * screens give up at #1E. */
#define BN_TICK_VBLANKS      38u
/* The original's screens sit for #1E ticks of #26 vblanks: 23,6 s each,
 * and the cycle walks three of them before the demo, so the demo starts
 * around 70 s in. Measured on the reference recording, the original is
 * the same: title 23,3 s, demo at 76 s.
 *
 * The v0.63 spiral added 3,4 s to each change of screen and pushed that
 * to 77 s, and the wait was asked to fit in 30 s on 2026-12-15. Nine
 * ticks give 7,6 s a screen, so three screens and two spirals come to
 * 29,5 s. This is a deliberate departure from the original's timing -
 * the only one in the attract - and it also shortens the game over and
 * high score screens, which count the same ticks.
 *
 * It breaks the tie to #1F that SE_TEMPO_ESPERA (AAED) reads, where a
 * screen that timed out is what makes the spiral slow. The port does not
 * read TEMPORIZADOR for that: bn_frontend_transition() is told `slow`
 * from the screen's own return, so the spiral stays slow on a timeout
 * whatever the tick count is. */
#define BN_MENU_TICKS        0x09u
#define BN_MENU_IDLE_FRAMES  ((ULONG)(BN_MENU_TICKS + 1u) * BN_TICK_VBLANKS)


/* The map line the options screen is drawn from. TELA_OPCOES sets
 * NIVEL_VRAM to #1FC0 and the viewport top is eight lines above it. */
#define BN_OPTIONS_MAP_LINE 0x1FB8u

/* COR_LOGOP for each box, with LOGOPR = 3 (XOR). */
#define BN_OPT_XOR_CTRL 0x1Cu   /* OPC_DESENHA_J1/J2: pure red       */
#define BN_OPT_XOR_MODE 0xE3u   /* OPC_DESENHA_MODO: green and blue  */

/* SCREEN 8 is GRB332, and the page uses only 64 of the 256 colours, so an
 * XOR can land on a colour that has no pen. Take the nearest one rather
 * than drop the highlight: the original had all 256 and never had to. */
/* The page uses only 64 of SCREEN 8's 256 colours, so a colour the original
 * names may have no pen at all - #1C, the title text's red shadow, is one.
 * Take the nearest rather than drop it. SCREEN 8 is GRB332, so green and
 * red carry three bits and blue two; the blue difference is scaled to match
 * before squaring. */
static int pen_nearest(const BN39_Renderer *r, UBYTE want)
{
    int exact = bn39_pen_for_color(r, want);
    int best = -1, bestd = 0x7FFF, i;

    if (exact >= 0) return exact;
    for (i = 0; i < (int)r->color_count; ++i) {
        int dg = (int)((r->color_value[i] >> 5) & 7u) - (int)((want >> 5) & 7u);
        int dr = (int)((r->color_value[i] >> 2) & 7u) - (int)((want >> 2) & 7u);
        int db = (int)(r->color_value[i] & 3u) - (int)(want & 3u);
        int d = dg * dg + dr * dr + db * db * 4;
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}

static int pen_xor(const BN39_Renderer *r, int pen, UBYTE mask)
{
    int out;
    if (pen < 0 || pen >= (int)r->color_count) return pen;
    out = pen_nearest(r, (UBYTE)(r->color_value[pen] ^ mask));
    return (out < 0) ? pen : out;
}

/* One pixel of the XOR rectangle. */
static void xor_pixel(BN_Frontend *fe, int x, int y, UBYTE mask)
{
    UBYTE *row[BN38_PLANES];
    UBYTE p;
    int sx, pen = 0, out;
    UBYTE byte, bit;

    if (x < 0 || x >= (int)BN39_WIDTH) return;
    if (y < 0 || y >= (int)BN39_FIELD_LINES) return;

    sx = BN_FIELD_X + x;
    byte = (UBYTE)(sx >> 3);
    bit = (UBYTE)(0x80u >> (sx & 7));
    for (p = 0; p < BN38_PLANES; ++p) {
        row[p] = bn38_ring_row(&fe->ring, p, (UWORD)y);
        if ((row[p][byte] & bit) != 0u) pen |= (1 << p);
    }
    out = pen_xor(&fe->renderer, pen, mask);
    for (p = 0; p < BN38_PLANES; ++p) {
        if (((out >> p) & 1) != 0) row[p][byte] |= bit;
        else row[p][byte] &= (UBYTE)~bit;
    }
}

/* The XOR rectangle SUB_C9 draws. It is an OUTLINE, not a filled block -
 * the recording of the original settles it: the chosen icon keeps its own
 * colours and only gains a one-pixel frame around it. */
static void xor_box(BN_Frontend *fe, int x1, int y1, int x2, int y2, UBYTE mask)
{
    int x, y;

    for (x = x1; x <= x2; ++x) { xor_pixel(fe, x, y1, mask); xor_pixel(fe, x, y2, mask); }
    for (y = y1 + 1; y < y2; ++y) { xor_pixel(fe, x1, y, mask); xor_pixel(fe, x2, y, mask); }
}

/* Repaint the menu from the map and put the three selection boxes on it.
 * The original XORs the old box off and the new one on; here the whole
 * screen is re-rendered instead, because a nearest-colour substitution in
 * pen_xor would not undo itself. */
static int options_redraw(BN_Frontend *fe, uint8_t j1, uint8_t j2, uint8_t two)
{
    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS))
        return 0;
    if (!bn40_pipeline_init(&fe->pipeline, &fe->renderer, fe->page, &fe->ring,
                            BN_OPTIONS_MAP_LINE))
        return 0;

    /* The pipeline fills the 192 lines of the playfield, because that is
     * all a stage ever shows: below it the game puts the border band and
     * the scoreboard. The menu has no scoreboard and runs the full 212
     * lines - its bottom row of bricks lives in map rows #1FD0 and #1FD1 -
     * so the rest is drawn here. */
    {
        UWORD y;
        for (y = BN39_FIELD_LINES; y < BN39_VISIBLE_LINES; ++y) {
            if (!bn39_render_map_scanline(&fe->renderer, fe->page,
                    (UWORD)(BN_OPTIONS_MAP_LINE + (y >> 3)),
                    (UBYTE)(y & 7), &fe->ring, y))
                return 0;
        }
    }

    /* OPC_DESENHA_MODO B3C2-B3EC: x = DOIS_JOGADORES*#1C + #28..#3E,
     * y = #11..#3E. */
    xor_box(fe, (int)two * 0x1C + 0x28, 0x11,
                (int)two * 0x1C + 0x3E, 0x3E, BN_OPT_XOR_MODE);
    /* OPC_DESENHA_J1 B34F-B37E: x = CONTROLE*#20 + #44..#63, y = #42..#7E. */
    xor_box(fe, (int)j1 * 0x20 + 0x44, 0x42,
                (int)j1 * 0x20 + 0x63, 0x7E, BN_OPT_XOR_CTRL);
    /* OPC_DESENHA_J2 B38B-B3B5: the same, at y = #82..#BE. */
    xor_box(fe, (int)j2 * 0x20 + 0x44, 0x82,
                (int)j2 * 0x20 + 0x63, 0xBE, BN_OPT_XOR_CTRL);

    blit_full(fe);
    return 1;
}

int bn_frontend_options(BN_Frontend *fe, BN_Input *input,
                        uint8_t *control_j1, uint8_t *control_j2,
                        uint8_t *two_players)
{
    uint8_t j1 = control_j1 ? *control_j1 : BN_CTRL_KEYBOARD;
    uint8_t j2 = control_j2 ? *control_j2 : BN_CTRL_KEYBOARD;
    uint8_t two = two_players ? *two_players : 0u;
    ULONG idle = 0;

    if (!options_redraw(fe, j1, j2, two)) return 0;

    for (;;) {
        int changed = 0;
        int key;
        uint8_t fire = 0u;

        bn_frontend_wait_frame(fe);

        bn_frontend_drain_keys(fe, input);

        /* B415: one key a frame, out of the buffer, exactly as the game
         * loop does. Everything below is the case chain B435 opens on
         * that key. */
        key = bn_input_take_any(input);

        /* B427: a key of zero is the only one that skips the chain. Any
         * other, recognised or not, comes out at B526 and B561 puts
         * TEMPORIZADOR back to zero - so pressing anything here puts the
         * timeout off, and the space bar, whose #20 & #1F is 0 and
         * matches no case, does only that. */
        if (key >= 0) idle = 0;

        /* Not in the original: #1B falls through B510 like any other
         * unknown key. On the Amiga it is the way out of the program. */
        if (key == (int)BN_KEY_ESC) return 0;

        /* B438-B4B3: the key is masked with #1F first, so these are
         * "A" (#41 & #1F = 1), "B" (2) and "C" (3): A toggles the player
         * count, B and C step each player's control on by one, mod five. */
        if (key == (int)BN_KEY_A) { two = (uint8_t)(1u - two); changed = 1; }
        if (key == (int)BN_KEY_B) {
            j1 = (uint8_t)((j1 + 1u) % BN_CTRL_COUNT); changed = 1;
        }
        if (key == (int)BN_KEY_C) {
            j2 = (uint8_t)((j2 + 1u) % BN_CTRL_COUNT); changed = 1;
        }
        if (changed && !options_redraw(fe, j1, j2, two)) return 0;

        /* B4B6-B523 move the picture with the arrows through VDP register
         * 18. This port has no equivalent register, and the AGA display is
         * already centred, so the keys are accepted and ignored. */

        /* B5DA-B5E5: the screen ends on #0D and on nothing else - or on
         * the joystick trigger, which TECLA_OU_TIRO (A137-A142) turns
         * into #0D. The trigger is read on whichever control player one
         * has chosen, so the player confirms with the device just picked;
         * the keyboard has none, which is why the space bar cannot end
         * this screen. */
        bn_input_read(input, j1, 0, 0, &fire);
        if (fire || key == (int)BN_KEY_RETURN || key == (int)BN_KEY_ENTER) {
            if (control_j1) *control_j1 = j1;
            if (control_j2) *control_j2 = j2;
            if (two_players) *two_players = two;
            return 1;
        }

        /* B5E8-B5FC: the loop also ends when TEMPORIZADOR passes #1E, and
         * both exits fall into TRANSICAO. That timeout is what lets this
         * screen sit inside the attract cycle, where DEMO (B9BB) calls it
         * before the demonstration. Without it the cycle would stop here
         * and wait for a player who is not there. */
        if (++idle >= BN_MENU_IDLE_FRAMES) {
            if (control_j1) *control_j1 = j1;
            if (control_j2) *control_j2 = j2;
            if (two_players) *two_players = two;
            return 2;
        }
    }
}

/* ------------------------------------------------------------------ */
/* TELA_TITULO's logo animation (B03D-B0FF)                            */
/* ------------------------------------------------------------------ */

/* The logo is part of the map; what moves it is a run of VRAM block copies.
 * COPY_PARAMS (A1B9) pops SX, SY, NX, NY, DX, DY in that order - not the
 * order its own comment gives - so each copy is 32 wide by 16 tall and the
 * movement is VERTICAL: a 32-pixel column of the picture slides sixteen
 * pixels up or down, six blocks at a time, and that is the whole trick.
 *
 * Every pass works one column, then the column steps on by 32 and the
 * direction flips, so the logo ripples. Six vblanks between passes. */
#define BN_TITLE_COL_FIRST  0x10u   /* B02E: DAAE5 starts here        */
#define BN_TITLE_COL_STEP   0x20u   /* B0C8                           */
#define BN_TITLE_COL_WRAP   0xF0u   /* B0D0: back to the first        */
#define BN_TITLE_BLOCK_W    0x20u   /* NX                             */
#define BN_TITLE_BLOCK_H    0x10u   /* NY                             */
#define BN_TITLE_BLOCKS     6u      /* B0C0: DAAE6 runs 0..#50 by #10 */
#define BN_TITLE_FRAMES     6u      /* B0EE-B0FF: six vblanks a pass  */

/* Move one block within the ring. x and the width are multiples of eight,
 * so this is whole bytes in every plane. */
static void title_block(BN_Frontend *fe, UBYTE x, UBYTE sy, UBYTE dy)
{
    UBYTE p;
    UWORD r;
    UWORD first = (UWORD)((BN_FIELD_X + (int)x) >> 3);
    UWORD bytes = (UWORD)(BN_TITLE_BLOCK_W >> 3);

    for (p = 0; p < BN38_PLANES; ++p) {
        for (r = 0; r < BN_TITLE_BLOCK_H; ++r) {
            UBYTE *s = bn38_ring_row(&fe->ring, p, (UWORD)(sy + r));
            UBYTE *d = bn38_ring_row(&fe->ring, p, (UWORD)(dy + r));
            CopyMem((APTR)(s + first), (APTR)(d + first), (ULONG)bytes);
        }
    }
}

/* One pass over a column: six blocks, up or down. */
static void title_wave(BN_Frontend *fe, UBYTE column, int up)
{
    UBYTE i;

    for (i = 0; i < BN_TITLE_BLOCKS; ++i) {
        UBYTE n = (UBYTE)(i * BN_TITLE_BLOCK_H);
        if (up) {
            /* B04E-B07D: from #40+n to #30+n, climbing. */
            title_block(fe, column, (UBYTE)(0x40u + n), (UBYTE)(0x30u + n));
        } else {
            /* B083-B0B2: from #80-n to #90-n, descending - it starts at the
             * bottom so a block is never read after being overwritten. */
            title_block(fe, column, (UBYTE)(0x80u - n), (UBYTE)(0x90u - n));
        }
    }
}

/* TELA_TITULO AF8A-B02B prints four lines. The strings are stored in capitals
 * with bit 7 marking the letters that stay capital, which is what
 * bn_font_text_code undoes; TXT_POS gives each one its pixel position and
 * TXT_CORES sets colour #FC on shadow #1C over a transparent background. */
#define BN_TITLE_TEXT_COLOR  0xFCu
#define BN_TITLE_TEXT_SHADOW 0x1Cu

static const char bn_title_copyright[] = {
    (char)0xC3,'O','P','Y','R','I','G','H','T',' ','1','9','8','7',' ',
    (char)0xD2,'A','D','A','R','S','O','F','T'            /* AFAB */
};
static const char bn_title_author[] = {
    'B','Y',' ',(char)0xC3,'.',(char)0xCB,'R','A','M','E','R'   /* AFD4 */
};
static const char bn_title_demo[] = {
    (char)0xD7,'A','I','T',' ','F','O','R',' ',
    'D','E','M','O','N','S','T','R','A','T','I','O','N'   /* AFF0 */
};
static const char bn_title_play[] = {
    (char)0xC8,'I','T',' ','A','N','Y',' ','K','E','Y',' ',
    'T','O',' ','P','L','A','Y'                           /* B017 */
};


/* ------------------------------------------------------------------
 * The loading screen. BREAK.TIT is a program, not a picture: AUTOEXEC.BAS
 * runs it with BLOAD "break.tit",R before it loads the resources and
 * BREAK.PRG. What it draws lives in src/aga/bn_loading_screen.c, where the
 * host can see it; what is left here is the palette and the wait.
 * ------------------------------------------------------------------ */

/* The original keeps this screen up for exactly as long as the drive takes
 * to read break.vd1, break.vd2 and break.prg - the better part of ten
 * seconds of floppy. Nothing is being waited for here, so it is held for
 * three seconds and a key or the trigger cuts it short. This number is the
 * one thing on this screen that is a decision of the port and not the
 * original's. */
#define BN_LOADING_FRAMES 150ul

static void fill_planes(BN_Frontend *fe, UBYTE pen)
{
    UBYTE p;
    /* The game's picture is gone from the screen. */
    fe->scene_dirty = BN_SCENE_ALL;
    fe->hud_on_screen = 0u;
    for (p = 0; p < BN38_PLANES; ++p)
        memset((APTR)fe->screen->RastPort.BitMap->Planes[p],
               ((pen & (UBYTE)(1u << p)) != 0u) ? 0xFF : 0x00,
               (size_t)BN_SCREEN_BPR * BN_SCREEN_H);
}

int bn_frontend_loading(BN_Frontend *fe, BN_Input *input)
{
    BN_PlanarTarget target;
    BN_GameInput in;
    uint16_t palette[BN_RFF_PALETTE_COLORS];
    UBYTE *block;
    UBYTE p;
    ULONG frame;
    int drawn;

    if (!fe || !fe->screen) return 1;
    block = (UBYTE *)AllocMem((ULONG)BN_RFF_BLOCK_BYTES, MEMF_ANY);
    /* Without the buffer there is no loading screen, but there is still a
     * game: this is not a reason to fail the start. */
    if (!block) return 1;

    drawn = (bn_rff_decode(bn_rff_data, BN_RFF_DATA_BYTES,
                           block, BN_RFF_BLOCK_BYTES) == BN_RFF_BLOCK_BYTES);
    if (drawn) {
        for (p = 0; p < BN38_PLANES; ++p)
            target.plane[p] = (UBYTE *)fe->screen->RastPort.BitMap->Planes[p];
        target.row_bytes = BN_SCREEN_BPR;
        target.rows = BN_SCREEN_H;
        fill_planes(fe, 0u);   /* and marks the screen dirty */
        drawn = bn_loading_draw(&target, block, BN_FIELD_X, BN_RFF_SCREEN_Y);
    }
    if (drawn) {
        /* 8B50-8B71 sets the sixteen colours one at a time with SETPLT.
         * Here they take pens 0-15 of the sixty-four: nothing else is on
         * the screen yet, and apply_palette() puts the map's own colours
         * back before anything else is drawn. */
        struct ViewPort *vp = &fe->screen->ViewPort;
        bn_rff_palette(block, palette);
        for (p = 0; p < (UBYTE)BN_RFF_PALETTE_COLORS; ++p)
            SetRGB4(vp, (ULONG)p, (ULONG)((palette[p] >> 8) & 15u),
                    (ULONG)((palette[p] >> 4) & 15u),
                    (ULONG)(palette[p] & 15u));
    }
    FreeMem((APTR)block, (ULONG)BN_RFF_BLOCK_BYTES);
    if (!drawn) return 1;

    for (frame = 0; frame < BN_LOADING_FRAMES; ++frame) {
        bn_frontend_wait_frame(fe);
        if (bn_frontend_quit_requested()) break;
        bn_frontend_drain_keys(fe, input);
        if (bn_input_take(input, BN_KEY_ESC)) {
            fill_planes(fe, fe->pen_black);
            apply_palette(fe);
            return 0;
        }
        if (bn_input_take_any(input) >= 0) break;
        bn_frontend_read_input(&in);
        if (in.launch) break;
    }

    /* Blank the picture before the palette changes under it, or the logo
     * flashes in the map's colours for the frames before the title paints. */
    fill_planes(fe, fe->pen_black);
    apply_palette(fe);
    return bn_frontend_quit_requested() ? 0 : 1;
}

static void title_text(BN_Frontend *fe)
{
    BN_PlanarTarget target;
    UBYTE p;
    int pen_text, pen_shadow;

    for (p = 0; p < BN38_PLANES; ++p)
        target.plane[p] = bn38_ring_row(&fe->ring, p, 0);
    target.row_bytes = BN_SCREEN_BPR;
    target.rows = BN39_VISIBLE_LINES;

    /* #FC is in the page; #1C, the red shadow, is not, so it lands on the
     * nearest red there is. */
    pen_text = pen_nearest(&fe->renderer, BN_TITLE_TEXT_COLOR);
    pen_shadow = pen_nearest(&fe->renderer, BN_TITLE_TEXT_SHADOW);
    if (pen_text < 0) pen_text = (int)fe->pen_hud_white;
    if (pen_shadow < 0) pen_shadow = (int)fe->pen_black;

    /* TXT_POS is ( y x ), so these are the x and y of AF9E, AFC7, AFE3 and
     * B00A, with BN_FIELD_X putting the 256-pixel picture on the screen. */
    bn_text_draw(&target, bn_title_copyright, (UWORD)sizeof bn_title_copyright,
                 BN_FIELD_X + 0x2C, 0x18, (UBYTE)pen_text, (UBYTE)pen_shadow);
    bn_text_draw(&target, bn_title_author, (UWORD)sizeof bn_title_author,
                 BN_FIELD_X + 0x5A, 0x22, (UBYTE)pen_text, (UBYTE)pen_shadow);
    bn_text_draw(&target, bn_title_demo, (UWORD)sizeof bn_title_demo,
                 BN_FIELD_X + 0x33, 0xA7, (UBYTE)pen_text, (UBYTE)pen_shadow);
    bn_text_draw(&target, bn_title_play, (UWORD)sizeof bn_title_play,
                 BN_FIELD_X + 0x3D, 0xB1, (UBYTE)pen_text, (UBYTE)pen_shadow);

}

/* ------------------------------------------------------------------
 * A tela de creditos do port, que o original nao tem.
 *
 * Preta, antes de tudo: nao sai do mapa como as outras telas, entao o
 * ring e zerado em vez de desenhado, e o texto vai por cima.
 *
 * Sobre a caixa das letras: bn_font_text_code faz c ^= 0x20 em tudo
 * que tem o bit 0x40, entao uma MAIUSCULA no fonte sai minuscula na
 * tela, e o bit 7 e que da a maiuscula. Por isso as maiusculas aqui
 * aparecem como 0xC2, 0xD2... e as minusculas como letras maiusculas
 * cruas. E a mesma convencao de bn_title_copyright.
 * ------------------------------------------------------------------ */
/* "BREAKER" */
static const char bn_cred_title[] = {
    (char)0xC2, (char)0xD2, (char)0xC5, (char)0xC1, (char)0xCB,
    (char)0xC5, (char)0xD2
};
/* "AMIGA AGA PORT BY" */
static const char bn_cred_by[] = {
    (char)0xC1, (char)0xCD, (char)0xC9, (char)0xC7, (char)0xC1, ' ',
    (char)0xC1, (char)0xC7, (char)0xC1, ' ', (char)0xD0, (char)0xCF,
    (char)0xD2, (char)0xD4, ' ', (char)0xC2, (char)0xD9
};
/* "Fernando Collazo - Claude Opus5" */
static const char bn_cred_names[] = {
    (char)0xC6, 'E', 'R', 'N', 'A', 'N', 'D', 'O', ' ', (char)0xC3,
    'O', 'L', 'L', 'A', 'Z', 'O', ' ', '-', ' ', (char)0xC3, 'L', 'A',
    'U', 'D', 'E', ' ', (char)0xCF, 'P', 'U', 'S', '5'
};
/* "Christmas 2026" */
static const char bn_cred_when[] = {
    (char)0xC3, 'H', 'R', 'I', 'S', 'T', 'M', 'A', 'S', ' ', '2', '0',
    '2', '6'
};

#define BN_CRED_FRAMES 250u   /* 5 s a 50 Hz, ou ate uma tecla */

/* Centra uma linha na largura da tela, nao na do campo de 256: a tela
 * esta toda preta, entao nao ha quadro a respeitar. */
static void cred_line(const BN_PlanarTarget *t, const char *s, UWORD n,
                      int y, UBYTE advance, UBYTE tall,
                      UBYTE pen_text, UBYTE pen_shadow)
{
    BN_TextStyle st;
    int w;
    st.pen_text = pen_text;
    st.pen_shadow = pen_shadow;
    st.tall = tall;
    st.advance = advance;
    st.surround = 0u;
    st.opaque = 0u;
    st.pen_bg = 0u;
    w = (int)((n - 1u) * advance + 10u);
    bn_text_draw_styled(t, s, n, ((int)BN_SCREEN_W - w) / 2, y, &st);
}

int bn_frontend_credits(BN_Frontend *fe, BN_Input *raw)
{
    BN_PlanarTarget target;
    UBYTE p;
    int pen_text, pen_shadow;
    ULONG frames = 0ul;

    if (!fe || !raw) return 0;

    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS))
        return 0;

    /* Preto: o ring inteiro em cor 0, bordas incluidas. As outras telas
     * recebem isto do mapa; esta nao tem mapa nenhum. */
    for (p = 0; p < BN38_PLANES; ++p) {
        UWORD y;
        for (y = 0; y < BN39_VISIBLE_LINES; ++y)
            memset(bn38_ring_row(&fe->ring, p, y), 0, BN_SCREEN_BPR);
    }

    for (p = 0; p < BN38_PLANES; ++p)
        target.plane[p] = bn38_ring_row(&fe->ring, p, 0);
    target.row_bytes = BN_SCREEN_BPR;
    target.rows = BN39_VISIBLE_LINES;

    pen_text = pen_nearest(&fe->renderer, BN_TITLE_TEXT_COLOR);
    pen_shadow = pen_nearest(&fe->renderer, BN_TITLE_TEXT_SHADOW);
    if (pen_text < 0) pen_text = (int)fe->pen_hud_white;
    if (pen_shadow < 0) pen_shadow = (int)fe->pen_black;

    /* O titulo em letra alta e mais espacada, para nao sumir: com o
     * avanco de 7 das outras linhas sao 52 pixels de 320. */
    cred_line(&target, bn_cred_title, (UWORD)sizeof bn_cred_title,
              46, 14u, 1u, (UBYTE)pen_text, (UBYTE)pen_shadow);
    cred_line(&target, bn_cred_by, (UWORD)sizeof bn_cred_by,
              104, 7u, 0u, (UBYTE)pen_text, (UBYTE)pen_shadow);
    cred_line(&target, bn_cred_names, (UWORD)sizeof bn_cred_names,
              124, 7u, 0u, (UBYTE)pen_text, (UBYTE)pen_shadow);
    cred_line(&target, bn_cred_when, (UWORD)sizeof bn_cred_when,
              158, 7u, 0u, (UBYTE)pen_text, (UBYTE)pen_shadow);

    blit_full(fe);

    {
        int r;
        for (;;) {
            bn_frontend_wait_frame(fe);
            if (bn_frontend_quit_requested()) { r = 0; break; }
            if (bn_input_take(raw, BN_KEY_ESC)) { r = 0; break; }
            if (bn_input_take_any(raw) >= 0) { r = 1; break; }
            if (++frames >= BN_CRED_FRAMES) { r = 1; break; }
        }
        /* Devolver as margens ao ring. Elas sao escritas UMA vez, no
         * open, e as telas seguintes contam com isso: o pipeline
         * redesenha os 256 pixels do campo e nunca os 32 de cada
         * lado. A limpeza preta acima as apagou, e sem isto a borda
         * cinza fica esburacada pelo resto da sessao. */
        fill_ring_margins(fe);
        return r;
    }
}

int bn_frontend_title(BN_Frontend *fe, BN_Input *raw)
{
    BN_GameInput in;


    if (!raw) return 0;

    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS))
        return 0;
    if (!bn40_pipeline_init(&fe->pipeline, &fe->renderer, fe->page, &fe->ring,
                            BN_TITLE_MAP_LINE))
        return 0;
    title_text(fe);
    blit_full(fe);

    /* The attract/game sequence may have left Paula playing the game score.
     * Stop it at the hardware boundary before initializing the title score:
     * merely replacing the software sequence pointers can leave a previous
     * voice audible for a DMA block, and the original title starts cleanly. */
    bn_frontend_music_title(fe);

    {
        UBYTE column = BN_TITLE_COL_FIRST;
        int up = 0;
        UBYTE wait = BN_TITLE_FRAMES;
        ULONG idle_frames = 0;

        for (;;) {
            bn_frontend_wait_frame(fe);

            if (--wait == 0) {
                wait = BN_TITLE_FRAMES;
                title_wave(fe, column, up);
                /* The wave slides whole columns of the picture, the text
                 * among them, so it is put back on top each time. The
                 * original never has to: it prints into VRAM once and the
                 * copies work on the logo's own rows. */
                title_text(fe);
                blit_full(fe);
                /* B0C5-B0E9: the column moves on and the direction flips. */
                column = (UBYTE)(column + BN_TITLE_COL_STEP);
                if (column == BN_TITLE_COL_WRAP) column = BN_TITLE_COL_FIRST;
                up = !up;
            }

            if (bn_frontend_quit_requested()) return 0;
            /* The title explicitly says WAIT FOR DEMONSTRATION.  The
             * original cycles into DEMO after its idle timer; player input
             * is the escape hatch into the options screen, not a requirement
             * for the attract sequence to begin. */
            bn_frontend_drain_keys(fe, raw);
            if (bn_input_take(raw, BN_KEY_ESC)) return 0;
            if (bn_input_take_any(raw) >= 0) return 1;
            bn_frontend_read_input(&in);
            if (in.launch) return 1;
            if (++idle_frames >= 1500ul) return 2; /* 30 s at PAL 50 Hz */
        }
    }
}


/* ------------------------------------------------------------------ */
/* TELA_GAME_OVER (AEB4)                                               */
/* ------------------------------------------------------------------ */

#define BN_GAME_OVER_MAP_LINE 0x1F38u /* NIVEL_VRAM #1F40 minus 8 rows */

/* ---------------------------------------------------------------------
 * TELA_PONTOS (ABD7): the screen that says what each kind of block is.
 *
 * NIVEL_VRAM is #1F60 and, as on the title and options screens, the
 * viewport starts eight map rows earlier. That puts the five rows of
 * sample blocks at y #20, #40, #60, #80 and #A0, level with the five lines
 * of text the routine prints at x #69.
 *
 * The three COPY_VRAM calls in the loop (ACAF-AD00) read as a shuffle
 * through a scratch strip at (0,#E0), but what they come to is one thing:
 * the four 16-pixel blocks of a row are rotated right by one, the last
 * becoming the first. The strip sits at x #20..#5F of the picture, which
 * BN_FIELD_X turns into screen x 64..127 - whole bytes, 8 of them - so
 * here the rotation is just bytes moving along the row.
 * ------------------------------------------------------------------ */
#define BN_POINTS_MAP_LINE   0x1F58u
#define BN_POINTS_ROWS       5u
#define BN_POINTS_TEXT_X     0x69u  /* AC0A, AC2D, AC4B, AC68, AC88 */
#define BN_POINTS_ROW_H      0x10u  /* NY of all three copies */
#define BN_POINTS_BLK_BYTE   ((BN_FIELD_X + 0x20) / 8)   /* x #20 of the picture */
#define BN_POINTS_BLK_BYTES  (0x40u / 8u)                /* NX #40 */
#define BN_POINTS_BLK_STEP   (0x10u / 8u)                /* one block */
#define BN_POINTS_FRAMES     8u     /* AD13: eight vblanks a step */

static const char bn_points_scores[] = {
    '1','0',' ','2','0',' ','3','0',' ','4','0',' ',
    'P','O','I','N','T','S'                                       /* AC15 */
};
static const char bn_points_action[] = {
    (char)0xC1,'C','T','I','O','N',' ',
    (char)0xC2,'L','O','C','K','S'                                /* AC38 */
};
static const char bn_points_bonus[] = {
    (char)0xC2,'O','N','U','S',' ',
    (char)0xC2,'L','O','C','K','S'                                /* AC56 */
};
static const char bn_points_expand[] = {
    (char)0xC5,'X','P','A','N','D',' ','&',' ','S','H','R','I','N','K' /* AC73 */
};
static const char bn_points_special[] = {
    (char)0xD3,'P','E','C','I','A','L',' ',
    (char)0xC2,'L','O','C','K','S'                                /* AC93 */
};

static const UBYTE bn_points_row_y[BN_POINTS_ROWS] = {
    0x20u, 0x40u, 0x60u, 0x80u, 0xA0u
};

static void points_text(BN_Frontend *fe)
{
    BN_PlanarTarget target;
    BN_TextStyle style;
    UBYTE p;
    int pen_text, pen_shadow;

    for (p = 0; p < BN38_PLANES; ++p)
        target.plane[p] = bn38_ring_row(&fe->ring, p, 0);
    target.row_bytes = BN_SCREEN_BPR;
    target.rows = BN39_VISIBLE_LINES;

    /* ABF4-AC00: the same #FC on #1C the title uses. */
    pen_text = pen_nearest(&fe->renderer, BN_TITLE_TEXT_COLOR);
    pen_shadow = pen_nearest(&fe->renderer, BN_TITLE_TEXT_SHADOW);
    if (pen_text < 0) pen_text = (int)fe->pen_hud_white;
    if (pen_shadow < 0) pen_shadow = (int)fe->pen_black;

    /* ABF1-AC05: TXT_ALTO on, TXT_ESPACO 7, TXT_SOMBRA 0. */
    style.pen_text = (UBYTE)pen_text;
    style.pen_shadow = (UBYTE)pen_shadow;
    style.tall = 1u;
    style.advance = (UBYTE)BN_TEXT_ADVANCE;
    style.surround = 0u;
    style.opaque = 0u;
    style.pen_bg = 0u;

#define POINTS_LINE(str, row)                                                \
    bn_text_draw_styled(&target, (str), (UWORD)sizeof (str),                 \
                        BN_FIELD_X + (int)BN_POINTS_TEXT_X,                  \
                        (int)bn_points_row_y[(row)], &style)
    POINTS_LINE(bn_points_scores,  0);
    POINTS_LINE(bn_points_action,  1);
    POINTS_LINE(bn_points_bonus,   2);
    POINTS_LINE(bn_points_expand,  3);
    POINTS_LINE(bn_points_special, 4);
#undef POINTS_LINE
}

static void points_rotate(BN_Frontend *fe)
{
    UBYTE i, p, j;
    UWORD k;

    for (i = 0; i < BN_POINTS_ROWS; ++i) {
        for (k = 0; k < BN_POINTS_ROW_H; ++k) {
            UWORD y = (UWORD)(bn_points_row_y[i] + k);
            for (p = 0; p < BN38_PLANES; ++p) {
                UBYTE *row = bn38_ring_row(&fe->ring, p, y) + BN_POINTS_BLK_BYTE;
                UBYTE keep0 = row[BN_POINTS_BLK_BYTES - 2u];
                UBYTE keep1 = row[BN_POINTS_BLK_BYTES - 1u];
                for (j = (UBYTE)BN_POINTS_BLK_BYTES; j-- > BN_POINTS_BLK_STEP; )
                    row[j] = row[j - BN_POINTS_BLK_STEP];
                row[0] = keep0;
                row[1] = keep1;
            }
        }
    }
}

int bn_frontend_points(BN_Frontend *fe, BN_Input *input)
{
    BN_GameInput in;
    UWORD y;
    UBYTE wait = BN_POINTS_FRAMES;
    ULONG idle = 0;

    if (!fe || !fe->screen || !input) return 0;
    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS))
        return 0;
    if (!bn40_pipeline_init(&fe->pipeline, &fe->renderer, fe->page, &fe->ring,
                            BN_POINTS_MAP_LINE))
        return 0;
    /* The pipeline draws the 192 lines a stage has; this screen, like the
     * options one, uses all 212. */
    for (y = BN39_FIELD_LINES; y < BN39_VISIBLE_LINES; ++y) {
        if (!bn39_render_map_scanline(&fe->renderer, fe->page,
                (UWORD)(BN_POINTS_MAP_LINE + (y >> 3)),
                (UBYTE)(y & 7u), &fe->ring, y))
            return 0;
    }
    points_text(fe);
    blit_full(fe);

    for (;;) {
        bn_frontend_wait_frame(fe);

        if (--wait == 0) {
            wait = BN_POINTS_FRAMES;
            /* The text is at x #69 of the picture, clear of the blocks, so
             * rotating them leaves it alone. */
            points_rotate(fe);
            blit_full(fe);
        }

        if (bn_frontend_quit_requested()) return 0;
        bn_frontend_drain_keys(fe, input);
        if (bn_input_take(input, BN_KEY_ESC)) return 0;
        if (bn_input_take_any(input) >= 0) return 1;
        bn_frontend_read_input(&in);
        if (in.launch) return 1;
        /* AD2A-AD3E: or until TEMPORIZADOR passes #1E. */
        if (++idle >= BN_MENU_IDLE_FRAMES) return 2;
    }
}

/* The game over animation works straight on the screen bitmap, as the
 * original works straight on VRAM: the growth has to be visible while it
 * happens - the recording catches frames with the old text still standing
 * between two stretched copies of itself - and that is lost if it is
 * composed off-screen and shown once. */
#define BN_GO_PACE 2   /* steps between frames, to match the original's pace */

/* The screen as something to draw into, for everything that is not the
 * game frame: the menus, the pause, the score table, the loading
 * picture. Whatever uses this writes over the field, so the next frame
 * of play copies it back in full rather than trying to repair it. The
 * game frame itself uses hud_target() and does not come through here. */
static void screen_target(BN_Frontend *fe, BN_PlanarTarget *target)
{
    UBYTE p;
    fe->scene_dirty = BN_SCENE_ALL;
    fe->hud_on_screen = 0u;
    for (p = 0; p < BN38_PLANES; ++p)
        target->plane[p] = (UBYTE *)fe->screen->RastPort.BitMap->Planes[p];
    target->row_bytes = BN_SCREEN_BPR;
    target->rows = BN_SCREEN_H;
}

/* On the MSX the music is driven by the interrupt, so it plays
 * through anything the main program is doing - and as of 2026-12-14
 * so does it here, from bn_music_server(). This used to tick the
 * music by hand, as did six other waits in this file, because the
 * tune stopped dead otherwise; all seven are gone and a wait is just
 * a wait again. */
static void menu_frame(BN_Frontend *fe)
{
    bn_frontend_wait_frame(fe);
}

/* TRANSICAO (AAF9), which the disassembly calls "efeito de troca de tela
 * em espiral com COPY_VRAM".
 *
 * Every screen of the attract cycle ends in it and the port had none of
 * it: the screens cut straight to the next one. Reported on 2026-12-15.
 *
 * The original walks a spiral of 16x16 blocks, copying each one from VRAM
 * (0,0). Its screen is 256 by 192 with the brick surround hard against
 * the edge, so (0,0) IS a brick. Its grid is 14 by 10 blocks inside the
 * surround: 154 of them, ending at (144, 96) - the middle, which is
 * exactly where the last of the picture goes in the reference recording,
 * at 34,8 s.
 *
 * HERE (0,0) IS NOT A BRICK. This screen is 320 wide and the map is 256,
 * so fill_ring_margins() paints BN_FIELD_X columns of flat pen_border
 * down each side. The v0.62 spiral copied that flat margin and wiped the
 * screen instead of bricking it over - seen on the A1200 on 2026-12-15.
 * The brick that answers to the original's (0,0) is the first cell of the
 * map, at (BN_FIELD_X, 0).
 *
 * With the source right, the geometry is the original's shifted by
 * BN_FIELD_X: the map is 256 wide here too, so the grid is 14 columns as
 * there, and 11 rows rather than 10 because this screen is 212 lines
 * rather than 192. 168 blocks, 3,4 s at a block a frame.
 *
 * SE_TEMPO_ESPERA (AAED) waits a frame per block only while TEMPORIZADOR
 * is at or past #1F, so the spiral is slow when the screen timed out and
 * instant when the player pressed something - that is `slow` here. */
#define BN_TRANS_STEP 16
#define BN_TRANS_NH   14
#define BN_TRANS_NV   11
/* The map's own top-left cell: a brick, where (0,0) is flat margin. */
#define BN_TRANS_SRC_X BN_FIELD_X
#define BN_TRANS_SRC_Y 0

void bn_frontend_transition(BN_Frontend *fe, int slow)
{
    BN_PlanarTarget target;
    int x = BN_FIELD_X, y = BN_TRANS_STEP;
    int sx = BN_TRANS_STEP, sy = BN_TRANS_STEP;
    int nh = BN_TRANS_NH, nv = BN_TRANS_NV;
    int i;

    if (!fe || !fe->screen) return;
    screen_target(fe, &target);

    for (;;) {
        for (i = 0; i < nh; ++i) {
            x += sx;
            (void)bn_planar_copy_rect(&target, BN_TRANS_SRC_X, BN_TRANS_SRC_Y,
                                      x, y, BN_TRANS_STEP, BN_TRANS_STEP);
            if (slow) bn_frontend_wait_frame(fe);
        }
        sx = -sx;
        --nh;
        for (i = 0; i < nv; ++i) {
            y += sy;
            (void)bn_planar_copy_rect(&target, BN_TRANS_SRC_X, BN_TRANS_SRC_Y,
                                      x, y, BN_TRANS_STEP, BN_TRANS_STEP);
            if (slow) bn_frontend_wait_frame(fe);
        }
        sy = -sy;
        --nv;
        if (nv < 0) break;
    }
}

static void anim_game_over_tall(BN_Frontend *fe, const BN_PlanarTarget *target)
{
    int d;
    for (d = BN_GAME_OVER_TALL_STEPS - 1; d >= 0; --d) {
        bn_game_over_tall_step(target, BN_FIELD_X, d);
        if ((d % BN_GO_PACE) == 0) menu_frame(fe);
    }
}

static void anim_game_over_wide(BN_Frontend *fe, const BN_PlanarTarget *target)
{
    int d;
    for (d = BN_GAME_OVER_WIDE_STEPS - 1; d >= 0; --d) {
        bn_game_over_wide_step(target, BN_FIELD_X, d);
        if ((d % BN_GO_PACE) == 0) menu_frame(fe);
    }
}

/* "Game Over": #C7 "AME " #CF "VER" at AF01, which the case folding turns
 * back into one capital and the rest lower case. */
static const char bn_game_over_text[] = {
    (char)0xC7,'A','M','E',' ',(char)0xCF,'V','E','R'             /* AF01 */
};

/* ---------------------------------------------------------------------
 * TELA_RECORDES (B121). The drawing lives in src/aga/bn_scores_screen.c,
 * where the host can see it; what is left here is the viewport, the pens,
 * and LE_NOME's loop over real key presses.
 * ------------------------------------------------------------------ */
#define BN_SCORES_MAP_LINE 0x1F98u   /* NIVEL_VRAM #1FA0 less eight rows */

static void scores_pens(BN_Frontend *fe, BN_ScoresPens *pens)
{
    int text = pen_nearest(&fe->renderer, BN_TITLE_TEXT_COLOR);
    int shadow = pen_nearest(&fe->renderer, BN_TITLE_TEXT_SHADOW);
    int bg = pen_nearest(&fe->renderer, BN_SCORES_BG_COLOR);

    if (text < 0) text = (int)fe->pen_hud_white;
    if (shadow < 0) shadow = (int)fe->pen_black;
    if (bg < 0) bg = (int)fe->pen_black;
    pens->pen_text = (UBYTE)text;
    pens->pen_shadow = (UBYTE)shadow;
    pens->pen_bg = (UBYTE)bg;
}

static void ring_target(BN_Frontend *fe, BN_PlanarTarget *target)
{
    UBYTE p;
    for (p = 0; p < BN38_PLANES; ++p)
        target->plane[p] = bn38_ring_row(&fe->ring, p, 0);
    target->row_bytes = BN_SCREEN_BPR;
    target->rows = BN39_VISIBLE_LINES;
}

int bn_frontend_scores(BN_Frontend *fe, BN_Input *input, BN_Scores *sc,
                       uint16_t points)
{
    BN_PlanarTarget target;
    BN_ScoresPens pens;
    BN_GameInput in;
    UWORD y;
    UBYTE slot;
    char buf[BN_SCORES_NAME_MAX];
    UBYTE len = 0u;
    ULONG idle;

    if (!fe || !fe->screen || !input || !sc) return 0;
    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS))
        return 0;
    if (!bn40_pipeline_init(&fe->pipeline, &fe->renderer, fe->page, &fe->ring,
                            BN_SCORES_MAP_LINE))
        return 0;
    for (y = BN39_FIELD_LINES; y < BN39_VISIBLE_LINES; ++y) {
        if (!bn39_render_map_scanline(&fe->renderer, fe->page,
                (UWORD)(BN_SCORES_MAP_LINE + (y >> 3)),
                (UBYTE)(y & 7u), &fe->ring, y))
            return 0;
    }
    ring_target(fe, &target);
    scores_pens(fe, &pens);

    slot = bn_scores_insert(sc, points);
    bn_scores_draw_table(&target, sc, &pens, BN_FIELD_X);
    bn_scores_draw_heading(&target, &pens, BN_FIELD_X, slot != 0u);
    if (slot) bn_scores_draw_field(&target, &pens, BN_FIELD_X, slot,
                                   buf, 0u, 1);
    blit_full(fe);

    /* B327-B339 when the score missed the table: just the word and a key.
     * Otherwise LE_NOME, until Return. */
    for (idle = 0; ; ++idle) {
        int raw;
        int changed = 0;

        bn_frontend_wait_frame(fe);
        if (bn_frontend_quit_requested()) return 0;
        bn_frontend_drain_keys(fe, input);
        if (bn_input_take(input, BN_KEY_ESC)) return 0;

        if (slot == 0u) {
            /* ESPERA_TECLA (A14B) gives up after TEMPORIZADOR passes #1E. */
            if (bn_input_take_any(input) >= 0) return 1;
            bn_frontend_read_input(&in);
            if (in.launch) return 1;
            if (idle >= BN_MENU_IDLE_FRAMES) return 2;
            continue;
        }

        while ((raw = bn_input_take_any(input)) >= 0) {
            UBYTE ch = bn_input_ascii(input, (UBYTE)raw);
            if (ch == 13u) {                      /* A58C-A591 */
                UBYTE i;
                if (len == 0u) {                  /* B2F1-B31E */
                    len = (UBYTE)sizeof bn_scores_anon_text;
                    for (i = 0u; i < len; ++i) buf[i] = bn_scores_anon_text[i];
                }
                for (i = 0u; i < BN_SCORES_NAME_CAP; ++i)
                    sc->name[slot][i] = (i < len) ? (UBYTE)buf[i] : 0u;
                sc->name_len[slot] = len;
                bn_scores_save(sc, BN_SCORES_FILENAME);   /* B321 */
                bn_scores_draw_field(&target, &pens, BN_FIELD_X, slot,
                                     buf, len, 0);
                blit_full(fe);
                return 1;
            }
            if (ch == 8u) {                       /* A4EC-A50A */
                if (len) { --len; changed = 1; }
            } else if (ch > 0x1Fu && ch < 0x7Eu &&
                       len < (UBYTE)BN_SCORES_NAME_MAX) {  /* A50D-A53E */
                buf[len++] = (char)bn_scores_fold_key(ch);
                changed = 1;
            }
        }
        if (changed) {
            bn_scores_draw_field(&target, &pens, BN_FIELD_X, slot,
                                 buf, len, 1);
            blit_full(fe);
        }
    }
}

int bn_frontend_game_over(BN_Frontend *fe, BN_Input *input)
{
    BN_PlanarTarget target;
    BN_TextStyle style;
    BN_GameInput in;
    UWORD y;
    int pen_text, pen_shadow;

    if (!fe || !fe->screen || !input) return 0;
    if (!bn38_ring_init(&fe->ring, fe->plane, BN_SCREEN_BPR, BN_RING_ROWS))
        return 0;
    if (!bn40_pipeline_init(&fe->pipeline, &fe->renderer, fe->page, &fe->ring,
                            BN_GAME_OVER_MAP_LINE))
        return 0;

    /* TELA_GAME_OVER calls DESENHA_FASE. Unlike the gameplay viewport, the
     * menu uses all 212 visible rows, so render the final 20 rows as well. */
    for (y = BN39_FIELD_LINES; y < BN39_VISIBLE_LINES; ++y) {
        if (!bn39_render_map_scanline(&fe->renderer, fe->page,
                (UWORD)(BN_GAME_OVER_MAP_LINE + (y >> 3)),
                (UBYTE)(y & 7u), &fe->ring, y))
            return 0;
    }
    blit_full(fe);

    /* AED8-AEF8: TXT_SOMBRA #FF, so the shadow goes all the way round;
     * TXT_ALTO on; #E3 (cyan) on #04 (dark red); spacing 6; at (#64,#60).
     * The text goes straight onto the screen, because the stretching that
     * follows works there. */
    screen_target(fe, &target);
    pen_text = pen_nearest(&fe->renderer, 0xE3u);
    pen_shadow = pen_nearest(&fe->renderer, 0x04u);
    if (pen_text < 0) pen_text = (int)fe->pen_hud_white;
    if (pen_shadow < 0) pen_shadow = (int)fe->pen_black;
    style.pen_text = (UBYTE)pen_text;
    style.pen_shadow = (UBYTE)pen_shadow;
    style.tall = 1u;
    style.advance = 6u;
    style.surround = 0xFFu;
    style.opaque = 0u;
    style.pen_bg = 0u;
    bn_text_draw_styled(&target, bn_game_over_text,
                        (UWORD)sizeof bn_game_over_text,
                        BN_FIELD_X + 0x64, 0x60, &style);

    /* AF0E-AF1A: tall, wide, tall, wide, tall. */
    anim_game_over_tall(fe, &target);
    anim_game_over_wide(fe, &target);
    anim_game_over_tall(fe, &target);
    anim_game_over_wide(fe, &target);
    anim_game_over_tall(fe, &target);

    /* AF1D: ESPERA_TECLA (A14B), which is not a wait without end - it
     * zeroes TEMPORIZADOR and, once that passes #1E, answers as though
     * Return had been pressed. That is what lets the attract cycle walk
     * through this screen on its own. */
    {
        ULONG idle = 0;
        for (;;) {
            bn_frontend_wait_frame(fe);
            if (bn_frontend_quit_requested()) return 0;
            bn_frontend_drain_keys(fe, input);
            if (bn_input_take(input, BN_KEY_ESC)) return 0;
            if (bn_input_take_any(input) >= 0) return 1;
            bn_frontend_read_input(&in);
            if (in.launch) return 1;
            if (++idle >= BN_MENU_IDLE_FRAMES) return 2;
        }
    }
}

/* Rows of the ring that changed under a standing window. Held as a
 * physical ring row: the erase runs before the scroll step, and after
 * it the same pixels answer to a screen row 1 to 16 lower. Two in one
 * frame do not happen in a match, and the honest answer for them is
 * the whole field. */
static void mark_dirty_rows(BN_Frontend *fe, uint16_t top, uint16_t rows)
{
    uint16_t phys;
    UBYTE b;
    if (rows == 0u) return;
    phys = bn38_ring_physical_row(&fe->ring, top);
    if (phys == 0xFFFFu || rows > BN_SCREEN_H) {
        fe->scene_dirty = BN_SCENE_ALL;
        return;
    }
    /* Both buffers show that brick; each puts it right the next time
     * it is drawn. A second erase before a buffer got to the first is
     * rare enough that the honest answer for it is the whole field. */
    for (b = 0; b < BN_DISP_PAGES; ++b) {
        if (fe->dirty_rows[b] != 0u) {
            fe->scene_dirty = BN_SCENE_ALL;
            return;
        }
    }
    for (b = 0; b < BN_DISP_PAGES; ++b) {
        fe->dirty_phys[b] = phys;
        fe->dirty_rows[b] = rows;
    }
}

int bn_frontend_erase_pending_brick(BN_Frontend *fe, const BN_GameState *game)
{
    uint16_t y = game ? (uint16_t)game->pending_brick_y : 0u;
    int erased = bn_brick_erase_pending(&fe->renderer, fe->page, &fe->ring, game);
    /* The ring changed where the window is looking. Sixteen rows of it,
     * not the 192 the whole-field copy used to put back: APAGAR_TIJOLO
     * blanks a 16x16 brick and nothing else. */
    if (erased) mark_dirty_rows(fe, y, 16u);
    return erased;
}

void bn_frontend_present(BN_Frontend *fe, const BN_GameState *game,
                         int show_score)
{
    BN_PlanarTarget target;

    {
        /* THE FLIP, AND THE SCROLL.
         *
         * The frame is built in the buffer that is NOT on screen and
         * shown whole at the end of it. Before two buffers, a thing
         * was gone from the screen between being erased and being
         * drawn again - the ball for 100 to 130 of the 313 lines of a
         * field, the paddles for 144 to 188 - and that is what was
         * making them blink.
         *
         * The window itself is shared: both buffers show the same 212
         * rows of the stage, so SCROLL_PASSO moves it once and both
         * follow. What is NOT shared is how far each buffer has
         * fallen behind, because a buffer is drawn every other frame:
         * `moved` is one frame of scroll, for the window; `shift` is
         * everything since THIS buffer was last drawn, for its
         * objects and its missing rows.
         */
        UWORD origin = fe->ring.origin_row;
        UWORD moved = (UWORD)(fe->last_origin + BN_RING_ROWS - origin);
        UBYTE back;
        UWORD shift;
        int rebased = 0;
        while (moved >= BN_RING_ROWS) moved = (UWORD)(moved - BN_RING_ROWS);
        /* bn38_ring_sync refuses a step larger than 16, so anything
         * above that is not a scroll: it is the ring having been
         * rebuilt under us by a menu or a restart. The window stays
         * where it is and the field is copied into it. */
        if (moved > 16u) {
            moved = 0u;
            fe->scene_dirty = BN_SCENE_ALL;
        }
        /* Safe mode pins the window as well as copying every frame,
         * so `Breaker safe` is the v0.50 display exactly: one fixed
         * 212-row window, the field copied into it. It still flips,
         * because the flip is what the two buffers are for. */
        if (fe->always_copy) moved = 0u;

        if (moved != 0u) {
            if (moved > fe->disp_origin) {
                /* Out of room above. The window goes back to the foot
                 * of both buffers and both are filled from scratch -
                 * two frames of it, and neither is seen half done. */
                fe->disp_origin = (uint16_t)(BN_DISP_ROWS - BN_SCREEN_H);
                fe->scene_dirty = BN_SCENE_ALL;
                rebased = 1;
            } else {
                fe->disp_origin = (uint16_t)(fe->disp_origin - moved);
            }
        }

        back = (UBYTE)(fe->back ^ 1u);
        fe->back = back;
        set_window_planes(fe);

        shift = (UWORD)(fe->buf_origin[back] + BN_RING_ROWS - origin);
        while (shift >= BN_RING_ROWS) shift = (UWORD)(shift - BN_RING_ROWS);
        /* Two frames of scroll at most 16 rows each. Past that the
         * ring was rebuilt, and this buffer knows nothing. */
        if (shift > 32u) {
            shift = 0u;
            fe->scene_dirty = BN_SCENE_ALL;
        }
        if (shift != 0u) fe->hud_on_screen &= (UBYTE)~BN_PAGE_BIT(back);

        hud_target(fe, &target);
        {
            int full = fe->always_copy || rebased ||
                       (fe->scene_dirty & BN_PAGE_BIT(back)) != 0u;
            if (!full) {
                /* Where this buffer's own objects were. They did not
                 * move in it, so they are `shift` rows further down
                 * the window than when they were drawn. */
                bn_sprite_blit_begin(&fe->sprite_blit);
                if (!bn_sprite_blit_restore(&fe->sprite_blit, &target,
                                            &fe->ring, shift, back)) {
                    full = 1;
                }
                bn_sprite_blit_end(&fe->sprite_blit);
            }
            /* Screen rows 0 to `shift` - 1 are new to this buffer's
             * window and hold nothing; row `shift` holds the top rule
             * it painted at its own row 0. Those come out of the
             * ring, and nothing else does. */
            if (!full && shift != 0u)
                (void)blit_field_rows(fe, 0u, (UWORD)(shift + 1u));
            if (!full && fe->dirty_rows[back] != 0u) {
                /* A brick was erased in the ring under a window that
                 * may have scrolled since: name the rows by the
                 * origin standing now. */
                UWORD y = (UWORD)(fe->dirty_phys[back] + BN_RING_ROWS - origin);
                while (y >= BN_RING_ROWS) y = (UWORD)(y - BN_RING_ROWS);
                if (y < (UWORD)BN39_FIELD_LINES) {
                    UWORD n = fe->dirty_rows[back];
                    if ((UWORD)(y + n) > (UWORD)BN39_FIELD_LINES)
                        n = (UWORD)(BN39_FIELD_LINES - y);
                    (void)blit_field_rows(fe, y, n);
                }
            }
            if (!full) paint_rules(fe);
            if (full) {
                blit_ring(fe);
                fe->hud_on_screen &= (UBYTE)~BN_PAGE_BIT(back);
            }
        }
        fe->dirty_rows[back] = 0u;
        fe->buf_origin[back] = origin;
        fe->last_origin = origin;
        fe->scene_dirty &= (UBYTE)~BN_PAGE_BIT(back);
    }
    /* From here the draws are recorded against the buffer being
     * drawn, so that the next time it comes round it knows what to
     * put right. */
    bn_sprite_blit_begin_frame(&fe->sprite_blit, fe->back);
    /* The field put right in the back buffer, and the target the
     * objects will be drawn into. */
    /* Only the sound effect. The music is the vertical blank's now. */
    bn_audio_update(&fe->audio, &game->sound);

    /* Paint back to front, which on the MSX is highest slot number first:
     * the ball is slots 16-17, the scoreboard 8-15, the paddles 0-7. */
    /* RASTRO_BOLA's four circles, under the ball. Sprite slots 18-21 are
     * coloured 9 and 13 alternately, the same blue and cyan as the paddles,
     * and the trail is drawn before the ball because the ball is slots
     * 16-17 and the MSX paints the highest slot number first. */
    bn_sprite_blit_begin(&fe->sprite_blit);
    /* One clump: the four trail circles are the ball's own last four
     * positions, so they and the ball fit in one rectangle. */
    bn_sprite_blit_group(&fe->sprite_blit, 0u);
    if (!game->game_over && !game->mode_elevator) {
        uint8_t i;
        for (i = 0; i < BN_TRAIL_COUNT; ++i) {
            uint8_t pat = game->trail_pattern[i];
            if (pat < BN_TRAIL_FIRST || pat > BN_TRAIL_LAST) continue;
            (void)bn_sprite_blit_draw(&fe->sprite_blit, &target, fe->page, pat,
                     BN_FIELD_X + (int)game->trail_x[i] - BN_SPR_ORIGIN,
                     (int)game->trail_y[i] - BN_SPR_ORIGIN,
                     (i & 1u) ? fe->pen_paddle_front : fe->pen_paddle_back);
        }
    }

    /* During the loss pause FISICA_BOLA returns at 9C53 without touching
     * SPR_BOLA, so the ball stays on screen where it stopped. Only the
     * elevator hides it (9C29 writes #C8). */
    if (!game->game_over && !game->mode_elevator) {
        bn_sprite_blit_ball(&fe->sprite_blit, &target, fe->page,
                            BN_FIELD_X + (int)(game->ball_x >> 8),
                            (int)(game->ball_y >> 8), game->ball_frame,
                            fe->pen_ball_back, fe->pen_ball_front);
    }
    /* Nothing may read or write those planes until the last blit is in. */
    bn_sprite_blit_end(&fe->sprite_blit);

    /* THE PADDLES COME BEFORE THE SCOREBOARD NOW.
     *
     * The original paints highest sprite slot first - the ball is
     * 16-17, the scoreboard 8-15, the paddles 0-7 - so the paddles
     * went last, on top of everything. They cannot reach the band:
     * RAQ2 sits at row 182 and is 16 rows of a 192-row field, and
     * the band starts at 192. Nothing overlaps, so the picture is the
     * same and the paddles stop being the last thing drawn - they
     * were off the screen for 144 to 188 lines of every field because
     * of it. With two buffers that no longer shows, but it is still
     * the right order and it costs nothing.
     */
    /* RAQ1_Y #DC is the hidden-paddle sentinel. */
    bn_sprite_blit_begin(&fe->sprite_blit);
    /* And one clump each: a paddle is four cells of 16 pixels
     * touching, on one row. */
    bn_sprite_blit_group(&fe->sprite_blit, 1u);
    if (game->paddle_y != BN_SPR_PADDLE_HIDDEN) {
        bn_sprite_blit_paddle(&fe->sprite_blit, &target, fe->page,
                              BN_FIELD_X + (int)game->paddle_x,
                              (int)game->paddle_y, game->paddle_width,
                              fe->pen_paddle_back, fe->pen_paddle_front);
    }
    bn_sprite_blit_group(&fe->sprite_blit, 2u);
    bn_sprite_blit_paddle(&fe->sprite_blit, &target, fe->page,
                          BN_FIELD_X + (int)game->paddle2_x, BN_PADDLE2_Y,
                          game->paddle_width,
                          fe->pen_paddle_back, fe->pen_paddle_front);
    bn_sprite_blit_end(&fe->sprite_blit);
    /* The trail, the ball and the two paddles in one stretch: the
     * whole of what the Blitter draws, and the stage it took. */

    /* MOSTRA_PLACAR's two rows. The original redraws them every frame and
     * so did this, at 284 of the 313 lines of the field; the picture is
     * the same one almost every time, so it is drawn once into its own
     * strip and copied in. */
    if (!hud_strip_current(fe, game, show_score)) {
        hud_strip_build(fe, game, show_score);
        fe->hud_on_screen = 0u;      /* neither buffer has the new one */
    }
    /* An object that reached past the foot of the field wrote into the
     * band. The strip goes back over it here, in this same frame, which
     * is what lets the next frame repair from the ring instead of
     * copying the whole field. */
    if (bn_sprite_blit_band_touched(&fe->sprite_blit, fe->back)) {
        fe->hud_on_screen &= (UBYTE)~BN_PAGE_BIT(fe->back);
    }
    /* Nothing else writes the band, so once the strip is in it the copy
     * is only needed again when the strip changed or the field copy
     * repainted the band underneath. */
    if ((fe->hud_on_screen & BN_PAGE_BIT(fe->back)) == 0u) {
        hud_strip_blit(fe);
        fe->hud_on_screen |= BN_PAGE_BIT(fe->back);
    }

    /* The frame is whole in the new window, so the window may be shown.
     * The copper reloads the bitplane pointers at the next vertical
     * blank, which is after this returns: nothing half drawn ever
     * reaches the screen through the move itself.
     *
     * Charged to `copy`, because this is what the copy became. */
    show_window(fe);
}

/* The frame's pace. It takes the frontend because every caller has one
 * and because a future wait may need it; the wait itself is the
 * vertical blank and nothing else. */
/* How many frames a pixel of background drift takes. At 4 the checker
 * crosses its own 16 pixel period in a little over a second, which
 * reads as a slow slide behind the bricks rather than as movement of
 * the field. */
#define BN_BG_SCROLL_FRAMES 4u

/* Turn the background's three colours with the stage.
 *
 * The level is not an event - MOSTRA_PLACAR reads it off NIVEL_VRAM -
 * so there is no tick to hang a colour swap on, and swapping mid-scroll
 * would show as a line travelling up the field. The colour is a
 * function of that same NIVEL_VRAM instead, so it moves with the
 * scroll and no seam can form. Off unless asked for: without it the
 * game stays the blue the original is. */
static void bg_tint_frame(BN_Frontend *fe)
{
    uint16_t pens[BN_BGSPR_PEN_COUNT];
    uint16_t nivel_vram;
    uint8_t i;

    nivel_vram = (uint16_t)((fe->pipeline.source_map_line + 8u) &
                            BN39_MAP_LINE_MASK);
    if (fe->bg_tint_known && nivel_vram == fe->bg_tint_line) return;
    fe->bg_tint_line = nivel_vram;
    fe->bg_tint_known = 1u;

    if (!bn_bg_tint_pens(nivel_vram, pens)) return;
    for (i = 0; i < BN_BGSPR_PEN_COUNT; ++i) {
        uint16_t c = pens[i];
        SetRGB4(&fe->screen->ViewPort, (ULONG)bn_bgsprite_pens[i],
                (ULONG)((c >> 8) & 15u), (ULONG)((c >> 4) & 15u),
                (ULONG)(c & 15u));
    }
}

void bn_frontend_wait_frame(BN_Frontend *fe)
{
    if (!fe) return;
    WaitTOF();
    /* The background drifts on its own, which is the whole point of
     * having moved it off the bitplanes: nothing else in the frame
     * does any work for it. */
    if (fe->bgspr.on && ++fe->bg_tick >= BN_BG_SCROLL_FRAMES) {
        fe->bg_tick = 0u;
        bn_bgsprite_hw_scroll(&fe->bgspr, ++fe->bg_phase);
    }
    if (fe->bgspr.on && fe->bg_tint_on) bg_tint_frame(fe);
}































void bn_frontend_set_always_copy(BN_Frontend *fe, int on)
{
    if (fe) fe->always_copy = on ? 1u : 0u;
}



const char *bn_frontend_error(const BN_Frontend *fe)
{
    return fe->error;
}
