#!/usr/bin/env python3
"""Gera src/data/bn_rff_data.{c,h} a partir do BREAK.RFF do disco original.

BREAK.TIT (o programa que o AUTOEXEC.BAS executa com BLOAD "break.tit",R)
carrega este arquivo em VRAM com COPY e depois o descompacta. O arquivo tem
o cabecalho de quatro bytes do COPY de disco do MSX - NX e NY em palavras
little-endian, aqui 256 pontos por 52 linhas - seguido de 52*128 = 6656
bytes de carga, que sao o fluxo RLE e nao pixels.

Esta ferramenta nao interpreta nada: so copia a carga para um array C. Quem
a descompacta e src/aga/bn_loading_screen.c, com o mesmo RLE do original.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# O caminho do BREAK.RFF e da pasta de saida podem vir na linha de
# comando; sem eles valem os lugares de sempre. Quem monta o projeto a
# partir do proprio disquete passa o seu:
#   python tools/gen_rff_data.py /caminho/BREAK.RFF src/data
SRC = ROOT / 'analysis' / 'reference' / 'original_disk' / 'BREAK.RFF'
OUT = ROOT / 'src' / 'data'
if len(sys.argv) > 1:
    SRC = Path(sys.argv[1])
if len(sys.argv) > 2:
    OUT = Path(sys.argv[2])

HEAD = ('/* Gerado por tools/gen_rff_data.py a partir do BREAK.RFF original.\n'
        ' * Nao editar a mao. */\n')


def main():
    blob = SRC.read_bytes()
    nx = blob[0] | (blob[1] << 8)
    ny = blob[2] | (blob[3] << 8)
    payload = blob[4:]
    if nx != 256 or ny * 128 != len(payload):
        sys.exit('cabecalho COPY inesperado: nx=%d ny=%d carga=%d'
                 % (nx, ny, len(payload)))

    h = [HEAD, '#ifndef BN_RFF_DATA_H\n#define BN_RFF_DATA_H\n#include <stdint.h>\n\n']
    h.append('/* Carga do BREAK.RFF: %d bytes, o fluxo RLE da tela de carregamento. */\n'
             % len(payload))
    h.append('#define BN_RFF_DATA_BYTES %uu\n' % len(payload))
    h.append('extern const uint8_t bn_rff_data[BN_RFF_DATA_BYTES];\n\n#endif\n')
    (OUT / 'bn_rff_data.h').write_text(''.join(h))

    c = [HEAD, '#include "bn_rff_data.h"\n\n',
         'const uint8_t bn_rff_data[BN_RFF_DATA_BYTES] = {\n']
    for i in range(0, len(payload), 12):
        c.append('    ' + ' '.join('0x%02X,' % b for b in payload[i:i + 12]) + '\n')
    c.append('};\n')
    (OUT / 'bn_rff_data.c').write_text(''.join(c))
    print('bn_rff_data: %d bytes (%dx%d)' % (len(payload), nx, ny))


if __name__ == '__main__':
    main()
