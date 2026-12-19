/* The five control types of LE_CONTROLE (B8A7) on Amiga hardware. */
#include "bn_input.h"
/* bn_decode_joy1dat lives here; the gamepad types are exactly LE_JOYSTICK. */
#include "bn_joystick.h"

#ifdef BN_HOST_TEST
/* The host suite drives the decoders directly; the hardware is stubbed so
 * the arithmetic can be tested without an Amiga. */
static uint16_t bn_stub_joy[2];
static uint8_t  bn_stub_pra = 0xFFu;
void bn_input_stub_joy(uint8_t port, uint16_t v) { bn_stub_joy[port & 1u] = v; }
void bn_input_stub_pra(uint8_t v)     { bn_stub_pra = v; }
#define JOYDAT(p)     (bn_stub_joy[(p) & 1u])
#define PRA()         (bn_stub_pra)
#else
typedef unsigned short UWORD;
typedef unsigned char  UBYTE;
#define JOY0DAT  (*(volatile UWORD *)0xDFF00Au)  /* port 1: mouse counters */
#define JOY1DAT  (*(volatile UWORD *)0xDFF00Cu)  /* port 2                 */
#define CIAA_PRA (*(volatile UBYTE *)0xBFE001u)
/* The keyboard is NOT read from the CIA here. While the system is up,
 * input.device owns the keyboard interrupt, does the handshake and clears
 * the CIA flags; a second reader would race it for the bytes and disturb
 * the OS besides. The key events arrive as IDCMP_RAWKEY from the frontend's
 * backdrop window instead, carrying the same raw codes with bit 7 set on
 * release - which is the model the rest of this file is written to. */
#define JOYDAT(p)     ((p) ? JOY1DAT : JOY0DAT)
#define PRA()         (CIAA_PRA)
#endif

void bn_input_init(BN_Input *s)
{
    uint8_t i;
    if (!s) return;
    for (i = 0u; i < BN_KEY_SLOTS; ++i) { s->held[i] = 0u; s->pressed[i] = 0u; }
    s->pressed_count = 0u;
    s->mouse_prev[0] = 0u; s->mouse_prev[1] = 0u;
    s->mouse_primed[0] = 0u; s->mouse_primed[1] = 0u;
}

static void key_down(BN_Input *s, uint8_t code)
{
    uint8_t i;
    for (i = 0u; i < BN_KEY_SLOTS; ++i) if (s->held[i] == code) return;
    for (i = 0u; i < BN_KEY_SLOTS; ++i)
        if (s->held[i] == 0u) { s->held[i] = code; break; }
    if (s->pressed_count < BN_KEY_SLOTS)
        s->pressed[s->pressed_count++] = code;
}

static void key_up(BN_Input *s, uint8_t code)
{
    uint8_t i;
    for (i = 0u; i < BN_KEY_SLOTS; ++i)
        if (s->held[i] == code) { s->held[i] = 0u; return; }
}

void bn_input_key_event(BN_Input *s, uint8_t raw)
{
    if (!s) return;
    /* IECODE_UP_PREFIX: bit 7 marks the release of the code below it. */
    if ((raw & 0x80u) != 0u) key_up(s, (uint8_t)(raw & 0x7Fu));
    else key_down(s, (uint8_t)(raw & 0x7Fu));
}

void bn_input_release_all(BN_Input *s)
{
    uint8_t i;
    if (!s) return;
    for (i = 0u; i < BN_KEY_SLOTS; ++i) s->held[i] = 0u;
    s->pressed_count = 0u;
}

int bn_input_held(const BN_Input *s, uint8_t code)
{
    uint8_t i;
    if (!s) return 0;
    for (i = 0u; i < BN_KEY_SLOTS; ++i) if (s->held[i] == code) return 1;
    return 0;
}

int bn_input_take(BN_Input *s, uint8_t code)
{
    uint8_t i, j;
    if (!s) return 0;
    for (i = 0u; i < s->pressed_count; ++i) {
        if (s->pressed[i] != code) continue;
        for (j = (uint8_t)(i + 1u); j < s->pressed_count; ++j)
            s->pressed[j - 1u] = s->pressed[j];
        --s->pressed_count;
        return 1;
    }
    return 0;
}

int bn_input_take_any(BN_Input *s)
{
    uint8_t i;
    int code;
    if (!s || s->pressed_count == 0u) return -1;
    code = (int)s->pressed[0];
    for (i = 1u; i < s->pressed_count; ++i)
        s->pressed[i - 1u] = s->pressed[i];
    --s->pressed_count;
    return code;
}

int8_t bn_input_clamp_mouse(int delta)
{
    /* LIMITA_MOUSE (B807-B81D), written on the signed value. */
    if (delta < 0) return (int8_t)((delta < -8) ? -8 : delta);
    return (int8_t)((delta > 8) ? 8 : delta);
}

/* A mouse port's two 8-bit quadrature counters, as a signed difference. */
static void mouse_delta(BN_Input *s, uint8_t port, int8_t *dx, int8_t *dy)
{
    uint16_t now = (uint16_t)JOYDAT(port);
    uint8_t p = (uint8_t)(port & 1u);
    int mx, my;

    if (!s->mouse_primed[p]) {
        s->mouse_primed[p] = 1u;
        s->mouse_prev[p] = now;
        *dx = 0; *dy = 0;
        return;
    }
    mx = (int)(int8_t)(uint8_t)((now & 0xFFu) - (s->mouse_prev[p] & 0xFFu));
    my = (int)(int8_t)(uint8_t)((now >> 8) - (s->mouse_prev[p] >> 8));
    s->mouse_prev[p] = now;
    *dx = bn_input_clamp_mouse(mx);
    *dy = bn_input_clamp_mouse(my);
}

void bn_input_read(BN_Input *s, uint8_t type, int8_t *dx, int8_t *dy,
                   uint8_t *fire)
{
    int8_t x = 0, y = 0;
    uint8_t f = 0u;

    if (!s) { if (dx) *dx = 0; if (dy) *dy = 0; if (fire) *fire = 0u; return; }

    switch (type) {
    case BN_CTRL_KEYBOARD:
        /* GTSTCK 0 is the cursor keys, and LE_JOYSTICK turns any direction
         * into exactly three pixels, so the keyboard gets the same step. */
        if (bn_input_held(s, BN_KEY_RIGHT)) x = 3;
        else if (bn_input_held(s, BN_KEY_LEFT)) x = -3;
        if (bn_input_held(s, BN_KEY_DOWN)) y = 3;
        else if (bn_input_held(s, BN_KEY_UP)) y = -3;
        /* And no trigger at all. LE_GATILHO (A114) calls GTTRIG with
         * A = 1 and then A = 2 - the two joystick ports - and never with
         * A = 0, which on the MSX is the space bar. So the keyboard type
         * has no fire button in this game: the space bar reaches the
         * program only as key #20 out of CHGET, and the one screen that
         * ends on a trigger, TELA_OPCOES, ends on #0D (B5DA-B5E5) or on
         * what TECLA_OU_TIRO turns the joystick trigger into. #20 & #1F
         * is 0, so B435's case chain has nothing for the space bar and
         * B561 only puts TEMPORIZADOR back to zero: on the options
         * screen the space bar does not choose, it postpones.
         *
         * Reading it as a trigger here was this port's own, and it was
         * what made the options screen shut the moment the bar went
         * down. Nothing is lost by dropping it - the ball is never
         * served by hand (JOGO_INIT leaves it launched), so the only
         * trigger the game reads is the one on a joystick port. */
        break;

    case BN_CTRL_GAMEPAD1:
    case BN_CTRL_GAMEPAD2: {
        uint8_t port = (uint8_t)(type == BN_CTRL_GAMEPAD2);
        bn_decode_joy1dat((uint16_t)JOYDAT(port), &x, &y);
        /* Port 1's fire is PRA bit 6, port 2's is bit 7. */
        if ((PRA() & (uint8_t)(port ? 0x80u : 0x40u)) == 0u) f = 1u;
        break;
    }

    case BN_CTRL_MOUSE1:
    case BN_CTRL_MOUSE2: {
        uint8_t port = (uint8_t)(type == BN_CTRL_MOUSE2);
        mouse_delta(s, port, &x, &y);
        if ((PRA() & (uint8_t)(port ? 0x80u : 0x40u)) == 0u) f = 1u;
        break;
    }

    default: break;
    }

    if (dx) *dx = x;
    if (dy) *dy = y;
    if (fire) *fire = f;
}

/* The Amiga keyboard's raw codes #00-#40, as the unshifted characters of
 * the usual layout. Zero means the key gives no character. */
static const char bn_key_char[0x41] = {
    '`','1','2','3','4','5','6','7','8','9','0','-','=','\\', 0 , 0 ,
    'q','w','e','r','t','y','u','i','o','p','[',']', 0 , 0 , 0 , 0 ,
    'a','s','d','f','g','h','j','k','l',';','\'', 0 , 0 , 0 , 0 , 0 ,
     0 ,'z','x','c','v','b','n','m',',','.','/', 0 , 0 , 0 , 0 , 0 ,
    ' '
};

uint8_t bn_input_ascii(const BN_Input *s, uint8_t raw)
{
    char c;

    if (raw == BN_KEY_RETURN || raw == BN_KEY_ENTER) return 13u;
    if (raw == BN_KEY_BACKSP) return 8u;
    if (raw > 0x40u) return 0u;
    c = bn_key_char[raw];
    if (c == 0) return 0u;
    if (c >= 'a' && c <= 'z' && s &&
        (bn_input_held(s, BN_KEY_LSHIFT) || bn_input_held(s, BN_KEY_RSHIFT)))
        c = (char)(c - 'a' + 'A');
    return (uint8_t)c;
}
