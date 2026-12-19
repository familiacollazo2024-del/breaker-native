#!/usr/bin/env python3
"""Monta src/data/ a partir do SEU disquete do Breaker original.

  python tools/extract.py <pasta-com-os-arquivos-do-disco>

A pasta tem de conter os arquivos como eles estao no disco de 1987:

  BREAK.PRG   o programa - dai saem os digitos do placar e a musica
  BREAK.RFF   a tela de carregamento, comprimida
  BREAK.VD1   a primeira pagina de VRAM do cenario
  BREAK.VD2   a segunda

POR QUE ISTO EXISTE. O codigo deste port e nosso e esta todo aqui. Os
dados do jogo - cenario, musica, tela de carregamento, digitos - nao
sao: sao de 1987, de C. Kramer e da Radarsoft, e nao se distribuem
junto. Quem tem o disquete monta o jogo inteiro com este script; quem
nao tem, nao monta, e e assim que deve ser.

O que este script escreve em src/data/ fica fora do controle de versao
pelo .gitignore, de proposito: nenhum byte do original entra neste
repositorio por descuido.

A fonte do texto e a excecao que confirma a regra. Ela NAO vem do
disco: a BIOS do MSX fornecia os glifos e o programa so guardava o
ponteiro, entao ela foi desenhada a mao em tools/gen_font_text.py e e
a unica parte visivel deste port que nao vem dos dados originais.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, 'src', 'data')

NEEDED = ('BREAK.PRG', 'BREAK.RFF', 'BREAK.VD1', 'BREAK.VD2')


def find(folder, name):
    """O MSX nao distingue maiusculas; o sistema de arquivos pode."""
    for entry in os.listdir(folder):
        if entry.upper() == name:
            return os.path.join(folder, entry)
    return None


def run(script, *args):
    cmd = [sys.executable, '-I', os.path.join(HERE, script)] + list(args)
    print('  ' + script + ' ' + ' '.join(os.path.basename(a) for a in args))
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = r.stdout.decode('utf-8', 'replace').strip()
    if out:
        print('      ' + out.replace('\n', '\n      '))
    if r.returncode != 0:
        sys.exit('%s falhou.' % script)


def main(folder):
    if not os.path.isdir(folder):
        sys.exit('%s nao e uma pasta.' % folder)

    found = {}
    missing = []
    for name in NEEDED:
        path = find(folder, name)
        if path:
            found[name] = path
        else:
            missing.append(name)
    if missing:
        sys.exit('faltam em %s: %s\n'
                 'Sao os arquivos do disquete original, como estao nele.'
                 % (folder, ', '.join(missing)))

    os.makedirs(DATA, exist_ok=True)
    print('Montando src/data/ a partir de %s' % folder)

    prg = found['BREAK.PRG']
    run('gen_font_digits.py', prg, os.path.join(DATA, 'bn_font_digits.c'))
    run('gen_music_data.py', prg, os.path.join(DATA, 'bn_music_data.c'))
    run('gen_music_notes.py', prg, os.path.join(DATA, 'bn_music_notes.c'))
    run('gen_rff_data.py', found['BREAK.RFF'], DATA)
    run('gen_map_data.py', found['BREAK.VD1'],
        os.path.join(DATA, 'bn_map_vd1.inc'))
    run('gen_map_data.py', found['BREAK.VD2'],
        os.path.join(DATA, 'bn_map_vd2.inc'))
    # Esta nao le o disco: desenha a fonte.
    run('gen_font_text.py', os.path.join(DATA, 'bn_font_text.c'),
        os.path.join(DATA, 'bn_font_text.h'))
    # E esta nao fica em src/data: a grade contra a qual a fisica joga
    # vive junto do codigo do jogo, mas vem do cenario como o resto.
    run('gen_map_initial.py', found['BREAK.VD1'], found['BREAK.VD2'],
        os.path.join(ROOT, 'src', 'game', 'bn_game_map_initial.h'))

    print('\nPronto. Agora BUILD.BAT compila o jogo.')


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
