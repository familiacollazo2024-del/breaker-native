#ifndef BN_GAME_PROGRESSION_BN48_H
#define BN_GAME_PROGRESSION_BN48_H
#include <stdint.h>
#include "bn_game_core.h"
#include "bn_scroll_pipeline_bn40.h"

typedef struct BN48_Progression {
    uint16_t completed_scrolls;
    uint16_t rendered_lines;
    uint8_t last_step_ok;
    uint8_t initialized;
    uint8_t phase_synced;
} BN48_Progression;

/* Attach the original 16-pixel vertical progression to the live game loop.
 * Call once after BN40 pipeline initialization, then once per displayed frame
 * after bn_game_step(). Returns: 1 = one scroll pixel advanced, 0 = idle,
 * -1 = renderer/ring synchronization failure. */
/* Fill the whole collision grid from the page, the way DESENHA_FASE
 * (A707) fills it: its 32 calls to DESENHA_LINHA each paint a row and
 * store the tiles it painted into MAPA_TIJOLOS, so the grid is by
 * construction the stage that is on screen. map_line is the top of the
 * viewport, NIVEL_VRAM - 8. The baked-in bn_game_map_initial is only the
 * first stage's; a demonstration that starts anywhere else needs this. */
void bn48_load_map(BN_GameState *g, const uint8_t *page, uint16_t map_line);

int bn48_progression_init(BN48_Progression *p, BN_GameState *g);
int bn48_progression_frame(BN48_Progression *p, BN_GameState *g,
                           BN40_ScrollPipeline *pipeline);
#endif
