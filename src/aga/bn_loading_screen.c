/* A tela de carregamento do BREAK.TIT. Ver bn_loading_screen.h. */
#include "bn_loading_screen.h"

/* 8A5C-8ACA. Um byte de controle por grupo:
 *   len = (b & #7F) + 1
 *   b & #80  -> BIGFIL (016B) escreve len copias do byte seguinte
 *   senao    -> LDIRMV/LDIRVM copiam len bytes literais
 * e o contador de saida desce de len a cada grupo, ate zerar. */
uint32_t bn_rff_decode(const uint8_t *src, uint32_t src_len,
                       uint8_t *dst, uint32_t dst_len)
{
    uint32_t si = 0u, di = 0u;

    if (!src || !dst) return 0u;
    while (di < dst_len) {
        uint8_t b;
        uint32_t n;

        if (si >= src_len) break;
        b = src[si++];
        n = (uint32_t)(b & 0x7Fu) + 1u;
        /* O original subtrai len do contador sem olhar: com o arquivo do
         * disco a conta fecha em zero exatamente. Aqui o excesso para no
         * fim do buffer em vez de dar a volta. */
        if (n > dst_len - di) n = dst_len - di;
        if (b & 0x80u) {
            uint8_t v;
            if (si >= src_len) break;
            v = src[si++];
            while (n--) dst[di++] = v;
        } else {
            if (si + n > src_len) break;
            while (n--) dst[di++] = src[si++];
        }
    }
    return di;
}

/* Tres bits por canal, como no SCREEN 5 e no SCREEN 8: a mesma conta que
 * bn39_palette_init usa, para que as duas paletas combinem. */
static uint16_t level4(uint8_t v)
{
    return (uint16_t)(((uint16_t)(v & 7u) * 15u + 3u) / 7u);
}

void bn_rff_palette(const uint8_t *block, uint16_t *rgb12)
{
    unsigned i;

    if (!block || !rgb12) return;
    for (i = 0u; i < BN_RFF_PALETTE_COLORS; ++i) {
        uint8_t green = block[2u * i];        /* E */
        uint8_t rb    = block[2u * i + 1u];   /* A = vermelho<<4 | azul */
        rgb12[i] = (uint16_t)((level4((uint8_t)(rb >> 4)) << 8) |
                              (level4(green) << 4) |
                               level4(rb));
    }
}

int bn_loading_draw(const BN_PlanarTarget *target, const uint8_t *block,
                    int field_x, int top_y)
{
    unsigned row, col, p;
    unsigned first_byte;

    if (!target || !block) return 0;
    if (field_x < 0 || (field_x & 7) != 0) return 0;
    if (top_y < 0) return 0;
    if ((unsigned)top_y + BN_RFF_PICTURE_LINES > target->rows) return 0;
    first_byte = (unsigned)field_x / 8u;
    if (first_byte + BN_RFF_PICTURE_WIDTH / 8u > target->row_bytes) return 0;
    for (p = 0u; p < BN38_PLANES; ++p)
        if (!target->plane[p]) return 0;

    for (row = 0u; row < BN_RFF_PICTURE_LINES; ++row) {
        /* SCREEN 5 guarda dois pixels por byte, o da esquerda no nibble
         * alto. Quatro bytes de origem dao os oito pixels de um byte de
         * plano, e field_x multiplo de 8 deixa tudo alinhado. */
        const uint8_t *src = block +
            (unsigned long)(BN_RFF_HEADER_LINES + row) * BN_RFF_LINE_BYTES;
        unsigned long off = (unsigned long)((unsigned)top_y + row) *
                            target->row_bytes + first_byte;

        for (col = 0u; col < BN_RFF_PICTURE_WIDTH / 8u; ++col) {
            const uint8_t *q = src + col * 4u;
            uint8_t pix[8];
            pix[0] = (uint8_t)(q[0] >> 4); pix[1] = (uint8_t)(q[0] & 15u);
            pix[2] = (uint8_t)(q[1] >> 4); pix[3] = (uint8_t)(q[1] & 15u);
            pix[4] = (uint8_t)(q[2] >> 4); pix[5] = (uint8_t)(q[2] & 15u);
            pix[6] = (uint8_t)(q[3] >> 4); pix[7] = (uint8_t)(q[3] & 15u);
            for (p = 0u; p < BN38_PLANES; ++p) {
                uint8_t bits = 0u, i;
                for (i = 0u; i < 8u; ++i)
                    if ((pix[i] & (uint8_t)(1u << p)) != 0u)
                        bits |= (uint8_t)(0x80u >> i);
                /* Os planos 4 e 5 recebem zero: as canetas vao so ate 15.
                 * Escrever sempre limpa o que estivesse ali. */
                target->plane[p][off + col] = bits;
            }
        }
    }
    return 1;
}
