#include "bn_bg_tint.h"
#include "bn_hud.h"

const uint8_t bn_bg_tint_shade[BN_BG_TINT_SHADES] = { 5u, 10u, 15u };

/* The hue runs 0..1535: six sectors of 256, the usual rainbow walk.
 * Sector 4 at offset 0 is pure blue, so that is where a game starts. */
#define TINT_SECTOR   256u
#define TINT_TURN     (6u * TINT_SECTOR)
#define TINT_BLUE     (4u * TINT_SECTOR)

static uint16_t tint_hue(uint16_t nivel_vram)
{
    uint16_t delta, phase;
    /* Before the start line the level is 1, so hold the opening blue. */
    if (nivel_vram > BN_HUD_LEVEL_BASE_LINE) return TINT_BLUE;
    delta = (uint16_t)(BN_HUD_LEVEL_BASE_LINE - nivel_vram);
    phase = (uint16_t)(delta % BN_BG_TINT_CYCLE);
    /* One full turn across the cycle: 1536 / 256 = 6 per map line. */
    return (uint16_t)((TINT_BLUE + phase * 6u) % TINT_TURN);
}

uint16_t bn_bg_tint_rgb12(uint16_t nivel_vram, uint8_t shade)
{
    uint16_t hue, off;
    uint8_t sector, v, up, down, r, g, b;

    if (shade >= BN_BG_TINT_SHADES) return 0u;
    v = bn_bg_tint_shade[shade];
    hue = tint_hue(nivel_vram);
    sector = (uint8_t)(hue / TINT_SECTOR);
    off = (uint16_t)(hue % TINT_SECTOR);

    /* Rounded so the ramp reaches v at the end of a sector rather than
     * stopping one short, which would leave a dark notch at each. */
    up   = (uint8_t)(((uint32_t)off * v + TINT_SECTOR / 2u) / TINT_SECTOR);
    down = (uint8_t)(v - up);

    switch (sector) {
    case 0:  r = v;    g = up;   b = 0u;   break;
    case 1:  r = down; g = v;    b = 0u;   break;
    case 2:  r = 0u;   g = v;    b = up;   break;
    case 3:  r = 0u;   g = down; b = v;    break;
    case 4:  r = up;   g = 0u;   b = v;    break;
    default: r = v;    g = 0u;   b = down; break;
    }
    return (uint16_t)(((uint16_t)r << 8) | ((uint16_t)g << 4) | b);
}

int bn_bg_tint_pens(uint16_t nivel_vram, uint16_t *out)
{
    uint8_t i;
    if (!out) return 0;
    /* bn_bgsprite_pens is the three shades once per sprite pair. */
    for (i = 0; i < BN_BG_TINT_SHADES; ++i) {
        uint16_t c = bn_bg_tint_rgb12(nivel_vram, i);
        out[i] = c;
        out[i + BN_BG_TINT_SHADES] = c;
    }
    return 1;
}
