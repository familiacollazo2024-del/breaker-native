/* Host prediction: DMA restarts before and after giving the noise a channel
 * of its own. Mirrors update_music() in src/amiga/bn_audio.c.
 * Prediction of 2026-12-14, checked against `dma restarts` in the game.
 *
 *   gcc -I src/game -I src/data -o pred tools/music_fix_predict.c \
 *       src/game/bn_music.c src/data/bn_music_data.c src/data/bn_music_notes.c
 */
#include <stdio.h>
#include <stdint.h>
#include "bn_music.h"
#include "bn_music_data.h"
#define PMIN 124u
#define B8 8u
#define B16 16u
#define B32 32u
static uint16_t period_for(uint16_t p){uint32_t q;if(p<=1u)return 0u;q=((uint32_t)p*1015ul)>>8;
 if(q<PMIN)q=PMIN; if(q>0xFFFFul)q=0xFFFFul; return (uint16_t)q;}
static uint16_t square_pick(uint16_t base,uint16_t now,uint16_t*out){
 uint16_t p32=(uint16_t)((base+2u)>>2),p16=(uint16_t)((base+1u)>>1),need;
 need=(now==B32)?PMIN:(uint16_t)(PMIN+8u); if(p32>=need){*out=p32;return B32;}
 need=(now==B16)?PMIN:(uint16_t)(PMIN+8u); if(p16>=need){*out=p16;return B16;}
 *out=(base<PMIN)?PMIN:base; return B8;}

static void run(const char*name,uint16_t song,uint8_t tempo,uint8_t chans,int ticks)
{
    BN_Music m; int v,t;
    long before=0, after=0;
    uint16_t b_before[3]={0,0,0}; uint8_t s_before[3]={0xFF,0xFF,0xFF};
    uint16_t b_after[3]={0,0,0};
    int noise_armed=0; long noise_ticks=0;

    bn_music_init(&m); bn_music_start(&m,song,tempo,chans);
    for(t=0;t<ticks;++t){
        int noise_vol=0;
        bn_music_tick(&m);
        for(v=0;v<3;++v){
            uint8_t tn,ns,src; uint16_t base,per,bytes,vol;
            if(!bn_music_voice_on(&m,v)) continue;
            tn=bn_music_voice_tone(&m,v); ns=bn_music_voice_noise(&m,v);
            if(!tn&&!ns) continue;
            base=period_for(bn_music_voice_period(&m,v));

            /* v0.57: one channel a voice, repointed on every change of source */
            src=(tn&&ns)?2u:(ns?1u:0u);
            if(src!=0u) bytes=4096u;
            else bytes=square_pick(base?base:PMIN,b_before[v],&per);
            if(src!=s_before[v]||bytes!=b_before[v]) before++;
            s_before[v]=src; b_before[v]=bytes;

            /* v0.58: the noise has its own channel; a voice channel carries
               a square and is repointed only across a table boundary. */
            vol=1u; if(tn&&ns) vol=1u;
            if(ns) noise_vol+=vol;
            if(!tn||base==0u) continue;
            bytes=square_pick(base,b_after[v],&per);
            if(bytes!=b_after[v]) after++;
            b_after[v]=bytes;
        }
        if(noise_vol){ noise_ticks++; if(!noise_armed){noise_armed=1; after++;} }
        if(!bn_music_playing(&m)){bn_music_init(&m);bn_music_start(&m,song,tempo,chans);}
    }
    printf("%-8s em %.0f s:  reinicios de DMA  v0.57 %4ld  ->  v0.58 %4ld   (%ld tiques com ruido)\n",
        name, ticks/50.0, before, after, noise_ticks);
}
int main(void){
    run("TITULO",BN_MUSIC_TITLE,BN_MUSIC_TITLE_TEMPO,BN_MUSIC_TITLE_CHANNELS,3000);
    run("JOGO",BN_MUSIC_GAME,BN_MUSIC_GAME_TEMPO,BN_MUSIC_GAME_CHANNELS,3000);
    return 0;}
