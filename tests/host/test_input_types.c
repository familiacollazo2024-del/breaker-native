/* Os cinco tipos de controle de LE_CONTROLE (B8A7).
 *
 * No MSX, GTSTCK com A=0 lê as setas do teclado e A=1/2 as duas portas de
 * joystick; GTPAD 12-14 e 16-18 leem os dois mouses. Daí os cinco tipos que
 * a TELA_OPCOES percorre, e as três categorias que o jogador vê: teclado,
 * gamepad e mouse.
 *
 * O que distingue mouse de joystick não é a porta: é que LE_JOYSTICK dá
 * sempre ±3 (B874/B87F) enquanto LIMITA_MOUSE (B807) deixa passar o
 * deslocamento real, limitado a ±8. O mouse é proporcional. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_input.h"

void bn_input_stub_joy(uint8_t port, uint16_t v);
void bn_input_stub_pra(uint8_t v);

/* IDCMP_RAWKEY hands over the raw code with IECODE_UP_PREFIX (bit 7) set
 * on release, which is exactly what bn_input_key_event takes. */
static void send_key(BN_Input *s, uint8_t code, int release)
{
    bn_input_key_event(s, (uint8_t)(code | (release ? 0x80u : 0x00u)));
}

int main(void)
{
    BN_Input s;
    int8_t dx, dy;
    uint8_t fire;

    bn_input_init(&s);
    bn_input_stub_pra(0xFFu);          /* no button down */

    /* ---- teclado: as setas, a ±3 como LE_JOYSTICK ---- */
    send_key(&s, BN_KEY_RIGHT, 0);
    bn_input_read(&s, BN_CTRL_KEYBOARD, &dx, &dy, &fire);
    assert(dx == 3 && dy == 0 && fire == 0u);

    send_key(&s, BN_KEY_UP, 0);
    bn_input_read(&s, BN_CTRL_KEYBOARD, &dx, &dy, &fire);
    assert(dx == 3 && dy == -3);

    send_key(&s, BN_KEY_RIGHT, 1);     /* solta */
    bn_input_read(&s, BN_CTRL_KEYBOARD, &dx, &dy, &fire);
    assert(dx == 0 && dy == -3);

    send_key(&s, BN_KEY_UP, 1);
    send_key(&s, BN_KEY_LEFT, 0);
    send_key(&s, BN_KEY_DOWN, 0);
    bn_input_read(&s, BN_CTRL_KEYBOARD, &dx, &dy, &fire);
    assert(dx == -3 && dy == 3);

    /* O teclado nao tem gatilho. LE_GATILHO (A114) chama GTTRIG com A=1
     * e A=2, as duas portas de joystick, e nunca com A=0, que no MSX e a
     * barra de espaco. A barra chega ao programa so como a tecla #20 do
     * CHGET: em TELA_OPCOES ela cai fora da cadeia de casos (#20 & #1F =
     * 0) e a tela termina em #0D (B5DA-B5E5), nao nela. */
    send_key(&s, BN_KEY_SPACE, 0);
    bn_input_read(&s, BN_CTRL_KEYBOARD, &dx, &dy, &fire);
    assert(bn_input_held(&s, BN_KEY_SPACE));
    assert(fire == 0u);
    send_key(&s, BN_KEY_RETURN, 0);
    bn_input_read(&s, BN_CTRL_KEYBOARD, &dx, &dy, &fire);
    assert(fire == 0u);
    /* Mas ela continua sendo uma tecla, e e assim que ESPERA_TECLA
     * (A14B) a ve: uma so, consumida uma vez. */
    assert(bn_input_take(&s, BN_KEY_SPACE) == 1);
    assert(bn_input_take(&s, BN_KEY_SPACE) == 0);
    send_key(&s, BN_KEY_SPACE, 1);
    send_key(&s, BN_KEY_RETURN, 1);

    /* Uma tecla só conta um "pressed", e ele é consumido. */
    assert(bn_input_held(&s, BN_KEY_LEFT));
    assert(bn_input_take(&s, BN_KEY_LEFT) == 1);
    assert(bn_input_take(&s, BN_KEY_LEFT) == 0);
    assert(bn_input_held(&s, BN_KEY_LEFT));   /* continua pressionada */
    send_key(&s, BN_KEY_LEFT, 1);
    send_key(&s, BN_KEY_DOWN, 1);

    /* ---- gamepad: ±3 fixo, nas duas portas ---- */
    bn_input_stub_joy(0, 0x0003u);
    bn_input_read(&s, BN_CTRL_GAMEPAD1, &dx, &dy, &fire);
    assert(dx == 3 && dy == 0);
    bn_input_stub_joy(1, 0x0300u);
    bn_input_read(&s, BN_CTRL_GAMEPAD2, &dx, &dy, &fire);
    assert(dx == -3 && dy == 0);

    /* O botão: porta 1 é o bit 6 de PRA, porta 2 o bit 7. */
    bn_input_stub_pra((uint8_t)~0x40u);
    bn_input_read(&s, BN_CTRL_GAMEPAD1, &dx, &dy, &fire);
    assert(fire == 1u);
    bn_input_read(&s, BN_CTRL_GAMEPAD2, &dx, &dy, &fire);
    assert(fire == 0u);
    bn_input_stub_pra(0xFFu);

    /* ---- mouse: proporcional, limitado a ±8 ---- */
    assert(bn_input_clamp_mouse(0) == 0);
    assert(bn_input_clamp_mouse(5) == 5);     /* passa como é */
    assert(bn_input_clamp_mouse(-5) == -5);
    assert(bn_input_clamp_mouse(8) == 8);
    assert(bn_input_clamp_mouse(9) == 8);     /* B81B */
    assert(bn_input_clamp_mouse(127) == 8);
    assert(bn_input_clamp_mouse(-8) == -8);
    assert(bn_input_clamp_mouse(-9) == -8);   /* B811 */
    assert(bn_input_clamp_mouse(-128) == -8);

    /* A primeira leitura só fixa a base: não há deslocamento ainda. */
    bn_input_init(&s);
    bn_input_stub_joy(0, 0x2020u);
    bn_input_read(&s, BN_CTRL_MOUSE1, &dx, &dy, &fire);
    assert(dx == 0 && dy == 0);

    bn_input_stub_joy(0, 0x2525u);            /* +5 em cada eixo */
    bn_input_read(&s, BN_CTRL_MOUSE1, &dx, &dy, &fire);
    assert(dx == 5 && dy == 5);

    bn_input_stub_joy(0, 0x2323u);            /* -2 */
    bn_input_read(&s, BN_CTRL_MOUSE1, &dx, &dy, &fire);
    assert(dx == -2 && dy == -2);

    bn_input_stub_joy(0, 0x4040u);            /* +29, limitado a 8 */
    bn_input_read(&s, BN_CTRL_MOUSE1, &dx, &dy, &fire);
    assert(dx == 8 && dy == 8);

    /* Os contadores do mouse são de 8 bits e dão a volta: #FE -> #02 é +4,
     * não -252. É por isso que a diferença é tomada em oito bits. */
    bn_input_init(&s);
    bn_input_stub_joy(0, 0xFEFEu);
    bn_input_read(&s, BN_CTRL_MOUSE1, &dx, &dy, &fire);
    bn_input_stub_joy(0, 0x0202u);
    bn_input_read(&s, BN_CTRL_MOUSE1, &dx, &dy, &fire);
    assert(dx == 4 && dy == 4);

    /* ---- as três categorias que o jogador escolhe ---- */
    assert(BN_CTRL_COUNT == 5u);
    assert(BN_CTRL_KEYBOARD == 0u);   /* GTSTCK 0  */
    assert(BN_CTRL_GAMEPAD1 == 1u);   /* GTSTCK 1  */
    assert(BN_CTRL_GAMEPAD2 == 2u);   /* GTSTCK 2  */
    assert(BN_CTRL_MOUSE1   == 3u);   /* GTPAD 12  */
    assert(BN_CTRL_MOUSE2   == 4u);   /* GTPAD 16  */

    /* Losing the keyboard clears everything held, so a key stuck down
     * while the window went inactive does not drive the paddle for ever. */
    bn_input_init(&s);
    send_key(&s, BN_KEY_LEFT, 0);
    assert(bn_input_held(&s, BN_KEY_LEFT));
    bn_input_release_all(&s);
    assert(!bn_input_held(&s, BN_KEY_LEFT));
    bn_input_read(&s, BN_CTRL_KEYBOARD, &dx, &dy, &fire);
    assert(dx == 0 && dy == 0);

    puts("INPUT_TYPES: PASS");
    return 0;
}
