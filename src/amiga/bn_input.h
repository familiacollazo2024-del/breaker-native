#ifndef BN_INPUT_H
#define BN_INPUT_H
/* The five control types of LE_CONTROLE (B8A7), which the options screen
 * picks between. On the MSX, GTSTCK with A=0 reads the cursor keys, so type
 * zero is the keyboard; A=1/2 are the two joystick ports; GTPAD 12-14 and
 * 16-18 are the two mouse ports.
 *
 *   0  keyboard      LE_JOYSTICK with PORTA_STICK = 0
 *   1  gamepad 1     LE_JOYSTICK with PORTA_STICK = 1
 *   2  gamepad 2     LE_JOYSTICK with PORTA_STICK = 2
 *   3  mouse 1       LE_MOUSE1 (B820)
 *   4  mouse 2       LE_MOUSE2 (B840)
 *
 * The Amiga has two controller ports, not the MSX's two joystick plus two
 * mouse ports, so ports 1 and 2 here are the machine's own DB9 ports: a
 * gamepad type reads that port as a digital stick, a mouse type reads the
 * same port's quadrature counters. */
#include <stdint.h>

#define BN_CTRL_KEYBOARD 0u
#define BN_CTRL_GAMEPAD1 1u
#define BN_CTRL_GAMEPAD2 2u
#define BN_CTRL_MOUSE1   3u
#define BN_CTRL_MOUSE2   4u
#define BN_CTRL_COUNT    5u

/* Raw Amiga key codes, as the CIA-A serial port delivers them. */
#define BN_KEY_UP      0x4Cu
#define BN_KEY_DOWN    0x4Du
#define BN_KEY_RIGHT   0x4Eu
#define BN_KEY_LEFT    0x4Fu
#define BN_KEY_RETURN  0x44u
#define BN_KEY_ENTER   0x43u
#define BN_KEY_SPACE   0x40u
#define BN_KEY_ESC     0x45u
#define BN_KEY_A       0x20u
#define BN_KEY_B       0x35u
#define BN_KEY_C       0x33u
/* Not a key the original knows: the pause is an addition of this port. */
#define BN_KEY_F1      0x50u

/* Up to this many keys are tracked as held at once. */
#define BN_KEY_SLOTS 8u

typedef struct BN_Input {
    uint8_t  held[BN_KEY_SLOTS];   /* raw codes currently down, 0 = free */
    uint8_t  pressed[BN_KEY_SLOTS];/* codes that went down since the last read */
    uint8_t  pressed_count;
    uint16_t mouse_prev[2];        /* last JOY0DAT/JOY1DAT counter pair */
    uint8_t  mouse_primed[2];      /* a first read only establishes the base */
} BN_Input;

void bn_input_init(BN_Input *s);
/* Feed one raw key code, bit 7 set on release. The frontend takes these
 * from IDCMP_RAWKEY, because input.device owns the keyboard while the
 * system is up: polling the CIA's shift register behind it would race for
 * the bytes and disturb the OS. The codes are the same either way. */
void bn_input_key_event(BN_Input *s, uint8_t raw);
/* Forget every held key, for when the window loses the keyboard. */
void bn_input_release_all(BN_Input *s);
/* Non-zero while that raw code is held. */
int  bn_input_held(const BN_Input *s, uint8_t code);
/* Non-zero once per press, consuming it. */
int  bn_input_take(BN_Input *s, uint8_t code);
/* Consume and return the next newly pressed raw key, or -1 if none. */
int  bn_input_take_any(BN_Input *s);

/* The shift keys, which only the name entry needs. */
#define BN_KEY_LSHIFT  0x60u
#define BN_KEY_RSHIFT  0x61u
#define BN_KEY_BACKSP  0x41u

/* A raw key code as a character, for the one place the game reads text:
 * LE_NOME (A4A1) on the high score screen. Returns 0 for keys that are not
 * characters, 8 for backspace and 13 for Return or Enter, which is what
 * LE_NOME tests for. Either shift gives capitals; the shifted punctuation
 * of a particular layout is not something the original has an opinion
 * about, so only the letters change. */
uint8_t bn_input_ascii(const BN_Input *s, uint8_t raw);
/* LIMITA_MOUSE (B807): a mouse delta is clamped to +-8, and is otherwise
 * proportional - unlike the joystick's fixed +-3. */
int8_t bn_input_clamp_mouse(int delta);
/* Fill dx/dy/launch for one control type. */
void bn_input_read(BN_Input *s, uint8_t type, int8_t *dx, int8_t *dy,
                   uint8_t *fire);
#endif
