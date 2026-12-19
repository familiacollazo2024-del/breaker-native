/* JOGO_LACO empties the keyboard buffer as it goes; the port must too.
 *
 * TECLA_OU_TIRO (A126) calls LE_TECLA (A0F0), and LE_TECLA is CHSNS
 * followed by CHGET: it takes one character OUT of the MSX BIOS buffer.
 * JOGO_LACO calls it once a frame, at B99B, right after LOGICA_QUADRO,
 * and compares what came back with #1B at B99E. So however many keys are
 * pressed during a match, the buffer is empty by the time VIDAS reaches
 * zero - and the two screens that follow, TELA_GAME_OVER's ESPERA_TECLA
 * (AF1D) and TELA_RECORDES's (B339), both of which answer to ANY key,
 * start from nothing and really wait.
 *
 * The port's BN_Input keeps a queue of presses eight deep. The game loop
 * used to lift only two codes out of it, ESC and F1, so every other key
 * pressed during the match - the space bar that serves the ball, the
 * arrows that move the paddle - stayed in it. By the end of a match the
 * queue was full of stale presses, and the game over screen ate one and
 * the high score screen the next: both went by in a blink.
 *
 * This test runs the two disciplines over the same match and looks at
 * what each leaves behind for the screens that come after. */
#include <assert.h>
#include <stdio.h>

#include "bn_input.h"

#define MATCH_FRAMES 600u

/* One match's worth of key traffic: the ball is served with the space bar
 * every so often and the paddle is nudged left and right in between. Only
 * presses matter - a release never enters the queue. */
static void match_frame(BN_Input *s, unsigned frame)
{
    if (frame % 97u == 0u) {
        bn_input_key_event(s, BN_KEY_SPACE);
        bn_input_key_event(s, (uint8_t)(BN_KEY_SPACE | 0x80u));
    }
    if (frame % 23u == 0u) {
        bn_input_key_event(s, BN_KEY_LEFT);
        bn_input_key_event(s, (uint8_t)(BN_KEY_LEFT | 0x80u));
    }
    if (frame % 31u == 0u) {
        bn_input_key_event(s, BN_KEY_RIGHT);
        bn_input_key_event(s, (uint8_t)(BN_KEY_RIGHT | 0x80u));
    }
}

/* What an ESPERA_TECLA screen sees on its first frame. */
static int first_frame_of_next_screen(BN_Input *s)
{
    return bn_input_take_any(s);
}

int main(void)
{
    BN_Input old_way, new_way;
    unsigned frame;
    int left_over_old, left_over_new;
    int game_over_old, scores_old;
    int game_over_new, scores_new;

    bn_input_init(&old_way);
    bn_input_init(&new_way);

    for (frame = 1u; frame <= MATCH_FRAMES; ++frame) {
        match_frame(&old_way, frame);
        match_frame(&new_way, frame);

        /* The old loop: two codes by name, nothing else. */
        (void)bn_input_take(&old_way, BN_KEY_ESC);
        (void)bn_input_take(&old_way, BN_KEY_F1);

        /* The new loop, which is LE_TECLA: one character a frame, and
         * ESC and F1 are tested on the one that came back. */
        {
            int key = bn_input_take_any(&new_way);
            assert(key != (int)BN_KEY_ESC);
            assert(key != (int)BN_KEY_F1);
        }
    }

    left_over_old = (int)old_way.pressed_count;
    left_over_new = (int)new_way.pressed_count;
    printf("after %u frames: old loop leaves %d keys, new loop leaves %d\n",
           MATCH_FRAMES, left_over_old, left_over_new);

    /* The old loop saturated the queue - eight presses waiting, and the
     * oldest of them from the opening seconds of the match. */
    assert(left_over_old == (int)BN_KEY_SLOTS);
    assert(left_over_new == 0);

    /* AF1D and B339 in turn. With the old loop both are answered at
     * once by keys the player pressed while playing. */
    game_over_old = first_frame_of_next_screen(&old_way);
    scores_old    = first_frame_of_next_screen(&old_way);
    printf("old loop: game over dismissed by %02X, high scores by %02X\n",
           (unsigned)game_over_old, (unsigned)scores_old);
    assert(game_over_old >= 0);
    assert(scores_old >= 0);

    /* With the new loop both screens find nothing and wait. */
    game_over_new = first_frame_of_next_screen(&new_way);
    scores_new    = first_frame_of_next_screen(&new_way);
    printf("new loop: game over sees %d, high scores see %d\n",
           game_over_new, scores_new);
    assert(game_over_new == -1);
    assert(scores_new == -1);

    /* And a key pressed on the game over screen itself still answers it,
     * without carrying on into the high scores. */
    bn_input_key_event(&new_way, BN_KEY_SPACE);
    bn_input_key_event(&new_way, (uint8_t)(BN_KEY_SPACE | 0x80u));
    assert(first_frame_of_next_screen(&new_way) == (int)BN_KEY_SPACE);
    assert(first_frame_of_next_screen(&new_way) == -1);
    puts("a key on the game over screen answers it and nothing after it");

    return 0;
}
