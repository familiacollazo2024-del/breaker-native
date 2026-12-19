/* Pesa o dual playfield: por tela, quantas cores iriam para cada
 * camada. Os tiles 0..63 do atlas sao os tijolos do jogo (a frente); o
 * resto e moldura, quadriculado e enfeite (o fundo).
 *
 * AGA da no maximo quatro bitplanes por playfield, ou seja 16 cores de
 * cada lado. Este programa responde se a arte cabe nisso. Em
 * 2026-12-15 a resposta foi nao: a pior tela pede 35 cores na frente e
 * 38 no fundo. Ver o CHANGELOG. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"
static uint8_t page_[BN39_PAGE_BYTES];
static uint8_t pix(uint8_t tile, unsigned row, unsigned x)
{
    uint16_t off = (uint16_t)((uint16_t)(tile >> 5) * 2048u +
                              (uint16_t)row * 256u + (uint16_t)(tile & 31u) * 8u);
    return page_[off + x];
}
int main(void)
{
    unsigned top, wf = 0, wb = 0, wf_top = 0;
    if (!bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page_, BN39_PAGE_BYTES)) return 3;
    puts("tela    frente  fundo");
    for (top = 0; top + 24u <= 0x1FFFu; top += 24u) {
        unsigned sf[256], sb[256], nf = 0, nb = 0, y, tx, x;
        memset(sf, 0, sizeof sf); memset(sb, 0, sizeof sb);
        for (y = 0; y < 192u; ++y) {
            /* Uma linha de mapa cobre oito de tela: vram_y anda a cada
             * oito, e pixel_row e o resto. A primeira versao desta conta
             * usava line = top + y e varreu oito vezes a area certa. */
            unsigned line = top + (y >> 3), row = y & 7u;
            for (tx = 0; tx < 32u; ++tx) {
                uint8_t t = bn39_tile_at(page_, (uint16_t)line, (uint8_t)tx);
                unsigned is_fg = (t < 64u);
                for (x = 0; x < 8u; ++x) {
                    uint8_t c = pix(t, row, x);
                    if (is_fg) { if (!sf[c]) { sf[c] = 1u; ++nf; } }
                    else       { if (!sb[c]) { sb[c] = 1u; ++nb; } }
                }
            }
        }
        if (nf > wf) { wf = nf; wf_top = top; }
        if (nb > wb) wb = nb;
        if (top < 192u * 10u) printf("%5u   %4u    %4u\n", top, nf, nb);
    }
    printf("\npior caso: frente %u cores (linha %u), fundo %u cores\n", wf, wf_top, wb);
    printf("planos: frente %u, fundo %u\n",
           wf <= 16u ? 4u : wf <= 32u ? 5u : 6u,
           wb <= 16u ? 4u : wb <= 32u ? 5u : 6u);
    puts(wf <= 16u && wb <= 16u ? "cabe em dual playfield 4+4"
                                : "NAO cabe em dual playfield 4+4");
    return 0;
}
