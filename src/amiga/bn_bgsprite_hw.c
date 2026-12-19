#include <exec/memory.h>
#include <graphics/gfxbase.h>
#include <graphics/view.h>
#include <proto/exec.h>
#include <inline/exec_protos.h>
#include <string.h>
#include <stdio.h>
#include "bn_bgsprite_hw.h"
#include "bn_bgsprite_plan.h"

extern struct ExecBase *SysBase;

/* Full by default; `Breaker nobg` and `Breaker bg1` turn it down. */
uint8_t bn_bgsprite_mode = 2u;

/* Each step says so before it runs, so that when the machine stops the
 * last line printed is the step that stopped it. The Guru takes the
 * program down but leaves the Shell's output standing.
 *
 * Quiet unless `Breaker bgtrace` asks for it. This is kept rather than
 * deleted because it earned its place: the #8000000B of v0.70 had
 * survived a reading of every offset by hand, and these lines found it
 * in one run, on the line that called SetRGB32 with pen 68 of a
 * 64-entry ColorMap. The next such fault will want them again. */
uint8_t bn_bgsprite_trace = 0u;

/* See the header: the band around the picture, written into COLOR00. */
uint16_t bn_bgsprite_color0_in  = 0u;
uint16_t bn_bgsprite_color0_out = 0u;
uint16_t bn_bgsprite_last_line  = 0u;

static void step(const char *what)
{
    if (!bn_bgsprite_trace) return;
    printf("bg: %s\n", what);
    fflush(stdout);
}

static struct GfxBase *GfxBase = 0;

/* The six graphics calls this needs, written out the way the rest of
 * the Amiga side writes its library calls. The NDK's inline header
 * would bring them, but it drags in declarations this compiler will
 * not parse cleanly, and the project builds with no warnings.
 *
 * Offsets, from graphics.library's own table: CBump -366, CMove -372,
 * CWait -378, FreeVPortCopLists -540 and UCopperListInit -594. All of
 * them are older than AGA, so none needs a version test. */
static void __CBump(__reg("a6") struct GfxBase *,
                    __reg("a1") struct UCopList *) = "\tjsr\t-366(a6)";
static LONG __CMove(__reg("a6") struct GfxBase *,
                    __reg("a1") struct UCopList *,
                    __reg("d0") APTR, __reg("d1") LONG) = "\tjsr\t-372(a6)";
static LONG __CWait(__reg("a6") struct GfxBase *,
                    __reg("a1") struct UCopList *,
                    __reg("d0") LONG, __reg("d1") LONG) = "\tjsr\t-378(a6)";
static void __FreeVPortCopLists(__reg("a6") struct GfxBase *,
                                __reg("a0") struct ViewPort *)
    = "\tjsr\t-540(a6)";
static void __UCopperListInit(__reg("a6") struct GfxBase *,
                              __reg("a0") struct UCopList *,
                              __reg("d0") LONG) = "\tjsr\t-594(a6)";
#define CBump(c)                __CBump(GfxBase, (c))
#define CMove(c,d,v)            __CMove(GfxBase, (c), (d), (v))
#define CWait(c,v,h)            __CWait(GfxBase, (c), (v), (h))
#define FreeVPortCopLists(vp)   __FreeVPortCopLists(GfxBase, (vp))
#define UCopperListInit(c,n)    __UCopperListInit(GfxBase, (c), (n))

/* The copper list macros, written out rather than taken from
 * gfxmacros.h: that header's versions differ between NDK releases, and
 * what they do is two calls. */
#define BN_CMOVE(c,reg,val)  do { CMove((c), (APTR)(ULONG)(reg), (LONG)(val)); \
                                  CBump(c); } while (0)
#define BN_CWAIT(c,v,h)      do { CWait((c), (LONG)(v), (LONG)(h)); \
                                  CBump(c); } while (0)
#define BN_CEND(c)           BN_CWAIT((c), 10000L, 255L)


#define CUSTOM        0xDFF000UL
#define REG_BPLCON2   (CUSTOM + 0x104UL)
#define REG_FMODE     (CUSTOM + 0x1FCUL)
#define REG_SPRPT(s)  (CUSTOM + 0x120UL + (ULONG)(s) * 4UL)
#define REG_SPRPOS(s) (CUSTOM + 0x140UL + (ULONG)(s) * 8UL)
#define REG_SPRCTL(s) (CUSTOM + 0x142UL + (ULONG)(s) * 8UL)
#define REG_COLOR00   (CUSTOM + 0x180UL)

/* Where in the line COLOR00 changes hands, in colour clocks - half a
 * lores pixel count, which is what CWait takes.
 *
 * The left one is the display window's own edge, BN_BGPLAN_DIW_X.
 *
 * The right one CANNOT be: the window ends at colour clock 224 and a
 * Copper wait reaches 222. Measured the hard way, twice. At 224 the
 * write never happened at all and the right overscan stayed black
 * while the left went grey. At 220 it happened but landed late, and
 * left a thread of black some six pixels wide past the edge of the
 * picture.
 *
 * So the change is made EARLY, inside the picture, at colour clock
 * 210. Nothing is lost by it: the picture's last 32 pixels are the
 * border margin, which begins at colour clock 208, so the Copper is
 * painting those pixels the colour the bitplanes already give them -
 * and pen 0 is the only one it can reach, the margin being solid
 * border colour in every plane. */
#define BN_COL_X_IN   ((LONG)(BN_BGPLAN_DIW_X >> 1))
#define BN_COL_X_OUT  210L

/* No SPRBANK, and no colours written from here.
 *
 * AGA's SPRBANK would point the sprites at colours the game does not
 * use, and BPLCON3's bank would be how to write them. Neither took on
 * the A1200 on 2026-12-15: the sprites came out in the game's colours
 * 20..27, and the colour writes landed in the game's own palette and
 * repainted the title screen. Both are extended registers, and making
 * them answer would mean rebuilding BPLCON0, which cannot be read
 * back.
 *
 * So the colours are brought to the pens instead. A sprite pair reads
 * a fixed four of the first 32 pens, and bn39_reserve_pens puts the
 * background's three colours on exactly those, for both pairs. From
 * here there is nothing to do: the frontend writes the palette with
 * SetRGB4 as it always has. */

/* Pair 2/3 takes the bank's colours 4..7, pair 4/5 takes 8..11. Both
 * pairs show the same pattern, so both get the same three colours -
 * the duplication R-Type 2's copper list does for all four pairs. */
static const uint8_t bn_pair_base[2] = { 4u, 8u };

/* BPLCON2: the bitplanes in front of the sprites, and EHB kept dead.
 *
 * Two things were got wrong here on the way, both seen on the A1200 on
 * 2026-12-15 and both from writing this register with a value built
 * from scratch:
 *
 *   - PFxP says how far forward a playfield sits, and the sense is the
 *     opposite of what it reads like: 4 puts the playfield BEHIND all
 *     eight sprites - it is what Intuition uses, because the mouse
 *     pointer has to be in front - and 0 puts it in front. With 4 the
 *     background drew over the title's own text.
 *
 *   - Bit 9 is KILLEHB, and six bitplanes in lores are Extra Half
 *     Brite unless it is set. Clearing it turned the whole screen's
 *     colours 32..63 into half-bright copies of 0..31: the frame went
 *     from grey to gold and the text from orange to blue. The screen
 *     is six planes deep, so this bit is not optional.
 *
 * Everything else in the register is left at zero, which is what a
 * single playfield with no genlock wants. */
#define BN_BPLCON2_KILLEHB 0x0200u
#define BN_BPLCON2 ((uint16_t)(BN_BPLCON2_KILLEHB | (0u << 3) | 0u))

/* FMODE: sprites 64 pixels wide, bitplanes left as the system has them.
 *
 * Bits 2 and 3 are SPR32 and SPAGEM, and both together give the widest
 * sprite. Bits 0 and 1 are the BITPLANES' fetch width, and this
 * register cannot be read back - so they have to be written to the
 * value the system is already using, and getting that wrong tears the
 * whole screen.
 *
 * Measured, not guessed: writing 0 there on 2026-12-15 turned the
 * A1200's display into diagonal ribbons, and writing 3 brought it
 * back. Intuition fetches 64 bits a time for this screen. */
#define BN_FMODE_SPR64  0x000Cu
#define BN_FMODE_BPL64  0x0003u
#define BN_FMODE ((uint16_t)(BN_FMODE_SPR64 | BN_FMODE_BPL64))

const uint8_t bn_bgsprite_pens[BN_BGSPR_PEN_COUNT] = {
    21u, 22u, 23u,   /* sprites 2 and 3 */
    25u, 26u, 27u    /* sprites 4 and 5 */
};

int bn_bgsprite_colors(const uint8_t *page, uint8_t *colors)
{
    BN_BgPattern pat;
    uint8_t i;

    if (!page || !colors) return 0;
    if (!bn_bgsprite_pattern(page, 0u, BN_BGPLAN_FIELD_X / 8u, &pat)) return 0;
    /* Pen 0 of the sprite is the transparent one, so the three that
     * follow are the ones that need a pen - once for each pair. */
    for (i = 0; i < 3u; ++i) {
        colors[i]     = pat.pen_color[i + 1u];
        colors[i + 3u] = pat.pen_color[i + 1u];
    }
    return 1;
}


static int emit_list(BN_BgSpriteHw *hw, struct UCopList *ucl)
{
    BN_BgPlanStep steps[BN_BGPLAN_STEPS];
    uint8_t n, i, band;
    uint16_t line, total;
    ULONG addr = (ULONG)hw->live;

    n = bn_bgsprite_plan_line(steps, (uint8_t)BN_BGPLAN_STEPS);
    if (!n) return 0;
    /* Mode 1 keeps only each sprite's first showing: no repositioning,
     * so no wait, and a list short enough to rule the size in or out. */
    if (bn_bgsprite_mode == 1u) n = (uint8_t)BN_BGSPR_COUNT;

    /* The playfield priority goes after a wait for the first line, so
     * it lands after whatever Intuition sets up for the ViewPort
     * rather than before it. */
    BN_CWAIT(ucl, 0L, 0L);
    BN_CMOVE(ucl, REG_BPLCON2, BN_BPLCON2);
    BN_CMOVE(ucl, REG_FMODE, BN_FMODE);
    for (i = 0; i < (uint8_t)BN_BGSPR_COUNT; ++i) {
        uint8_t s = (uint8_t)(BN_BGPLAN_FIRST_SPR + i);
        BN_CMOVE(ucl, REG_SPRPT(s), (UWORD)(addr >> 16));
        BN_CMOVE(ucl, REG_SPRPT(s) + 2UL, (UWORD)(addr & 0xFFFFu));
    }

    /* Then, for every line of the field, the showings in the order the
     * plan put them. A wait of 0 means the sprite has not been used yet
     * on this line and needs none.
     *
     * The band's two writes wrap each line: the picture's colour 0 at
     * the left edge of the display window, the border colour at the
     * right. Everything the Copper emits for a line has to climb in
     * horizontal position or the wait falls through to the next line,
     * so the left write goes before the sprites and the right write
     * after them - which they do: the field starts 32 pixels into the
     * window, so no sprite ever waits as early as the left edge. */
    band = (uint8_t)(bn_bgsprite_last_line != 0u);
    total = band ? bn_bgsprite_last_line : (uint16_t)BN_BGPLAN_LINES;
    for (line = 0; line < total; ++line) {
        /* Past the last line of the field, the sprites are switched
         * off. Writing SPRxPOS restarts a sprite, so the last write of
         * the loop would keep it showing into the scoreboard below -
         * which it did on the A1200, as a band of checker across the
         * bottom frame. A position and control of zero stops it. This
         * sits at the head of the line, before the band's left write,
         * because its wait is at horizontal zero. */
        if (line == (uint16_t)BN_BGPLAN_LINES) {
            BN_CWAIT(ucl, (LONG)line, 0L);
            for (i = 0; i < (uint8_t)BN_BGSPR_COUNT; ++i) {
                uint8_t s2 = (uint8_t)(BN_BGPLAN_FIRST_SPR + i);
                BN_CMOVE(ucl, REG_SPRPOS(s2), 0u);
                BN_CMOVE(ucl, REG_SPRCTL(s2), 0u);
            }
        }
        if (band) {
            BN_CWAIT(ucl, (LONG)line, BN_COL_X_IN);
            BN_CMOVE(ucl, REG_COLOR00, bn_bgsprite_color0_in);
        }
        if (line < (uint16_t)BN_BGPLAN_LINES) {
            for (i = 0; i < n; ++i) {
                if (steps[i].wait_x)
                    BN_CWAIT(ucl, line, steps[i].wait_x >> 1);
                BN_CMOVE(ucl, REG_SPRPOS(steps[i].sprite),
                         (UWORD)bn_bgsprite_plan_pos(&steps[i], line));
            }
        }
        if (band) {
            BN_CWAIT(ucl, (LONG)line, BN_COL_X_OUT);
            BN_CMOVE(ucl, REG_COLOR00, bn_bgsprite_color0_out);
        }
    }
    /* With no band there is still the sprite shutdown to emit. */
    if (!band) {
        BN_CWAIT(ucl, (LONG)BN_BGPLAN_LINES, 0L);
        for (i = 0; i < (uint8_t)BN_BGSPR_COUNT; ++i) {
            uint8_t s3 = (uint8_t)(BN_BGPLAN_FIRST_SPR + i);
            BN_CMOVE(ucl, REG_SPRPOS(s3), 0u);
            BN_CMOVE(ucl, REG_SPRCTL(s3), 0u);
        }
    }
    BN_CEND(ucl);
    return 1;
}

int bn_bgsprite_hw_open(BN_BgSpriteHw *hw, struct ViewPort *vp,
                        const uint8_t *page, const BN39_Renderer *r,
                        void *gfx_base)
{
    BN_BgPattern pat;
    LONG want;

    if (!hw || !vp || !page || !r || !gfx_base) return 0;
    memset(hw, 0, sizeof *hw);
    GfxBase = (struct GfxBase *)gfx_base;
    hw->vp = vp;

    if (!bn_bgsprite_mode) { hw->error = "background sprites off"; return 0; }
    step("reading the pattern");
    if (!bn_bgsprite_pattern(page, 0u, BN_BGPLAN_FIELD_X / 8u, &pat)) {
        hw->error = "the field's background is not the four colour checker";
        return 0;
    }

    step("asking for memory");
    hw->phases = (uint8_t *)AllocMem(BN_BGSPR_BLOCK, MEMF_FAST);
    if (!hw->phases)
        hw->phases = (uint8_t *)AllocMem(BN_BGSPR_BLOCK, MEMF_PUBLIC);
    hw->live = (uint8_t *)AllocMem(BN_BGSPR_BYTES, MEMF_CHIP | MEMF_CLEAR);
    if (!hw->phases || !hw->live) {
        hw->error = "no memory for the background sprite";
        bn_bgsprite_hw_close(hw);
        return 0;
    }

    /* The plan places every showing at an odd hardware pixel, and the
     * ninth bit of that lives in the data's control word, shared by all
     * of them - so the plan and the data have to agree on it. */
    {
        BN_BgPlanStep first[BN_BGPLAN_STEPS];
        uint16_t hstart;
        if (!bn_bgsprite_plan_line(first, (uint8_t)BN_BGPLAN_STEPS)) {
            hw->error = "the copper plan came out empty";
            bn_bgsprite_hw_close(hw);
            return 0;
        }
        hstart = first[0].x;
        step("building the phases");
        if (!bn_bgsprite_build_phases(&pat, hw->phases, BN_BGSPR_BLOCK,
                                      BN_BGPLAN_DIW_Y, hstart)) {
            hw->error = "the sprite phases would not build";
            bn_bgsprite_hw_close(hw);
            return 0;
        }
    }
    memcpy(hw->live, hw->phases, BN_BGSPR_BYTES);

    step("allocating the copper list");
    hw->ucl = (struct UCopList *)AllocMem(sizeof(struct UCopList),
                                          MEMF_PUBLIC | MEMF_CLEAR);
    if (!hw->ucl) {
        hw->error = "no memory for the copper list";
        bn_bgsprite_hw_close(hw);
        return 0;
    }
    /* One move per showing, one wait for all but each sprite's first,
     * plus the handful at the top and the end. */
    want = (LONG)BN_BGPLAN_LINES *
           ((LONG)BN_BGPLAN_STEPS * 2L - (LONG)BN_BGSPR_COUNT) + 32L;
    /* Four more on every line of the picture for the band: a wait and
     * a move at each edge of the display window. */
    want += 4L * (LONG)bn_bgsprite_last_line;
    if (bn_bgsprite_trace) {
        printf("bg: copper list of %ld instructions\n", (long)want);
        fflush(stdout);
    }
    fflush(stdout);
    UCopperListInit(hw->ucl, want);
    step("writing the copper list");
    if (!emit_list(hw, hw->ucl)) {
        hw->error = "the copper list would not build";
        bn_bgsprite_hw_close(hw);
        return 0;
    }

    /* From here the ViewPort owns the list: FreeVPortCopLists frees it,
     * and freeing it here as well would free it twice. */
    step("attaching it to the ViewPort");
    Forbid();
    vp->UCopIns = hw->ucl;
    Permit();
    hw->ucl = 0;
    hw->on = 1u;
    step("attached");
    return 1;
}

void bn_bgsprite_hw_scroll(BN_BgSpriteHw *hw, uint16_t phase)
{
    uint8_t k;
    if (!hw || !hw->on || !hw->live || !hw->phases) return;
    k = (uint8_t)(phase % BN_BGSPR_PHASES);
    if (k == hw->phase) return;
    hw->phase = k;
    /* The data the hardware is reading is swapped whole. The control
     * words are the same in every phase, so the sprite does not move -
     * only the pattern inside it does. */
    memcpy(hw->live, hw->phases + bn_bgsprite_phase_offset(k),
           BN_BGSPR_BYTES);
}

void bn_bgsprite_hw_close(BN_BgSpriteHw *hw)
{
    if (!hw) return;
    if (hw->on && hw->vp) {
        Forbid();
        hw->vp->UCopIns = 0;
        Permit();
        FreeVPortCopLists(hw->vp);
        hw->on = 0u;
    }
    if (hw->ucl) {   /* only if it was never handed over */
        FreeMem(hw->ucl, sizeof(struct UCopList));
        hw->ucl = 0;
    }
    if (hw->live) { FreeMem(hw->live, BN_BGSPR_BYTES); hw->live = 0; }
    if (hw->phases) { FreeMem(hw->phases, BN_BGSPR_BLOCK); hw->phases = 0; }
    hw->vp = 0;
}
