#ifndef BN_FRONTEND_H
#define BN_FRONTEND_H

/* Amiga AGA frontend for Breaker Native.
 *
 * This is the display and input side of the game: it owns the custom screen,
 * the six Chip RAM bitplanes behind the scroll ring, the palette taken from
 * the original map, and the joystick decode. It must never contain gameplay
 * rules: those live in src/game.
 *
 * Target: A1200 / 68020 / AGA / 2 MB Chip RAM, built with VBCC (+aos68k). */

#include <stdint.h>
#include "bn_input.h"
#include "bn_scores.h"
#include "bn_game_core.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_hud.h"
#include "bn_audio.h"
#include <exec/interrupts.h>
#include "bn_sprite_blit.h"

struct Screen; /* opaque here so this header stays free of Amiga includes */

#define BN_SCREEN_W       320u
/* The MSX shows 212 lines of the 256-line page; see BN39_VISIBLE_LINES. */
#define BN_SCREEN_H       BN39_VISIBLE_LINES
#define BN_SCREEN_BPR      40u
#define BN_SCREEN_DEPTH     6u

/* The ring needs 16 rows of slack above the visible 256 for the scroll phase. */
#define BN_RING_ROWS      272u
#define BN_RING_BYTES     (BN_SCREEN_BPR * BN_RING_ROWS)

/* THE DISPLAY BUFFER.
 *
 * The field used to be copied out of the ring into a 212-row screen
 * every time the stage moved - 46 080 bytes, 321 raster lines of a
 * 313-line field, on 45% of frames. That copy was also what made the
 * ball, the paddles and the bricks blink: for those 321 lines the
 * screen held the stage with nothing drawn on it, and a frame measured
 * off the recording of the v0.50 shows exactly that, with the frames
 * either side of it whole.
 *
 * So the screen does not hold a copy of the window any more: it IS a
 * window into a buffer far taller than the display, and scrolling is
 * six bitplane pointers moving. The window walks UP the buffer, because
 * the original scrolls by decrementing SCROLL_Y and the picture slides
 * down; when it runs out of room above, one copy puts it back at the
 * bottom and it starts again. With 768 rows of slack and about one row
 * of scroll in every other frame, that is one copy in some 1 400
 * frames - under half a minute of play - against one in two. */
/* DOIS BUFFERS.
 *
 * Tirar a copia nao acabou com o piscar, so com a parte dele que era
 * do cenario. Medido na v0.51: apagar e redesenhar os quatorze
 * objetos custa 150 das 213 linhas do quadro, e entre o apagar e o
 * redesenhar um objeto nao esta na tela - a bola por 100 a 130
 * linhas, as raquetes por 144 a 188, mais da metade de um campo.
 *
 * Com dois buffers o quadro e montado fora do ar e so aparece
 * inteiro. Ficou barato porque a copia inteira acabou: era ela que
 * tornaria o duplo buffer caro, tendo de rodar em quase todo quadro
 * porque cada buffer esta dois quadros atras do outro. */
#define BN_DISP_PAGES       2u
#define BN_DISP_SLACK     512u
#define BN_DISP_ROWS      (BN_SCREEN_H + BN_DISP_SLACK)
#define BN_DISP_BYTES     ((uint32_t)BN_SCREEN_BPR * (uint32_t)BN_DISP_ROWS)

/* The original 256-pixel MSX field, centred in the 320-pixel display. */
#define BN_FIELD_X         32

/* Pens above the 60 colours the map palette uses. */
/* Pens are resolved at open time: most of the original's sprite colours are
 * already in the map palette, and only the missing ones take one of the pens
 * above it. See resolve_pens() in bn_frontend.c. */
/* The MAP LINE the original draws at the top of the viewport for the first
 * stage: BN_GAME_START_LINE (NIVEL_VRAM #1F18, set by JOGO at B91D) less
 * the eight lines DESENHA_FASE goes back. So it draws #1F10..#1F2F, which
 * is exactly the grid in bn_game_map_initial.h. Not a pixel address. */
#define BN_MAP_START_LINE  (BN_GAME_START_LINE - 8u)

/* TELA_TITULO (AF6D) sets NIVEL_VRAM #1F80, so DESENHA_FASE draws from
 * #1F78. The logo is part of the map - no font needed for it. The four text
 * lines the original prints over it do need the BIOS font; see ROADMAP.md. */
#define BN_TITLE_MAP_LINE  0x1F78u

/* RAQ2 sits at a fixed Y; MOVE_RAQUETES never moves it vertically. */
#define BN_PADDLE2_Y   0xB6

/* The frame's work, cut where one kind of work ends and another begins.
 * In the order they run: the game's own step and logic; the brick erase
 * and the scroll pipeline; the ring copied into the screen; the music and
 * audio tick; and the objects drawn over it. */

/* The three blocks whose memory the summary reports. The scoreboard
 * strip and the page are read and written by the CPU alone and belong
 * in Fast RAM; the sprite pattern table is fetched by the Blitter and
 * has to be Chip. On 2026-12-14 the first two were coming out of Chip,
 * which cost 15 lines a frame and made a strip rebuild cost a whole
 * field, so where they land is no longer left to assumption. */

#include "bn_bgsprite_hw.h"

typedef struct BN_Frontend {
    struct Screen       *screen;
    struct Window       *window;   /* backdrop, for IDCMP_RAWKEY only */
    uint16_t            *blank_pointer; /* invisible Intuition sprite in Chip RAM */
    BN38_PlanarRing      ring;
    /* The six Chip RAM planes the display reads, BN_DISP_ROWS rows each,
     * and where in them the 212 visible rows begin. The screen's BitMap
     * carries that same base in its Planes[], so everything that writes
     * through RastPort.BitMap->Planes[] writes into the window without
     * knowing the buffer is there. */
    uint8_t             *disp[BN_DISP_PAGES][BN38_PLANES];
    uint16_t             disp_origin;
    /* The buffer this frame draws into and shows at the end of it. */
    uint8_t              back;
    /* The ring origin each buffer was last drawn at, which is how far
     * the window has slid since - two frames' worth, not one. */
    uint16_t             buf_origin[BN_DISP_PAGES];
    /* Rows of the ring that changed under a standing window - a brick
     * erased - held as a PHYSICAL ring row so a scroll between the
     * erase and the present cannot misplace them. */
    uint16_t             dirty_phys[BN_DISP_PAGES];
    uint16_t             dirty_rows[BN_DISP_PAGES];
    BN39_Renderer        renderer;
    /* The checkered background, drawn by the hardware sprites instead
     * of the bitplanes so it can slide on its own. */
    BN_BgSpriteHw        bgspr;
    uint16_t             bg_phase;
    uint8_t              bg_tick;
    uint8_t              bg_tint_on;    /* colour turns with the stage */
    uint8_t              bg_tint_known;
    uint16_t             bg_tint_line;
    BN40_ScrollPipeline  pipeline;
    uint8_t             *page;
    uint8_t             *plane[BN38_PLANES];
    uint8_t              pen_border;      /* COR_BORDA #49 */
    uint8_t              pen_black;       /* SCREEN 8 colour #00 */
    uint8_t              pen_paddle_back; /* sprite colour  9, #00F */
    uint8_t              pen_paddle_front;/* sprite colour 13, #0FF */
    uint8_t              pen_ball_front;  /* sprite colour 10, #F00 */
    uint8_t              pen_ball_back;   /* sprite colour 14, #FF0 */
    uint8_t              pen_hud_white;   /* sprite colour 15, #FFF */
    uint8_t              pen_bonus[BN_BONUS_COUNT];
    uint8_t              pen_count;
    BN_Audio             audio;
    BN_Music             music;
    /* How much of each PAL frame the work takes, in raster lines out of 313.
     * Past the whole frame WaitTOF waits for the next one and everything -
     * the music above all - runs at half speed. The frame is added up from
     * its stages, not measured as one stretch: a stretch longer than a
     * whole field comes back from the raster counter as a small number,
     * and that is what hid the overruns of the first readings. */
    /* The scoreboard, drawn once into a 16-row strip of its own and copied
     * into the screen every frame. Redrawing it in place cost 284 of the
     * 313 lines of a PAL field on a 14 MHz 020 - half the frame - and
     * almost every frame drew the same thing twice. The strip is rebuilt
     * only when one of the values below stops matching the game. */
    uint8_t             *hud_strip;       /* BN38_PLANES x 16 x 40 bytes */
    uint8_t              hud_valid;
    uint8_t              hud_level;
    uint32_t             hud_score;
    uint8_t              hud_lives;
    uint8_t              hud_bonus[BN_BONUS_COUNT];
    uint8_t              hud_show_score;
    uint8_t              hud_border;      /* the band behind it */
    /* How often the strip is actually redrawn. It copies 3 840 bytes in
     * 20,7 lines while the ring copy does 50 880 in 37,0: seven times
     * the cost per byte. Either the strip is not in Fast RAM, or it is
     * being rebuilt far more often than the handful of events in a
     * match would explain, and only a count tells them apart. */
    /* The VBlank server that counts fields for the meter's clock. It
     * has to outlive the call that adds it, so it lives here. */
    /* The music, ticked by the vertical blank and not by the frame.
     * Tied to the frame loop it dragged whenever a frame ran long -
     * and 34,6% of them did on 2026-12-14 - while on the MSX it is
     * the interrupt that plays it. `music_live` is what the server
     * reads to know the audio is up; it is cleared before the server
     * is removed. */
    struct Interrupt     music_server;
    uint8_t              music_server_on;
    volatile uint8_t     music_live;
    /* Does the server actually get every field on the real machine?
     * The player reported on 2026-12-14 that the music sounds right
     * on a 68030 with the JIT and wrong on the A1200, and guessed
     * the sound engine is starved. If it is, these say so: ticks
     * short of fields means the server is missing vertical blanks. */
    /* Fields the server did NOT run on, counted from inside it: the
     * jump in the field count since its own last run, minus one. The
     * tick count alone cannot say this, because the field counter
     * starts early in bn_frontend_open and the music server only at
     * the end of it - the v0.56 reading was 2788 of 2901, and there
     * was no telling the startup gap from real misses. This can. */

    /* The trail, the ball and the paddles, through the Blitter. Drawn by
     * the CPU they cost 167,6 of the 308 lines of the frame - 288
     * read-modify-writes into Chip RAM per sprite, up to fourteen
     * sprites a frame. Empty if the Chip RAM for the pattern table was
     * not there, and then every draw goes back to bn_sprite_draw(). */
    BN_SpriteBlit        sprite_blit;
    /* The field is copied out of the ring only when the stage actually
     * moved or something else wrote the ring. On every other frame the
     * ring still holds the picture under the sprites - they are drawn
     * into the screen, never into the ring - so the screen is put right
     * by restoring those few blocks. Measured 2026-12-14: the copy is
     * 421,8 of the 598 lines of the frame, and the restore is a
     * fraction of that. */
    /* Safe mode: copy the whole field every frame into a window that
     * never moves - the v0.50 display exactly. Slow and known-good, so
     * a fault that happens in both modes is neither the repair's nor
     * the scrolling window's. */
    uint8_t              always_copy;
    /* One bit per buffer: something wrote the ring or the screen and
     * that buffer has to be filled from scratch. Both bits, always,
     * because a menu or a restart invalidates the one it did not
     * draw into as much as the one it did. */
    uint8_t              scene_dirty;
    /* Which call opened the screen: 1 the tag call with the display
     * mode named, 2 the tag call letting Intuition choose, 3 the 1.3
     * OpenScreen. Reported at exit so a machine that needs the
     * fallback says so. */
    uint8_t              screen_path;
    /* GfxBase->ChipRevBits0 before and after SetChipRev: bit 0 hires
     * Agnus, 1 hires Denise, 2 Alice, 3 Lisa. The last two are AGA. */
    uint8_t              chip_rev_before;
    uint8_t              chip_rev_after;
    uint8_t              hud_on_screen; /* bit per buffer: band is right */
    uint16_t             last_origin;
    const char          *error;
} BN_Frontend;

/* Open libraries, rebuild the original map page, allocate the Chip RAM ring,
 * initialise the renderer pipeline and open the screen. Returns 1 on success.
 * On failure the frontend is left safe to pass to bn_frontend_close(). */
int  bn_frontend_open(BN_Frontend *fe);

/* Release everything bn_frontend_open() acquired. Safe to call twice. */
void bn_frontend_close(BN_Frontend *fe);

/* Sample joystick port 2 and the port-2 fire button into a game input. */
void bn_frontend_read_input(BN_GameInput *in);

/* Take every IDCMP_RAWKEY waiting on the backdrop window into the input
 * state. input.device owns the keyboard while the system is up, so this is
 * the only honest way to read it; call it once a frame before reading. */
void bn_frontend_drain_keys(BN_Frontend *fe, BN_Input *in);

/* True after Intuition reports IDCMP_CLOSEWINDOW; fire buttons are not quit. */
int  bn_frontend_quit_requested(void);

/* Erase the brick the game core is waiting on. Returns 1 when both visual
 * halves were written, which is the only case where the caller may call
 * bn_game_commit_brick_erase() and release the point. */
int  bn_frontend_erase_pending_brick(BN_Frontend *fe, const BN_GameState *game);

/* Rebuild the ring and the viewport from the start of the stage, without
 * touching the screen or the allocations. This is what a restart needs. */
int  bn_frontend_reset_scene(BN_Frontend *fe);

/* The same, anywhere in the stage: nivel_vram is NIVEL_VRAM, so the top
 * line of the viewport is eight below it. JOGO (B91D) passes #1F18; DEMO
 * (B9D3) passes whichever of DEMO_FASES its turn landed on. */
int  bn_frontend_reset_scene_at(BN_Frontend *fe, uint16_t nivel_vram);

/* BREAK.TIT, the program AUTOEXEC.BAS runs before BREAK.PRG: the red
 * "Breaker" logo over "Copyright 1987 Radarsoft / by C.Kramer" and
 * "LOADING.....". Returns 0 if the player quit during it, 1 otherwise.
 * A failure to draw it is not a failure to start: it returns 1. */
int  bn_frontend_loading(BN_Frontend *fe, BN_Input *input);

/* Show the title screen and wait. Returns 1 for player input (options),
 * 2 when the idle period expires (start Attract Mode), or 0 to quit. */
/* A tela de creditos do port: preta, antes de tudo. Devolve 0 se o
 * jogador pediu para sair, 1 quando passou. */
int  bn_frontend_credits(BN_Frontend *fe, BN_Input *raw);
int  bn_frontend_title(BN_Frontend *fe, BN_Input *raw);

/* TELA_OPCOES (B3F2). The screen is not printed: the words and the drawings
 * are part of the map at NIVEL_VRAM #1FC0, so it needs no font - which is
 * why this screen can exist while TELA_PONTOS still cannot. The selections
 * are XOR boxes (OPC_DESENHA_J1/J2/MODO).
 *
 *   A  one or two players       B  player 1's control, cycling 0..4
 *   C  player 2's control       arrows  shift the picture (VDP register 18)
 *   RETURN or fire  play        ESC  quit
 *
 * 0 quits. 1 is RETURN or the trigger. 2 is the screen timing out after
 * its #1E ticks (B5E8-B5FC), which is what lets DEMO (B9BB) show it inside
 * the attract cycle; both 1 and 2 fall into TRANSICAO in the original, so
 * a caller that wanted a game plays on either. The chosen control types
 * and the two-player flag are written on 1 and on 2. */
/* TELA_PONTOS (ABD7), the second screen of the attract cycle: what each
 * kind of block is and what it is worth. 0 quits, 1 is the player asking
 * to play, 2 is the screen timing out so the cycle goes on. */
int  bn_frontend_points(BN_Frontend *fe, BN_Input *input);

int  bn_frontend_options(BN_Frontend *fe, BN_Input *input,
                         uint8_t *control_j1, uint8_t *control_j2,
                         uint8_t *two_players);

/* TELA_GAME_OVER (AEB4): draw the original #1F40 map and its initial text.
 * Returns 1 when the screen has been rendered, 0 on renderer failure. */
/* TELA_RECORDES (B121): the table, the new score put in its place, and
 * the name of whoever got there. Writes SCORES.BRK when a name is given.
 * 0 quits, 1 is the player, 2 is the screen timing out. */
int  bn_frontend_scores(BN_Frontend *fe, BN_Input *input, BN_Scores *scores,
                        uint16_t points);

/* TELA_GAME_OVER (AEB4): the words, then the five stretches that blow
 * them up to fill the screen, then a wait for a key. 0 quits, 1 is the
 * player, 2 is ESPERA_TECLA giving up after its #1E ticks. */
int  bn_frontend_game_over(BN_Frontend *fe, BN_Input *input);

/* MUS_TOCA_JOGO (926C): the in-game tune. On the MSX it gets only voices A
 * and B because C belongs to the sound effects; here the effects have a
 * Paula channel of their own, so all three voices play. */
void bn_frontend_music_game(BN_Frontend *fe);
/* MUS_TOCA_TITULO (B9AF, BA60): the song a match or the demonstration
 * hands back to, and the one the game over and high score screens run on. */
void bn_frontend_music_title(BN_Frontend *fe);

/* NOT IN THE ORIGINAL: the port's own pause, on F1. Holds the frame and
 * the music until F1 comes again; 0 means leave, as ESC does. */
int  bn_frontend_pause(BN_Frontend *fe, BN_Input *raw);

/* Copy the scroll ring to the screen bitplanes, draw the paddles and ball,
 * then the scoreboard. Pass show_score 0 to blank the score field, which is
 * how the game-over wait blinks it. */
void bn_frontend_present(BN_Frontend *fe, const BN_GameState *game,
                         int show_score);

/* Block until the next vertical blank (50 Hz PAL), measuring how long the
 * frame's work took on the way. */
void bn_frontend_wait_frame(BN_Frontend *fe);

/* Start the frame's clock here rather than at bn_frontend_present, so the
 * figure covers the step, the logic, the erase and the scroll as well as
 * the drawing. Without it the measurement begins at the present and the
 * game's own work is invisible to it. The frame's own figure is the sum
 * of its stages, so a frame is only measured as far as it is marked. */
/* Zero the worst line and the late frame count, to measure one stretch. */
/* The worst frame seen, in raster lines out of the 313 of a PAL field.
 * It can exceed 313: that is a frame that cost more than a whole field. */
/* The mean of those frames, same unit. The worst alone says nothing about
 * how often it happens; together they do. */
/* How many frames the mean is over. */

/* Close the stretch that has been running since the last mark and charge
 * it to `stage`. The frame is one sequence, so every mark both ends the
 * stage it names and starts the next one; bn_frontend_frame_begin opens
 * the first. A frame with no clock of its own - the menus, the pause -
 * charges nothing, exactly as it counts no frame. */
/* The stage's share of a frame, in tenths of a raster line, averaged over
 * the same frames as bn_frontend_mean_lines. Tenths because the cheap
 * stages are worth less than one line of 64 us. */
/* The worst single frame that stage had, and what that stage cost in the
 * worst frame of all. Both in tenths of a raster line. */
/* Scoreboard strips rebuilt since the reset. */
/* Frames that copied the whole field out of the ring, rather than just
 * repairing where the sprites had been. */
/* Frames on which the window moved instead - the scroll that costs six
 * pointers rather than 46 080 bytes. */
/* Rectangles the repair used: one per clump when the clump held
 * together, one per sprite when it did not. The first number is what
 * the grouping is worth; the second is how often it gave up. */
/* TRANSICAO (AAF9): the spiral of bricks that closes over a screen at
 * the end of every one of the attract cycle. `slow` waits a frame per
 * block, as the original does while TEMPORIZADOR is past #1F - that is,
 * when the screen timed out rather than the player ending it. */
void bn_frontend_transition(BN_Frontend *fe, int slow);

/* Turn safe mode on AFTER bn_frontend_open(), which clears the
 * structure. */
void bn_frontend_set_always_copy(BN_Frontend *fe, int on);
/* Its name, for the summary. */

/* Reason the last bn_frontend_open() failed, or 0 when it succeeded. */
const char *bn_frontend_error(const BN_Frontend *fe);

#endif
