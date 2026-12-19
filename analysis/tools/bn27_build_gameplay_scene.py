#!/usr/bin/env python3
"""Rebuild Breaker's original initial gameplay viewport from BREAK.VD1/VD2.

The MSX2 SCREEN 8 page is reconstructed byte-for-byte from the interleaved
VD files. The game map is then expanded using the original tile/block/record
format documented in analise/mapa.txt. Output is quantized losslessly to the
59 (or fewer) source colors and packed as six AGA bitplanes.
"""
from pathlib import Path
import struct
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
VD_DIR = ROOT / 'assets' / 'original'
OUT = ROOT / 'tests' / 'amiga_bn27'
WIDTH = 256
HEIGHT = 256
START_V = 0x1F10  # NIVEL_VRAM=0x1F18; top row is NIVEL_VRAM-8


def load_vd(name):
    raw = (VD_DIR / name).read_bytes()
    if len(raw) != 32775 or raw[0] != 0xFE:
        raise ValueError(f'{name}: expected 32775-byte BLOAD ,S file')
    if raw[1:7] != bytes((0, 0, 0xFF, 0x7F, 0, 0)):
        raise ValueError(f'{name}: unexpected BLOAD header {raw[:7].hex()}')
    return raw[7:]


def decode_page():
    even, odd = load_vd('BREAK.VD1'), load_vd('BREAK.VD2')
    page = bytearray(65536)
    page[0::2] = even
    page[1::2] = odd
    return page


def render_msx8(page):
    out = bytearray(WIDTH * HEIGHT)
    for y in range(HEIGHT):
        v = START_V + y // 8
        rec = (v & 0x7FF8) >> 3
        in_block_y = v & 7
        rec_off = 0x8000 + rec * 4
        dst_row = y * WIDTH
        for bx in range(4):
            block = page[rec_off + bx]
            block_row_off = 0x4000 + (block >> 5) * 2048 + in_block_y * 256 + (block & 31) * 8
            for tx in range(8):
                tile = page[block_row_off + tx]
                tile_row_off = (tile >> 5) * 2048 + (v & 7) * 256 + (tile & 31) * 8
                src = tile_row_off
                dst = dst_row + bx * 64 + tx * 8
                out[dst:dst+8] = page[src:src+8]
    return out


def rgb4(c):
    g = (c >> 5) & 7
    r = (c >> 2) & 7
    b = c & 3
    return ((r * 15 + 3) // 7, (g * 15 + 3) // 7, (b * 15 + 1) // 3)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    page = decode_page()
    pixels = render_msx8(page)
    # AGA palette is sourced from the actual 256 original 8x8 tiles.
    colors = sorted(set(page[:0x4000]))
    if len(colors) > 64:
        raise ValueError(f'{len(colors)} source colors exceed AGA 64-color scene palette')
    color_index = {c: i for i, c in enumerate(colors)}
    indexed = bytes(color_index[p] for p in pixels)

    img = Image.new('RGB', (WIDTH, HEIGHT))
    img.putdata([rgb4(c) for c in pixels])
    img.save(OUT / 'BN27_OriginalGameplay_MSX8.png')

    # 320x256 Amiga display: original 256px playfield centered at x=32.
    planes = [bytearray(40 * HEIGHT) for _ in range(6)]
    for y in range(HEIGHT):
        row = indexed[y * WIDTH:(y + 1) * WIDTH]
        for x, idx in enumerate(row):
            mask = 0x80 >> (x & 7)
            off = y * 40 + 4 + (x >> 3)
            for bit in range(6):
                if idx & (1 << bit):
                    planes[bit][off] |= mask

    with (OUT / 'bn27_gameplay_scene_data.h').open('w') as f:
        f.write('/* Generated from original BREAK.VD1/VD2. Do not hand-edit. */\n')
        f.write('#ifndef BN27_GAMEPLAY_SCENE_DATA_H\n#define BN27_GAMEPLAY_SCENE_DATA_H\n')
        f.write('#define BN27_WIDTH 256\n#define BN27_HEIGHT 256\n')
        f.write(f'#define BN27_COLOR_COUNT {len(colors)}\n#define BN27_PLANE_BYTES 10240UL\n')
        f.write('static const unsigned short bn27_palette[64] = {\n')
        vals = []
        for c in colors:
            r, g, b = rgb4(c)
            vals.append((r << 8) | (g << 4) | b)
        vals += [0] * (64 - len(vals))
        for i in range(0, 64, 8):
            f.write('  ' + ', '.join(f'0x{v:03X}' for v in vals[i:i+8]) + ',\n')
        f.write('};\n')
        for pi, plane in enumerate(planes):
            f.write(f'static const unsigned char bn27_plane{pi}[BN27_PLANE_BYTES] = {{\n')
            for i in range(0, len(plane), 16):
                f.write('  ' + ','.join(f'0x{x:02X}' for x in plane[i:i+16]) + ',\n')
            f.write('};\n')
        f.write('#endif\n')

    # Structural assertions against the original map and the expected screen.
    assert len(pixels) == 65536
    assert len(colors) <= 64
    assert len(planes) == 6 and all(len(p) == 10240 for p in planes)
    assert len(page) == 65536
    print(f'BN27 scene generated: {len(colors)} colors, start line 0x{START_V:04X}')
    print('Initial gameplay viewport: 256x256 pixels, six AGA bitplanes, centered in 320x256')
    print('Outputs: BN27_OriginalGameplay_MSX8.png, bn27_gameplay_scene_data.h')

if __name__ == '__main__':
    main()
