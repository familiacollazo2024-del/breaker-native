#!/usr/bin/env python3
"""Gera src/data/bn_map_vd1.inc e bn_map_vd2.inc a partir do disco original.

Uso:
  python tools/gen_map_data.py BREAK.VD1 src/data/bn_map_vd1.inc
  python tools/gen_map_data.py BREAK.VD2 src/data/bn_map_vd2.inc

BREAK.VD1 e BREAK.VD2 sao as duas paginas de VRAM do cenario, 32 775
bytes cada: sete bytes de cabecalho de arquivo binario do MSX e 32 768
de dados, que e exatamente uma pagina de SCREEN 8. Este script escreve
os dados como uma lista de inicializadores C, que bn_map_data.c inclui
dentro de um array.

Os sete bytes do cabecalho nao entram. A conferencia esta logo abaixo:
#FE e o marcador de BLOAD, e os seis seguintes sao endereco de inicio,
de fim e de execucao, em little endian.

Nada aqui interpreta os dados - eles atravessam o script como estao.
Nenhum byte do original fica neste repositorio: o arquivo de saida vai
para src/data/, que o .gitignore nao versiona.
"""
import sys

HEADER = 7          # o cabecalho BLOAD do MSX
PAGE = 32768        # uma pagina de SCREEN 8
PER_LINE = 16


def main(src_path, out_path):
    data = open(src_path, "rb").read()

    if len(data) != HEADER + PAGE:
        sys.exit("%s tem %d bytes; esperados %d (%d de cabecalho + %d de "
                 "pagina). Este nao parece ser um BREAK.VD do disco "
                 "original." % (src_path, len(data), HEADER + PAGE,
                                HEADER, PAGE))
    if data[0] != 0xFE:
        sys.exit("%s nao comeca com #FE: nao e um binario BLOAD do MSX."
                 % src_path)

    page = data[HEADER:]

    with open(out_path, "w", newline="\n") as f:
        for i in range(0, PAGE, PER_LINE):
            row = page[i:i + PER_LINE]
            f.write("    " + " ".join("0x%02X," % b for b in row) + "\n")

    print("%s: %d bytes -> %s" % (src_path, PAGE, out_path))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("uso: gen_map_data.py <BREAK.VDn> <saida.inc>")
    main(sys.argv[1], sys.argv[2])
