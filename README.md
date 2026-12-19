# Breaker Native

**Breaker** (Radarsoft, 1987, MSX2, de C. Kramer) rodando nativo em
Amiga AGA, a 50 quadros por segundo num A1200 de 68020.

Não é emulação. O jogo foi lido do Z80 original instrução por
instrução e reescrito em C para o Amiga: a física, o rolamento, o
desenho, a música, o ciclo de atração. O que sai na tela é o jogo de
1987; o que o faz sair é código novo.

---

## O que este repositório tem, e o que não tem

**Tem** o código do port — tudo que foi escrito para esta máquina.

**Não tem** os dados do jogo: o cenário, a música, a tela de
carregamento, os dígitos do placar, a grade do primeiro nível. Esses
são de 1987, de C. Kramer e da Radarsoft, e não se distribuem junto.

Quem tem o disquete monta o jogo inteiro em um comando. Quem não tem,
não monta — e é assim que deve ser.

A fonte do texto é a exceção que confirma a regra. Ela **não** vem do
disco: no MSX os glifos vinham da ROM da BIOS e o programa só guardava
o ponteiro, então ela foi desenhada à mão, em arte ASCII, em
[`tools/gen_font_text.py`](tools/gen_font_text.py). É a única parte
visível deste port que não vem dos dados originais.

---

## Montar

Você precisa de:

- os arquivos do seu disquete do Breaker: `BREAK.PRG`, `BREAK.RFF`,
  `BREAK.VD1`, `BREAK.VD2`
- Python 3
- [VBCC](http://sun.hasenbraten.de/vbcc/) com o NDK do AmigaOS 3

```
python tools/extract.py /caminho/para/os/arquivos/do/disco
BUILD.BAT
```

O primeiro comando escreve `src/data/` e
`src/game/bn_game_map_initial.h`. Nada do que ele escreve é
versionado: o `.gitignore` cuida disso, de propósito.

O segundo produz `Breaker`, um executável de uns 162 KB. Copie-o para
um volume do Amiga e rode-o de uma Shell.

Para um disquete pronto: `MAKEADF.BAT`.

### A suíte

```
sh tests/host/run_all.sh
```

62 testes, que rodam no computador e não no Amiga. Eles também
precisam dos dados, então rode `extract.py` antes.

---

## Como funciona

Vale a pena saber três coisas antes de ler o código.

**O mapa tem 8 192 linhas, não 212.** `bn39_tile_at` mascara a linha
com `0x1FFF`. O jogo começa na linha 7 952 e desce. Uma linha de mapa
cobre oito linhas de tela, e nada está guardado contiguamente: cada
tile sai de uma indireção registro → bloco → tile, a mesma que
`DESENHA_LINHA` (A673) percorria.

**A tela não copia nada.** O Amiga não redesenha o cenário quando ele
rola: a tela é uma janela num buffer muito mais alto, e rolar são seis
ponteiros de bitplane andando. A cópia que existia custava 321 linhas
de varredura em 45% dos quadros, e era ela que fazia a bola piscar.

**O xadrez do fundo são sprites de hardware**, atrás dos bitplanes,
posicionados pelo Copper linha a linha. O pen 0 é o buraco por onde
eles aparecem — e é por isso que ele não pode ser usado como uma cor
qualquer. A borda cinza em volta da imagem também é do Copper, duas
escritas de COLOR00 por linha.

O [`ROADMAP.md`](ROADMAP.md) tem o resto, item por item, com as
medidas que decidiram cada um — inclusive as que provaram que eu
estava errado.

## Como o jogo foi lido

O programa de Z80 foi desmontado e documentado antes de uma linha de C
ser escrita. Esse trabalho está em [`analysis/`](analysis/): 108
documentos e as ferramentas que os produziram — decodificador de Z80,
grafo de fluxo, IR, liveness de flags, contratos de pilha.

O que não está lá é a listagem desmontada nem os arquivos do disco.
[`analysis/README.md`](analysis/README.md) explica a linha.

---

## O que ficou de fora

**Um port para ECS / A500.** Medido e respondido: não chega a
velocidade jogável. O build 68000 funciona, a memória cabe em 1 MB de
Chip, mas as cores não cabem — 48 no pior caso contra os 32 pens de
uma tela ECS — e a velocidade decide sozinha: 1 a 2 quadros por
segundo contra os 50 necessários.

`src/core/bn_longdiv.c` (a divisão de 32 bits que o 68000 não tem) e
`src/aga/bn_pen32.c` (alocação dinâmica de pens) ficam no repositório,
fora do `BUILD.BAT` e cobertos pela suíte, para quem quiser retomar
por outro caminho.

**Um Software Failure #80000004** que aparecia depois de uns 70
segundos de jogo. Não voltou a aparecer desde que a pilha mudou, e
duas corridas independentes passaram do limiar — uma de 4 112 quadros
e uma de 300 segundos contínuos. Mas nenhuma delas foi uma partida
humana, e por isso o item continua aberto.

---

## Créditos

O jogo original é **Breaker**, de **C. Kramer**, publicado pela
**Radarsoft** em 1987 para MSX2. Este port não é afiliado a eles nem
autorizado por eles, e não substitui o original.

O port é de **Fernando Collazo** e **Claude Opus 5**, Natal de 2026.

## Licença

O **código deste repositório** está sob a licença
[MIT](LICENSE) — use, modifique e redistribua à vontade, mantendo o
aviso de copyright.

A licença cobre o que está aqui, e só isso. Ela **não alcança os dados
do jogo original**, que não são nossos para licenciar: o cenário, a
música, a tela de carregamento e os dígitos continuam de C. Kramer e
da Radarsoft, e nenhum deles está neste repositório. Montá-los a
partir do seu disquete é coisa sua; redistribuí-los, também.

A fonte do texto em `tools/gen_font_text.py` é desenhada aqui, não
extraída, e portanto é MIT como o resto.
