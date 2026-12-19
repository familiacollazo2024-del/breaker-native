/* Host measurement: which square table each note of each song lands on,
 * how much of each song is noise, and how often the Amiga side has to
 * repoint a channel (which restarts its DMA, and clicks).
 *
 * Reproduces bn_audio_period_for() and square_pick() from src/amiga/bn_audio.c
 * - that file is Amiga-only and never compiles on the host.
 *
 *   gcc -I src/game -I src/data -o meas tools/music_wave_meas.c \
 *       src/game/bn_music.c src/data/bn_music_data.c src/data/bn_music_notes.c
 *
 * Reading of 2026-12-14 is in CHANGELOG.md under v0.57. */
#include <stdio.h>
#include <stdint.h>
#include "bn_music.h"
#include "bn_music_data.h"

#define PMIN 124u
#define B8 8u
#define B16 16u
#define B32 32u
#define NOISE_PERIOD 160u   /* BN_AUDIO_NOISE_PERIOD */

static uint16_t period_for(uint16_t psg)
{
    uint32_t q;
    if (psg <= 1u) return 0u;
    q = ((uint32_t)psg * 1015ul) >> 8;
    if (q < PMIN) q = PMIN;
    if (q > 0xFFFFul) q = 0xFFFFul;
    return (uint16_t)q;
}

static uint16_t square_pick(uint16_t base, uint16_t now, uint16_t *out)
{
    uint16_t p32 = (uint16_t)((base + 2u) >> 2);
    uint16_t p16 = (uint16_t)((base + 1u) >> 1);
    uint16_t need;
    need = (now == B32) ? PMIN : (uint16_t)(PMIN + 8u);
    if (p32 >= need) { *out = p32; return B32; }
    need = (now == B16) ? PMIN : (uint16_t)(PMIN + 8u);
    if (p16 >= need) { *out = p16; return B16; }
    *out = (base < PMIN) ? PMIN : base;
    return B8;
}

static void run(const char *name, uint16_t song, uint8_t tempo, uint8_t chans, int ticks)
{
    BN_Music m;
    int v, t;
    long on[3] = {0,0,0};
    long tab[3][3] = {{0}};        /* 8,16,32 per voice */
    long tone_only[3]={0,0,0}, noise_only[3]={0,0,0}, both[3]={0,0,0}, neither[3]={0,0,0};
    long swaps[3] = {0,0,0};
    long dma_restart[3] = {0,0,0};
    uint16_t cur_bytes[3] = {0,0,0};
    uint8_t  cur_src[3] = {0xFF,0xFF,0xFF};  /* 0 square, 1 mixed */
    uint16_t pmin_seen[3] = {65535,65535,65535}, pmax_seen[3]={0,0,0};

    bn_music_init(&m);
    bn_music_start(&m, song, tempo, chans);

    for (t = 0; t < ticks; ++t) {
        bn_music_tick(&m);
        for (v = 0; v < 3; ++v) {
            uint8_t tn, ns;
            uint16_t base, per, bytes;
            uint8_t src;
            if (!bn_music_voice_on(&m, v)) { neither[v]++; continue; }
            tn = bn_music_voice_tone(&m, v);
            ns = bn_music_voice_noise(&m, v);
            if (tn && ns) both[v]++;
            else if (tn) tone_only[v]++;
            else if (ns) noise_only[v]++;
            else { neither[v]++; continue; }
            on[v]++;
            base = period_for(bn_music_voice_period(&m, v));
            if (base == 0u) continue;
            if (ns) { src = 1u; bytes = 4096u; per = NOISE_PERIOD; }
            else    { src = 0u; bytes = square_pick(base, cur_bytes[v], &per); }
            if (src == 0u) {
                if (bytes == B8) tab[v][0]++;
                else if (bytes == B16) tab[v][1]++;
                else tab[v][2]++;
                if (cur_src[v] == 0u && cur_bytes[v] != bytes) swaps[v]++;
            }
            if (src != cur_src[v] || bytes != cur_bytes[v]) dma_restart[v]++;
            cur_src[v] = src; cur_bytes[v] = bytes;
            if (per < pmin_seen[v]) pmin_seen[v] = per;
            if (per > pmax_seen[v]) pmax_seen[v] = per;
        }
        if (!bn_music_playing(&m)) { bn_music_init(&m); bn_music_start(&m, song, tempo, chans); }
    }

    printf("=== %s  (%d ticks = %.1f s at 50 Hz)\n", name, ticks, ticks/50.0);
    for (v = 0; v < 3; ++v) {
        printf("  voz %c: ativa %5ld   tom %5ld  ruido %5ld  tom+ruido %5ld  calada %5ld\n",
               'A'+v, on[v], tone_only[v], noise_only[v], both[v], neither[v]);
        printf("         tabela  8=%ld  16=%ld  32=%ld   trocas de tabela %ld   reinicios de DMA %ld\n",
               tab[v][0], tab[v][1], tab[v][2], swaps[v], dma_restart[v]);
        if (pmax_seen[v])
            printf("         periodo Paula %u..%u\n", pmin_seen[v], pmax_seen[v]);
    }
    printf("\n");
}

int main(void)
{
    run("TITULO", BN_MUSIC_TITLE, BN_MUSIC_TITLE_TEMPO, BN_MUSIC_TITLE_CHANNELS, 3000);
    run("JOGO",   BN_MUSIC_GAME,  BN_MUSIC_GAME_TEMPO,  BN_MUSIC_GAME_CHANNELS,  3000);
    return 0;
}
