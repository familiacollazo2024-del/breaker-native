/* Breaker Native - Amiga AGA entry point.
 *
 * This is the game. It owns nothing but the loop: the frontend owns the
 * display and the input, src/game owns the rules, and src/aga owns the
 * scroll pipeline, the brick erase and the scoreboard. Every subsystem
 * reached a working state as a numbered BN demo under analysis/legacy-demos;
 * this file is where they run as one program instead of one demo per step.
 *
 * Controls are chosen on the options screen, as TELA_OPCOES does: keyboard,
 * either gamepad port, or either mouse port. A picks one or two players,
 * B and C each player's control, RETURN or fire plays, ESC quits.
 */
#include <stdio.h>
#include <string.h>

#include "bn_frontend.h"
#include "bn_bgsprite_hw.h"

/* Bumped by hand with the git tag, so a screenshot names its build. */
#define BN_VERSION "v1.0"
#include "bn_game_core.h"
#include "bn_game_progression_bn48.h"
#include "bn_input.h"

#include <exec/execbase.h>
#include <exec/tasks.h>

extern struct ExecBase *SysBase;
static struct Task *__FindTask(__reg("a1") const char *,
                               __reg("a6") struct ExecBase *) =
    "\tjsr\t-294(a6)";
#define FindTask(n) __FindTask((n), SysBase)

/* The AmigaOS Shell hands a program the stack its own `stack` command set,
 * and the default is 4 096 bytes. The frame of main() alone used to be
 * 2 328 of them, because the frontend, the game state, the progression
 * and the score table were ordinary locals. What is left has to cover
 * every call below main *and* the VBlank server, which runs fifty times
 * a second on whatever stack the interrupted task is using. A stack that
 * runs out on an Amiga does not fault: it writes over whatever lies
 * below, and the program dies later somewhere else.
 *
 * vbcc's startup reads __stack and gives the program at least this much,
 * whatever the Shell says. The big structures are static as well, which
 * is what really takes main() off the stack - belt and braces, because a
 * crash that takes eighty seconds to arrive is expensive to diagnose. */
unsigned long __stack = 65536ul;

/* JOGO (B91D) writes NIVEL_VRAM and only then calls JOGO_INIT (AA72),
 * which draws the stage from wherever NIVEL_VRAM points and never touches
 * it again. DEMO (B9D3) writes it too, from DEMO_FASES, which is why the
 * demonstration can start in the middle of the stage. */
static int start_stage(BN_Frontend *fe, BN_GameState *game,
                       BN48_Progression *progression, uint8_t two_players,
                       uint16_t nivel_vram)
{
    if (!bn_frontend_reset_scene_at(fe, nivel_vram)) return 0;
    bn_frontend_music_game(fe);
    bn_game_init(game);
    /* bn_game_init lays down the first stage's grid, which is the only one
     * compiled in. Anywhere else the grid has to come off the page, as
     * DESENHA_LINHA builds it while it paints. */
    if (nivel_vram != BN_GAME_START_LINE)
        bn48_load_map(game, fe->page,
                      (uint16_t)((nivel_vram - 8u) & BN39_MAP_LINE_MASK));
    /* JOGO_INIT does not touch DOIS_JOGADORES: TELA_OPCOES set it and it
     * survives into the game, so re-apply it after the reset. */
    bn_game_set_two_players(game, two_players);
    return bn48_progression_init(progression, game) ? 1 : 0;
}

/* DEMO (B9BB-BA60): both paddles are computer-controlled.  The original
 * sends RAQ1 from left to right and back, while RAQ2 tracks the ball.  Keep
 * the same game/scroll/render path as a real game so the demonstration is
 * not a canned animation.  A key or fire exits to the options screen. */
/* DEMO_INDICE (B9BA), a byte of the program's own data: it survives every
 * demonstration and every game, so the four stages come round in turn. */
static uint8_t demo_index = 0u;

static int run_attract(BN_Frontend *fe, BN_Input *raw, BN_GameState *game,
                       BN48_Progression *progression)
{
    BN_GameInput in, exit_input;
    unsigned long frame;
    const unsigned long demo_frames = 1500ul; /* original > 30 s timer */

    /* DEMO_LACO (BA43-BA5D) asks only for a key and for TEMPORIZADOR. It
     * never looks at VIDAS, so running the demonstration out of balls ends
     * nothing: BOLA_PERDIDA takes the counter to zero, leaves it there and
     * inverts the ball, and the demonstration plays on to its own timer.
     * bn_game_demo_begin() is what holds the VIDAS == 0 test back, so the
     * loop below has no game over to watch for. */

    /* INICIO (BACE) sets DOIS_JOGADORES to 0 and the demonstration never
     * changes it; what keeps the two paddles apart is that DEMO_LACO is
     * not JOGO_LACO, which is what bn_game_demo_begin() records. */
    /* B9BE-B9E8: the entry DEMO_INDICE points at becomes NIVEL_VRAM, and
     * only then does the offset step on, so the first demonstration of a
     * session starts at #1C38 - level 12. The offset outlives the call,
     * exactly as the byte at B9BA outlives it in the original. */
    if (!start_stage(fe, game, progression, 0u,
                     bn_demo_stages[demo_index >> 1])) return -1;
    demo_index = bn_demo_next_index(demo_index);
    bn_game_demo_begin(game);
    bn_frontend_present(fe, game, 1);
    /* The present just above did not wait for the flyback, so the beam
     * is somewhere in the middle of a field. Landing on a field boundary
     * first, and only then zeroing the meter, keeps that half frame out
     * of the figures - measured from mid-field it reads as a frame that
     * very nearly missed. */
    bn_frontend_wait_frame(fe);
    for (frame = 0; frame < demo_frames; ++frame) {
        /* The demonstration costs what a match costs, so it is measured
         * the same way - and it is what someone who only watches the
         * attract cycle will have a figure for. */
        bn_frontend_drain_keys(fe, raw);
        if (bn_frontend_quit_requested() || bn_input_take(raw, BN_KEY_ESC))
            return 0;
        if (bn_input_take_any(raw) >= 0) return 1;
        bn_frontend_read_input(&exit_input);
        if (exit_input.launch) return 1;

        /* DEMO_LACO (B9FD-BA43): use the same independently tested
         * original controller as the host regression suite. */
        bn_game_demo_control(game, &in);
        bn_game_step(game, &in);
        bn_game_logic_frame(game);
        if (game->brick_erase_pending &&
            bn_frontend_erase_pending_brick(fe, game))
            bn_game_commit_brick_erase(game);
        if (bn48_progression_frame(progression, game, &fe->pipeline) < 0)
            return -1;
        bn_frontend_present(fe, game, 1);
        bn_frontend_wait_frame(fe);
    }
    return 2; /* idle interval ended: return to the title cycle */
}

/* MENU_CICLO (BAEE-BB90). ESTADO_MENU walks 1..5 and every screen answers
 * the same question on the way out: did the player end it, or did it time
 * out? On the MSX that answer is TEMPORIZADOR, which TECLA_OU_TIRO zeroes
 * on a key and TEMPORIZADOR_TICK raises every #26 vblanks; MENU_FIM_CASE
 * (BB7F) compares it with #1E. Here each screen returns 2 for the timeout
 * and 1 for the player, which is the same fork. */
static int menu_screen(BN_Frontend *fe, BN_Input *raw, BN_GameState *game,
                       BN48_Progression *progression, BN_Scores *scores,
                       uint8_t *state, uint8_t *control_j1,
                       uint8_t *control_j2, uint8_t *two_players)
{
    int r;

    *state = (uint8_t)(*state % 5u + 1u);     /* BAF3-BB05 */

    /* TECLA_OU_TIRO reads the key of the moment: the original keeps no
     * queue of them, so a key pressed on one screen can never answer the
     * next, and a key still down when a screen ends is not an answer
     * either. Every screen of the cycle starts from a clean slate. */
    bn_frontend_drain_keys(fe, raw);
    bn_input_release_all(raw);

    /* Every screen of the cycle ends in TRANSICAO (AAF9): the spiral of
     * bricks closes over it before the next one is drawn. The original
     * waits a frame a block only while TEMPORIZADOR is past #1F, so the
     * spiral is slow on a timeout (r == 2) and instant when the player
     * ended the screen. */
    if (*state == 1u) {
        r = bn_frontend_title(fe, raw);
        if (r > 0) bn_frontend_transition(fe, r == 2);
        return r;
    }
    if (*state == 2u) {
        r = bn_frontend_points(fe, raw);
        if (r > 0) bn_frontend_transition(fe, r == 2);
        return r;
    }
    if (*state == 4u) {
        r = bn_frontend_game_over(fe, raw);
        if (r > 0) bn_frontend_transition(fe, r == 2);
        return r;
    }
    if (*state == 5u) {
        /* BB71: PONTOS is zeroed first, so no name is asked for. */
        r = bn_frontend_scores(fe, raw, scores, 0u);
        if (r > 0) bn_frontend_transition(fe, r == 2);
        return r;
    }

    /* State 3 is DEMO (B9BB), and the first thing DEMO does is call
     * TELA_OPCOES. The options screen is part of the attract cycle, not
     * only of a game: it shows for its #1E ticks and then the
     * demonstration starts behind it. */
    r = bn_frontend_options(fe, raw, control_j1, control_j2, two_players);
    if (r == 0) return 0;
    bn_frontend_transition(fe, r == 2);
    /* B9BE onwards runs whatever the options screen answered: RETURN there
     * closes the screen and the demonstration starts anyway. The choices
     * made on it are kept, because DOIS_JOGADORES and CONTROLE_J1/J2 are
     * plain variables that outlive the screen. */
    r = run_attract(fe, raw, game, progression);
    if (r < 0) return -1;
    /* DEMO_LACO ends with jp MUS_TOCA_TITULO (BA60). */
    if (r > 0) bn_frontend_music_title(fe);
    /* BB40-BB50: when the demonstration was cut short the original does
     * not start a game - it puts ESTADO_MENU back to 0 and TEMPORIZADOR
     * to #1E, so the cycle begins again at the title. */
    if (r == 1) { *state = 0u; r = 2; }
    return r;
}

int main(int argc, char **argv)
{
    /* Static, not locals: see __stack above. Together these were 2 328
     * bytes of a 4 096-byte stack. */
    static BN_Frontend      frontend;
    static BN_GameState     game;
    static BN48_Progression progression;
    BN_GameInput     input;
    BN_Input         raw;
    uint8_t          bg_tint;
    /* CONTROLE_J1/J2 and DOIS_JOGADORES are all db #00 at #923C-#923E. */
    uint8_t          control_j1 = BN_CTRL_KEYBOARD;
    uint8_t          control_j2 = BN_CTRL_KEYBOARD;
    uint8_t          two_players = 0u;
    static BN_Scores scores;
    unsigned long    frames = 0;
    unsigned long    games = 0;
    int              failure = 0;
    int              quit = 0;

    /* THE VERSION, IN THE FIRST LINE THE PLAYER SEES.
     *
     * On 2026-12-14 two readings came back from the A1200 without the
     * line the build existed to print, and nothing in the output said
     * which build had produced them - not the banner, not the
     * summary. The same capture was sent twice and neither of us
     * could tell. A reading that cannot name its own build is not
     * evidence, so from here every one of them says so out loud. */
    puts("Breaker Native " BN_VERSION " - original MSX2 Breaker on Amiga AGA");
    {
        struct Task *self = FindTask(0);
        if (self)
            printf("Stack: %lu bytes.\n",
                   (unsigned long)((ULONG)self->tc_SPUpper -
                                   (ULONG)self->tc_SPLower));
    }
    puts("Options: A players, B/C control, RETURN or fire plays, ESC quits.");

    bg_tint = 0u;

    /* The background dial is read before the frontend opens, because
     * that is where the sprites are set up. `Breaker nobg` leaves the
     * checker on the bitplanes as it has always been; `Breaker bg1`
     * builds a short copper list instead of the full one. */
    {
        int a;
        for (a = 1; a < argc; ++a) {
            if (!argv[a]) continue;
            if (strcmp(argv[a], "nobg") == 0) bn_bgsprite_mode = 0u;
            else if (strcmp(argv[a], "bg1") == 0) bn_bgsprite_mode = 1u;
            /* The background's colour turning with the stage is an
             * addition, not the original: measured against the MSX2
             * recording, Breaker keeps one blue the whole climb. So it
             * is asked for, never assumed. */
            else if (strcmp(argv[a], "bgtint") == 0) bg_tint = 1u;
            /* `Breaker bgtrace` narrates the background's open, step
             * by step, for the next time a machine stops inside it. */
            else if (strcmp(argv[a], "bgtrace") == 0) bn_bgsprite_trace = 1u;
        }
        if (bn_bgsprite_mode != 2u || bg_tint || bn_bgsprite_trace) {
            printf("Background sprites: mode %u, tint %s\n",
                   (unsigned)bn_bgsprite_mode, bg_tint ? "on" : "off");
            fflush(stdout);
        }
    }

    if (!bn_frontend_open(&frontend)) {
        printf("ERROR: %s\n", bn_frontend_error(&frontend));
        bn_frontend_close(&frontend);
        return 20;
    }

    /* The open clears the structure, so the dial is applied after it. */
    frontend.bg_tint_on = bg_tint;

    /* After the open, which clears the structure. `Breaker safe` copies
     * the whole field every frame, as v0.45 did, instead of repairing
     * the screen from the ring where the objects were. Slower, and the
     * code it leaves out is the newest code in the program: a fault
     * that happens in safe mode too is not that code's fault. */
    {
        int a;
        for (a = 1; a < argc; ++a)
            if (argv[a] && strcmp(argv[a], "safe") == 0) {
                bn_frontend_set_always_copy(&frontend, 1);
                puts("Safe copy: on (the whole field, every frame).");
            }
    }
    bn_input_init(&raw);
    /* Nothing has been played yet, and the summary at the end reads these
     * whichever way the program leaves. */
    bn_game_init(&game);
    memset(&progression, 0, sizeof progression);
    /* AUTOEXEC.BAS: BLOAD "break.tit",R comes first, and the screen it
     * draws stays up while the disk is read. */
    if (!bn_frontend_loading(&frontend, &raw)) {
        bn_frontend_close(&frontend);
        puts("quit");
        return 0;
    }
    /* The table is read once; TELA_RECORDES writes it back when a new name
     * goes in. Without the file the port starts from the one the original
     * disk ships. */
    if (bn_scores_load(&scores, BN_SCORES_FILENAME))
        puts("SCORES.BRK loaded");

    /* A tela de creditos do port, uma vez so, antes do ciclo de
     * atracao comecar. Sair dela por ESC sai do jogo. */
    if (!bn_frontend_credits(&frontend, &raw)) quit = 1;

    while (!quit && !failure) {
        uint8_t state = 0u;                        /* BAEE: ESTADO_MENU = 0 */
        int r;

        for (;;) {
            r = menu_screen(&frontend, &raw, &game, &progression, &scores,
                            &state, &control_j1, &control_j2, &two_players);
            if (r < 0) {
                puts("ERROR: attract mode stage/render failed");
                failure = 1;
                break;
            }
            if (r == 0) { quit = 1; break; }
            if (r != 2) break;                      /* BB84: a key - play */
        }
        if (quit || failure) break;

        /* MENU_FIM_CASE (BB87): JOGO, then TELA_GAME_OVER, then
         * TELA_RECORDES, and only then back to the top of the cycle.
         * JOGO (B91A) opens with TELA_OPCOES, before JOGO_INIT. */
        r = bn_frontend_options(&frontend, &raw,
                                &control_j1, &control_j2, &two_players);
        if (r == 0) { quit = 1; break; }

        if (!start_stage(&frontend, &game, &progression, two_players,
                         BN_GAME_START_LINE)) {
            puts("ERROR: stage could not be prepared");
            failure = 1;
            break;
        }
        ++games;
        bn_frontend_present(&frontend, &game, 1);

        /* The present just above did not wait for the flyback, so the
         * beam is somewhere in the middle of a field. Landing on a field
         * boundary first, and only then zeroing the meter, keeps that
         * half frame out of the figures - measured from mid-field it
         * reads as a frame that very nearly missed. */
        bn_frontend_wait_frame(&frontend);
        while (!game.game_over) {
            int key;

            /* The frame's clock starts here, not at the present, so the
             * figure covers the step and the scroll as well as the
             * drawing. 313 lines is a whole PAL field. */

            /* JOGO_LACO B934-B987: read player one's control into
             * RAQ1_DX/DY, and player two's into RAQ2_DX - or, with one
             * player, give the lower paddle the same delta. */
            bn_frontend_drain_keys(&frontend, &raw);
            bn_input_read(&raw, control_j1, &input.dx, &input.dy, &input.launch);
            if (two_players)
                bn_input_read(&raw, control_j2, &input.dx2, 0, 0);
            else
                input.dx2 = input.dx;
            input.pause = 0u;

            /* JOGO_LACO does the same work every frame: the interrupt
             * moves the ball and the paddles, then LOGICA_QUADRO runs. A
             * lost ball is not a state here - the physics pauses itself
             * for the hundred ticks of the loss sound and then carries
             * on. */
            bn_game_step(&game, &input);
            bn_game_logic_frame(&game);
            /* The ball, the paddles and LOGICA_QUADRO - the game itself,
             * with nothing of the Amiga in it. */

            /* LOGICA_QUADRO B798-B803: blank the two halves of the brick
             * that ATINGE_TIJOLO emptied, and only then take the point.
             * This runs before the scroll advance on purpose: the stored
             * TIJOLO_Y is a screen row of the frame the ball hit in, and
             * one scroll step would shift the ring origin under it. */
            if (game.brick_erase_pending &&
                bn_frontend_erase_pending_brick(&frontend, &game)) {
                bn_game_commit_brick_erase(&game);
            }

            if (bn48_progression_frame(&progression, &game,
                                       &frontend.pipeline) < 0) {
                puts("ERROR: scroll pipeline lost ring synchronisation");
                failure = 1;
                break;
            }
            /* The brick erase and the scroll pipeline: what writes into
             * the ring before the ring is copied out of it. */

            bn_frontend_present(&frontend, &game, 1);
            bn_frontend_wait_frame(&frontend);
            ++frames;

            /* B99B, after LOGICA_QUADRO: TECLA_OU_TIRO goes through
             * LE_TECLA (A0F0), which is CHSNS/CHGET. Every frame of
             * JOGO_LACO lifts one character out of the BIOS buffer, and
             * that is what leaves the buffer empty when the match ends.
             * This queue has to be emptied the same way, one key a
             * frame. Left to fill, the keys pressed during the match
             * were still waiting when it was over, and the two screens
             * that answer to any key - ESPERA_TECLA at AF1D for the game
             * over and at B339 for the high scores - were dismissed by
             * them before anyone could read them. */
            key = bn_input_take_any(&raw);

            /* B99E-B9AC: #1B, ESC, leaves the game. */
            if (key == (int)BN_KEY_ESC || bn_frontend_quit_requested()) {
                quit = 1; break;
            }

            /* NOT IN THE ORIGINAL: F1 holds the match. JOGO_LACO tests
             * one key and one only, #1B, and nothing else in the game
             * reads the keyboard; this is the port's own. It answers the
             * same key of the same frame, with the frame complete. */
            if (key == (int)BN_KEY_F1 &&
                !bn_frontend_pause(&frontend, &raw)) {
                quit = 1; break;
            }
        }
        if (quit || failure) break;

        /* JOGO_LACO ends with jp MUS_TOCA_TITULO (B9AF): the game score
         * stops here and the title song carries the game over screen and
         * the high score table. */
        bn_frontend_music_title(&frontend);

        printf("game %lu over - score %lu, bricks %u, scrolls %u\n",
               games, (unsigned long)game.score * 10ul,
               (unsigned int)game.destroyed_bricks,
               (unsigned int)progression.completed_scrolls);
        /* TELA_GAME_OVER (AEB4) draws the words, runs the five stretches
         * that blow them up, and waits for a key - the original's own
         * ESPERA_TECLA at AF1D. */
        if (!bn_frontend_game_over(&frontend, &raw)) { quit = 1; break; }

        /* And then TELA_RECORDES (B121), as MENU_FIM_CASE does at
         * BB8A-BB8D: the score takes its place in the table and whoever
         * got there types a name. */
        if (!bn_frontend_scores(&frontend, &raw, &scores,
                                (uint16_t)game.score)) { quit = 1; break; }
        /* BB90: jp MENU_CICLO - back to the title, not into a new game. */
    }

    bn_frontend_close(&frontend);

    printf("games         %lu\n", games);
    printf("frames        %lu\n", frames);
    printf("score         %lu\n", (unsigned long)game.score * 10ul);
    printf("lives         %u\n",  (unsigned int)game.lives);
    printf("bricks        %u\n",  (unsigned int)game.destroyed_bricks);
    printf("scrolls       %u\n",  (unsigned int)progression.completed_scrolls);
    puts(quit ? "quit" : (failure ? "FAILED" : "GAME OVER"));

    return failure ? 10 : 0;
}
