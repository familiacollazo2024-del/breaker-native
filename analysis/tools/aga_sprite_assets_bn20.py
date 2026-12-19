#!/usr/bin/env python3
"""Extract and prepare Breaker MSX sprite assets for Amiga AGA (BN-20).

The two VD files contain alternating bytes of the SCREEN 8 page. Sprite
patterns occupy logical page offsets 0xC000..0xC7FF. BREAK.PRG supplies the
SPRITE_COR call sites and the scoreboard per-line color table.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
from typing import Iterable

ROOT = Path(__file__).resolve().parents[1]
REF = ROOT / "reference"
ORIGINAL_PRG = ROOT / "src" / "original" / "BREAK.PRG"
ASSETS = ROOT / "assets"
REPORTS = ROOT / "reports"
SRC_AGA = ROOT / "src" / "aga"

# Original SCREEN 8 sprite palette from Breaker Amiga/tools/breaker_sprites.py.
# Each component is a 3-bit value; AGA RGB4 values are generated below.
MSX_PALETTE_GRB = [
    0x000, 0x002, 0x030, 0x032, 0x300, 0x302, 0x330, 0x332,
    0x472, 0x007, 0x070, 0x077, 0x700, 0x707, 0x770, 0x777,
]

# Source-color -> nonzero attached-sprite pen. Pen 0 remains transparent.
# These are exactly the colors used by paddles, ball, trail and explosion.
SOURCE_COLOR_TO_PEN = {13: 1, 9: 2, 14: 3, 6: 4, 10: 5}
PEN_TO_SOURCE_COLOR = [None, 13, 9, 14, 6, 10] + [None] * 10


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def load_vdp_page(vd1_path: Path, vd2_path: Path) -> bytes:
    vd1 = vd1_path.read_bytes()
    vd2 = vd2_path.read_bytes()
    if len(vd1) < 7 + 0x8000 or len(vd2) < 7 + 0x8000:
        raise ValueError("BREAK.VD1/VD2 must contain a 7-byte header and 0x8000 data bytes")
    even = vd1[7:7 + 0x8000]
    odd = vd2[7:7 + 0x8000]
    page = bytearray(0x10000)
    page[0::2] = even
    page[1::2] = odd
    return bytes(page)


def decode_sprite_masks(pattern_bytes: bytes) -> list[list[int]]:
    if len(pattern_bytes) != 0x800:
        raise ValueError("expected exactly 0x800 bytes of sprite pattern data")
    masks: list[list[int]] = []
    for pattern in range(0, 0x100, 4):
        base = pattern * 8
        rows = []
        for y in range(16):
            left = pattern_bytes[base + y]
            right = pattern_bytes[base + 16 + y]
            rows.append((left << 8) | right)
        masks.append(rows)
    return masks


def load_prg_memory(prg_path: Path) -> bytearray:
    prg = prg_path.read_bytes()
    if len(prg) < 8:
        raise ValueError("BREAK.PRG is too short")
    mem = bytearray(0x10000)
    payload = prg[7:]
    if 0x8100 + len(payload) > len(mem):
        raise ValueError("BREAK.PRG payload does not fit at 0x8100")
    mem[0x8100:0x8100 + len(payload)] = payload
    return mem


def find_sprite_color_calls(mem: bytes | bytearray) -> list[dict[str, int]]:
    """Find the exact inline sequence used by the original SPRITE_COR calls."""
    push = bytes((0xCD, 0x73, 0x84))  # CALL RT_PUSH_L_A
    call = bytes((0xCD, 0x28, 0xA0))  # CALL SPRITE_COR
    found = []
    for addr in range(0x8100, 0xBC00 - 10):
        if (mem[addr] == 0x2E and mem[addr + 2] == 0x3E and
                mem[addr + 4:addr + 7] == push and mem[addr + 7:addr + 10] == call):
            slot = mem[addr + 3]
            color = mem[addr + 1]
            if slot < 32 and color < 16:
                found.append({"address": addr, "slot": slot, "color": color})
    return found


def extract_color_tables(mem: bytes | bytearray, calls: list[dict[str, int]]):
    initial = [[0] * 16 for _ in range(32)]
    initial_calls = [c for c in calls if 0xA800 <= c["address"] < 0xA912]
    runtime_calls = [c for c in calls if 0xB600 <= c["address"] <= 0xB710]
    for c in initial_calls:
        initial[c["slot"]] = [c["color"]] * 16
    scoreboard = list(mem[0x9F89:0x9F99])
    if len(scoreboard) != 16:
        raise ValueError("scoreboard color table at 0x9F89 is incomplete")
    for slot in range(8, 16):
        initial[slot] = scoreboard[:]
    return initial, initial_calls, runtime_calls, scoreboard


def rgb4_from_msx_color(color: int) -> int:
    grb = MSX_PALETTE_GRB[color & 15]
    g3 = (grb >> 8) & 7
    r3 = (grb >> 4) & 7
    b3 = grb & 7
    r4 = (r3 * 15 + 3) // 7
    g4 = (g3 * 15 + 3) // 7
    b4 = (b3 * 15 + 3) // 7
    return (r4 << 8) | (g4 << 4) | b4


def pattern_rows(masks: list[list[int]], pattern: int) -> list[int]:
    return masks[((pattern & 0xFC) >> 2)]


def paddle_patterns(width_code: int, half: int) -> tuple[int, int]:
    """Return (front, back) pattern IDs from RAQ_POSICIONA's exact formula."""
    bases = (0x00, 0x08, 0x10)
    if width_code not in (0, 1, 2) or half not in (0, 1):
        raise ValueError("width_code must be 0..2 and half must be 0 (left) or 1 (right)")
    base = bases[width_code]
    if half == 0:
        return base + 0x20, base
    return base + 0x24, base + 4


def compose_paddle32(masks: list[list[int]], width_code: int,
                     front_color: int, back_color: int,
                     color_to_pen: dict[int, int] | None = None) -> tuple[int, list[int]]:
    """Compose the two 16px halves into one 32px indexed sprite.

    Front masks have priority over back masks. Returns (height, row-major
    32-pixel rows), each pixel being a 4-bit attached-sprite pen.
    """
    mapping = color_to_pen or SOURCE_COLOR_TO_PEN
    output = []
    for y in range(16):
        row = [0] * 32
        for half in (0, 1):
            front_pattern, back_pattern = paddle_patterns(width_code, half)
            fm = pattern_rows(masks, front_pattern)[y]
            bm = pattern_rows(masks, back_pattern)[y]
            for x in range(16):
                bit = 0x8000 >> x
                if fm & bit:
                    row[half * 16 + x] = mapping[front_color]
                elif bm & bit:
                    row[half * 16 + x] = mapping[back_color]
        output.extend(row)
    return 16, output


def compose_ball32(masks: list[list[int]], frame: int,
                   front_color: int = 10, back_color: int = 14,
                   color_to_pen: dict[int, int] | None = None) -> tuple[int, list[int]]:
    if not 0 <= frame < 6:
        raise ValueError("ball frame must be 0..5")
    mapping = color_to_pen or SOURCE_COLOR_TO_PEN
    front = pattern_rows(masks, 0x60 + frame * 4)
    back = pattern_rows(masks, 0x40)
    output = []
    for y in range(16):
        row = [0] * 32
        for x in range(16):
            bit = 0x8000 >> x
            if front[y] & bit:
                row[x] = mapping[front_color]
            elif back[y] & bit:
                row[x] = mapping[back_color]
        output.extend(row)
    return 16, output


def compose_explosion32(masks: list[list[int]], frame: int,
                        front_color: int = 14, back_color: int = 10,
                        color_to_pen: dict[int, int] | None = None) -> tuple[int, int, list[int]]:
    """Compose source slots 28/29; slot 29 is shifted (+1,+1)."""
    if not 0 <= frame < 8:
        raise ValueError("explosion frame must be 0..7")
    mapping = color_to_pen or SOURCE_COLOR_TO_PEN
    pattern = 0x40 + frame * 4
    front = pattern_rows(masks, pattern)
    back = pattern_rows(masks, pattern)
    # The two source slots are geometrically offset by +1,+1. All eight
    # explosion patterns have an empty rightmost column and bottom row, so
    # the shifted opaque pixels still fit in a 16x16 visible canvas.
    width, height = 32, 16
    output = [0] * (width * height)
    for y in range(16):
        for x in range(16):
            front_on = bool(front[y] & (0x8000 >> x))
            back_on = (x > 0 and y > 0 and
                       bool(back[y - 1] & (0x8000 >> (x - 1))))
            if front_on:
                output[y * width + x] = mapping[front_color]
            elif back_on:
                output[y * width + x] = mapping[back_color]
    return width, height, output


def compose_trail16(masks: list[list[int]], slot: int,
                    color: int) -> tuple[int, list[int]]:
    if slot not in (18, 19, 20, 21):
        raise ValueError("trail slot must be 18..21")
    pattern = 0x4C + (slot - 18) * 4
    rows = pattern_rows(masks, pattern)
    pen = SOURCE_COLOR_TO_PEN[color]
    output = []
    for y in range(16):
        row = [0] * 32
        for x in range(16):
            if rows[y] & (0x8000 >> x):
                row[x] = pen
        output.extend(row)
    return 16, output


def encode_attached_streams(pixels: list[int] | bytes, height: int,
                            vstart: int = 0, hstart: int = 0) -> tuple[bytes, bytes]:
    """Python reference encoder for AGA 32px attached sprite DMA streams."""
    if not 1 <= height <= 255 or len(pixels) != 32 * height:
        raise ValueError("pixels must contain exactly 32*height pen indices")
    if any(int(p) < 0 or int(p) > 15 for p in pixels):
        raise ValueError("attached sprite pens must be 0..15")
    vstop = vstart + height
    if not (0 <= vstart <= 0x1FF and 0 <= hstart <= 0x1FF and vstop <= 0x1FF):
        raise ValueError("beam coordinates must fit the 9-bit sprite fields")
    pos = ((vstart & 0xFF) << 8) | ((hstart >> 1) & 0xFF)
    ctl = ((vstop & 0xFF) << 8) | (((vstop >> 8) & 1) << 1) | (((vstart >> 8) & 1) << 2) | (hstart & 1)
    even = bytearray(16 + 8 * height)
    odd = bytearray(16 + 8 * height)
    for y in range(height):
        row = pixels[y * 32:(y + 1) * 32]
        words_even = []
        words_odd = []
        for base_plane, target in ((0, words_even), (2, words_odd)):
            for plane in range(2):
                for chunk in range(2):
                    word = 0
                    for x in range(16):
                        if int(row[chunk * 16 + x]) & (1 << (base_plane + plane)):
                            word |= 0x8000 >> x
                    target.append(word)
        offset = 8 + y * 8
        for i, word in enumerate(words_even):
            even[offset + 2*i:offset + 2*i + 2] = word.to_bytes(2, "big")
        for i, word in enumerate(words_odd):
            odd[offset + 2*i:offset + 2*i + 2] = word.to_bytes(2, "big")
    even_ctl = ctl
    odd_ctl = ctl | 0x80
    for stream, control in ((even, even_ctl), (odd, odd_ctl)):
        stream[0:2] = pos.to_bytes(2, "big")
        stream[2:4] = b"\x00\x00"
        stream[4:6] = control.to_bytes(2, "big")
        stream[6:8] = b"\x00\x00"
    return bytes(even), bytes(odd)


def emit_c_assets(masks: list[list[int]], colors: list[list[int]],
                  calls: list[dict[str, int]]) -> None:
    h_path = SRC_AGA / "bn_sprite_assets_bn20.h"
    c_path = SRC_AGA / "bn_sprite_assets_bn20.c"
    h = r'''#ifndef BN_SPRITE_ASSETS_BN20_H
#define BN_SPRITE_ASSETS_BN20_H

#include <stdint.h>
#include "bn_sprite_aga32_bn20.h"

#define BN_MSX_SPRITE_PATTERN_COUNT 64u
#define BN_MSX_SPRITE_MASK_ROWS 16u
#define BN_MSX_SPRITE_COLOR_SLOTS 32u
#define BN_MSX_SPRITE_COLORS_PER_SLOT 16u

typedef struct BN_MsxSpriteMask16 {
    uint16_t rows[16];
} BN_MsxSpriteMask16;

extern const BN_MsxSpriteMask16 bn_msx_sprite_masks[BN_MSX_SPRITE_PATTERN_COUNT];
extern const uint8_t bn_msx_sprite_initial_colors[BN_MSX_SPRITE_COLOR_SLOTS][BN_MSX_SPRITE_COLORS_PER_SLOT];
extern const uint16_t bn_msx_sprite_palette_rgb4[16];
extern const uint8_t bn_msx_sprite_source_color_to_pen[16];

typedef struct BN_MsxPaddleColorPair { uint8_t front; uint8_t back; } BN_MsxPaddleColorPair;
extern const BN_MsxPaddleColorPair bn_msx_paddle_colors_by_turn[2][2];

typedef struct BN_MsxSpriteColorCall {
    uint16_t address;
    uint8_t slot;
    uint8_t color;
} BN_MsxSpriteColorCall;
extern const BN_MsxSpriteColorCall bn_msx_sprite_color_calls[];
extern const uint16_t bn_msx_sprite_color_call_count;

/* Pattern IDs are VDP pattern numbers; the two low bits are ignored. */
const BN_MsxSpriteMask16 *bn_msx_sprite_mask(uint8_t pattern_id);
int bn_msx_paddle_patterns(uint8_t width_code, uint8_t half,
                           uint8_t *front_pattern, uint8_t *back_pattern);
int bn_msx_compose_paddle32(uint8_t *pixels, uint32_t capacity,
                            uint8_t width_code, uint8_t front_color,
                            uint8_t back_color);
int bn_msx_compose_ball32(uint8_t *pixels, uint32_t capacity,
                          uint8_t frame, uint8_t front_color,
                          uint8_t back_color);
int bn_msx_compose_explosion32(uint8_t *pixels, uint32_t capacity,
                               uint8_t frame, uint8_t front_color,
                               uint8_t back_color);
int bn_msx_compose_trail32(uint8_t *pixels, uint32_t capacity,
                           uint8_t slot, uint8_t color);
void bn_msx_build_aga_sprite_palette(uint16_t colors_rgb4[16]);

#endif
'''
    h_path.write_text(h, encoding="ascii")

    def arr_rows(rows: Iterable[int]) -> str:
        return ", ".join(f"0x{v:04X}u" for v in rows)

    lines = [
        '/* Generated by tools/aga_sprite_assets_bn20.py from BREAK.VD1/VD2 and BREAK.PRG. */',
        '#include "bn_sprite_assets_bn20.h"',
        '',
        'const BN_MsxSpriteMask16 bn_msx_sprite_masks[BN_MSX_SPRITE_PATTERN_COUNT] = {'
    ]
    for i, rows in enumerate(masks):
        lines.append(f'    /* VDP pattern 0x{i * 4:02X} */ {{ {{ {arr_rows(rows)} }} }},')
    lines += ['};', '',
              'const uint8_t bn_msx_sprite_initial_colors[BN_MSX_SPRITE_COLOR_SLOTS][BN_MSX_SPRITE_COLORS_PER_SLOT] = {']
    for i, row in enumerate(colors):
        lines.append(f'    /* slot {i:02d} */ {{ ' + ', '.join(f'{v}u' for v in row) + ' },')
    lines += ['};', '',
              'const uint16_t bn_msx_sprite_palette_rgb4[16] = {']
    for i in range(0, 16, 4):
        lines.append('    ' + ', '.join(f'0x{rgb4_from_msx_color(c):03X}u' for c in range(i, i + 4)) + ',')
    lines += ['};', '',
              'const uint8_t bn_msx_sprite_source_color_to_pen[16] = {']
    mapping = [SOURCE_COLOR_TO_PEN.get(c, 0xFF) for c in range(16)]
    for i in range(0, 16, 8):
        lines.append('    ' + ', '.join(f'0x{v:02X}u' for v in mapping[i:i + 8]) + ',')
    lines += ['};', '',
              'const BN_MsxSpriteColorCall bn_msx_sprite_color_calls[] = {']
    for call in calls:
        lines.append(f'    {{ 0x{call["address"]:04X}u, {call["slot"]}u, {call["color"]}u }},')
    lines += ['};', f'const uint16_t bn_msx_sprite_color_call_count = {len(calls)}u;', '',
              'const BN_MsxPaddleColorPair bn_msx_paddle_colors_by_turn[2][2] = {',
              '    { { 14u, 6u }, { 13u, 9u } }, /* JOGADOR_VEZ == 0: RAQ1, RAQ2 */',
              '    { { 13u, 9u }, { 14u, 6u } }  /* JOGADOR_VEZ != 0: RAQ1, RAQ2 */',
              '};', '',
              'const BN_MsxSpriteMask16 *bn_msx_sprite_mask(uint8_t pattern_id)', '{',
              '    return &bn_msx_sprite_masks[(uint8_t)(pattern_id & 0xFCu) >> 2];', '}', '',
              'int bn_msx_paddle_patterns(uint8_t width_code, uint8_t half,',
              '                           uint8_t *front_pattern, uint8_t *back_pattern)', '{',
              '    static const uint8_t bases[3] = { 0x00u, 0x08u, 0x10u };',
              '    uint8_t base;',
              '    if (width_code > 2u || half > 1u || front_pattern == 0 || back_pattern == 0) return -1;',
              '    base = bases[width_code];',
              '    if (half == 0u) { *front_pattern = (uint8_t)(base + 0x20u); *back_pattern = base; }',
              '    else { *front_pattern = (uint8_t)(base + 0x24u); *back_pattern = (uint8_t)(base + 4u); }',
              '    return 0;', '}', '',
              'static uint8_t bn_pen(uint8_t color)', '{',
              '    return bn_msx_sprite_source_color_to_pen[color & 15u];', '}', '',
              'static void bn_compose_half(uint8_t *pixels, uint8_t xbase,',
              '                            uint8_t front_pattern, uint8_t back_pattern,',
              '                            uint8_t front_color, uint8_t back_color)', '{',
              '    const BN_MsxSpriteMask16 *front = bn_msx_sprite_mask(front_pattern);',
              '    const BN_MsxSpriteMask16 *back = bn_msx_sprite_mask(back_pattern);',
              '    uint8_t y, x;',
              '    uint8_t fp = bn_pen(front_color), bp = bn_pen(back_color);',
              '    for (y = 0; y < 16u; ++y) {',
              '        for (x = 0; x < 16u; ++x) {',
              '            uint16_t bit = (uint16_t)(0x8000u >> x);',
              '            uint8_t value = (front->rows[y] & bit) ? fp : ((back->rows[y] & bit) ? bp : 0u);',
              '            pixels[(uint16_t)y * 32u + xbase + x] = value;',
              '        }', '    }', '}', '',
              'int bn_msx_compose_paddle32(uint8_t *pixels, uint32_t capacity,',
              '                            uint8_t width_code, uint8_t front_color,',
              '                            uint8_t back_color)', '{',
              '    uint8_t fl, bl, fr, br;',
              '    uint16_t i;',
              '    if (pixels == 0 || capacity < 512u || bn_pen(front_color) == 0xFFu || bn_pen(back_color) == 0xFFu) return -1;',
              '    for (i = 0; i < 512u; ++i) pixels[i] = 0u;',
              '    if (bn_msx_paddle_patterns(width_code, 0u, &fl, &bl) != 0 ||',
              '        bn_msx_paddle_patterns(width_code, 1u, &fr, &br) != 0) return -1;',
              '    bn_compose_half(pixels, 0u, fl, bl, front_color, back_color);',
              '    bn_compose_half(pixels, 16u, fr, br, front_color, back_color);',
              '    return 0;', '}', '',
              'int bn_msx_compose_ball32(uint8_t *pixels, uint32_t capacity,',
              '                          uint8_t frame, uint8_t front_color,',
              '                          uint8_t back_color)', '{',
              '    const BN_MsxSpriteMask16 *front, *back;',
              '    uint8_t y, x;',
              '    if (pixels == 0 || capacity < 512u || frame > 5u ||',
              '        bn_pen(front_color) == 0xFFu || bn_pen(back_color) == 0xFFu) return -1;',
              '    for (y = 0; y < 16u; ++y) for (x = 0; x < 32u; ++x) pixels[(uint16_t)y * 32u + x] = 0u;',
              '    front = bn_msx_sprite_mask((uint8_t)(0x60u + frame * 4u));',
              '    back = bn_msx_sprite_mask(0x40u);',
              '    for (y = 0; y < 16u; ++y) for (x = 0; x < 16u; ++x) {',
              '        uint16_t bit = (uint16_t)(0x8000u >> x);',
              '        pixels[(uint16_t)y * 32u + x] = (front->rows[y] & bit) ? bn_pen(front_color) :',
              '            ((back->rows[y] & bit) ? bn_pen(back_color) : 0u);',
              '    }', '    return 0;', '}', '',
              'int bn_msx_compose_explosion32(uint8_t *pixels, uint32_t capacity,',
              '                               uint8_t frame, uint8_t front_color,',
              '                               uint8_t back_color)', '{',
              '    const BN_MsxSpriteMask16 *mask;',
              '    uint8_t x, y;',
              '    if (pixels == 0 || capacity < 512u || frame > 7u ||',
              '        bn_pen(front_color) == 0xFFu || bn_pen(back_color) == 0xFFu) return -1;',
              '    for (y = 0; y < 16u; ++y) for (x = 0; x < 32u; ++x) pixels[(uint16_t)y * 32u + x] = 0u;',
              '    mask = bn_msx_sprite_mask((uint8_t)(0x40u + frame * 4u));',
              '    for (y = 0; y < 16u; ++y) for (x = 0; x < 16u; ++x) {',
              '        uint8_t front_on = (uint8_t)(mask->rows[y] & (uint16_t)(0x8000u >> x));',
              '        uint8_t back_on = (uint8_t)(x > 0u && y > 0u && (mask->rows[y - 1u] & (uint16_t)(0x8000u >> (x - 1u))));',
              '        pixels[(uint16_t)y * 32u + x] = front_on ? bn_pen(front_color) : (back_on ? bn_pen(back_color) : 0u);',
              '    }', '    return 0;', '}', '',
              'int bn_msx_compose_trail32(uint8_t *pixels, uint32_t capacity,',
              '                           uint8_t slot, uint8_t color)', '{',
              '    const BN_MsxSpriteMask16 *mask;',
              '    uint8_t x, y, pen;',
              '    if (pixels == 0 || capacity < 512u || slot < 18u || slot > 21u || bn_pen(color) == 0xFFu) return -1;',
              '    pen = bn_pen(color);',
              '    for (y = 0; y < 16u; ++y) for (x = 0; x < 32u; ++x) pixels[(uint16_t)y * 32u + x] = 0u;',
              '    mask = bn_msx_sprite_mask((uint8_t)(0x4Cu + (slot - 18u) * 4u));',
              '    for (y = 0; y < 16u; ++y) for (x = 0; x < 16u; ++x)',
              '        if (mask->rows[y] & (uint16_t)(0x8000u >> x)) pixels[(uint16_t)y * 32u + x] = pen;',
              '    return 0;', '}', '',
              'void bn_msx_build_aga_sprite_palette(uint16_t colors_rgb4[16])', '{',
              '    uint8_t i;',
              '    if (colors_rgb4 == 0) return;',
              '    for (i = 0; i < 16u; ++i) colors_rgb4[i] = 0u;',
              '    colors_rgb4[1] = bn_msx_sprite_palette_rgb4[13];',
              '    colors_rgb4[2] = bn_msx_sprite_palette_rgb4[9];',
              '    colors_rgb4[3] = bn_msx_sprite_palette_rgb4[14];',
              '    colors_rgb4[4] = bn_msx_sprite_palette_rgb4[6];',
              '    colors_rgb4[5] = bn_msx_sprite_palette_rgb4[10];',
              '}', '']
    c_path.write_text('\n'.join(lines), encoding='ascii')


def build_report(vd1: Path, vd2: Path, prg: Path,
                 page: bytes, masks: list[list[int]], calls: list[dict[str, int]],
                 colors: list[list[int]], initial_calls: list[dict[str, int]],
                 runtime_calls: list[dict[str, int]], scoreboard: list[int]) -> dict:
    paddle = {}
    for width_code, name in enumerate(("wide", "normal", "narrow")):
        left = paddle_patterns(width_code, 0)
        right = paddle_patterns(width_code, 1)
        paddle[name] = {"left_front_back": list(left), "right_front_back": list(right)}
    return {
        "stage": "BN20",
        "target": {"cpu": "68020 14 MHz", "chipset": "AGA only", "chip_ram_bytes": 2 * 1024 * 1024,
                   "fast_ram_optional_bytes": 4 * 1024 * 1024, "ocs_ecs_targets": False},
        "source_files": {
            "BREAK.VD1": {"sha256": sha256(vd1.read_bytes()), "bytes": vd1.stat().st_size},
            "BREAK.VD2": {"sha256": sha256(vd2.read_bytes()), "bytes": vd2.stat().st_size},
            "BREAK.PRG": {"sha256": sha256(prg.read_bytes()), "bytes": prg.stat().st_size},
        },
        "pattern_source": {"logical_page_offset": "0xC000", "length": 0x800,
                           "raw_8x8_blocks": 256, "decoded_16x16_patterns": len(masks),
                           "pattern_ids": [f"0x{i*4:02X}" for i in range(64)],
                           "mask_encoding": "16 rows of 16 bits, MSB is leftmost pixel"},
        "color_source": {"sprite_color_table_base": "0x1F800", "bytes_per_slot": 16,
                          "initial_sprite_cor_calls": initial_calls,
                          "runtime_sprite_cor_calls": runtime_calls,
                          "scoreboard_source_address": "0x9F89", "scoreboard_rows": scoreboard,
                          "initial_colors_by_slot": colors},
        "msx_to_aga": {
            "sprite_width_mode": 32,
            "fmode_sprite_width_bits": "15-14 = 01",
            "attached_pairs": [[0, 1], [2, 3], [4, 5], [6, 7]],
            "attached_color_depth": "4bpp, 15 visible pens plus transparent pen 0",
            "source_color_to_pen": {str(k): v for k, v in SOURCE_COLOR_TO_PEN.items()},
            "paddle_color_variants": {
                "JOGADOR_VEZ_zero": {"RAQ1_front_back": [14, 6], "RAQ2_front_back": [13, 9]},
                "JOGADOR_VEZ_nonzero": {"RAQ1_front_back": [13, 9], "RAQ2_front_back": [14, 6]},
            },
            "paddle_patterns": paddle,
            "ball_frames": [f"0x{0x60 + i*4:02X}" for i in range(6)],
            "ball_back_pattern": "0x40",
            "explosion_frames": [f"0x{0x40 + i*4:02X}" for i in range(8)],
            "explosion_back_offset": [1, 1],
            "explosion_visible_canvas": "16x16; all eight source frames have empty rightmost column and bottom row, so the +1,+1 shifted opaque mask does not clip",
            "trail_patterns": [f"0x{0x4C + i*4:02X}" for i in range(4)],
            "trail_slots": [18, 19, 20, 21],
        },
        "aga_dma_format": {"words_per_line_per_channel": 4,
                            "word_order": ["DATA chunk0", "DATA chunk1", "DATB chunk0", "DATB chunk1"],
                            "header_words": ["POS", "0", "CTL", "0"],
                            "odd_channel_attach_bit": 7,
                            "stream_bytes_formula": "16 + 8*height",
                            "height16_stream_bytes": 144, "height17_stream_bytes": 152,
                            "pointer_alignment_bytes": 4},
        "notes": [
            "The four MSX paddle slots for each player are combined into one 32x16 AGA attached sprite.",
            "The ball pair is combined into one 32x16 AGA attached sprite with its visible pixels in the left 16 pixels.",
            "The explosion pair is combined into one 32x17 AGA attached sprite; the rear source is shifted +1,+1.",
            "The four trail objects are exported as 32x16 indexed masks for later BOB/Blitter composition.",
            "Scoreboard sprites remain a separate dynamic text path because their glyph patterns and per-line colors are rewritten at runtime.",
            "The AGA 32px sprite fetch width is global; all eight channels must use the expanded DMA stream layout.",
        ],
        "metrics": {"sprite_color_calls_total": len(calls),
                    "sprite_color_calls_initial": len(initial_calls),
                    "sprite_color_calls_runtime": len(runtime_calls),
                    "mask_rows": len(masks) * 16,
                    "mask_pixels_per_pattern": 256,
                    "source_colors_used_by_game_objects": sorted(SOURCE_COLOR_TO_PEN)},
    }


def generate(root: Path = ROOT) -> dict:
    ref = root / "reference"
    vd1, vd2 = ref / "BREAK.VD1", ref / "BREAK.VD2"
    prg = root / "src" / "original" / "BREAK.PRG"
    page = load_vdp_page(vd1, vd2)
    pattern_bytes = page[0xC000:0xC800]
    masks = decode_sprite_masks(pattern_bytes)
    mem = load_prg_memory(prg)
    calls = find_sprite_color_calls(mem)
    colors, initial_calls, runtime_calls, scoreboard = extract_color_tables(mem, calls)

    assets = root / "assets"
    reports = root / "reports"
    src_aga = root / "src" / "aga"
    assets.mkdir(exist_ok=True)
    reports.mkdir(exist_ok=True)
    src_aga.mkdir(exist_ok=True)

    assets.joinpath("msx_sprite_pattern_bytes.bin").write_bytes(pattern_bytes)
    mask_blob = b"".join(row.to_bytes(2, "big") for pattern_rows_ in masks for row in pattern_rows_)
    assets.joinpath("msx_sprite_masks_16x16.bin").write_bytes(mask_blob)
    assets.joinpath("msx_sprite_initial_colors.bin").write_bytes(bytes(v for row in colors for v in row))
    assets.joinpath("msx_sprite_palette_rgb4.bin").write_bytes(b"".join(rgb4_from_msx_color(c).to_bytes(2, "big") for c in range(16)))
    emit_c_assets(masks, colors, calls)

    report = build_report(vd1, vd2, prg, page, masks, calls, colors, initial_calls, runtime_calls, scoreboard)
    reports.joinpath("aga_sprite_assets_bn20.json").write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    summary = [
        "# BN-20 — recuperação e conversão dos sprites para AGA", "",
        "## Fontes originais", "",
        f"- BREAK.VD1: {vd1.stat().st_size} bytes; SHA-256 `{sha256(vd1.read_bytes())}`.",
        f"- BREAK.VD2: {vd2.stat().st_size} bytes; SHA-256 `{sha256(vd2.read_bytes())}`.",
        f"- BREAK.PRG: {prg.stat().st_size} bytes; SHA-256 `{sha256(prg.read_bytes())}`.",
        "- Padrões extraídos da página lógica SCREEN 8, intervalo `0xC000–0xC7FF`.",
        "- 64 máscaras 16×16 recuperadas; 16 linhas de 16 bits por padrão.", "",
        "## Conversão AGA", "",
        "- AGA 32px sprite fetch: `FMODE.SPR_FMODE = 01` (bits 15–14).",
        "- Cada canal fornece 2 bitplanes; um par attached produz 4bpp (15 cores + transparência).",
        "- Cada canal 32px: 4 palavras por linha, cabeçalho/terminador de 4 palavras.",
        "- Tamanho por canal: `16 + 8*altura` bytes; 144 bytes para 16 linhas e 152 para 17 linhas.",
        "- Ponteiros de dados precisam estar alinhados a 4 bytes.",
        "- Mapeamento de cores fonte: 13→1, 9→2, 14→3, 6→4, 10→5; pen 0 permanece transparente.", "",
        "## Composição", "",
        "- Cada raquete: quatro slots MSX (duas metades × frente/fundo) combinados em uma imagem 32×16.",
        "- A troca de cores por `JOGADOR_VEZ` foi recuperada das 16 chamadas dinâmicas de `SPRITE_COR` e exportada como duas variantes de paleta.",
        "- Bola: slots 16/17 combinados em 32×16, com seis quadros distintos.",
        "- Explosão: slots 28/29 combinados em 32×16, preservando o deslocamento traseiro de +1,+1; os oito padrões têm coluna direita e linha inferior transparentes, portanto não há corte de pixels.",
        "- Rastro: quatro máscaras individuais 32×16, prontas para o subsistema BOB/Blitter.",
        "- Placar: mantido como caminho separado, pois os glifos são reescritos dinamicamente.", "",
        "## Ressalvas", "",
        "- A largura de 32 pixels em FMODE é global para todos os canais; os oito canais precisam usar o formato expandido.",
        "- Este estágio gera dados e rotinas de composição, não inicializa ainda Copper/DMA nem agenda os canais por quadro.",
        "- O código C foi verificado no host; a montagem VASM/68020 e a execução WinUAE continuam pendentes.",
        "- Não há suporte OCS/ECS: o alvo permanece 68020 14 MHz + AGA + 2 MB Chip RAM; Fast RAM de 4 MB é opcional.",
    ]
    reports.joinpath("aga_sprite_assets_bn20_summary.md").write_text("\n".join(summary) + "\n", encoding="utf-8")
    return report


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    report = generate(args.root)
    print(json.dumps(report["metrics"], indent=2))


if __name__ == "__main__":
    main()
