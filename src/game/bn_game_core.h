#ifndef BN_GAME_CORE_H
#define BN_GAME_CORE_H
#include <stdint.h>
#include "bn_game_map_initial.h"
#include "bn_sound.h"
#define BN_GAME_MAP_EMPTY 0xFFu
#define BN_GAME_MAX_LIVES 5u
typedef struct BN_GameInput { int8_t dx; int8_t dy; int8_t dx2; uint8_t launch; uint8_t pause; } BN_GameInput;
/* RASTRO_BOLA leaves four circles behind the ball, placing one every four
 * frames and ageing all of them by one pattern each time: what is on screen
 * is always #4C, #50, #54 and #58, getting smaller with age. */
#define BN_TRAIL_COUNT   4u
#define BN_TRAIL_FIRST   0x48u
#define BN_TRAIL_LAST    0x58u

typedef struct BN_GameState {
    uint8_t map[BN_GAME_MAP_W*BN_GAME_MAP_H];
    uint16_t ball_x, ball_y;       /* MSX original 8.8 fixed point */
    int16_t ball_vx, ball_vy;      /* signed 8.8 fixed point */
    uint8_t paddle_x, paddle_y;       /* RAQ1_X / RAQ1_Y */
    uint8_t paddle2_x;                /* RAQ2_X: lower paddle at Y=#B6 */
    int8_t paddle_dx, paddle_dy;
    int8_t paddle2_dx;
    uint8_t paddle_width;          /* original RAQ_LARGURA: 0x18 normal */
    uint8_t lives;
    uint32_t score;                /* display score is score * 10 */
    uint16_t destroyed_bricks;
    uint8_t launched;
    uint8_t lost_ball;          /* set for the one frame a life was taken */
    uint8_t game_over;
    uint8_t bounce_count;
    uint8_t ball_frame;
    uint8_t mode_elevator;       /* MODO_ELEVADOR: #ED enters, #FD leaves */
    uint8_t scroll_requested;   /* INICIA_SCROLL request; renderer performs scroll */
    uint8_t brick_erase_pending; /* APAGAR_TIJOLO: visual erase awaits renderer */
    uint8_t pending_brick_x;     /* TIJOLO_X in pixels, top-left of 2x2 brick */
    uint8_t pending_brick_y;     /* TIJOLO_Y in pixels, top-left of 2x2 brick */
    uint8_t pending_brick_type;  /* TIJOLO_TIPO from original map cell */
    uint8_t two_players;         /* DOIS_JOGADORES */
    /* The demonstration runs DEMO_LACO (B9FD), not JOGO_LACO, so the
     * one-player rule that pins RAQ2 to RAQ1 is simply not in its
     * path: DEMO_LACO writes RAQ2_X from the ball instead. This flag
     * is which of the two loops is running, and it is not the
     * original's - DOIS_JOGADORES stays 0 through the demo. */
    uint8_t demo;
    uint8_t player_turn;         /* JOGADOR_VEZ: 0/1 */
    uint8_t controller_swap;     /* CONTROLE_J1/J2 swapped by LOGICA_QUADRO */
    uint32_t next_player_switch; /* PROX_TROCA, in internal points */
    uint8_t scroll_allowed;       /* PODE_ROLAR: map rows prepared for scroll */
    uint8_t scroll_y;             /* SCROLL_Y: native hardware scroll phase */
    uint8_t scroll_count;         /* SCROLL_CONTA: remaining 1-pixel steps */
    uint8_t map_offset_y;         /* MAPA_DESLOC_Y: logical vertical map offset */
    uint8_t scroll_steps_done;    /* diagnostic count within current 16-step scroll */
    /* TIJOLO_EFEITO (99D0) and the timed effects it starts. */
    uint8_t bonus_state[4];       /* BONUS_ESTADO: 0 or the oval's colour */
    uint8_t bonus_blink;          /* BONUS_PISCA: frames of the all-four blink */
    uint8_t bonus_points;         /* BONUS_PONTOS: extra points, one per 8 frames */
    uint8_t effect_div8;          /* DIV_8 */
    uint16_t width_timer;         /* TEMPO_LARGURA */
    uint16_t hidden_timer;        /* TEMPO_ESCONDIDA */
    /* RASTRO_BOLA (9DDB): four circles left behind the ball, in sprite
     * slots 18-21, coloured 9 and 13 alternately. */
    uint8_t trail_x[BN_TRAIL_COUNT];
    uint8_t trail_y[BN_TRAIL_COUNT];
    uint8_t trail_pattern[BN_TRAIL_COUNT];  /* 0 = never placed */
    uint8_t trail_div;                      /* DIV_RASTRO      */
    uint8_t trail_index;                    /* RASTRO_INDICE   */
    /* SOM_PRIORIDADE/FREQ/DFREQ/DURACAO. Globals in the original too. */
    BN_Sound sound;
} BN_GameState;

/* The four bonus ovals, in the order BLOCO_BONUS (9809) indexes them, with
 * the sprite colour each is lit in. All four lit sum to #2D. */
#define BN_BONUS_COUNT   4u
#define BN_BONUS_COLOR_0 0x0Au  /* red    - TIJOLO_TIPO & #60 == #00 */
#define BN_BONUS_COLOR_1 0x0Cu  /* green  -                    #20 */
#define BN_BONUS_COLOR_2 0x09u  /* blue   -                    #40 */
#define BN_BONUS_COLOR_3 0x0Eu  /* yellow -                    #60 */
#define BN_BONUS_ALL     0x2Du
#define BN_BONUS_BLINK_FRAMES 0x64u  /* 100 */

/* Paddle widths BLOCO_ESPECIAL (9928) moves between, in pixels. */
#define BN_PADDLE_W_MIN 0x10u
#define BN_PADDLE_W_DEF 0x18u
#define BN_PADDLE_W_MAX 0x20u
#define BN_WIDTH_TIMER_FRAMES  0x01F4u  /* 500  */
#define BN_HIDDEN_TIMER_FRAMES 0x0400u  /* 1024 */
void bn_game_init(BN_GameState *g);
void bn_game_step(BN_GameState *g, const BN_GameInput *in);
/* DEMO_LACO (B9FD): derive the automatic attract-mode controls from the
 * original state. This is deliberately separate from normal player input. */
void bn_game_demo_control(BN_GameState *g, BN_GameInput *in);

/* B9F0-B9FA, what DEMO does between JOGO_INIT and DEMO_LACO: it
 * zeroes TEMPORIZADOR and seeds RAQ1_DX with 3, so the upper paddle
 * is already moving when the loop starts. Without the seed the first
 * DEMO_LACO pass finds RAQ1_X at #80 - between the two limits it
 * tests - keeps the previous delta of zero, and the paddle never
 * moves at all. Also marks the state as the demonstration's. */
void bn_game_demo_begin(BN_GameState *g);

/* DEMO_FASES (B9B2): four NIVEL_VRAM starting points for the
 * demonstration, db #38,#1C,#70,#1A,#80,#19,#F0,#1C - that is #1C38,
 * #1A70, #1980 and #1CF0. With the level rule of MOSTRA_PLACAR,
 * (#1F18 - NIVEL_VRAM) / 64 + 1, those are levels 12, 19, 23 and 9.
 * A NIVEL_VRAM is not where the drawing starts: the top line of the
 * viewport is NIVEL_VRAM - 8. */
#define BN_DEMO_STAGES 4u
#define BN_GAME_START_LINE 0x1F18u      /* JOGO B91D: a real game's */
extern const uint16_t bn_demo_stages[BN_DEMO_STAGES];

/* DEMO_INDICE (B9BA) is a byte offset into that table, not an entry
 * number. B9D6-B9E8 reads the entry, then steps the offset by two and
 * masks it with 6, so it walks 0, 2, 4, 6 and wraps. */
uint8_t bn_demo_next_index(uint8_t index);
/* LOGICA_QUADRO: acknowledge the renderer's two-half brick erase.
 * Returns 1 and awards one point only when an erase was pending. */
uint8_t bn_game_commit_brick_erase(BN_GameState *g);
/* Configure the original two-player paddle mode. */
void bn_game_set_two_players(BN_GameState *g, uint8_t enabled);
/* LOGICA_QUADRO: process score-based player changes once per game frame. */
uint8_t bn_game_logic_frame(BN_GameState *g);
/* JOGO_LACO B98D: the outer loop ends the game when VIDAS reaches zero,
 * after LOGICA_QUADRO, not inside BOLA_PERDIDA. */
/* Native equivalents of INICIA_SCROLL (9A82) and SCROLL_PASSO (9E7C).
 * Renderer must prepare the entering row before enabling scroll_allowed. */
void bn_game_set_scroll_allowed(BN_GameState *g, uint8_t allowed);
uint8_t bn_game_start_scroll(BN_GameState *g);
uint8_t bn_game_scroll_step(BN_GameState *g);
/* Raw access to the collision buffer by cell. Outside the 32 columns it
 * answers as a wall; rows wrap, because the buffer is circular. */
uint8_t bn_game_tile_at(const BN_GameState *g, int x, int y);

/* The row of the collision buffer that a screen pixel row falls in.
 * VERIFICA_CELULA (9C00-9C1B) adds MAPA_DESLOC_Y to the ball's screen Y and
 * keeps eight bits, so the buffer is a 32-row ring that scrolls with the
 * picture rather than a fixed picture of the stage. */
uint8_t bn_game_map_row(const BN_GameState *g, uint8_t screen_y);

/* Replace one row of the collision buffer with 32 tile indices, which is
 * what DESENHA_8_TILES (A5F4) does as it draws that row: it stores every
 * tile it paints into MAPA_TIJOLOS. Without this the picture scrolls and
 * the collisions do not. */
void bn_game_set_map_row(BN_GameState *g, uint8_t row, const uint8_t *tiles);

/* TIJOLO_EFEITO (99D0): the effect of the brick just hit. Walls do nothing;
 * a plain brick adds TIJOLO_TIPO >> 5 points on top of the one LOGICA_QUADRO
 * gives after the erase, which is why the board moves in 10, 20, 30 and 40.
 * The rest dispatch on TIJOLO_TIPO & #0E: #08 arrow, #0A diagonal, #0C
 * special, #0E bonus. */
void bn_game_brick_effect(BN_GameState *g, uint8_t type);

/* EFEITOS_TEMPO (98AE) plus BONUS_ANIMA (97D3): once per frame. Counts the
 * width and hidden-paddle timers down, pays one bonus point every eight
 * frames, and runs the all-four-bonus blink. */
void bn_game_effects_tick(BN_GameState *g);

/* RASTRO_BOLA (9DDB), the fifth call of INT_JOGO: once a frame, but it only
 * places a circle every fourth. Silent while the elevator carries the ball,
 * which is also when the ball itself is hidden. */
void bn_game_trail_tick(BN_GameState *g);

/* Non-zero when bonus oval i is lit; the value is its sprite colour. */
uint8_t bn_game_bonus_lit(const BN_GameState *g, uint8_t i);
#endif
