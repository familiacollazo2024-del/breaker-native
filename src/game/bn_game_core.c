/* BN32: audited native C translation of selected original Breaker MSX2 routines.
 * Anchors: JOGO_INIT (AA72), MOVE_RAQUETES (9AA7), COLISAO_RAQUETE (9A29),
 * BOLA_INVERTE_X/Y (969D/9674), ATINGE_TIJOLO (9B3B), FISICA_BOLA (9C47).
 * Coordinates and velocities retain the original 8.8 fixed-point units.
 */
#include "bn_game_core.h"
#include <string.h>
/* BOLA_INVERTE_X/Y: inspect bit 7 of the integer byte, then select
 * the opposite signed 8.8 speed exactly as the Z80 routine does. */
static void invert_x(BN_GameState *g) { g->ball_vx=(g->ball_vx<0)?0x0200:-0x0200; g->bounce_count++;
    bn_sound_play(&g->sound, &bn_sfx_bounce_h); }
static void invert_y(BN_GameState *g) { g->ball_vy=(g->ball_vy<0)?0x0200:-0x0200; g->bounce_count++;
    bn_sound_play(&g->sound, &bn_sfx_bounce_v); }
static int16_t vx_direita(int16_t v) { return (v<0)?-0x0100:0x0300; }
static int16_t vx_esquerda(int16_t v) { return (v<0)?-0x0300:0x0100; }
static int16_t vy_baixo(int16_t v) { return (v<0)?-0x0100:0x0300; }
static int16_t vy_cima(int16_t v) { return (v<0)?-0x0300:0x0100; }
/* "o outro eixo fica +-1": the slow value, keeping the current direction. */
static int16_t vx_lento(int16_t v) { return (v<0)?-0x0100:0x0100; }
static int16_t vy_lento(int16_t v) { return (v<0)?-0x0100:0x0100; }
uint8_t bn_game_tile_at(const BN_GameState *g, int x, int y) {
    if(x<0 || x>=32) return 0x80; /* outside the field behaves as a wall */
    return g->map[((uint8_t)y & 31u)*32 + x];   /* rows are a ring */
}

uint8_t bn_game_map_row(const BN_GameState *g, uint8_t screen_y) {
    /* 9C00-9C08: BOLA_Y_INT + MAPA_DESLOC_Y, eight bits, then & #F8. */
    return (uint8_t)(((uint8_t)(screen_y + g->map_offset_y) & 0xF8u) >> 3);
}

void bn_game_set_map_row(BN_GameState *g, uint8_t row, const uint8_t *tiles) {
    uint8_t i;
    if(!g || !tiles) return;
    row &= 31u;
    for(i=0;i<32u;++i) g->map[row*32u+i] = tiles[i];
}
static void hit_brick(BN_GameState *g, int cx, int cy) {
    uint8_t t;
    int x,y;
    if(cx<0 || cx>=32) return;
    cy = (int)((uint8_t)cy & 31u);              /* the buffer is a ring */
    if((g->ball_y>>8)>=0xB4 || g->brick_erase_pending) return;
    t=g->map[cy*32+cx];
    if(t==0xFF || (t&0xE0u)==0xE0u || (t&0x80u)) return;
    /* ATINGE_TIJOLO first steps left according to the hit cell's bit 0,
     * THEN reads that left-hand cell to decide the vertical half. The two
     * flags must not be taken from the same byte: on the lower-right tile,
     * bit 4 belongs to the lower-left tile after the horizontal adjustment. */
    x=cx-(t&1u);
    if(x<0||x>30) return;
    {   uint8_t left_cell=g->map[cy*32+x];
        y=cy-((left_cell&0x10u)?1:0);
    }
    y = (int)((uint8_t)y & 31u);
    {   int y2=(int)((uint8_t)(y+1) & 31u);
        g->map[y*32+x]=0xFF; g->map[y*32+x+1]=0xFF;
        g->map[y2*32+x]=0xFF; g->map[y2*32+x+1]=0xFF; }
    /* ATINGE_TIJOLO marks VRAM cells empty immediately, but LOGICA_QUADRO
     * awards the point only after COPY_VRAM erases both visual halves. */
    g->brick_erase_pending=1u;
    g->pending_brick_x=(uint8_t)(x*8);
    /* The collision map is a 32-row ring. TIJOLO_Y is its physical map
     * row; COPY_VRAM erases at the corresponding visible screen row after
     * subtracting MAPA_DESLOC_Y (the inverse of VERIFICA_CELULA's add). */
    g->pending_brick_y=(uint8_t)((uint8_t)(y*8) - g->map_offset_y);
    g->pending_brick_type=t;
    bn_sound_play(&g->sound, &bn_sfx_brick);   /* 9BA9 */
    /* TIJOLO_EFEITO is applied at the hit, not at the erase. */
    bn_game_brick_effect(g, t);
}
static void paddle_collision(BN_GameState *g, uint8_t px, uint8_t py,
                             int8_t dx, int8_t dy) {
    uint8_t bx=(uint8_t)(g->ball_x>>8), by=(uint8_t)(g->ball_y>>8);
    uint8_t c=(uint8_t)(g->paddle_width+8u), b=(uint8_t)(px-12u);
    uint8_t rel=(uint8_t)(bx-b);
    if(rel>=c || rel<4u) return;
    rel=(uint8_t)(py-by);
    if(rel>=12u || rel<4u) return;
    /* 9A4C-9A54: and #80 on BOLA_VY_INT, then "jp nz" skips the inversion.
     * Bit 7 set is a negative velocity, the ball going up - so the bounce
     * happens when the ball is coming DOWN onto the paddle. This test used
     * to be the other way round, which made the paddle solid never: the
     * ball could only bounce if it was already leaving. */
    if(g->ball_vy>=0) invert_y(g);
    if(dx) g->ball_vx=(dx<0)?vx_esquerda(g->ball_vx):vx_direita(g->ball_vx);
    if(dy) g->ball_vy=(dy<0)?vy_cima(g->ball_vy):vy_baixo(g->ball_vy);
}

void bn_game_init(BN_GameState *g) {
    memcpy(g->map,bn_game_map_initial,sizeof(g->map));
    g->ball_x=0x8000; g->ball_y=0x0090;
    g->ball_vx=0x0200; g->ball_vy=0x0200;
    g->paddle_x=0x80; g->paddle_y=0x90;
    g->paddle2_x=0x80;
    g->paddle_dx=0; g->paddle_dy=0; g->paddle2_dx=0; g->demo=0;
    g->paddle_width=0x18; g->lives=5; g->score=0;
    g->destroyed_bricks=0; g->launched=1; g->lost_ball=0;
    g->game_over=0; g->bounce_count=0; g->ball_frame=0;
    g->mode_elevator=0; g->scroll_requested=0;
    g->brick_erase_pending=0; g->pending_brick_x=0;
    g->pending_brick_y=0; g->pending_brick_type=0;
    g->two_players=0u; g->player_turn=0u; g->controller_swap=0u;
    g->next_player_switch=100u;
    g->scroll_allowed=0u; g->scroll_y=0xFFu; g->scroll_count=0u;
    g->map_offset_y=0u; g->scroll_steps_done=0u;
    g->bonus_state[0]=0u; g->bonus_state[1]=0u;
    g->bonus_state[2]=0u; g->bonus_state[3]=0u;
    {   uint8_t i;
        for(i=0;i<BN_TRAIL_COUNT;++i) {
            g->trail_x[i]=0u; g->trail_y[i]=0u; g->trail_pattern[i]=0u;
        }
    }
    g->trail_div=0u; g->trail_index=0u;
    g->bonus_blink=0u; g->bonus_points=0u; g->effect_div8=0u;
    g->width_timer=0u; g->hidden_timer=0u;
    bn_sound_init(&g->sound);
}
static void ball_lost(BN_GameState *g) {
    /* BOLA_PERDIDA (9BCB). The entry test is the whole trick: when the loss
     * sound already holds the priority, the life has been taken and only the
     * two inversions run. The sound is also what measures the pause -
     * SOM_TOCA gives it 100 ticks - because FISICA_BOLA refuses to move the
     * ball while that priority is held. There is no serve and no parked
     * ball: after two seconds it simply resumes, already inverted.
     * The game over belongs to JOGO_LACO (B98D), not here. */
    if (g->sound.priority != 0x3Cu) {
        bn_sound_play(&g->sound, &bn_sfx_ball_lost);  /* 9BDE */
        if (g->lives != 0u) --g->lives;               /* 9BE1-9BE9 */
        g->lost_ball = 1u;                            /* this frame only */
    }
    invert_y(g);                                      /* 9BEC */
    invert_x(g);                                      /* 9BEF */
}

uint8_t bn_game_commit_brick_erase(BN_GameState *g) {
    if (!g || !g->brick_erase_pending) return 0u;
    /* Mirrors LOGICA_QUADRO B7FA-B803: clear APAGAR_TIJOLO, then PONTOS++. */
    g->brick_erase_pending=0u;
    g->score++;
    g->destroyed_bricks++;
    return 1u;
}

void bn_game_set_two_players(BN_GameState *g, uint8_t enabled) {
    if (!g) return;
    g->two_players = enabled ? 1u : 0u;
    g->player_turn = 0u;
    g->controller_swap = 0u;
    g->next_player_switch = 100u;
}

uint8_t bn_game_logic_frame(BN_GameState *g) {
    if (!g) return 0u;
    /* JOGO_LACO B98D-B9AC tests VIDAS == 0 after LOGICA_QUADRO, so the frame
     * in which the last life goes finishes normally. BOLA_PERDIDA itself
     * only decrements, and it stops at zero (9BE5) rather than wrapping.
     *
     * That test belongs to JOGO_LACO and to nothing else. DEMO_LACO
     * (BA43-BA5D) asks only for a key and for TEMPORIZADOR: it never looks
     * at VIDAS, so the demonstration carries on with the counter empty and
     * the ball bouncing off the bottom edge, until its own timer ends it. */
    if (g->lives == 0u && !g->demo) g->game_over = 1u;
    if (!g->two_players || g->score < g->next_player_switch)
        return 0u;
    /* LOGICA_QUADRO B606-B64E: toggle JOGADOR_VEZ, exchange the two
     * controller assignments, then advance PROX_TROCA by exactly 100. */
    g->player_turn ^= 1u;
    g->controller_swap ^= 1u;
    g->next_player_switch += 100u;
    bn_sound_play(&g->sound, &bn_sfx_player_swap);  /* B65E */
    return 1u;
}

void bn_game_set_scroll_allowed(BN_GameState *g, uint8_t allowed) {
    if (!g) return;
    g->scroll_allowed = allowed ? 1u : 0u;
}

uint8_t bn_game_start_scroll(BN_GameState *g) {
    /* INICIA_SCROLL returns unless PODE_ROLAR is set and no scroll is active. */
    if (!g || !g->scroll_allowed || g->scroll_count) return 0u;
    g->scroll_count = 16u;
    g->scroll_steps_done = 0u;
    return 1u;
}

uint8_t bn_game_scroll_step(BN_GameState *g) {
    if (!g || !g->scroll_count) return 0u;
    /* SCROLL_PASSO: decrement first; clear PODE_ROLAR on the 16th step. */
    --g->scroll_count;
    if (!g->scroll_count) g->scroll_allowed = 0u;
    /* MSX VDP register 23 is replaced by this phase for the AGA copper/display
     * adapter. Unsigned wrap is intentional (#00 follows #FF). */
    --g->scroll_y;
    if (!g->mode_elevator) {
        g->ball_y = (uint16_t)(g->ball_y + 0x0100u);
    }
    --g->map_offset_y;
    ++g->scroll_steps_done;
    return 1u;
}

/* FISICA_BOLA (9C47), the first call of INT_JOGO. */
static void ball_physics(BN_GameState *g) {
    int tx,ty;
    uint8_t bx,by,cell;
    int16_t nx,ny;

    /* 9C47-9C4B: elevator mode jumps straight to 9C8D, skipping both the
     * pause test and the paddles. */
    if(!g->mode_elevator) {
        /* 9C4E-9C53: while the loss sound holds the priority the ball does
         * not move. That is the pause after a life is lost; see ball_lost. */
        if(g->sound.priority==0x3Cu) return;

        /* 9C54-9C8A: both paddles are tested unconditionally - the direction
         * check lives inside COLISAO_RAQUETE, and the paddle's own movement
         * is passed to the ball whichever way it is travelling. RAQ1 is
         * skipped only when parked at #DC; RAQ2 sits at #B6 with no DY. */
        if(g->paddle_y!=0xDC)
            paddle_collision(g,g->paddle_x,g->paddle_y,g->paddle_dx,g->paddle_dy);
        paddle_collision(g,g->paddle2_x,0xB6,g->paddle2_dx,0);
    }

    /* VERIFICA_CELULA (9BF2) comes after them, at 9C8D: cells #ED and #FD
     * turn elevator mode on and off. */
    bx=(uint8_t)(g->ball_x>>8); by=(uint8_t)(g->ball_y>>8);
    tx=(bx & 0xF8u)>>3; ty=bn_game_map_row(g,by);
    cell=bn_game_tile_at(g,tx,ty);
    if(cell==0xEDu) g->mode_elevator=1u;
    else if(cell==0xFDu) g->mode_elevator=0u;
    if(g->mode_elevator) {
        /* 9C97: INICIA_SCROLL and out; the ball does not advance. */
        g->scroll_requested=1u;
        bn_sound_play(&g->sound, &bn_sfx_elevator);   /* 9A9E */
        return;
    }

    bx=(uint8_t)(g->ball_x>>8); by=(uint8_t)(g->ball_y>>8);
    tx=bx>>3; ty=(int)bn_game_map_row(g,by);

    /* Horizontal neighbor checks reproduce 9C9D..9CDE. A cell whose
     * upper three bits are #111 is empty; walls (#80..#DF) still collide. */
    if(g->ball_vx!=0) {
        int nx_cell=tx + (g->ball_vx<0 ? -1 : 1);
        cell=bn_game_tile_at(g,nx_cell,ty);
        if((cell & 0xE0u)!=0xE0u) {
            hit_brick(g,nx_cell,ty);
            invert_x(g);
        }
    }

    /* Vertical neighbor checks reproduce 9CDF..9D34. Downward collision
     * below #BC is treated as a lost ball by the original routine. */
    if(g->ball_vy!=0) {
        int ny_cell=ty + (g->ball_vy<0 ? -1 : 1);
        cell=bn_game_tile_at(g,tx,ny_cell);
        if((cell & 0xE0u)!=0xE0u) {
            hit_brick(g,tx,ny_cell);
            if(g->ball_vy>0 && by>=0xBCu) ball_lost(g);
            else invert_y(g);
        }
    }

    /* Top edge, scroll threshold and bottom loss thresholds from 9D35..9D76. */
    by=(uint8_t)(g->ball_y>>8);
    if(by<0xB4u) {
        if(by<0x28u && g->ball_vy<0) g->scroll_requested=1u;
        if(by<0x08u && g->ball_vy<0) invert_y(g);
    } else if(by>=0xC4u && g->ball_vy>=0) {
        ball_lost(g);
    }

    /* The original adds the possibly modified signed 8.8 velocities last. */
    nx=(int16_t)(g->ball_x+g->ball_vx);
    ny=(int16_t)(g->ball_y+g->ball_vy);
    g->ball_x=(uint16_t)nx; g->ball_y=(uint16_t)ny;

}

/* MOVE_RAQUETES (9AA7), the third call of INT_JOGO: it runs after the
 * physics, so the ball collides against the positions the frame started
 * with. RAQ2_X is updated before RAQ1_X. */
static void move_paddles(BN_GameState *g) {
    int x,y;
    x=(int)g->paddle2_x+g->paddle2_dx; if(x<0x16)x=0x16; if(x>=0xE6)x=0xE6;
    g->paddle2_x=(uint8_t)x;
    x=(int)g->paddle_x+g->paddle_dx; if(x<0x16)x=0x16; if(x>=0xE6)x=0xE6;
    g->paddle_x=(uint8_t)x;
    /* 9ADF-9AE4: a paddle parked at #DC does not move vertically either. */
    if(g->paddle_y!=0xDC) {
        y=(int)g->paddle_y+g->paddle_dy; if(y<0x28)y=0x28; if(y>=0xA0)y=0xA0;
        g->paddle_y=(uint8_t)y;
    }
}

void bn_game_trail_tick(BN_GameState *g)
{
    uint8_t i, slot;

    if (!g) return;
    /* 9DDB-9DDF: no trail while the elevator carries the ball. */
    if (g->mode_elevator) return;
    /* 9DE0-9DE9: DIV_RASTRO counts down modulo four, so one placement every
     * fourth frame. */
    g->trail_div = (uint8_t)((g->trail_div - 1u) & 3u);
    if (g->trail_div != 0u) return;

    /* 9DEA-9DF7: RASTRO_INDICE cycles 4, 8, 12, 0 as a byte offset into the
     * four four-byte sprite entries, so the slot is that over four. */
    g->trail_index = (uint8_t)((g->trail_index + 4u) & 0x0Cu);
    slot = (uint8_t)(g->trail_index >> 2);

    /* 9DFB-9E0B: the circle goes where the ball is, newest pattern. */
    g->trail_y[slot] = (uint8_t)(g->ball_y >> 8);
    g->trail_x[slot] = (uint8_t)(g->ball_x >> 8);
    g->trail_pattern[slot] = BN_TRAIL_FIRST;

    /* 9E0C-9E29: all four patterns then advance by four, the one just
     * placed included - which is why the newest circle on screen is #4C and
     * not #48, and the oldest is #58 just before its slot comes round. */
    for (i = 0u; i < BN_TRAIL_COUNT; ++i) {
        if (g->trail_pattern[i] == 0u) continue;   /* never placed yet */
        g->trail_pattern[i] = (uint8_t)(g->trail_pattern[i] + 4u);
    }
}

const uint16_t bn_demo_stages[BN_DEMO_STAGES] = {
    0x1C38u, 0x1A70u, 0x1980u, 0x1CF0u            /* B9B2 */
};

/* B9DC-B9E8: RT_ADD2 then AND with 6. */
uint8_t bn_demo_next_index(uint8_t index) {
    return (uint8_t)((index + 2u) & 6u);
}

/* B9F5-B9F7: ld a,003h / ld (RAQ1_DX),a, before the loop is entered. */
void bn_game_demo_begin(BN_GameState *g) {
    if (!g) return;
    g->demo = 1u;
    g->paddle_dx = 3;
}

void bn_game_demo_control(BN_GameState *g, BN_GameInput *in) {
    int x;
    if (!g || !in) return;

    /* DEMO_LACO (B9FD-BA43): RAQ1_DX is forced right below #32 and
     * left at/above #C9; otherwise its previous direction is retained.
     * RAQ2_X is assigned BOLA_X (integer byte) every frame, not merely
     * moved by BOLA_VX. RAQ2_DX receives the signed integer byte of BOLA_VX.
     * RAQ1_DY is not written by the original demo routine. */
    x = (int)g->paddle_x;
    in->dx = g->paddle_dx;
    if (x < 0x32) in->dx = 3;
    else if (x >= 0xC9) in->dx = -3;
    in->dy = g->paddle_dy;
    g->paddle2_x = (uint8_t)(g->ball_x >> 8);
    in->dx2 = (int8_t)(g->ball_vx >> 8);
    in->launch = 1u;
    in->pause = 0u;
}

void bn_game_step(BN_GameState *g, const BN_GameInput *in) {
    if (!g || !in || g->game_over) return;

    /* lost_ball marks the one frame in which a life was taken, for the
     * frontend and the tests. The original keeps no such state. */
    g->lost_ball=0u;
    g->scroll_requested=0u;

    /* JOGO_LACO (B934-B987) runs before the interrupt: it reads the controls
     * into RAQ1_DX/DY and RAQ2_DX and, with one player, gives the lower
     * paddle the upper paddle's position. Mirroring the input alone is not
     * the same thing - the two clamp independently, so once either reached a
     * wall on its own they would stay apart for good. */
    g->paddle_dx=in->dx; g->paddle_dy=in->dy; g->paddle2_dx=in->dx2;
    /* LB97E (B97E-B987), inside JOGO_LACO and nowhere else. It does two
     * things, and both belong here: RAQ2_DX takes the control delta that
     * was just read (B97E-B981) and RAQ2_X takes RAQ1_X (B984-B987). The
     * delta alone would not hold them together, because the two clamp
     * independently and would stay apart once either met a wall; and the
     * position alone would not either, because MOVE_RAQUETES steps RAQ2
     * before RAQ1. Taking both here means no caller can break the lock by
     * passing a dx2 of its own.
     *
     * The demonstration reaches the physics through DEMO_LACO, which has
     * already put RAQ2_X on the ball, so none of this runs there. */
    if(!g->two_players && !g->demo) {
        g->paddle2_dx=g->paddle_dx;
        g->paddle2_x=g->paddle_x;
    }

    /* INT_JOGO (9ED2), in its order: the physics reads the paddles, then
     * they move, then the timed effects run. */
    ball_physics(g);
    /* ANIMA_SPRITES (9DA3) is called after the physics on every interrupt,
     * including the 100-frame loss-sound pause. Keep this visual clock out
     * of ball_physics(): that routine returns early while sound priority is
     * #3C, but the original sprite animation continues cycling. */
    g->ball_frame++;
    if (g->ball_frame >= 6u) g->ball_frame = 0u;
    move_paddles(g);
    /* BONUS_ANIMA (97D3) sits before MOVE_RAQUETES and EFEITOS_TEMPO (98AE)
     * after it; neither reads a position MOVE_RAQUETES writes, so one call
     * here is equivalent to the interrupt's two. */
    bn_game_effects_tick(g);
    /* RASTRO_BOLA (9DDB) is the fifth call, right after EFEITOS_TEMPO. */
    bn_game_trail_tick(g);
}

/* ---- TIJOLO_EFEITO (99D0) and the effects it starts ---------------------- */

/* BLOCO_ACAO_A (9744): arrow block #08/#28/#48/#68. The arrow's own axis
 * gets the fast value, the other axis the slow one. */
static void bloco_acao_a(BN_GameState *g, uint8_t type)
{
    switch (type & 0x60u) {
    case 0x00u: g->ball_vy = vy_cima(g->ball_vy);     g->ball_vx = vx_lento(g->ball_vx); break;
    case 0x20u: g->ball_vy = vy_baixo(g->ball_vy);    g->ball_vx = vx_lento(g->ball_vx); break;
    case 0x40u: g->ball_vx = vx_esquerda(g->ball_vx); g->ball_vy = vy_lento(g->ball_vy); break;
    default:    g->ball_vx = vx_direita(g->ball_vx);  g->ball_vy = vy_lento(g->ball_vy); break;
    }
    bn_sound_play(&g->sound, &bn_sfx_action);  /* 9782 */
}

/* BLOCO_ACAO_B (9785): diagonal arrow #0A/#2A/#4A/#6A. */
static void bloco_acao_b(BN_GameState *g, uint8_t type)
{
    switch (type & 0x60u) {
    case 0x00u: g->ball_vy = vy_cima(g->ball_vy);  g->ball_vx = vx_direita(g->ball_vx);  break;
    case 0x20u: g->ball_vy = vy_cima(g->ball_vy);  g->ball_vx = vx_esquerda(g->ball_vx); break;
    case 0x40u: g->ball_vx = vx_esquerda(g->ball_vx); g->ball_vy = vy_baixo(g->ball_vy); break;
    default:    g->ball_vx = vx_direita(g->ball_vx);  g->ball_vy = vy_baixo(g->ball_vy); break;
    }
    bn_sound_play(&g->sound, &bn_sfx_action);  /* 97C3 */
}

/* BLOCO_ESPECIAL (9928): #00 25 bonus points, #20 hide paddle 1 for 1024
 * frames, #40 widen by 8 up to 32, #60 narrow by 8 down to 16. At either
 * limit the block does nothing at all - it does not even restart the timer. */
static void bloco_especial(BN_GameState *g, uint8_t type)
{
    switch (type & 0x60u) {
    case 0x00u:
        g->bonus_points = 25u;
        bn_sound_play(&g->sound, &bn_sfx_special_pts);   /* 9940 */
        break;
    case 0x20u:
        g->paddle_y = 0xDCu;
        g->hidden_timer = BN_HIDDEN_TIMER_FRAMES;
        bn_sound_play(&g->sound, &bn_sfx_paddle_hide);   /* 995B */
        break;
    case 0x40u:
        if (g->paddle_width >= BN_PADDLE_W_MAX) return;
        g->paddle_width = (uint8_t)(g->paddle_width + 8u);
        g->width_timer = BN_WIDTH_TIMER_FRAMES;
        bn_sound_play(&g->sound, &bn_sfx_width_up);      /* 99CC */
        break;
    default:
        if (g->paddle_width <= BN_PADDLE_W_MIN) return;
        g->paddle_width = (uint8_t)(g->paddle_width - 8u);
        g->width_timer = BN_WIDTH_TIMER_FRAMES;
        bn_sound_play(&g->sound, &bn_sfx_width_down);    /* 9999 */
        break;
    }
}

/* BLOCO_BONUS (9809): toggle one oval; with all four lit, an extra life. */
static void bloco_bonus(BN_GameState *g, uint8_t type)
{
    static const uint8_t colour[BN_BONUS_COUNT] = {
        BN_BONUS_COLOR_0, BN_BONUS_COLOR_1, BN_BONUS_COLOR_2, BN_BONUS_COLOR_3
    };
    uint8_t i = (uint8_t)((type & 0x60u) >> 5);
    uint8_t sum;

    if (g->bonus_blink != 0u) return;  /* ignored while the blink runs */

    g->bonus_state[i] ^= colour[i];

    sum = (uint8_t)(g->bonus_state[0] + g->bonus_state[1] +
                    g->bonus_state[2] + g->bonus_state[3]);
    if (sum == BN_BONUS_ALL) {
        g->bonus_blink = BN_BONUS_BLINK_FRAMES;
        bn_sound_play(&g->sound, &bn_sfx_bonus_all);     /* 9877 */
        ++g->lives;
    }
    bn_sound_play(&g->sound, &bn_sfx_bonus_one);         /* 9881 */
}

void bn_game_brick_effect(BN_GameState *g, uint8_t type)
{
    if (!g) return;
    if (type & 0x80u) return;              /* 99D3: walls do nothing */

    if ((type & 0x08u) == 0u) {
        /* 99DE-99F5: a plain brick is worth TIJOLO_TIPO >> 5, on top of the
         * single point LOGICA_QUADRO adds once the erase is acknowledged. */
        g->score += (uint32_t)(type >> 5);
        return;
    }

    switch (type & 0x0Eu) {
    case 0x08u: bloco_acao_a(g, type);  break;
    case 0x0Au: bloco_acao_b(g, type);  break;
    case 0x0Cu: bloco_especial(g, type); break;
    case 0x0Eu: bloco_bonus(g, type);   break;
    default: break;
    }
}

void bn_game_effects_tick(BN_GameState *g)
{
    if (!g) return;

    /* SOM_TICK, once per frame, like the interrupt does. */
    bn_sound_tick(&g->sound);

    /* BONUS_ANIMA (97D3): run the blink down, then clear the four ovals. */
    if (g->bonus_blink != 0u) {
        --g->bonus_blink;
        if (g->bonus_blink == 0u) {
            g->bonus_state[0] = 0u; g->bonus_state[1] = 0u;
            g->bonus_state[2] = 0u; g->bonus_state[3] = 0u;
        }
    }

    /* EFEITOS_TEMPO 98AE: the paddle goes back to 24 wide. */
    if (g->width_timer != 0u) {
        --g->width_timer;
        if (g->width_timer == 0u) {
            g->paddle_width = BN_PADDLE_W_DEF;
            bn_sound_play(&g->sound, &bn_sfx_width_normal);  /* 98D4 */
        }
    }

    /* 98D7: one bonus point every eight frames.
     * The original increments only the low byte of PONTOS here
     * (ld a,(PONTOS) / inc a / ld (PONTOS),a), so a bonus point paid while
     * the score's low byte is #FF costs 256. Reproduced on purpose. */
    g->effect_div8 = (uint8_t)((g->effect_div8 + 1u) & 7u);
    if (g->effect_div8 == 0u && g->bonus_points != 0u) {
        --g->bonus_points;
        g->score = (g->score & 0xFFFFFF00ul) |
                   (uint32_t)((uint8_t)((uint8_t)g->score + 1u));
        bn_sound_play(&g->sound, &bn_sfx_bonus_point);       /* 9900 */
    }

    /* 9903: the hidden paddle comes back at Y #90. */
    if (g->hidden_timer != 0u) {
        --g->hidden_timer;
        if (g->hidden_timer == 0u) {
            g->paddle_y = 0x90u;
            bn_sound_play(&g->sound, &bn_sfx_paddle_back);   /* 9924 */
        }
    }
}

uint8_t bn_game_bonus_lit(const BN_GameState *g, uint8_t i)
{
    if (!g || i >= BN_BONUS_COUNT) return 0u;
    return g->bonus_state[i];
}
