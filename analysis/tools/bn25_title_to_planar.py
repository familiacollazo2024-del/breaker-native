#!/usr/bin/env python3
"""Convert the original Breaker title screenshot into a 16-color Amiga planar header."""
from pathlib import Path
from PIL import Image
import argparse

def convert(source: Path, output: Path):
    image = Image.open(source).convert('RGB').resize((256, 212), Image.Resampling.NEAREST)
    indexed = image.quantize(colors=16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    palette = indexed.getpalette()[:48]
    palette += [0] * (48-len(palette))
    pixels = list(indexed.getdata())
    planes = []
    for plane in range(4):
        data = bytearray(212*32)
        for y in range(212):
            for x in range(256):
                if (pixels[y*256+x] >> plane) & 1:
                    data[y*32+(x>>3)] |= 0x80 >> (x&7)
        planes.append(data)
    lines = ['/* Generated from original Breaker title screen. */', '#ifndef BN25_TITLE_SCREEN_DATA_H', '#define BN25_TITLE_SCREEN_DATA_H', '#define BN25_IMAGE_W 256', '#define BN25_IMAGE_H 212', '#define BN25_ROW_BYTES 32', 'static const unsigned short bn25_palette[16] = {']
    for i in range(16):
        r,g,b=palette[i*3:i*3+3]
        lines.append(f'  0x{((r>>4)<<8)|((g>>4)<<4)|(b>>4):03X},')
    lines.append('};')
    for p,data in enumerate(planes):
        lines.append(f'static const unsigned char bn25_plane{p}[{len(data)}] = {{')
        for i in range(0,len(data),16):
            lines.append('  '+','.join(f'0x{v:02X}' for v in data[i:i+16])+',')
        lines.append('};')
    lines.append('#endif')
    output.write_text('\n'.join(lines)+'\n')
    return {'source_size': Image.open(source).size, 'native_size': (256,212), 'colors': len(set(pixels)), 'plane_bytes_each': len(planes[0]), 'header_bytes': output.stat().st_size}

if __name__ == '__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('source', type=Path)
    ap.add_argument('output', type=Path)
    args=ap.parse_args()
    print(convert(args.source,args.output))
