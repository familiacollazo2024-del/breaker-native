# Changelog

## v1.0 - a versao final

O port esta pronto. O que esta versao acrescenta a v0.76 e uma tela de
creditos, a borda cinza que faltava nos quatro lados, e uma leitura
longa do crash que ficava em aberto. Tudo o mais que veio junto foi
medida: o que um port para ECS / A500 custaria, e a resposta de que
nao cabe.

### A tela de creditos

Uma tela propria antes do ciclo de atracao, por 5 s ou ate uma tecla:
BREAKER, AMIGA AGA PORT BY, Fernando Collazo - Claude Opus5,
Christmas 2026. O fundo mostra o quadriculado em vez de preto, por
escolha: desde a v0.74 ele vem de sprites de hardware ATRAS dos
bitplanes, entao limpa-los revela os sprites.

A caixa das letras se escreve ao contrario do que se le.
`bn_font_text_code` faz `c ^= 0x20` em tudo que tem o bit 0x40, entao
uma MAIUSCULA no fonte sai minuscula na tela e o bit 7 e que da a
maiuscula.

### A borda cinza, nos quatro lados

O MSX enche tudo em volta da imagem de 256x212 com COR_BORDA. O port
so tinha isso nos lados, porque os lados sao 32 pixels reais dos 320 e
vivem nos bitplanes. Acima e abaixo nao ha bitplane nenhum: o que
aparece ali e COLOR00.

Agora sao escritas de COLOR00 na lista de Copper que os sprites de
fundo ja mantem - e nenhum custo de CPU, porque quem escreve e o
Copper. O pen 0 passou a ser a cor da borda, e o preto e a excecao,
reposta linha a linha nas duas bordas da janela.

Tres coisas que custaram medida e vale guardar:

- O sistema carrega COLOR00 do ColorMap no topo do quadro, ANTES de a
  imagem comecar. Deixar preto ali pinta a faixa de cima de preto faca
  o Copper o que fizer.
- Deixar COLOR00 cinza o tempo todo nao serve: o pen 0 E visivel
  dentro da imagem, e e ele que faz o preto entre as pecas. Ele e o
  buraco por onde os sprites do xadrez aparecem.
- A janela acaba no colour clock 224 e uma espera de Copper so alcanca
  222. A escrita da direita se faz cedo, no 210, dentro da propria
  margem, onde pinta o que ja estava pintado.

Medido: zero pixels nao cinzas antes do cinza, dos dois lados; o preto
dentro da imagem em 26,3% antes e depois; 49,5 a 49,9 fps.

### O crash de ~70 s, com uma retratacao

Um binario de teste com a demonstracao esticada de 30 para 300
segundos correu os 300 inteiros sem Guru, aos ~90 s marcando LEVEL 13
a 49,9 fps - e o nivel ter subido prova jogo seguido. Quatro vezes o
limiar em que a falha aparecia.

A retratacao: antes disso eu disse que tres corridas longas tinham
passado do limiar. Nao tinham. Eu media o tempo da SESSAO, nao o de
JOGO CONTINUO, e a demonstracao para sozinha aos 30 segundos.

O item fica aberto de proposito. Nenhuma corrida teve teclado, e a
demonstracao move as duas raquetes pelo controlador do original: se a
falha dependia de um estado que so o jogo humano alcanca, ela segue
fora do alcance destas medidas.

### E o que nao entrou: o port para ECS / A500

Medido e respondido. O build 68000 funciona, depois que `bn_longdiv`
deu a divisao de 32 bits que a toolchain nao tinha. A memoria cabe em
1 MB de Chip. As cores nao cabem: 48 no pior caso contra os 32 pens de
uma tela ECS, e 584 das 8192 posicoes do mapa passam de 32 - a medida
anterior, que dizia 22 e que 32 bastavam, varria so as linhas 0..169 e
estava errada.

E a velocidade decide sozinha: 1 a 2 quadros por segundo contra os 50
necessarios, 25 a 50 vezes fora, e isso com a tela nem sendo exibida,
o que POUPA trabalho. Um port ECS deste renderer nao chega a
velocidade jogavel.

`bn_longdiv` e `bn_pen32` ficam no repositorio, fora do BUILD.BAT e
cobertos pela suite, para quem quiser retomar por outro caminho.


## v0.76 - o Shell volta a ficar quieto

O fundo imprimia oito linhas `bg:` em toda partida, mais a linha de
modo. Em jogo isso e so ruido.

As linhas nao foram apagadas: foram postas atras de `Breaker bgtrace`.
Elas mereceram ficar - o Guru `#8000000B` da v0.70 tinha sobrevivido a
uma leitura de todos os offsets a mao, e estas linhas o acharam em uma
rodada, na que chamava `SetRGB32` com o pen 68 de uma ColorMap de 64
entradas. A proxima falha dessas vai querer as mesmas linhas.

A linha `Background sprites:` tambem so sai quando algum dos tres
botoes foi mexido. Sem argumentos o Shell mostra as tres linhas de
sempre e mais nada - conferido no emulador:

```
Breaker Native v0.76 - original MSX2 Breaker on Amiga AGA
Stack: 65536 bytes.
Options: A players, B/C control, RETURN or fire plays, ESC quits.
```

E com `bgtrace`, as oito voltam. Tambem conferido.

Os avisos de falha (`bg: off (...)`) ficam como estao: so aparecem
quando o fundo nao abre, e nesse caso o silencio seria pior.


## v0.75 - a cor do fundo acompanha a subida (opcional)

`Breaker bgtint` faz as tres cores do quadriculado girarem conforme a
fase avanca. Sem o argumento nada muda: o jogo segue no azul do
original, que e o que a gravacao do MSX2 mostra do nivel 1 ao 9.

### Nao havia onde pendurar a troca

A primeira ideia - trocar a cor "ao passar de fase" - nao tem momento
em que acontecer. O level do placar nao e um evento: `MOSTRA_PLACAR`
(95A6-95BD) o **le da posicao**,

```
level = (#1F18 - NIVEL_VRAM) >> 6 + 1      /* uma level = 64 linhas */
```

e o numero simplesmente vira no meio da rolagem, sem tela limpa e sem
redesenho. Trocar a cor ali deixaria metade do campo discordando da
outra, e como o quadriculado atravessa a emenda, a mudanca apareceria
como uma linha horizontal subindo pela tela.

### A cor e funcao de NIVEL_VRAM

Entao a cor sai do mesmo numero de onde sai o level. Isso resolve tres
coisas de uma vez:

- **Sem emenda.** A cor varia com a rolagem em vez de saltar numa
  fronteira, o que elimina a emenda em vez de disfarca-la.
- **Sem estado.** Nao ha contador que possa sair de passo com o placar.
- **A demonstracao acerta de graca.** Ela comeca nos levels 9, 12, 19
  e 23, nao no 1. Um contador de transicoes comecaria errado nos
  quatro.

Um giro completo do matiz a cada 256 linhas de mapa - quatro levels,
cerca de dez alturas de campo. As tres intensidades do original (5,
10, 15 de 15) sao mantidas e so o matiz gira, para o padrao nao perder
a profundidade.

### Conferido na maquina, nao so no teste

Capturado no A1200 com a demonstracao em `LEVEL:12`, os tres tons
medidos na tela batem com o que a funcao calcula para o NIVEL_VRAM em
que ela estava (#1C32, seis linhas depois do inicio em #1C38):

```
tom  5   previsto #035   medido #035
tom 10   previsto #06A   medido #06A
tom 15   previsto #09F   medido #09F
```

Suite de 58 para 59.


## v0.74 - os dois defeitos que o jogo mostrou

Testado em partida: o fundo cobria metade do campo, e cada tijolo que
a bola quebrava deixava um quadrado azul por cima dos sprites.

### O tijolo quebrado

`bn_brick_erase_at` preenche a celula com os tiles de celula vazia -
e esses tiles **sao** o quadriculado: `EE`, `EF`, `FE`, `FF`, os
mesmos quatro que a medida do fundo tinha achado por outro caminho.
Pintados nos bitplanes, ficam na frente dos sprites.

Agora, com o buraco ligado, a celula fica em cor 0. `test_bgsprite_erase`
prende isso, e confere tambem que um tijolo ainda e apagado de
verdade.

### Metade do campo

Medido, nao suposto:

| | cobertura |
|---|---|
| 4 sprites de 16 px | 8 de 16 slots |
| 2 sprites de 16 px | 2 slots |
| 4 sprites de 32 px | 5 de 8 slots |
| **4 sprites de 64 px** | **o campo inteiro** |

Um sprite reposicionado pelo copper e mostrado **duas** vezes na
linha, nao quatro - e nem isso e constante, porque com dois sprites
sao duas exibicoes ao todo. Tirar as esperas piora: os sprites sao
movidos antes de terminar e saem rasgados. Oito sprites alcancariam
os 16 slots, mas quatro pares querem doze pens para tres cores e a
paleta tem cinco livres - as 59 cores do jogo nao tem uma unica
repetida.

**A causa do limite nao foi nomeada.** O que se fez foi contorna-la:
a 64 px o campo sao QUATRO slots, cobertos por quatro sprites com UMA
exibicao cada. Sem reposicionamento, o limite nao se aplica - a
primeira exibicao de um sprite nunca falhou.

### O preco: o FMODE

Sprites largos pedem o `FMODE`, que foi evitado ate aqui justamente
porque nao se pode ler de volta: os bits 0 e 1 dele sao a largura de
busca dos **bitplanes**, e escreve-los errado estraga a tela inteira.
Foi o que aconteceu - escrever 0 ali virou o display em fitas
diagonais. Escrevendo 3, voltou. O Intuition busca 64 bits por vez
nesta tela; o valor esta medido, nao suposto, e anotado onde se le.

Os dados do sprite passam a 8 bytes por plano por linha, com as
palavras de controle num long word cada.

```
cobertura do campo   237 de 256 px (o resto e o espaco do proprio padrao)
```


## v0.73 - o fundo nos sprites, funcionando no A1200

Com o WinUAE a mao, o ciclo passou a ser de minutos, e o que faltava
eram quatro coisas - todas achadas por olhar a tela, nenhuma por
inspecao.

### 1. O SPRBANK nao pega, e nem o banco do BPLCON3

A ideia de dar aos sprites um banco de cores proprio **nao funcionou
na maquina**. Com `SPRBANK` posto, os sprites sairam nas cores 20..27
do jogo, que e o que um `SPRBANK` de 0 da; e escrever as cores pelo
banco do `BPLCON3` foi parar na paleta do jogo, repintando a tela de
titulo. Sao registradores estendidos, e faze-los responder passaria
por reconstruir o `BPLCON0`, que nao se pode ler de volta.

Entao as cores vao ate os pens, nao o contrario. Um par de sprites le
quatro dos 32 primeiros pens - o par 2/3 desenha em 21..23, o 4/5 em
25..27 - e `bn39_reserve_pens` poe as tres cores do quadriculado
exatamente neles, uma vez para cada par. Quem estava la muda de pen e
nao de cor. A paleta cresce em tres, de 59 para 62, dentro dos 64.

Some do codigo o `SPRBANK`, o `BPLCON3`, o `SetRGB32` e a ColorMap. A
paleta e carregada pelo `SetRGB4` de sempre.

### 2. O BPLCON2 tem dois jeitos de estar errado, e eu achei os dois

**O sentido do PFxP e o oposto do que parece.** 4 poe o playfield
ATRAS dos oito sprites - e o que o Intuition usa, porque o ponteiro do
mouse tem de ficar na frente - e 0 o poe na frente. Com 4, o fundo
desenhou por cima do texto do titulo.

**O bit 9 e o KILLEHB, e nao e opcional aqui.** Seis bitplanes em
lores sao Extra Half Brite a menos que ele esteja ligado. Zera-lo
transformou as cores 32..63 da tela em copias de meio brilho das
0..31: a moldura foi de cinza a dourado e o texto de laranja a azul.
A tela tem seis planos, entao esse bit fica.

### 3. O sprite nao parava onde o campo para

Os dados tem 208 linhas, uma folga de um tile para o scroll vertical
usar; o campo tem 192. O `VSTOP` seguia a altura dos dados e o
quadriculado atravessava o placar. Agora para em `BN_BGSPR_SHOWN`.

### 4. E a ultima escrita de posicao ficava valendo

Escrever `SPRxPOS` recomeca um sprite, entao a ultima da lista o
mantinha aceso linha abaixo. Passada a ultima linha do campo, os
quatro recebem posicao e controle zero.

### O que esta funcionando, visto na tela

Fundo quadriculado azul, atras dos tijolos e do texto, deslizando
sozinho, sem encostar no placar, com a paleta do jogo intacta.

O deslize foi medido comparando duas capturas a 400 ms: o padrao
andou 4 px na imagem, com a janela em cerca de 1,8x, o que da os 2 px
do Amiga que 20 quadros a uma fase cada quatro produzem.

### Como isto foi testado

O WinUAE passou a ser rodado daqui: config propria, ADF proprio e uma
pasta montada onde o `startup-sequence` despeja a saida. Nada da
instalacao do usuario e tocado. A janela do emulador e capturada pelo
seu proprio handle, entao o que entra na imagem e so ela.


## v0.72 - achado: a ColorMap tem 64 entradas e eu pedi a 68

A medida da v0.71 apontou o lugar em uma rodada. A ultima linha antes
do Guru foi:

```
bg: setting the sprite colours (SetRGB32)
```

### O que estava errado

`SetRGB32(vp, 68, ...)`. A tela tem **seis bitplanes**, entao a
ColorMap que o Intuition lhe deu tem **64 entradas**. O `SPRBANK` me
deu um indice de cor - 68 - que essa ColorMap nao tem, e escrever
depois do fim dela levou a memoria junto. O `#8000000B` nao era a
instrucao errada: era a memoria ja destruida quando a CPU chegou la.

Isto desfaz uma coisa que eu disse ao propor o caminho. Falei que o
`SPRBANK` daria aos sprites um banco de cores livre "onde seis
bitplanes nunca chegam", e e verdade **no hardware**. O que nao e
verdade e que se chegue la pela ColorMap do sistema: ela tem o tamanho
da tela, nao o da paleta do chip.

### Como ficou

As cores saem da ColorMap e vao para a copperlist, que e por onde o
R-Type 2 e o Risky Woods sempre as escreveram.

Acima de 31, AGA chega a uma cor pelo banco do `BPLCON3`: o banco e o
indice dividido por 32, e `COLOR00..31` passam a enderecar esse banco.
As nossas seis estao todas no banco 2, entao e um seletor, seis
escritas e o seletor de volta.

Elas vao no **fim** da lista, passada a ultima linha que se ve. Os
registradores de cor guardam o que recebem, entao uma passagem os
acerta de vez; e deixar o `BPLCON3` com qualquer coisa so importa dali
ate o topo do quadro seguinte, onde o Intuition escreve o dele. E o
que faz isto nao custar nenhum palpite sobre os bits do `BPLCON3` que
nao sao meus.

Com isso somem do codigo, de uma vez: `SetRGB32`, a dependencia de
V39 para cor, e a ColorMap. Sobram cinco chamadas de
`graphics.library`, todas anteriores ao AGA.

A versao imprime o numero que explica tudo, para a proxima captura
mostrar a prova:

```
bg: the screen's colour map holds 64 entries, the sprites want colour 68
```

Os tres botoes da v0.71 continuam: `nobg`, `bg1`, e nada para o cheio.


## v0.71 - medir o Guru da v0.70

A v0.70 morreu no A1200 com **erro #8000000B** antes de a tela do
titulo aparecer. `8000000B` e a excecao de linha-F: a CPU encontrou
uma instrucao `1111` onde devia haver codigo, que e o que se ve quando
o salto foi para dados ou quando a memoria ja estava corrompida.

### O que a inspecao descartou

Conferi os seis offsets de `graphics.library` que escrevi a mao
contra os pragmas do NDK, um a um:

| | pragma | offset | registradores |
|---|---|---|---|
| CBump | 0x16e | -366 | a1 |
| CMove | 0x174 | -372 | a1, d0, d1 |
| CWait | 0x17a | -378 | a1, d0, d1 |
| FreeVPortCopLists | 0x21c | -540 | a0 |
| UCopperListInit | 0x252 | -594 | a0, d0 |
| SetRGB32 | 0x354 | -852 | a0, d0-d3 |

**Todos certos.** A contagem da lista tambem fecha: emito 5 386
instrucoes e peco 5 392. Nada saltou aos olhos, e adivinhar mais seria
so gastar o tempo de quem testa.

### Entao a maquina que mede

Cada etapa da abertura se anuncia antes de correr, e o Guru derruba o
programa mas deixa o que o Shell ja imprimiu. A ultima linha na tela e
a etapa que matou.

E um botao de tres posicoes, lido antes de o frontend abrir:

```
Breaker nobg   0  nada e montado, o fundo fica nos bitplanes
Breaker bg1    1  uma exibicao por sprite: 64 dos 256 px do campo,
                  e uma lista de ~780 instrucoes em vez de ~5 390
Breaker        2  tudo
```

Se **1** roda e **2** nao, o tamanho da lista de copper e a culpa. Se
nenhum dos dois roda, sao os sprites em si. Se **0** roda, o resto do
jogo esta inteiro e o problema esta todo nesta adicao.

### Um erro de entrega

A v0.70 se anunciava como **v0.69**: `BN_VERSION` e um `#define` que
eu nao atualizei. Nao muda o binario em nada, mas e um numero errado
na tela de quem testa, e foi assim que a captura chegou confusa.


## v0.70 - o fundo quadriculado passa para os sprites

O quadriculado azul sai dos bitplanes e passa a ser desenhado pelos
sprites do hardware, que o fazem deslizar sozinho. O campo, os tijolos
e a bola nao mudaram em nada.

### A reconciliacao que faltava

A conta de cor que ficou por explicar na entrada anterior estava
errada, e o erro era meu: **uma linha de mapa cobre oito linhas de
tela**. O renderizador anda com `line + (y >> 3)` e usa `y & 7` como
linha de pixel; eu varri `line + y`, ou seja oito vezes a area certa.
Refeita a conta, a medida do dual playfield continua negativa (frente
37 cores, fundo 34), so que agora pelo numero certo.

### O que a medida mostrou

| | |
|---|---|
| cores do fundo | 4: preto, `#000055`, `#0000AA`, `#0000FF` |
| periodo do padrao | 16 por 16 pixels |
| tiles que o compoem | 4: `EE`, `EF`, `FE`, `FF` |
| telas que o contem | **167 de 170** |

Quatro cores e o que um sprite tem: dois bitplanes, tres cores e o
transparente, com o preto caindo no `COLOR00` por tras de tudo.

### Como ficou

Quatro sprites de 16 px, cada um mostrado quatro vezes na mesma linha
pelo copper, cobrem os 256 px do campo. Os quatro leem **o mesmo
buffer** - o truque do R-Type 2, onde `SPR4PT` e `SPR0PT`. O
deslocamento lateral tem 16 fases prontas, 13 440 bytes que ficam em
Fast quando ha; rolar e copiar 840 bytes para o buffer que o hardware
le, uma vez a cada quatro quadros.

`FMODE` fica intocado: os sprites largos de AGA resolveriam a
multiplexacao de uma vez, mas esse registrador tambem comanda o fetch
dos bitplanes, e erra-lo estraga a tela inteira. Com 16 px, o pior que
um erro faz e o fundo ficar feio.

O que **precisa** de AGA e o `SPRBANK` do `BPLCON4`. Sem ele os
sprites leriam as cores 20 a 27, que estao entre as 59 do jogo; com
ele vao para as 16 que comecam em 64, onde seis bitplanes nunca
chegam. As cores sao escritas com `SetRGB32`, e duplicadas nos dois
pares usados - a mesma duplicacao que a copperlist do R-Type 2 faz.

O buraco nos bitplanes e um teste por celula, nao por pixel:
`bn39_set_bg_transparent` aprende os quatro tiles da unica tela que so
tem quadriculado, e o renderizador escreve cor 0 onde eles aparecem.

### O que o host pode garantir, e o que nao pode

Dois testes novos, a suite vai a 57. Garantem que o padrao e de quatro
cores, que os dois bitplanes o devolvem pixel a pixel, que as 16 fases
sao rotacoes e todas diferentes, que as palavras de controle codificam
a posicao com o bit impar em `SPRxCTL`, que as 16 exibicoes ladrilham
o campo sem buraco nem sobra, que nenhum sprite e reposicionado antes
de terminar de desenhar, e que o buraco nos planos acerta exatamente
os tiles do fundo.

**O que nenhum deles alcanca** e se o copper chega antes do feixe, e
se o `DIWSTRT` desta tela e mesmo `0x81`/`0x2C`. Se o fundo sair
deslocado no A1200, e essa constante - `BN_BGPLAN_DIW_X` em
`src/aga/bn_bgsprite_plan.h` - a primeira coisa a conferir.

Se qualquer parte falhar ao abrir, o jogo fica com o fundo de sempre:
isto e um acrescimo, nao uma dependencia.

### Um erro que a suite pegou

A primeira versao desta mudanca acrescentou tres campos ao
`BN39_Renderer` e **deixou de limpa-los em `bn39_palette_init`**.
O renderer e muitas vezes um local que ninguem zerou, entao uma pilha
que calhasse de ter um 1 em `bg_transparent` ligava o buraco nos
bitplanes sozinha, com uma tabela de tiles feita de lixo. Quem
derrubou foi `test_bn40_scroll_pipeline`, que declara o renderer na
pilha. `bn39_palette_init` agora zera os tres, e `test_bgsprite`
enche o renderer de `0xFF` antes de chama-lo para que isso nao volte.

```
binario   149 804 -> 157 352 bytes   (+7 548)
```


## 2026-12-15 - o R-Type 2 confirma o caminho, e corrige uma coisa que eu disse

Indicado o estudo do Codetapper sobre o R-Type 2
(codetapper.com/amiga/sprite-tricks/r-type-2/). Ele faz exatamente
isto: o fundo de quase todos os niveis e **um padrao de 64 px
desenhado com os sprites do hardware**, nao com bitplanes. Com os
sprites desligados o jogo fica parecido com a versao de Atari ST.

### Onde eu estava errado

Eu disse que os sprites dariam "16 cores que nao disputam nada com as
64 dos planos". **Nao e bem assim.** As cores de sprite sao por
**par**: cada par tem 3 cores mais o transparente. Oito sprites sao
quatro pares, ou seja **12 cores distintas**, nao 16 - e 15 se um par
for "attached", ao custo de o par passar a cobrir metade da largura.
O banco de 16 que o `SPRBANK` do `BPLCON4` escolhe em AGA e o lugar de
onde as cores saem; a divisao por pares continua valendo dentro dele.

O R-Type 2 mostra isso de forma limpa: a copperlist dele escreve as
**mesmas tres cores quatro vezes**, nas cores 17-19, 21-23, 25-27 e
29-31, uma para cada par, justamente porque quer o mesmo padrao em
todos.

Para o nosso caso nao muda nada de pratico: o quadriculado tem 3
cores alem do preto, e 3 e o que um par da. Mas a afirmacao estava
errada e fica corrigida.

### Dois truques que valem

**Ponteiros compartilhados.** No R-Type 2, `SPR4PT = SPR0PT`,
`SPR5PT = SPR1PT`, e assim por diante: sprites diferentes lendo o
mesmo buffer. Com isso o nosso fundo inteiro cabe em **um buffer so**:

```
sprites de 64 px (AGA) para os 256 px do campo   4, ou 5 com folga
bytes por linha                                  16
buffer de 208 linhas                             3 328 bytes
todos os sprites apontando para ele              3 328 bytes no total
```

Eu tinha calculado 13 312 bytes supondo um buffer por sprite. Sao
3 328.

**Multiplexacao por copper.** O R-Type 2 posiciona os 8 sprites,
espera o feixe passar e **reposiciona os mesmos 8 mais adiante na
mesma linha**, cobrindo 288 px com sprites de 16. Nos nao precisamos
- 5 sprites de 64 px ja cobrem os 320 da tela de uma vez - mas vale
saber que da, e que custaria ~4,6 KB de copperlist.

**E o liga-desliga.** Eles deixam a copperlist comecando por um salto
que pula a secao dos sprites, e trocam esse salto por um `NO-OP`
quando o fundo deve aparecer. Instantaneo, sem tocar no DMA.

### O que o R-Type 2 gasta e nos nao

Os 50 KB de Chip dele vem de **16 copias do padrao, cada uma
deslocada um pixel**, para rolar com precisao de pixel. Precisa disso
porque o padrao tem 64 px e cada sprite de 16 mostra um quarto
diferente: mover um pixel muda o conteudo de cada sprite.

O nosso padrao tem **16 px** e cabe inteiro, repetido, dentro de um
sprite de 64. Mover todos os sprites juntos de 0 a 15 px pelo
`SPRxPOS` desliza o padrao sem trocar dado nenhum, e no 16 volta ao
0 sem que se veja. **Sem copias, sem os 50 KB.**

### Custo de DMA

| sprites | ciclos por linha | de 226 |
|---|---|---|
| 4 | 16 | 7,1% |
| 5 | 20 | 8,8% |


## 2026-12-15 - branch dual-playfield: o fundo por sprites, sim

Perguntado se dariam os sprites, em vez do segundo playfield, e se
eles trariam 16 cores separadas. **Dao, e trazem.** O caminho e muito
mais barato que o dual playfield e nao pede nada da arte.

### O fundo, renderizado e medido

Renderizei a linha de mapa 0 pelo pipeline de verdade
(`tools/render_screen.c`): e o quadriculado puro, sem tijolo nenhum.

```
cores:    4 - preto, #000055, #0000AA, #0000FF
periodo:  16 por 16 pixels
largura:  252 px de azul, dentro dos 256 do campo
```

**Quatro cores e o que um sprite do Amiga tem**: dois bitplanes, tres
cores mais o transparente. O preto do fundo nem precisa do sprite -
cai no COLOR00 por tras de tudo.

### As contas

| | |
|---|---|
| largura de um sprite AGA em lores | ate 64 px (FMODE) |
| sprites para cobrir os 256 px do campo | **4** |
| sprites livres | 7 - o Intuition usa o 0 para o ponteiro |
| bytes por linha de sprite | 16 (64 px x 2 planos) |
| Chip para 208 linhas x 4 sprites | **13 312 bytes** |
| ciclos de DMA por linha | 4 por sprite, 16 ao todo, de 226 |

O scroll horizontal e `SPRxPOS` de 0 a 15 e volta ao 0 - o padrao se
repete a cada 16 px, entao o salto nao se ve. O vertical e somar 16
bytes ao ponteiro dos dados. Nenhum dos dois toca no renderizador do
mapa.

### As 16 cores separadas

Em AGA o `SPRBANK` do `BPLCON4` escolhe de qual banco de 16 da paleta
de 256 os sprites tiram as cores. Os bitplanes do jogo usam 59, ou
seja os bancos 0 a 3; os sprites podem usar o banco 4 em diante. Sao
**16 cores que nao disputam nada com as 64 dos planos** - exatamente
o que a pergunta supunha.

### O que precisa mudar no jogo

Uma coisa so, e pequena: hoje o quadriculado esta **nos bitplanes**.
Para o sprite aparecer por tras, o `render_scanline` tem de escrever
cor 0 onde o mapa pede um tile de quadriculado, em vez do padrao.

### Uma ressalva sobre a medida

Tentei confirmar as 4 cores por um segundo caminho, replicando
`bn39_tile_at` num programa a parte, e ele devolveu 22 cores para a
mesma tela. A imagem renderizada pelo pipeline real e que vale - e a
que o jogo desenha - mas a divergencia e minha e nao esta explicada.
Hoje ja errei duas contagens de cor, entao fica registrada em vez de
varrida para debaixo do tapete: antes de escrever o primeiro sprite,
reconciliar os dois caminhos.

## 2026-12-15 - branch dual-playfield: a medida diz que nao cabe

Primeiro passo do fundo com rolagem propria, num ramo separado para
nao misturar com a v0.69. A conclusao chegou antes do codigo, e ela e
negativa - com dois enganos meus pelo caminho, os dois por medir mal.

### O que eu disse errado

Afirmei que "os padroes do mapa usam 19 cores" e que, por isso, "as
cores nao sao o obstaculo". **Os dois estavam errados.**

A pagina de 64 KiB nao e um atlas de 64 cores: e a VRAM de SCREEN 8,
um byte por pixel, valores de 0 a 255. Meu contador descartava tudo
acima de 63, e as 19 cores eram so as que calharam de cair embaixo
desse corte. O numero certo, contado sobre a pagina inteira, e **59** -
que e exatamente o que `bn39_palette_init` sempre devolveu, e que eu
tinha na frente dos olhos sem reconciliar com o meu 19.

### A estrutura, agora olhada de verdade

Renderizei a pagina e os 256 tiles para uma imagem antes de continuar:

- tiles de **8x8**, padroes em 0x0000..0x3FFF, agrupados em blocos de
  oito; o mapa, em 0x8000, escolhe blocos;
- o atlas esta arrumado em tijolos de **16x16** (dois por dois tiles):
  32 tijolos de jogo nas quatro primeiras linhas, depois moldura,
  quadriculado, e os enfeites das telas;
- cada tijolo sozinho usa 4 a 8 cores. Essa parte era promissora.

### O numero que decide

AGA da no maximo **quatro bitplanes por playfield**: 16 cores de cada
lado. Separando os tiles 0..63 (tijolos) de todo o resto (moldura,
quadriculado, enfeite) e contando tela a tela, janela de 192 linhas:

```
pior tela:  frente 35 cores,  fundo 38 cores
melhor:     frente 13,        fundo 14
```

**Nao cabe.** Nem com folga nem apertado: cada camada quer 6 planos
onde o dual playfield oferece 4. A tela inteira, sem separar, vai de
22 a 47 cores.

`tools/dualpf_colors.c` faz essa conta e `tools/dump_tiles.c` despeja
o atlas numa imagem; ficam no ramo para quem quiser refazer a medida.

### O que seria preciso

Quantizar a arte para 16 cores por camada - de 35 e de 38. Nao e
trabalho de codigo, e de arte: 32 tijolos que hoje tem sombra propria
teriam de passar a dividir uma paleta de 16. O resultado muda de cara,
e so olhando para decidir se vale.

Nada disso esta no ramo ainda: ele tem as duas ferramentas de medida e
esta entrada, e nenhuma linha do jogo foi tocada.


## 2026-12-15 - v0.69: fora os marcadores e os medidores

Pedido: tirar do jogo a instrumentacao que guiou as oito versoes
anteriores. Ela cumpriu o que tinha de cumprir - foi ela que achou o
travo da bola, o ruido da musica, o slide show do Game Over e,
agora ha pouco, o `OSERR_TOODEEP` do disquete - e nada se perde ao
tira-la: as medidas estao neste CHANGELOG e o codigo esta no git,
tag a tag.

Saiu:

- as 28 funcoes de leitura (`bn_frontend_worst_lines`,
  `bn_frontend_why`, `bn_frontend_revive_*`, `bn_frontend_stage_*`,
  `bn_frontend_music_*`, `bn_frontend_mem_kind`, ...);
- o relogio de feixe inteiro: `beam_line()`, `raster_tick()`,
  `VPOSR`/`VHPOSR`, `BEAM_TICKS`, `PAL_TICKS`;
- as marcacoes de estagio (`bn_frontend_stage_mark`), o
  `bn_frontend_frame_begin` e o `bn_frontend_reset_meter`;
- a contagem de campos por servidor de vblank, que depois da
  remocao acima ja nao tinha quem a lesse, e com ela o proprio
  servidor;
- a medida dentro do servidor de musica, que agora so tica a musica e
  atualiza Paula;
- o resumo do fim, menos as quatro linhas que dizem como foi a
  partida (pontos, vidas, tijolos, rolagens).

Ficou o que faz trabalho. `bn_frontend_wait_frame()` virou o
`WaitTOF()` que ela sempre foi por baixo, e a mensagem de erro da
tela continua inteira - essa nao e medida, e o que o jogo diz quando
nao consegue abrir.

```
            v0.68       v0.69
binario     155 732     149 804 bytes   (-5 928, -3,8%)
```

Suite host 55/55, que como sempre nao ve `src/amiga/`; quem valida
esta limpeza e o `BUILD.BAT` e a revisao do diff, feita linha a linha
procurando remocao que nao fosse medida.


## 2026-12-15 - v0.68: ligar o AGA antes de pedir a tela

A instrumentacao da v0.67 respondeu de primeira:

```
ERROR: no screen: 320 by 212 deep 6; by id 7 (too many bitplanes),
any id 7 (too many bitplanes); chip 1606744, largest 1606616
```

**Codigo 7 pelos dois caminhos**, e 1,6 MB de Chip livre - entao nao e
memoria, e nomear o modo nao bastou. O sistema simplesmente nao aceita
seis bitplanes.

Minha hipotese da v0.67 estava meio certa: e profundidade mesmo, mas a
causa nao era o modo herdado, e sim **o que a graphics.library acha que
tem dentro da maquina**. Em lores, um chipset ECS para em cinco
bitplanes; e a biblioteca so sabe que ha AGA ali quando alguem lhe
diz.

Quem diz e o `SetPatch`, chamando `SetChipRev()`. Rodando pelo
Workbench o `SetPatch` ja passou e o jogo abre a tela; dando boot
direto no disquete nao ha `SetPatch` nenhum, a biblioteca fica com a
resposta conservadora, e o Intuition recusa com `OSERR_TOODEEP`.
Isso explica o jogo funcionar por um caminho e nao pelo outro **com o
mesmo binario**, que era o fato mais estranho do relato.

Entao o jogo faz a mesma chamada, antes de abrir a tela:

```c
if (GfxBase->LibNode.lib_Version >= 39u)
    (void)SetChipRev((ULONG)SETCHIPREV_BEST);
```

`SetChipRev` e o vetor **-888** da graphics.library (o pragma do NDK
da 0x378) e existe a partir da V39, dai a guarda de versao.
`SETCHIPREV_BEST` pede o melhor que o hardware tiver, entao num 500 de
verdade ela nao inventa AGA.

O jogo passou a dizer, no resumo e na mensagem de erro, o
`ChipRevBits0` antes e depois - bit 0 Agnus hires, 1 Denise hires,
**2 Alice e 3 Lisa, que sao os do AGA**:

```
screen       by display id, chiprev 3->15
```

3 e ECS; 15 e AGA.

### E o disquete aceita um SetPatch de verdade

A chamada acima e a que o `SetPatch` faz, mas se alguma maquina ainda
precisar do comando inteiro, agora basta **largar uma copia do
SetPatch na raiz do disquete**. O `startup-sequence` passou a ser:

```
IF EXISTS SetPatch
  SetPatch QUIET
ENDIF
Breaker
```

Ele usa o SetPatch se encontrar um e segue sem ele se nao houver. Nao
da para embarcar um: o SetPatch e da Commodore.

Se a tela ainda faltar, a mensagem agora traz
`chiprev X->Y` e a versao da graphics junto dos codigos, e a leitura
seguinte diz se a chamada pegou e o problema e outro.


## 2026-12-15 - v0.67: a tela pedida pelo nome do modo

O disquete da v0.66 da boot, roda o `startup-sequence` e o jogo chega
a imprimir o banner. Ai para:

```
Breaker Native v0.66 - original MSX2 Breaker on Amiga AGA
ERROR: OpenScreen failed
Breaker failed returncode 20
```

Pelo Workbench, o mesmo binario abre a tela e joga normalmente.

### O que o jogo pedia

`OpenScreen()` com uma `struct NewScreen` - a chamada de 1985. Nela o
unico modo que existe e o campo `ViewModes`, que estava em 0, e com
isso o modo da tela **vem do que o sistema estiver mostrando**. Com o
Workbench de pe, esse modo e um modo AGA e os seis bitplanes cabem.
Dando boot direto no jogo, sem Workbench nenhum, o modo herdado e
outro, e seis bitplanes em lores nao cabem num modo ECS - onde o teto
e cinco.

### O que passou a pedir

`OpenScreenTagList()`, com `SA_DisplayID` dizendo **PAL lores**
(0x00021000) em vez de herdar, e `SA_Depth 6`. Num A1200 o chipset e
AGA e esse modo aceita ate oito planos.

Tres caminhos, nesta ordem, e o jogo diz no fim qual serviu:

```
screen       by display id
```

1. a chamada por tags com o modo nomeado;
2. a mesma sem nomear o modo, caso este Kickstart nao conheca o id;
3. a `OpenScreen` de 1.3, que e o que a v0.66 fazia.

### E se eu estiver errado

A hipotese acima e minha; nao tenho a maquina para confirma-la antes
de entregar. Entao a falha passou a dizer por que, em vez de so
"failed": `SA_ErrorCode` devolve o motivo do Intuition, e a mensagem
traz os dois codigos, por extenso, com a Chip livre e o maior bloco.

```
no screen: 320 by 212 deep 6; by id 7 (too many bitplanes),
any id 7 (too many bitplanes); chip 1551360, largest 1044480
```

Se vier `too many bitplanes`, a leitura e que o modo nomeado tambem
esta sendo tratado como ECS. Se vier `unknown display mode`, o id
esta errado para este Kickstart. Em qualquer caso a proxima versao
sai com a resposta, nao com outro palpite.


## 2026-12-15 - v0.66: o disquete da v0.65 nao montava

O A1200 recusou a imagem da v0.65 com

```
Breaker has a checksum error on disk block 1189
```

O bloco 1189 e o diretorio `s`. O erro e meu e tem duas metades, e a
segunda e a que importa.

**A primeira:** `link()` escreve o bloco do arquivo na tabela de hash
do diretorio e **nao refazia o checksum do diretorio**. O root escapou
por acaso, porque `finish()` o soma depois de todos os links; o `s`,
somado dentro de `make_dir()` e so depois preenchido, ficou com o
checksum do estado anterior. Uma linha.

**A segunda, que e a seria:** o `verify_adf.py` deu tudo certo. Ele
conferia o checksum do root, do cabecalho do arquivo e do bitmap - e
**nao o do diretorio**. Eu escrevi um verificador para nao confiar no
gerador e deixei de fora justamente o bloco que o gerador estragava.
E o mesmo buraco da v0.60, quando instrumentei cinco motivos para a
copia do campo e deixei o sexto sem contar.

Entao desta vez consertei o verificador **primeiro**, e rodei contra a
imagem que eu havia entregue antes de tocar no gerador:

```
every structural block
  FAIL all 9 checksum (bad: 1189 (/s))
       reached: /Breaker, /s, /s/startup-sequence
```

Ele aponta o mesmo bloco que o AmigaDOS apontou. So entao arrumei o
`link()`.

O verificador agora **anda a arvore inteira** a partir do root - cada
diretorio, cada cadeia de hash, cada cabecalho e cada bloco de
extensao - e exige checksum de todos, dizendo quantos conferiu e
listando os nomes que alcancou. Nao e uma lista de blocos escolhidos
por mim.

O jogo nao mudou da v0.64 para ca.

### Um achado no caminho, que registro sem ter a resposta

Ao comparar o binario da arvore com o da extracao limpa, eles
diferiram em **4 bytes** - a primeira vez que isso acontece no
projeto. Nao era corrupcao: o VBCC tinha escolhido `a0` onde a outra
compilacao escolheu `a1`, nas mesmas quatro instrucoes
(`2f48`/`206f`/`2f10` contra `2f49`/`226f`/`2f11`). Codigo
equivalente.

Entao medi o determinismo em vez de supor: **quatro compilacoes
seguidas, em dois diretorios e em processos diferentes, deram
binarios identicos**, e a extracao limpa agora bate com a arvore ao
byte. A compilacao divergente foi uma anterior, do mesmo commit, e
**nao sei dizer por que divergiu**. O `BUILD.BAT` e uma chamada unica
de `vc` que compila e liga de uma vez, sem objetos intermediarios,
entao nao foi reaproveitamento de `.o` antigo; nao ha nenhum na
arvore.

O que entrego vem do binario reprodutivel. A imagem foi refeita a
partir dele, e as duas imagens - a desta arvore e a da extracao -
guardam o mesmo executavel: cada uma foi conferida contra o binario
do outro build, trocado.


## 2026-12-15 - v0.65: um disquete que da boot

Pedido um ADF. O jogo nao mudou nesta versao; o que mudou e que agora
existe um disquete de 880K que da boot num A1200 de fabrica.

Nao ha `xdftool` nem nenhuma ferramenta de ADF nesta maquina, entao
`tools/make_adf.py` monta a imagem do zero:

- **Boot block** com o codigo padrao do AmigaDOS: acha `dos.library`
  entre os residentes da ROM com `FindResident` e entrega o controle
  ao `RT_INIT` dela, que monta o disco e executa
  `s/startup-sequence`. A assinatura e `DOS\1`, FFS, que o Kickstart
  2.0 em diante tem na ROM. O checksum e a soma com vai-um circular
  que precisa dar tudo-um.
- **Root block** em 880, bitmap em 881, tabela de hash de 72 entradas.
- **File header** mais blocos de extensao: a tabela de um header cabe
  72 blocos e o executavel ocupa 302, entao a cadeia tem um header e
  quatro extensoes. Os blocos entram na tabela **de tras para frente**,
  que e a convencao do sistema de arquivos.
- **Bitmap** com um bit por bloco a partir do 2, bit menos
  significativo primeiro, 1 para livre.

Ocupa 314 dos 1760 blocos; sobram 723 KB.

### A prova

`tools/verify_adf.py` nao compartilha codigo nenhum com o gerador, de
proposito: ele anda a imagem como o AmigaDOS andaria - boot block,
root block, cadeias de hash, header e extensoes - e **compara byte a
byte** o que recupera com o executavel em disco. Confere tambem que o
`lea` do boot code aponta mesmo para `dos.library`, seguindo o
deslocamento como o 68000 faria em vez de confiar numa contagem de
bytes minha. Foi assim que peguei o unico erro do caminho, que era do
verificador: eu tinha contado 28 bytes de codigo onde ha 26.

Isso entrou na suite host como `test_adf_image`, que gera uma imagem
de um arquivo grande o bastante para precisar de blocos de extensao e
a le de volta. Sao 55 testes agora. Onde nao houver Python o teste e
pulado, nao falhado: a compilacao do alvo nao precisa de um.

`MAKEADF.BAT` gera e confere a imagem a partir do `Breaker` que o
`BUILD.BAT` deixou.


## 2026-12-15 - v0.64: a espera ate o attract cabe em 30 s

A espiral da v0.63 fechou certo, com os tijolos. Mas ela somou 3,4 s a
cada troca de tela, e o pedido foi que a espera ate o attract caiba em
**30 s no maximo**.

As telas contam `BN_MENU_TICKS` tiques de `BN_TICK_VBLANKS` vblanks, e
o ciclo anda tres telas antes da demo:

```
                 tela      ate a demo (3 telas + 2 espirais)
#1E (original)   23,56 s   77,4 s
#0C               9,88 s   36,4 s
#0A               8,36 s   31,8 s
#09               7,60 s   29,5 s   <- escolhido
#08               6,84 s   27,2 s
```

**#09.** Nove tiques dao 7,6 s por tela, e tres telas mais duas
espirais de 3,4 s somam **29,5 s**.

Duas coisas a dizer com franqueza:

**Isto e uma divergencia deliberada do original**, a unica no attract.
O original espera os mesmos 70 s que o port esperava - medi no video:
titulo 23,3 s, demo aos 76 s. A mudanca e por escolha, nao por
fidelidade.

**Encurta tambem as telas de game over e de recordes**, que contam os
mesmos tiques, de 23,6 s para 7,6 s.

E rompe a amarracao ao #1F que `SE_TEMPO_ESPERA` (AAED) le, onde o
temporizador passar de #1F e o que faz a espiral ser lenta. O port nao
le TEMPORIZADOR para isso: `bn_frontend_transition()` recebe `slow` do
retorno da propria tela, entao a espiral continua lenta quando a tela
expira, qualquer que seja a contagem.


## 2026-12-15 - v0.63: a espiral copiava a margem, nao o tijolo

A v0.62 no A1200: a espiral anda, mas **apaga a tela em vez de
cobri-la de tijolos**. Relatado com uma captura onde sobra a primeira
fileira da moldura, um pedaco do logo e, no resto, o fundo liso.

O erro e meu e e de uma linha. O original copia cada bloco da VRAM
(0,0), e a tela do MSX tem 256 por 192 com a moldura encostada na
borda: **(0,0) e um tijolo**. Aqui a tela tem 320 de largura para um
mapa de 256, e `fill_ring_margins()` pinta `BN_FIELD_X` colunas de
`pen_border` liso de cada lado. **(0,0) e margem lisa**, e era ela que
a espiral espalhava.

O tijolo que corresponde ao (0,0) do original e a primeira celula do
mapa, em **(BN_FIELD_X, 0)**.

Com a origem certa, a geometria tambem volta a ser a do original
deslocada: o mapa aqui tambem tem 256 de largura, entao a grade e de
**14 colunas, como la**, e nao as 18 que eu tinha calculado sobre os
320 da tela inteira. As linhas sao 11 em vez de 10 porque esta tela
tem 212 e nao 192.

```
            original      v0.62 (errado)   v0.63
origem      VRAM (0,0)    (0,0) = margem   (32, 0) = tijolo
grade       14 x 10       18 x 11          14 x 11
blocos      154           216              168
duracao     3,1 s         4,3 s            3,4 s
cobre       x 16..240     x 16..304        x 48..272
```

A faixa coberta agora para dentro da moldura dos dois lados - x 48 a
272 dentro de um mapa que vai de 32 a 288 - como o original para
dentro da sua.


## 2026-12-15 - v0.62: a espiral de tijolos que faltava nas trocas de tela

Dois relatos, de uma gravacao do original (`jogo.mp4`, 400,7 s):
o attract demora demais a comecar, e as trocas de tela deviam ter uma
animacao de blocos cinza se fechando.

### O tempo do attract esta certo - medido

Detectei no video os momentos de tela uniforme, que sao o fim de cada
transicao, e cronometrei:

```
original                               port
titulo       7,2 s a 30,5 s = 23,3 s   23,6 s  (#1E tiques de #26 vblanks)
titulo ate a demo   7,2 s a 76 s = 69 s   70,8 s  (tres telas de 23,6 s)
```

**Sao os mesmos tempos.** A espera nao e maior do que a do original. O
que o original tem e o que a faz passar: **4,3 s de animacao em cada
troca**, que o port cortava seco. Tres cortes secos de 23,6 s parecem
mais longos do que a mesma espera entrecortada por animacao.

A estrutura difere um pouco: no original a segunda tela dura 28 s e as
seguintes passam em 1 a 3 s, enquanto aqui as tres duram 23,6 s cada.
O total da no mesmo.

### A animacao: TRANSICAO (AAF9)

O disassembly a chama de "efeito de troca de tela em espiral com
COPY_VRAM". Anda uma espiral de blocos de 16x16, copiando cada um da
VRAM (0,0) - o primeiro tijolo da moldura, que nenhum passo sobrescreve
porque a espiral comeca em x 16. A grade do original e 14 por 10 numa
tela de 256 por 192: **154 blocos**. `SE_TEMPO_ESPERA` (AAED) espera um
quadro por bloco **so enquanto TEMPORIZADOR esta em #1F ou mais**, ou
seja, a espiral e lenta quando a tela expirou e instantanea quando o
jogador encerrou.

Andei a espiral do original em Python e ela termina em (144, 96), o
meio da tela - que e exatamente onde o ultimo pedaco de imagem some no
video, aos 34,8 s.

Esta tela e 320 por 212, entao a grade e 18 por 11 e a espiral tem
**216 blocos: 4,3 s a um bloco por quadro**, que e a duracao que medi
no video do original. A moldura fica de fora, como la, e as quatro
linhas abaixo de y 208 tambem sao moldura.

A copia de cada bloco cai no caminho alinhado que a v0.59 criou - 16
pixels sao 2 bytes inteiros -, entao custa 32 movimentos de byte por
plano, nao 16 read-modify-writes por linha.


## 2026-12-15 - v0.61 no A1200: o travo acabou, e o jogo chegou a 2,4%

```
Breaker Native v0.61
frames 4665, mean 165 of 313, worst 985, late 113 (2,4%)
  logic 4,8  scroll 17,4  copy 53,9  audio 1,0  hud 11,4  object 77,3
ball back 128 frames, 0 late, 0 field copies, worst 228 lines
  in worst  logic 21 scroll 0 copy 106 hud 20 object 79
copy marks  rebase 1, ring jump 0, buffer behind 0, brick 5, scene 375, objects 0
band puts   546 strip blits over an object
field copies 13 of 4665 frames
```

### A previsao, e o quanto ela ficou curta

```
                      v0.60           previsto      v0.61
field copies    516 de 1872 (27,6%)    ~2%      13 de 4665 (0,28%)
  destes, objects       476             ~0             0
ball back, atrasados  89 de 128         -        0 de 128
ball back, copias     85 de 128        ~0        0 de 128
```

**`objects` deu zero exato** e **a janela da volta da bola deu zero
atrasados em 128 quadros**, contra 89 antes. O travo que o jogador
relatou em 2026-12-14 acabou.

As copias de campo cairam para **0,28% dos quadros**, sete vezes
melhor do que os ~2% que eu previ - eu tinha suposto que as 20
marcacoes de cena da v0.60 valeriam 40 copias, e na pratica as
marcacoes de cena se repetem dentro de um menu e sao consumidas uma
vez so na volta ao jogo: **375 marcacoes, 13 copias**.

**`band puts 546`** e a contrapartida exata: 546 vezes a tira do
placar foi reposta por cima de um objeto, cada uma no lugar do que
antes era uma copia de campo inteira.

### O jogo inteiro

```
            v0.52    v0.58    v0.60    v0.61
quadro medio  267      204      245      165
atrasados   34,6%    14,9%    32,0%     2,4%
copy        116,2     79,6    122,3     53,9
```

**2,4% de quadros atrasados**, de 34,6% quando a medida comecou. E o
melhor resultado do port, e vem de um conserto de cinco linhas num
sitio que nenhuma das medidas anteriores apontava.

O pior quadro ainda e 985 linhas, mas nao e jogo: `hud 374,3` com
`copy 313,6` e `scroll 258,9` no mesmo quadro e uma troca de cena,
onde tudo e refeito de uma vez. Os quadros de partida estao em 165 de
media e a janela da volta da bola, que era o pior caso conhecido, tem
pior de 228.

### Os motivos que sobraram

`rebase 1`, `brick 5` em 4665 quadros - raros, como o comentario do
codigo sempre disse que seriam. `ring jump 0` e `buffer behind 0`
nunca aconteceram em nenhuma das duas leituras.


## 2026-12-15 - v0.60 no A1200: os cinco motivos deram zero, e era o sexto

```
frames 1872, mean 245 of 313, worst 778, late 599 (32,0%)
  logic 4,6  scroll 20,7  copy 122,3  audio 1,0  hud 16,2  object 80,6
ball back 128 frames, 89 late, 85 field copies, worst 424 lines
  in worst  logic 4 scroll 1 copy 297 hud 20 object 99
copy marks  rebase 0, ring jump 0, buffer behind 0, brick 0, scene 20
field copies 516 of 1872 frames
```

**Os cinco motivos que instrumentei deram zero dentro da partida**, e
as 20 marcacoes de cena valem no maximo 40 copias. Sobram **476 das
516 copias sem explicacao** - 92% delas.

**O buraco era meu.** `full` tambem fica verdadeiro quando
`bn_sprite_blit_restore()` devolve zero, e eu examinei esse caminho na
v0.59, decidi que "raramente falha" e nao o contei. Os zeros dos
outros cinco foram o que o apontou.

### A causa, exata

`bn_sprite_blit_draw()` marcava a lista inteira como irrecuperavel
quando um objeto passava do pe do campo:

```c
if (dest_offset / row_bytes + plan.rows > BN39_FIELD_LINES)
    sb->block_unusable[sb->page] = 1u;
```

A bola e perdida em `by >= #BC`, 188. O desenho tira `BN_SPR_ORIGIN`,
6, entao a linha de tela e **182** - e 182 mais as 16 linhas do
sprite da **198, contra as 192 do campo**. Durante os dois segundos de
pausa a bola fica parada exatamente ali, e depois sobe devagar: **todo
quadro da pausa e da subida copiava o campo inteiro**, 297 a 385
linhas. As raquetes nao fazem isso por um triz - a RAQ2 fica em #B6,
linha de tela 176, e 176 mais 16 da 192 certinho.

E isso tambem explica `ball back 85 field copies em 128 quadros`.

## 2026-12-15 - v0.61: a faixa volta por cima do objeto, e o campo fica onde esta

O objeto que passa do pe do campo escreve na faixa debaixo dele, e a
faixa nao e cenario: o ring nao sabe repo-la. Mas **a tira do placar e
blitada por cima dessa faixa mais adiante no mesmo quadro**, sempre
que `hud_on_screen` pedir - e `restore_rect()` ja para no pe do campo
sozinho.

Entao agora o bloco e registrado normalmente, o desenho diz que tocou
a faixa, e o quadro repoe a tira por cima. O custo sai de uma copia de
campo (297 a 385 linhas) para um blit de tira, que e o que a media de
`hud 16,2` ja mostra.

Conferido nos dados dos sprites, no host: a bola ocupa as linhas 0 a
11 das 16 do padrao, entao no ponto mais baixo ela pinta ate a linha
193 - duas linhas dentro da faixa. Sao essas que a tira cobre.

### A previsao

```
                        v0.60    v0.61 previsto
field copies         516 (28%)     ~40 (2%)
  dos quais objects        476            ~0
ball back, copias     85 de 128            ~0
```

O resumo ganhou `objects` em `copy marks` - o motivo que faltava - e
`band puts`, quantas vezes a tira foi reposta por cima de um objeto.
Se `objects` vier perto de zero e `band puts` vier alto, o conserto e
exatamente este.


## 2026-12-15 - v0.59 no A1200: o Game Over voltou a ser animacao, e o travo e real

```
Breaker Native v0.59
frames 2960, mean 224 of 313, worst 945, late 722 (24,4%)
  logic 4,7  scroll 16,4  copy 107,5  audio 1,0  hud 13,4  object 81,3
music missed 0 fields, worst gap 0
music ticks 7330 of 7437 fields, mean 5,9 worst 15 lines
ball back 160 frames, 110 late, worst 505 lines
  in worst  logic 3 scroll 17 copy 385 hud 20 object 78
dma restarts 144 channel repoints
field copies 639 of 2960 frames
```

### O Game Over, medido no video

A gravacao de 134,5 s a 30 quadros por segundo poe a animacao entre
**104,87 s e 107,37 s**: 75 quadros de video para os 100 passos, ou
seja **2,5 s contra os 2,0 s teoricos** de 100 passos a 50 Hz.
**Noventa e dois por cento dos quadros de video sao diferentes do
anterior** (6 repetidos em 74) - numa captura a 30 Hz de uma animacao
a 50 Hz, o esperado e 100%, e um slide show de 12 Hz daria uns 40%.

A animacao voltou a ser animacao. Nao esta perfeita: 2,5 s em vez de
2,0 quer dizer uns 40 passos por segundo, o que bate com o passo mais
caro (o largo, 6 786 toques) ainda estourar o campo de vez em quando.

### O travo da volta da bola e real, e e a copia do campo

```
                   quadros   atrasados
janela da volta       160      110    (68,8%)
sessao inteira       2960      722    (24,4%)
```

**Quase tres vezes a taxa geral.** O relato estava certo, e o meu
palpite de que poderia nao haver travo proprio estava errado.

A decomposicao do pior quadro dessas janelas nomeia o culpado:

```
worst 505 lines:  logic 3  scroll 17  copy 385  hud 20  object 78
```

**`copy 385`** e a copia do campo inteiro, `blit_ring()`. Nao e o
placar (20 linhas) e nao sao os objetos (78). E `field copies` esta em
**21,6% dos quadros**, contra 6,0% na v0.57 e 10,3% na v0.58 - embora
as tres sessoes nao se comparem direito, porque so esta e a v0.58
chegaram ao fim das vidas.

## 2026-12-15 - v0.60: por que o campo e copiado inteiro

A v0.59 disse **o que** custa - `blit_ring()` - e nao disse **por
que** ele e chamado. `full` e verdadeiro por cinco motivos diferentes
e o contador nao distinguia nenhum deles. Agora distingue, contado no
ponto onde a decisao e tomada:

```
copy marks   rebase N, ring jump N, buffer behind N, brick N, scene N
```

- **rebase**: a janela ficou sem espaco acima e voltou ao pe dos dois
  buffers;
- **ring jump**: o ring andou mais de 16 linhas num quadro, o que nao
  e rolagem e sim o ring ter sido refeito;
- **buffer behind**: este buffer ficou mais de 32 linhas atras;
- **brick**: um segundo tijolo apagado antes de o primeiro ter sido
  reposto nos dois buffers;
- **scene**: um menu, a tela de pontuacao ou a de carregamento
  escreveu por cima.

Cada marcacao suja **os dois** buffers, entao vale duas copias. A
linha da volta da bola passou a contar as copias dentro da janela:

```
ball back  N frames, M late, K field copies, worst W lines
```

Se K for perto de M, o travo da volta da bola e copia de campo e o
motivo acima diz qual. Se K for baixo, o custo esta noutro lugar e eu
procurei no sitio errado.

**Isto nao conserta nada.** E uma versao de medida, porque eu nao sei
a causa e escolher um conserto no escuro seria pior.


## 2026-12-14 - v0.58 no A1200, e a v0.59 conserta o Game Over

```
Breaker Native v0.58
frames 7915, mean 204 of 313, worst 999, late 1183 (14,9%)
  logic 4,8  scroll 25,4  copy 79,6  audio 0,9  hud 16,0  object 78,0
music missed 0 fields, worst gap 0
music ticks 16373 of 16478 fields, mean 6,0 worst 15 lines
dma restarts 321 channel repoints
repair rects 20276 grouped, 0 single
```

**"Ficou quase 100%."** O conserto do ruido pegou.

### A previsao bateu

```
reinicios de DMA por 1000 tiques de musica
  v0.57      365
  previsto   23 na musica do jogo, 15 na do titulo
  v0.58      19,6   (321 em 16373 tiques)
```

A sessao mistura as duas cancoes, e 19,6 cai entre os dois numeros
previstos. **Queda de 94,6%.** O relogio continua limpo: `missed 0`
pela segunda versao seguida.

### Dois defeitos novos relatados

**1. A animacao de Game Over virou slide show.** Diagnosticado e
consertado aqui - ver abaixo. **Nao e regressao da v0.58**: o ultimo
commit a tocar `bn_planar_copy.c` foi `510938c` e o unico a tocar
`bn_game_over_anim.c` foi `17ac112`. A animacao sempre custou isto; o
que mudou foi o jogador ter chegado ao Game Over.

**2. Travos ao perder uma vida, quando a bola volta ao jogo.** Sem
causa confirmada. A v0.59 mede, nao conserta.

## 2026-12-14 - v0.59: a copia planar deixa de ir bit a bit

`bn_planar_copy_rect()` copiava **um pixel por vez**: duas
multiplicacoes, quatro deslocamentos e um read-modify-write para cada
pixel de cada um dos seis planos. A metade alta da animacao de Game
Over copia 224 pixels por chamada, quatro chamadas por passo, dois
passos por quadro - **16 128 toques de memoria Chip por passo**, num
020 a 14 MHz, para um passo que tem 20 ms.

### Os dois caminhos novos

**Alinhado a byte.** Quando origem, destino e largura caem em bytes
inteiros, a copia vira movimento de bytes. A metade alta e sempre
assim (x 48, largura 224): **28 movimentos de byte por plano por
linha em vez de 224 read-modify-writes**.

**Par de colunas.** A metade larga copia uma coluna de um pixel para
duas colunas vizinhas, e as quatro chamadas do original sao dois
pares que leem a mesma coluna: AE3C com AE84, AE60 com AEA8. Lendo
uma vez e escrevendo duas - e as duas escritas caem no mesmo byte
sete vezes em oito, o que as funde num read-modify-write so - o par
custa tres toques por linha por plano em vez de seis.

O que sobra e bit a bit, mas andando com ponteiros de linha em vez de
multiplicar um endereco para cada pixel.

```
toques de memoria numa animacao inteira
  metade alta   1 419 264 ->   118 272   (12,0x)
  metade larga  1 403 136 ->   760 032   (1,8x)
  total         2 822 400 ->   878 304   (3,2x)

por passo, e a animacao faz dois por quadro
  alto   16 128 ->  1 344
  largo  12 528 ->  6 786
```

O que decide se a animacao cabe no quadro e o passo mais caro, e ele
cai de 16 128 para 6 786: **2,4x no gargalo**.

### E uma medida para o segundo defeito

O som de perda segura a prioridade #3C enquanto a bola fica parada; o
quadro em que ele larga e o quadro em que a bola volta. Os 32 quadros
seguintes passaram a ser medidos a parte:

```
ball back    N frames, M late, worst W lines
  in worst    logic .. scroll .. copy .. hud .. object ..
```

Se o pior quadro dessa janela nao se destacar do pior quadro geral, o
que se sente nao e um travo da volta da bola e sim os 14,9% de
quadros atrasados que o jogo ja tem.


## 2026-12-14 - v0.58: o ruido ganha um canal so dele

O diagnostico esta na entrada da v0.57: 40% da musica do jogo e ruido,
e cada entrada e saida dele reapontava o canal, reiniciando o DMA e
reatacando a amostra 18 a 36 vezes por segundo. No PSG o bit do mixer
nao reataca nada.

### O conserto

```
partida (vozes A B)    A->0  B->1  ruido->2  efeito->3
titulo  (vozes A B C)  A->0  B->1  C->2      ruido->3  (sem efeito)
```

O canal do ruido e escolhido pela contagem de vozes da cancao, entao
nunca cai num canal que uma voz esteja usando. Ele e armado na
primeira vez que soa e **nunca mais reapontado** - so o volume se
mexe, que e exatamente o que o bit do mixer faz no PSG.

As vozes ficam com os seus canais para o tom sozinho. Uma voz que
esta so no ruido tem o canal do tom **abaixado a zero, nunca
parado**: a quadrada continua girando por baixo e a volta ao tom nao
custa reinicio nenhum. So a travessia de uma fronteira de tabela de
quadrada reaponta alguma coisa.

Tom e ruido na mesma voz passaram a tocar em dois canais e as
amostras `mixed[]` sairam. O PSG faz o AND dos seus dois geradores, o
que nao aumenta a amplitude, entao cada lado leva metade do volume da
voz. **Isso aposenta o ultimo lugar onde o ruido era afinado junto com
a nota**: no canal dedicado ele sempre roda em
`BN_AUDIO_NOISE_PERIOD`, como o gerador separado do PSG. Saem 12 KB de
Chip das tres `mixed[]`.

### A previsao, e uma correcao da previsao anterior

```
reinicios de DMA por 60 s
          v0.57    v0.58
titulo     2303       46
jogo       1096       69
```

A previsao que registrei antes de escrever o conserto dizia 456 para
o titulo, porque supunha que as `mixed[]` continuariam. Elas nao
continuaram, e o titulo cai muito mais do que eu previ: de 38
reinicios por segundo para 0,8. Na partida, de ~18 para ~1,2.

O resumo ganhou a linha `dma restarts`, para conferir. Dividida pelos
`music ticks`: previsto 23 por 1000 tiques na musica do jogo e 15 por
1000 na do titulo, contra 365 por 1000 na v0.57.

### O que isto nao conserta

O panorama. A musica continua saindo de canais fixos, e na partida a
voz A fica num ouvido e a B no outro - com o ruido agora no canal 2,
que e da direita. Continua aberto no ROADMAP.


## 2026-12-14 - v0.57 no A1200: o relogio esta limpo, e o ruido e o suspeito

```
frames 2247, mean 196 of 313, worst 862, late 217 (9,7%)
  logic 4,8  scroll 33,5  copy 68,6  audio 0,9  hud 15,7  object 72,7
music missed 0 fields, worst gap 0
music ticks 3536 of 3648 fields, mean 5,5 worst 15 lines
repair rects 6052 grouped, 0 single
window moves 560, field copies 135, hud rebuilds 58
```

### A hipotese da fome morreu

**`music missed 0 fields, worst gap 0`.** O servidor nao perdeu um
unico campo em 3536 passagens. A contagem comeca na segunda passagem,
entao o arranque sai da conta por construcao, e os 112 campos que
separam 3536 de 3648 sao exatamente o intervalo entre o contador de
campos entrar em `bn_frontend_open` e o servidor de musica entrar no
fim dele. A ambiguidade da v0.56 esta resolvida: **nao havia campos
perdidos jogando.**

Junto com os 5,5 linhas de custo medio, isso fecha o relogio: a musica
tiquetou a 50 Hz exatos no A1200, do primeiro ao ultimo compasso. A
hipotese do jogador - falta de velocidade para o motor de som - esta
**descartada por medida**. E, como o relogio e o mesmo nas duas
maquinas, a diferenca que ele ouviu entre o 020 e o 030 com JIT nao
pode vir do tique da musica.

Desempenho, de passagem: 196 de media e 9,7% de atrasados, a melhor
leitura ate agora (v0.52: 267 e 34,6%).

### A tabela de 32 amostras pegou

Tocador rodado no host por 3000 tiques de cada cancao, com
`bn_audio_period_for()` e `square_pick()` replicados:

```
musica do jogo, tiques de tom puro, por tabela
  voz A   8 =    0   16 =    0   32 = 1770  (de 1772)
  voz B   8 =    0   16 =   33   32 = 1789  (de 1824)
```

**Zero tiques na tabela de 8.** O conserto da v0.54 chegou onde
precisava chegar: o tom da melodia toca com harmonicos ate o 15o. O
timbre do tom nao e mais o que ha de errado.

### O que sobrou, e e grande: o ruido troca a fonte do DMA

A mesma corrida mediu o peso do ruido, e ele nao e um detalhe:

```
musica do jogo, 3000 tiques (60 s)
  voz A   tom 1772 tiques (vol medio 40,5/64) | ruido 1228 (24,6/64)
          237 trechos de ruido, media 104 ms
  voz B   tom 1824 tiques (vol medio 43,1/64) | ruido 1176 (19,2/64)
          294 trechos de ruido, media 80 ms

musica do titulo, voz C
          1097 trechos de ruido em 60 s, media 1,7 tique (34 ms)
```

**Quarenta por cento da musica do jogo e ruido**, em volume
comparavel ao do tom. Nao e percussao ocasional: sao ~9 ataques por
segundo somando as duas vozes.

E cada entrada e cada saida do ruido **reinicia o DMA do canal**:
`DMACON` desliga, `AUDxLC/LEN/PER` reapontam, `DMACON` religa. Medido:

```
reinicios de DMA em 60 s
  jogo    voz A 474   voz B 620      (~18 por segundo somados)
  titulo  voz C 1489                 (~25 por segundo nessa voz so)
```

**No PSG isso nao custa nada.** O bit do mixer liga e desliga a
ligacao entre o gerador e a saida; os geradores continuam correndo em
fase e nada e reatacado. Piscar o bit do ruido a 25 Hz da uma textura
aspera limpa, e e um timbre, nao um defeito.

**Na Paula, cada pisca e um transiente.** A amostra recomeca do
indice zero, com o periodo novo, enquanto o volume esta alto. Dezoito
a trinta e seis vezes por segundo, no ritmo da musica. Nenhuma
correcao de afinacao, de compasso ou de harmonico tira isso - e e a
melhor explicacao que existe hoje para uma musica que mede certo em
tudo e continua soando errada.

A medida tambem mostrou o canal que resolve: **na musica do jogo a voz
C nao toca em nenhum dos 3000 tiques.** O canal 2 esta ocioso a
partida inteira.


## 2026-12-14 - v0.56 no A1200, e a v0.57 fecha a ambiguidade que sobrou

O medidor voltou. A correcao da cadeia do VERTB funcionou.

```
frames 1243, mean 200 of 313, worst 898, late 180 (14,5%)
  logic 4,9  scroll 22,4  copy 80,3  audio 0,9  hud 13,3  object 78,9
music ticks 2788 of 2901 fields, mean 5,5 worst 15 lines
repair rects 3336 grouped, 0 single
```

### O que ja esta respondido

**O servidor nao e lento.** 5,5 linhas em media e 15 no pior, de 313
que tem um campo: 1,8%. O tique cabe no campo com folga enorme, e o
numero repetiu exatamente o da v0.55. A fome, no sentido de o
trabalho nao caber no tempo, esta descartada.

### O que nao esta, e por que a v0.57 existe

2788 tiques de 2901 campos sao 96,1%, e **nao da para saber se os 113
que faltam sao arranque ou campos perdidos jogando.** O contador de
campos entra cedo em `bn_frontend_open` e o servidor de musica so no
fim dele, depois de abrir a tela e alocar 347 KB de Chip - entao uma
diferenca e esperada. Mas 113 campos sao 2,26 s, e limpar 347 KB de
Chip num 020/14 nao chega perto disso. Os dois lados sao plausiveis e
o numero nao decide.

A v0.57 conta de dentro do proprio servidor:

```
music missed  N fields, worst gap M
```

A cada passagem ele olha quanto o contador de campos andou desde a
sua propria ultima passagem; mais de um significa que o vertical
blank veio e ele nao rodou. **Sem arranque na conta, porque a medida
comeca na segunda passagem do servidor.** `worst gap` diz se as
perdas sao esparsas ou se houve uma pausa longa - uma leitura de
disco com o exec em `Disable`, por exemplo.

Se `missed` for 0, o servidor pega todos os campos enquanto existe, e
o defeito da musica nao esta no relogio.


## 2026-12-14 - v0.56: o servidor cortava a cadeia do vertical blank

**Um defeito meu, posto na v0.53, que so apareceu na versao cuja unica
razao de existir era medir.**

As duas leituras da v0.55:

```
A1200:    music ticks 3477 of   166 fields, mean 5,5 worst  15 linhas
030 JIT:  music ticks 6460 of     5 fields, mean 0,7 worst 312 linhas
```

3477 tiques contra 166 campos. E com o contador de campos morreu o
medidor inteiro: media 0, pior 3, todos os estagios em 0,0. A
`raster_tick()` monta o relogio como `campos x 35682 + linha x 114 +
pixel`; com os campos parados o relogio so anda dentro de um campo e
volta para tras toda vez, e a guarda de monotonicidade cobra zero de
cada etapa.

### A causa

Um servidor numa das cadeias do exec diz em `d0` se a cadeia
continua: **zero, com o Z ligado, deixa os servidores abaixo
rodarem; qualquer outra coisa corta a cadeia.** O
`bn_music_server()` entrou na v0.53 com prioridade -50, na frente do
contador de campos que esta em -60, e foi declarado `void`: voltava
com o que a ultima expressao tivesse deixado em `d0`.

Na v0.53 e na v0.54 a cauda da funcao deixava zero vezes o bastante
para ninguem notar. A v0.55 acrescentou a aritmetica do feixe no fim,
a cauda mudou, e o contador desabou.

**Era sorte desde o dia em que foi escrito, e a sorte acabou
justamente na versao feita para medir.** Os dois servidores agora
devolvem `LONG` e `return 0l`.

### O que as leituras quebradas ja entregaram

O custo do servidor de musica no A1200: **5,5 linhas em media, 15 no
pior, de 313 que tem um campo** - 1,8%. Isso descarta a fome no
sentido de o tique nao caber no campo. Se ele **e chamado** em todo
campo e o que o contador quebrado impediu de ler, e e o que a v0.56
responde.

O `worst 312 linhas` do 030 e quase um campo inteiro, num so tique, e
nao se explica pela carga - fica anotado para a proxima leitura.


## 2026-12-14 - v0.56: a versao no cabecalho, para a leitura se identificar

Mesma medida da v0.55, mais uma linha que devia existir desde o
comeco.

Em 2026-12-14 duas leituras voltaram do A1200 sem a linha
`music ticks` que a v0.55 existia para imprimir, e **nada na saida
dizia qual build as tinha produzido** - nem o cabecalho, nem o resumo.
Na segunda vez veio o mesmo par de capturas, identico digito por
digito, e nem o jogador nem eu tinhamos como notar. O binario antigo e
o novo diferem em 512 bytes num diretorio e 151 016 no outro: nada que
se veja numa tela de Shell.

Agora a primeira linha diz:

```
Breaker Native v0.56 - original MSX2 Breaker on Amiga AGA
```

**Uma leitura que nao sabe dizer de que build veio nao e prova.** Esta
e a correcao de um defeito meu de empacotamento, nao do jogo: eu vinha
pedindo capturas sem ter dado ao jogador como conferir o que estava
rodando.

`BN_VERSION` sobe a mao junto com a tag do git.

### O que as duas leituras da v0.54 disseram, de passagem

```
estagio      A1200   68030 JIT
  logic        4,6       0,3     15x
  scroll      18,3       0,2     92x
  hud         15,1       0,0     sumiu
  object      78,3      45,0      1,7x
  copy       115,5      80,0      1,4x
  media        232       125
  atrasados  385 (28,1%)    0 de 1604
```

Os estagios de CPU somem no JIT; os de Blitter caem pouco, porque o
Blitter continua sendo o Blitter. E o JIT nao perde um campo:
**0 atrasados em 1604 quadros contra 385 em 1372.** Isso da peso a
hipotese do jogador sem prova-la, que e exatamente o que a linha
`music ticks` resolve.


## 2026-12-14 - v0.55: medir se o servidor de musica pega todos os campos

Versao de medida, nao de conserto. O jogador testou num 68030 com JIT
em "fastest possible" e a musica toca normal; no A1200 020/14 nao. A
hipotese dele e que falta velocidade para o motor de som.

**E uma hipotese testavel, e ate agora eu so tinha argumentos contra
ela.** A musica esta num servidor de VBlank desde a v0.53, e um
servidor de VBlank roda porque o hardware manda, nao porque o laco do
quadro deu conta. Nas v0.52 o par `bn_music_tick` mais o update custava
uns 5 linhas no estagio `audio`, ou 0,3 ms - longe dos 20 ms de um
campo. Por esse raciocinio o servidor nao pode estar sendo pulado.

Mas o raciocinio nao e medida, e o teste do jogador tambem nao e
limpo: "fastest possible" no WinUAE desliga o cycle-exact, e isso muda
como a Paula e emulada, nao so a velocidade da CPU. Entao os dois
lados precisam de numero.

O servidor agora conta:

```
music ticks   N of M fields, mean X.X worst Y lines
```

Se N bater com M, o servidor pega todos os campos e a hipotese da
fome cai - o defeito esta no caminho do som, nao no relogio. Se N
ficar abaixo, ha campos sendo perdidos e da para ver quanto o
manipulador custa.

`raster_tick()` nao serve dentro da interrupcao: ela guarda
`bn_last_tick` para a checagem de monotonicidade do laco principal, e
uma interrupcao escrevendo ali cobraria bobagem dos estagios do
quadro. O servidor le a linha do feixe por conta propria.

### O que esta medicao ja descartou, antes de rodar

- **A afinacao.** O tocador rodado sem audio nenhum, no host, da as
  notas certas: a tabela tem a nota 57 em 254, que a 1789772,5/16 da
  440,4 Hz - la de concerto. O histograma de classes de altura do
  audio gravado casa com o do original com deslocamento de **0**
  semitons.
- **O panorama.** Medido +0,496 de correlacao L-R no port contra
  +0,964 no original, o MSX sendo mono - mas o jogador pos a separacao
  estereo do WinUAE em mono e a musica continuou estranha. O panorama
  e uma diferenca real e nao e esta diferenca.


## 2026-12-14 - A v0.54 no A1200: as tabelas nao custaram nada

1753 quadros, media 201 de 313, atrasados 190 (10,8%).

```
                  v0.53    v0.54   diferenca
  media           215,0   201,0    -14,0
  scroll           50,9    36,0    -14,9
  copy             73,1    71,4     -1,7
  object           67,3    73,7     +6,4
  audio             0,9     0,9      0,0
  atrasados       13,0%   10,8%     -2,2 pp
  window moves    40,0%   27,4%    -12,6 pp
  repair rects     3817    4685   (0 single nas duas)
```

**A media caiu 14 e o scroll caiu 14,9: e a mesma linha.** O custo por
movimento de janela e 127,2 na v0.53 e 131,5 na v0.54 - igual. O que
mudou foi a partida: 27,4% de quadros com scroll em vez de 40,0%. A
v0.54 so tocou no audio, entao nao era para mudar o desempenho, e nao
mudou.

O que ela confirma e o custo das tres tabelas de quadrada: **o estagio
`audio` ficou em 0,9 linhas nas duas leituras.** 56 bytes de Chip e
nada de CPU, como previsto. O agrupamento do reparo segue em `0
single` pela segunda leitura seguida, agora com 4685 retangulos.

Falta a unica coisa que esta versao existia para mudar: como a musica
soa.


## 2026-12-14 - A quadrada ganha resolucao: harmonico 3 vira harmonico 15

O conserto do que a medicao de hoje achou. A onda quadrada tinha oito
amostras por ciclo, entao o Nyquist da propria onda era 4f: so
sobravam os harmonicos 1 e 3, o 5 dobrava para 3f e o 7 para f. Medido
contra o original, 40 s do mesmo tema: buraco de 0,37x em 1,2-1,6 kHz
onde esses harmonicos deviam estar, e grave inchado 2,14x em 117 Hz
onde eles caiam de volta.

Agora sao tres tabelas da mesma onda - 8, 16 e 32 bytes - e a nota
escolhe a mais longa que a Paula ainda consegue tocar, porque ela nao
aceita periodo abaixo de 124. As tabelas mais longas rodam
proporcionalmente mais devagar, entao o periodo so se divide:

```
nota     tabela   periodo    harmonicos
 110 Hz  32 bytes    1008     1 a 15
 220 Hz  32 bytes     504     1 a 15
 440 Hz  32 bytes     252     1 a 15
 880 Hz  32 bytes     126     1 a 15
1200 Hz  16 bytes     184     1 a 7
1800 Hz   8 bytes     245     1 e 3
```

**A melodia inteira cabe na tabela de 32**, que e o que importa: as
tres vozes vivem entre 110 e 880 Hz. So notas acima de 888 Hz descem
para 16, e acima de 1776 Hz para 8, onde o ouvido ja nao distingue os
harmonicos altos de qualquer jeito.

As tres tabelas somam 56 bytes de Chip e nao custam CPU nenhuma.

**Histerese de oito contagens na escolha da tabela.** Trocar de tabela
e apontar o canal para outro lugar, o que reinicia o DMA daquela voz;
um glissando anda o periodo um passo por tique, e sem a margem uma
nota deslizando sobre a fronteira reiniciaria a cada tique e estalaria
o caminho todo. Subir de tabela pede periodo 132; ficar na que ja
esta, 124.

O efeito sonoro fica na tabela de 8: e um blip so, e deixa-lo quieto
mantem a proxima medicao sendo sobre a musica.

Fica de fora, e esta no roteiro: as amostras de tom-mais-ruido na
mesma voz continuam a oito por ciclo, e ali o ruido e afinado junto
com a nota. O PSG tem gerador de ruido separado; a Paula tem um
periodo por canal, entao isso nao se resolve com tabela.


## 2026-12-14 - A v0.53 no A1200: o compasso esta certo, o timbre nao

Leitura de 1640 quadros. **Media 215 de 313** - eu tinha previsto 215 -
e atrasados de 34,6% para **13,0%**. O `copy` caiu de 116,2 para 73,1 e
o reparo de uns 73 linhas por quadro para uns 30.
**`repair rects 3817 grouped, 0 single`**: o agrupamento pegou em todas
as 1507 vezes, nenhuma queda para o bloco a bloco.

O jogador: "ficou bem mais rapido, mas a musica parece musica de
atari 2600". Medido, nao discutido.

### O compasso esta certo, e provado

Os efeitos por tique modulam a amplitude, entao o envelope do audio
carrega a taxa da interrupcao. Quatro janelas do video do original
(`jogo.mp4`) dao picos de envelope em **12,50 Hz** e **16,75 Hz**. Os
dois tempos do port sao MUS_TEMPO 4 (titulo) e 3 (jogo); a 50 Hz isso
da 12,50 e 16,67, a 60 Hz daria 15,00 e 20,00. A razao medida
16,75/12,50 = 1,340 contra 4/3 = 1,333, e 12,50 x 4 = 50,0 Hz.

**O original tiquetava a 50 Hz; o port nunca tiquetou** - 25,0 Hz na
v0.44, 37,1 na v0.52. A gravacao da v0.53 no A1200 da 12,50 Hz
dominante na janela inteira, igual ao original. O compasso da v0.53 e
o do original. O "atari 2600" nao e velocidade.

### O timbre: um buraco em 1,2-1,6 kHz, e a aritmetica que o explica

40 s do mesmo tema de titulo de cada lado, espectro medio normalizado:

```
     Hz   original    port   port/orig
     90    0,1658   0,2248    1,36x
    117    0,0754   0,1616    2,14x   <- grave inchado
    152    0,0564   0,0924    1,64x
    257    0,1675   0,0935    0,56x
   1241    0,0495   0,0190    0,38x   <- buraco
   1613    0,0557   0,0208    0,37x   <- buraco
   2097    0,0214   0,0217    1,01x
   2726    0,0186   0,0173    0,93x
centroide: original 549 Hz, port 419 Hz  (-24%)
```

E um buraco, nao uma inclinacao: 2097 e 2726 Hz estao em 1,0x. Uma
diferenca de cadeia de gravacao seria suave; esta e localizada.

**A causa e a resolucao da onda quadrada.** `BN_AUDIO_SAMPLE_BYTES` e
8: oito amostras por ciclo. O Nyquist da propria onda e 4f, entao so
os harmonicos 1 e 3 existem; o 5 dobra para 3f e o 7 dobra para f.
Acima de 3f, nada. Uma nota de 250 Hz devia ter 250, 750, 1250, 1750,
2250; o port da 250 e 750 e mais nada - e o que dobrou de volta
engorda o grave. **Os dois sinais medidos, o buraco e o inchaco, saem
do mesmo mecanismo.**

Nao e regressao da v0.53: a v0.53 so mudou a taxa. O timbre sempre foi
este, e agora toca na velocidade cheia, onde se ouve.

### Um suspeito descartado

A troca de oitava de `efeitos()` faz `octave_flip ^= 0x80` e toca
nota-12 quando o resultado e zero, nota+12 quando nao e - um balanco
de duas oitavas, que parecia errado. O Z80 em 8BE5 faz exatamente
isso: `xor 080h`, `ld (ix+006h),a`, `jp nz` para o +12, senao -12. **O
port esta certo.**


## 2026-12-14 - A musica sai do laco do quadro, e o reparo vira tres retangulos

Duas coisas, pelos dois lados do que o jogador relatou na v0.52: "o
jogo apresenta slowdowns mas o mais prejudicado e a musica".

### A musica agora e tocada pelo vertical blank

Ela estava presa a `bn_frontend_present()`, um tique por quadro. Com
34,6% dos quadros passando de um campo, nesses quadros a musica andava
a **25 Hz em vez de 50** - o compasso escorregava, e era isso que se
ouvia primeiro.

**E o proprio codigo ja sabia.** O comentario em `menu_frame()` dizia,
desde que a funcao existe: "On the MSX the music is driven by the
interrupt, so it plays through anything the main program is doing.
Here it is driven by the frame loop". Agora tambem e tocada pela
interrupcao, num servidor de VBlank ao lado do que conta campos para o
medidor. **Isto e mais fiel ao original, nao menos.**

`bn_music_tick()` anda por tabelas e `bn_audio_music()` escreve
registradores da Paula; nenhum dos dois chama o sistema, aloca ou
espera, que e o que um servidor de interrupcao nao pode fazer. O
efeito sonoro fica no laco, onde depende do estado do jogo, e usa o
canal 3 - a musica usa o 0, o 1 e o 2, entao os dois nunca escrevem
no mesmo registrador. As trocas de musica ficaram dentro de
`Disable()`/`Enable()`, porque o servidor roda entre quaisquer duas
instrucoes do programa principal e uma troca de cancao tem de ser um
passo so para ele.

`bn_audio_update()` perdeu o parametro da musica: ela nao passa mais
por la.

**Sairam sete `bn_music_tick()` de mao**, espalhados pelas esperas e
pelos menus, que so existiam porque cada espera tinha de tiquetar a
musica. `menu_frame()` virou uma chamada a `bn_frontend_wait_frame()`
e mais nada.

### O reparo dos objetos: 84 blits onde 18 bastam

Medido na v0.52: o reparo custa 66 das 267 linhas do quadro, em 84
blits de duas palavras por 16 linhas, a uns 54 us cada - dos quais o
blit em si sao 64 ciclos. **O que custa e o numero de blits, nao o de
bytes.**

Os quatorze sprites nao sao quatorze coisas soltas: sao tres montes
que o frontend ja conhece. O rastro e a bola sao um - as quatro
circunferencias sao as quatro posicoes anteriores da propria bola -, e
cada raquete e outro, quatro celulas de 16 pixels encostadas numa
linha. Cada monte cabe num retangulo, e um retangulo e um blit por
plana:

```
raquete:      lo..lo+10 bytes, 16 linhas  -> 5 palavras x 16
rastro+bola:  uns 8 bytes, 32 a 44 linhas -> 4 palavras x 40
```

**18 blits no lugar de 84.** Com guardas: o retangulo tem de caber em
16 palavras e 64 linhas, caber na linha, e nao passar de tres vezes a
area dos blocos que o compoem. Um monte que se desfez - a bola
saltando, o rastro esticado - cai de volta no bloco a bloco, que
sempre esta certo.

O resumo passa a imprimir `repair rects N grouped, M single`, que e
como se ve se o agrupamento esta pegando.

O desenho continua um blit por sprite por plana, porque cada um tem o
seu padrao; para ele o caminho e outro e maior, e esta no roteiro.


## 2026-12-14 - O piscar acabou

O jogador confirmou na v0.52: **as raquetes e a bola pararam de
sumir.** O defeito foi aberto na v0.49, provado quadro a quadro na
v0.50, teve a metade do cenario resolvida na v0.51 - a copia do campo
- e a metade dos objetos resolvida na v0.52 - o duplo buffer.

Responde tambem a duvida que eu tinha deixado registrada: o
`ScrollVPort()` honra a troca de `Planes[]`, e nao so o `RyOffset`.
Se nao honrasse, os dois buffers nunca teriam se alternado e o piscar
seria o mesmo.

O que segue e custo, nao defeito - com uma excecao, que o jogador
levantou no mesmo dia: **"o jogo apresenta slowdowns mas o mais
prejudicado e a musica".** Com 34,6% dos quadros atrasados e o tick
preso ao laco de desenho, nesses quadros a musica anda a 25 Hz. O
comentario em `menu_frame()` ja dizia que no MSX a musica e tocada
pela interrupcao; aqui ela nunca foi.

## 2026-12-14 - A leitura da v0.52: o modelo acertou tudo

A1200 020/14 MHz, 1 222 quadros (420 pontos, 31 tijolos, 30 rolagens):

```
frame mean    267 of 313     previsto ~245
frames late   423 of 1222    34,6%   previsto ~35%
frame parts    mean   worst  in worst frame
  logic          4,6    80,3      6,5
  scroll        50,6   275,2    265,0
  copy         116,2   339,5    160,1
  audio          5,2    24,3      4,8
  hud           19,4   344,0    313,0
  object        72,1    99,2     78,0
window moves   480 of 1222   39,3%
field copies   127 of 1222   10,4%
```

Pela primeira vez o modelo previu a leitura antes dela sair, e e o
mesmo modelo que a segunda partida da v0.51 obrigou a construir:

```
estagio copy medido                141 996 linhas
  reparo dos objetos   1 095 x 73,2  80 154
  copias inteiras        127 x 220   27 889
  sobra                               33 953
  -> ScrollVPort, uma por quadro agora:  27,8 linhas
```

27,8 linhas por chamada, dentro da faixa de 32 a 67 que a v0.51 tinha
dado. As partes somam 268,1 contra a media de 267.

### O scroll desta partida foi pesado

`window moves 39,3%` contra 15 a 23% nas partidas da v0.51 - 30
rolagens em 1 222 quadros. E por isso que `scroll` subiu para 50,6 e
nao por regressao: e o renderizador desenhando mais linhas novas.

### Onde o quadro esta agora

```
objetos: reparo 66 + desenho 72   138 linhas   52% do quadro
scroll                             51
ScrollVPort                        28
hud                                19
copias inteiras que sobraram       23
logic + audio                      10
```

**Metade do quadro sao os 168 blits de duas palavras por 16 linhas que
apagam e redesenham quatorze objetos.** E o proximo alvo, e e maior
que tudo o mais junto.


## 2026-12-14 - Duplo buffer: o quadro so aparece inteiro

O quadro passa a ser montado no buffer que **nao** esta no ar e
mostrado de uma vez no fim. Entre apagar e redesenhar nao ha mais
nada para ver.

### Por que agora, e nao antes

Na v0.50 eu calculei que o duplo buffer levaria o jogo a 25 Hz: com
dois buffers, cada um esta dois quadros atras do outro, entao uma
origem que mudou em qualquer um dos dois ultimos quadros obrigaria a
copia inteira, e ela passaria de 45% para uns 80% dos quadros. Isso
era verdade enquanto existisse copia inteira. **A v0.51 acabou com
ela** - 6,4% dos quadros, e nenhuma por causa de rolagem. O que
sobrou do duplo buffer e barato.

### O que ele custa

- Um segundo buffer de exibicao. Os dois ficaram em **724 linhas**
  cada (a folga caiu de 768 para 512 linhas, porque a copia de rebase
  agora e invisivel): 347 520 bytes de Chip nos dois, uns **458 KiB**
  de Chip no total com o ring e o resto.
- Uma lista de blocos por buffer no `bn_sprite_blit`, porque o que um
  buffer tem de consertar e o que **ele** deixou, dois quadros atras,
  e nao o que esta no outro.
- `ScrollVPort()` em todo quadro em vez de so nos que rolam, porque e
  ele que troca o buffer. Medido na v0.51: entre 32 e 67 linhas. Deve
  somar umas 30 linhas a media.

### A contabilidade

A janela e **compartilhada**: os dois buffers mostram as mesmas 212
linhas da fase, entao o `SCROLL_PASSO` a move uma vez e os dois
seguem. O que nao e compartilhado e o atraso de cada um:

- `moved` - um quadro de rolagem, para a janela;
- `shift` - tudo que rolou desde que **este** buffer foi desenhado,
  para os objetos dele e para as linhas que faltam nele.

`scene_dirty` e `hud_on_screen` viraram um bit por buffer. Um menu ou
um reinicio sujam os dois, porque quem nao foi desenhado esta tao
errado quanto quem foi. Um tijolo apagado marca os dois, e cada um
devolve as 16 linhas na vez dele.

### As raquetes passaram a ser desenhadas antes do placar

O original pinta do slot mais alto para o mais baixo - a bola e 16-17,
o placar 8-15, as raquetes 0-7 - entao as raquetes iam por ultimo. Elas
nao alcancam a faixa: a RAQ2 fica na linha 182 e tem 16 linhas de um
campo de 192, e a faixa comeca na 192. Nada se sobrepoe, a imagem e a
mesma, e elas deixam de ser a ultima coisa desenhada - era por isso
que ficavam fora da tela por 144 a 188 linhas de cada campo. Com dois
buffers isso ja nao aparece, mas a ordem fica certa e nao custa nada.

Junto: o estagio `object` passa a ser uma faixa so, que e tudo o que o
Blitter desenha.


## 2026-12-14 - A segunda partida da v0.51: o ScrollVPort estava inocente

**Retrato o que escrevi na leitura anterior.** Eu disse que
`ScrollVPort()` custava 298 linhas. A segunda partida derruba isso: o
mesmo modelo aplicado a ela da **462**. Um custo por chamada nao pode
dar dois numeros diferentes, entao o modelo estava errado.

```
                  partida 1   partida 2
frames              4 112       1 771
frame mean            218         213
frames late          1046  25%    420  24%
copy                 90,0        94,0
window moves          960  23%    272  15%
field copies          262 6,4%    127 7,2%
```

A chave esta nas duas ultimas linhas: a partida 2 tem **um terco menos
movimentos de janela por quadro** e o `copy` dela e **igual** (94,0
contra 90,0). Logo o custo nao esta no movimento da janela.

### O que esta la e sempre esteve: o reparo dos objetos, 73 linhas por quadro

Resolvendo as duas leituras da v0.46 e da v0.48 juntas - mesma
estrutura, copia pela CPU, proporcoes de copia bem diferentes (31% e
43%) - como duas equacoes em duas incognitas:

```
reparo dos objetos, por quadro        73,2 linhas
copia inteira pela CPU               260,6 linhas   (eu dizia 357)
copia inteira pelo Blitter           219,6 linhas   (eu dizia 321)
ganho real do Blitter sobre a CPU       16%         (eu dizia 10%)
```

E isso fecha as duas partidas da v0.51: `262 x 220 + 3850 x 73,2` da
339 000 das 370 000 linhas medidas, e o resto sao 32 linhas por
movimento de janela na partida 1 e 67 na partida 2. **`ScrollVPort()`
custa algumas dezenas de linhas, nao 298.**

### Por que eu nao tinha visto

Na v0.46 eu escrevi que "o reparo nao custa nada de mensuravel",
calibrando contra os 421,8 da v0.45. Mas a v0.46 **tirou as margens do
caminho da copia** no mesmo passo - 9 216 escritas de byte por quadro.
Os dois efeitos se cancelaram e o reparo pareceu de graca. Ele nunca
foi: sao 73 linhas por quadro, e durante quatro versoes elas estiveram
escondidas atras da copia.

### Onde o quadro esta hoje

```
logic      4,7
scroll    22,0
copy      94,0   dos quais ~73 sao o reparo dos objetos
audio      5,2
hud       11,7
object    76,7   e o desenho dos mesmos objetos
```

**Apagar e redesenhar quatorze objetos custa 150 das 213 linhas do
quadro** - dois tercos. Sao 168 blits de duas palavras por 16 linhas,
e cada um sai por uns 54 us: o blit em si sao 64 ciclos, o resto e o
Blitter esperando fatia de barramento entre seis bitplanes.

### E e por isso que so os objetos ainda piscam

Medindo a gravacao de 67 s, 909 quadros de jogo a 30 Hz:

- **o placar cai em 1 quadro** (era 10 em 1 019 na v0.50): a copia
  inteira praticamente nao acontece mais, e o cenario parou de piscar,
  que e o que voce viu;
- **as raquetes e a bola caem em 15**, quase sempre para perto de zero.

A conta explica exatamente isso. Dentro de um quadro, um objeto fica
fora da tela desde o reparo ate o desenho dele:

```
bola e rastro   ~100 a 130 linhas   32% a 42% do campo
raquetes        ~144 a 188 linhas   46% a 60% do campo
```

As raquetes somem por mais da metade de cada campo porque sao
desenhadas por ultimo, depois do placar. Nao e corrupcao e nao e
lentidao: e a falta de duplo buffer, agora sem a copia por cima para
esconde-la.


## 2026-12-14 - A leitura da v0.51: a copia saiu, o ScrollVPort entrou no lugar

A1200 020/14 MHz, **4 112 quadros** - a partida mais longa ja medida
aqui (1 550 pontos, 122 tijolos, 60 rolagens):

```
frame mean    218 of 313    (v0.50: 273)
frame worst   846           (v0.50: 816)
frames late  1046 of 4112   25,4%   (v0.50: 45,3%)
frame parts    mean   worst  in worst frame
  logic          4,6    79,7      6,0
  scroll        32,2   281,0    258,0
  copy          90,0   386,8    187,4   (v0.50: 160,6)
  audio          5,1    10,4      5,0
  hud           16,1   350,0    312,3
  object        70,8   187,1     77,6
window moves   960 of 4112   23,3%
field copies   262 of 4112    6,4%   (v0.50: 45,3%)
hud rebuilds   125 of 4112
```

### A copia do campo praticamente acabou, como eu disse

De **45% dos quadros para 6,4%**. O que restou sao as cenas sujas -
menus, reinicio - e nao a rolagem. O tijolo apagado saiu da conta: 122
tijolos nesta partida e nenhum deles obrigou uma copia inteira.

### E ainda assim o estagio `copy` custa 90 linhas, nao 20

A conta nao deixa duvida. 262 copias inteiras a 321 linhas sao 84 102
linhas, 20,5 por quadro. O estagio mede 90,0 por quadro, 370 080 no
total. **Sobram 286 000 linhas, repartidas pelos 960 quadros em que a
janela andou: 298 linhas cada.** O numero quase nao muda se a copia
inteira custar 357 ou 300 em vez de 321 - da entre 288 e 304.

So existe uma coisa nova naqueles 960 quadros: a chamada a
`ScrollVPort()`. **Ela custa cerca de 298 linhas - 19 ms, quase um
campo inteiro.** Troquei uma copia de 321 linhas em 45% dos quadros
por uma chamada de 298 em 23%. A media caiu de 273 para 218 e os
atrasados de 45% para 25%, o que e real, mas nao e a metade que eu
tinha estimado.

`frames late 1046` contra `window moves 960`: **os quadros atrasados
agora sao os quadros em que a janela anda**, do mesmo jeito que antes
eram os que copiavam.

### Erro meu de estimativa, de novo, e pelo mesmo motivo

Eu disse que a media cairia "para perto de 130". Deu 218. Eu tratei
`ScrollVPort()` como se fosse escrever doze palavras, quando ela
reconstroi a lista do Copper, e os 386,8 do pior contra os 187,4 do
pior quadro dizem que o custo **varia** - o que nao e o feitio de uma
rotina de CPU de custo fixo, e e exatamente o feitio de uma espera
pelo feixe.

Isso importa para o que vem: se ela **espera** pelo vertical blank, a
maior parte desses 298 nao e trabalho, e o `WaitTOF` logo depois
esperaria de qualquer jeito - o medidor estaria contando uma espera
como se fosse custo, e `late 25%` seria em parte artefato. A proxima
versao mede a chamada num estagio proprio para nao ter que adivinhar.

### Nenhuma falha em 4 112 quadros

A partida mais longa desde que a pilha mudou, e bem mais longa que os
~70 segundos em que a #80000004 aparecia. Nao e prova, mas e a melhor
evidencia que a pilha era a causa.


## 2026-12-14 - A copia do campo acabou: a tela e uma janela no buffer

**Nao ha mais copia do campo.** O scroll passou a ser seis ponteiros de
bitplane, que e o que ele sempre deveria ter sido.

### Como

A tela tinha 212 linhas e o campo era copiado do ring para dentro dela
sempre que a fase andava: 46 080 bytes, 321 linhas de um campo de 313,
em 45% dos quadros. Agora existe um **buffer de 980 linhas em Chip
RAM** (6 planas de 39 200 bytes) e a tela e uma janela de 212 linhas
dentro dele.

`SCROLL_PASSO` decrementa `SCROLL_Y` e a origem do ring anda para tras,
o que faz a fase descer e a linha nova aparecer no topo. A janela faz o
mesmo **subindo** pelo buffer: os pixels ja escritos ficam onde estao e
passam a responder por uma linha de tela maior. Quando acaba o espaco
acima, uma copia devolve a janela ao pe do buffer e ela recomeca — com
768 linhas de folga e cerca de uma linha de scroll em um quadro sim
outro nao, isso e **uma copia a cada ~1 400 quadros** contra uma a cada
dois.

O `Planes[]` do BitMap da tela aponta para a janela, entao tudo que
escreve por `RastPort.BitMap->Planes[]` continua escrevendo nela sem
saber que o buffer existe. Quem move a janela e `ScrollVPort()`, pelo
`RyOffset` do `RasInfo` — e e chamado **no fim do quadro**, depois de
tudo desenhado, porque o copper so recarrega os ponteiros no proximo
retrace. Uma rebase, que preenche uma janela longe da que esta no ar,
fica invisivel ate estar inteira.

### O que cada quadro faz agora

- **Os objetos do quadro anterior**, devolvidos do ring. Eles nao se
  mexeram no buffer, entao estao `moved` linhas mais abaixo na janela
  do que quando foram desenhados: o `bn_sprite_blit_restore` ganhou
  esse deslocamento.
- **As linhas 0 a `moved`**, do ring. As primeiras sao novas para a
  janela; a ultima e onde o quadro anterior pintou o filete do topo.
- **Um tijolo apagado**, se houve: 16 linhas do ring, guardadas como
  **linha fisica** do ring e nao de tela, porque o apagamento roda
  antes do passo de scroll. Era isto que obrigava a copia inteira.
- **A faixa do placar**, inteira e em escritas diretas — as tres linhas
  de borda, o placar, a linha de baixo — quando a janela andou. Encher
  a faixa e so depois pousar o placar nela piscaria o placar em quase
  metade dos quadros, que e justamente o que esta versao existe para
  acabar.

### O que isto deve consertar

As duas coisas de uma vez: a media, que tinha 134 a 160 linhas so de
copia, e o piscar, cuja causa medida na v0.50 era a tela passar 321
linhas exibindo o cenario sem nada em cima.

O resumo passa a imprimir `window moves`, que e o scroll que custa seis
ponteiros, ao lado de `field copies`, que agora deve ser quase zero.

### O que nao foi feito

As planas que o Intuition alocou para a tela (50 880 bytes de Chip)
continuam alocadas e sem uso: a tela e aberta normalmente e so depois
tem o BitMap apontado para o buffer. Passar um `CUSTOMBITMAP` ao
`OpenScreen` economizaria isso, ao custo de mexer em todos os pontos
que escrevem pela tela. Em 2 MB de Chip nao vale a troca hoje.


## 2026-12-14 — A leitura da v0.50: o piscar esta provado

Duas partidas no A1200 020/14 MHz. A do Output Window:

```
frames        360        field copies  163 of 360
frame mean    273 of 313 hud rebuilds    6 of 360
frame worst   816        logic    4,4 /  81,0 /   6,1
frames late   163 of 360 scroll  12,9 / 145,0 / 144,3
                         copy   160,6 / 340,0 / 273,0
                         audio    5,0 /   9,6 /   5,0
                         hud     12,7 / 311,3 / 309,3
                         object  77,9 /  97,1 /  78,6
```

A da gravacao, mais longa: 1 147 quadros, media 297, pior 918,
`late 636`, `field copies 635`, `hud rebuilds 17`.

`late` e `field copies` sao o mesmo numero pela quarta vez (163=163,
636~635). Nenhuma das duas caiu.

### Os elementos nao somem: piscam, um quadro de cada vez

A gravacao de 117 s foi medida quadro a quadro, nao olhada. Recortei a
faixa do placar — que e estatica, entao so falta se a tela foi
fotografada no meio do desenho — e contei os pixels amarelos dela em
1 019 quadros de jogo a 30 Hz:

- **6 quadros sem placar nenhum**, 4 com o placar pela metade;
- em todos, **o quadro seguinte esta inteiro**.

O quadro 212 (t=32,07 s) e a prova: o cenario esta na tela, correto, e
**nao ha bola, nem rastro, nem as duas raquetes, nem o placar**. O 211
e o 213 tem tudo. Nao ha corrupcao: ha uma fotografia tirada depois da
copia do campo e antes de qualquer objeto ser desenhado.

Contando as raquetes em vez do placar, aparecem tambem dezenas de
quadros com **uma raquete cortada ao meio** — o mesmo efeito, pego mais
cedo.

Entao a hipotese da v0.49 estava certa, e a lista do sintoma era mesmo
a lista do que e reescrito todo quadro. A causa e **nao haver duplo
buffer**: num quadro que copia o campo, a tela passa 321 linhas — mais
de um campo inteiro — exibindo o cenario sem nada em cima dele.

A camera pega 30 por segundo de uma tela que troca 25 vezes por
segundo, entao 10 em 1 019 e piso, nao taxa.


## 2026-12-14 — A leitura da v0.49, e o que eu quebrei nela

A1200 020/14 MHz, 1 933 quadros (38 tijolos, 30 rolagens):

```
frame mean    265 of 313 lines
frame worst   896 of 313 lines
frames late   809 of 1933
frame parts    mean   worst  in worst frame  (lines)
  logic          4.5    81.8        5.4
  scroll        32.9   266.0      266.0
  copy         134.5   247.0      216.5
  audio          5.1    10.9        5.0
  hud           13.8   349.0      309.0
  object        74.7   186.3       94.3
field copies  809 of 1933 frames
hud rebuilds   41 of 1933 frames
```

### A estimativa do Blitter estava errada

Uma copia inteira custa **321 linhas**, contra 357 da CPU. **Dez por
cento, onde eu tinha estimado sessenta e quatro.**

Eu calibrei os ciclos livres de barramento pela propria medida da CPU e
o numero saiu generoso demais. O barramento e a parede, e o Blitter nao
a atravessa muito melhor que o 020. Fica registrado como estimativa
errada minha, nao como medida ruim.

`late 809` e `field copies 809` continuam sendo o mesmo numero.

### A copia voltou a levar as margens

Ela copiava so os 32 bytes da fase, pulando as margens com um modulo —
mais um quinto de trafego de graca, e errado. Um objeto na beirada
direita do campo escreve uma janela de duas palavras nos bytes 34 a 37,
e **dois deles estao na margem**. Quem limpava isso era a copia
inteira. Estreitando a copia, o lixo ficava na tela para sempre.

Agora sao os 40 bytes da linha outra vez, modulo zero, 20 palavras. Com
isso a copia da v0.50 faz **exatamente** o que a da v0.48 fazia, so que
pelo Blitter — o que tambem serve para a caca ao bug visual: deixa de
haver diferenca de comportamento entre as duas.

### Os elementos que somem: a hipotese

O relato e que a bola, as raquetes e os blocos somem de vez em quando.
Reli o caminho do Blitter inteiro — plano, janela de duas palavras,
modulos, blocos, corridas do ring, limites — e **nao achei nada fora do
lugar**. A copia, o reparo e o desenho escrevem nos mesmos bytes.

A explicacao que sobra, e que encaixa com a lista exata do que some:

**Nao ha duplo buffer.** Todo quadro apaga e redesenha as mesmas
coisas, e o feixe esta lendo a tela o tempo todo. Entre apagar e
redesenhar existe uma janela em que aquilo nao esta na tela. Num quadro
que copia o campo, essa janela tem 321 linhas — **mais de um campo
inteiro**. Se o feixe passar por ali, aquele objeto nao e exibido
naquele campo.

E repare no que some: bola, raquetes e blocos. Sao exatamente as tres
coisas que sao apagadas e redesenhadas todo quadro — os objetos pelo
reparo, os blocos pela copia do campo. O placar, que fica parado na
faixa, nao some. **A lista do sintoma e a lista do que e reescrito.**

Se for isso, some e volta — pisca, nao desaparece de vez. E e
independente do reparo da v0.46, entao acontece tambem com
`Breaker safe`. Sao as duas perguntas que decidem.

O conserto, se for isso, e duplo buffer: duas telas trocadas no
retrace. Custa mais 50 880 bytes de Chip RAM, que ha de sobra, e obriga
o reparo a guardar uma lista de blocos por buffer, porque cada buffer
esta dois quadros atrasado em relacao ao outro.


## 2026-12-14 — A copia do campo pelo Blitter, e sem as margens

Doze blits no lugar de 101 760 ciclos de barramento da CPU.

A leitura anterior disse onde esta o problema inteiro: `late 439` e
`field copies 439` eram o mesmo numero. Um quadro que repara a tela
custa 126 linhas e cabe com folga; um que copia o campo custa 483 e
leva dois campos. Nao ha nada no meio.

A copia e limite de barramento, entao nao adianta mexer no laco. Mas a
CPU e um jeito caro de usar o barramento: o 020 gasta dois ciclos por
palavra de cada lado — 101 760 ciclos para os 50 880 bytes — enquanto o
Blitter gasta um slot de leitura e um de escrita por palavra, 50 880
slots.

E o Blitter pula as margens de graca, com um modulo. Elas moram no ring
desde que mudaram de dono, e nada as muda; a tela recebe a sua copia
uma vez, quando abre (`fill_screen_margins()`). Sao 32 bytes por linha
em vez de 40: menos 20% de trafego, que com a CPU viraria uma chamada
por linha — exatamente o que custou mil linhas por quadro antes das
corridas entrarem.

`blit_ring_field()` faz duas blitadas por plana no pior caso, uma para
cada corrida do ring, 16 palavras de largura por ate 192 linhas. Doze
para o campo inteiro. `bn_sprite_blit_rect()` e a primitiva: D = A, sem
deslocamento, com os limites do BLTSIZE conferidos (64 palavras, 1 024
linhas) e os dois enderecos obrigados a serem pares.

Se o Blitter nao estiver disponivel — a tabela de celulas em Chip RAM
falhou na abertura — `blit_ring_field()` devolve 0 e a copia pela CPU
acontece como antes. O `blit_full()` dos menus continua sendo a CPU
copiando linhas inteiras de 40 bytes, entao uma tela de menu tambem nao
tem como deixar as margens erradas.

Estimado: 357 linhas para umas 129, e o quadro que copia de 483 para
uns 255 — dentro do campo de 313, o que acabaria com o atraso. A
estimativa calibra os ciclos livres pela propria medida da CPU, entao
carrega o erro dela. Nao medido.


## 2026-12-14 — A leitura da v0.48: os quadros atrasados sao exatamente os que copiam

A1200 020/14 MHz, 1 016 quadros (17 tijolos, 11 rolagens), saida limpa
pelo ESC:

```
Stack: 65536 bytes.
frame mean    280 of 313 lines
frame worst   940 of 313 lines
frames late   439 of 1016
frame parts    mean   worst  in worst frame  (lines)
  logic          4.5    24.4        6.5
  scroll        23.6   265.0      263.0
  copy         154.2   381.6      281.1
  audio          5.1    10.0        5.1
  hud           14.7   337.2      307.3
  object        78.2   104.4       77.2
field copies  439 of 1016 frames
hud rebuilds   19 of 1016 frames
```

### A tabela de paleta fez o que eu disse

`scroll` **48,0 para 23,6**, e o pior **550,0 para 265,0**. Metade, nos
dois. Era busca linear mesmo.

### `Stack: 65536`

O `__stack` pegou. **Nao caiu desta vez**, mas isto nao e prova de
nada: foram 1 016 quadros, e a falha da v0.47 veio depois de uns 70
segundos de jogo, bem mais do que esta partida durou. A pilha continua
sendo hipotese, so que agora com 64 KiB em vez de 4.

### O achado: `late 439` e `field copies 439`

Sao o mesmo numero, e nao e coincidencia. Um quadro e contado como
atrasado acima de 290 linhas, e as duas populacoes sao limpas:

```
quadro que repara   280,3 - 154,2 = 126 linhas   cabe, e sobra o dobro
quadro que copia    126 + 357     = 483 linhas   nao cabe, nem perto
```

**Todo quadro que repara a tela roda a 50 Hz. Todo quadro que copia o
campo leva dois campos.** Nao ha nada no meio. O jogo ja tem o
desempenho que se quer — em 57% dos quadros.

Uma copia inteira custa **357 linhas** (era 423 na v0.46; a diferenca
esta dentro da variacao entre partidas).

### Por que o Blitter, e nao o Copper, e o proximo passo

A copia e limite de barramento, nao de CPU, entao nao adianta
otimizar o laco. Mas a CPU e um jeito **caro** de usar o barramento:
o 020 gasta dois ciclos de barramento por palavra de cada lado, e a
medida acima diz quantos ciclos livres existem num campo — 89 000.

```
CPU hoje          101 760 ciclos de barramento   357 linhas  (medido)
Blitter, 40 bytes  50 880 slots                  179 linhas  (estimado)
Blitter, 32 bytes  36 864 slots                  129 linhas  (estimado)
```

Os 32 bytes sao o campo sem as margens, que nunca mudam desde que
passaram a morar no ring. Com a CPU isso nao valia nada — virava uma
chamada por linha, e foi exatamente esse o desastre da v0.44. Com o
Blitter e so um modulo: **doze blits para o campo inteiro**, dois por
plana, um para cada corrida do ring.

Se o numero sair perto disso, um quadro que copia passa de 483 para
**uns 255**, e nao sobra quadro atrasado nenhum.

A estimativa vem de calibrar os ciclos livres pela propria medida da
CPU, entao carrega o erro dela. So medindo.


## 2026-12-14 — Software Failure #80000004: o que se sabe e o que nao

A v0.47 jogou os niveis 1 e 2 por uns 80 segundos, com a tela correta,
e morreu com **Software Failure, error #80000004** — instrucao ilegal,
excecao 4 do 68000. O PC caiu num lugar que nao e codigo: ou um
endereco de retorno estragado, ou um salto por ponteiro lixo.

**Nao sei a causa.** O que se segue separa o que esta provado do que e
hipotese, e o que vai nesta versao serve para estreitar a busca.

### O que esta provado

A imagem estava certa ate o fim. No segundo 86, nivel 2, 590 pontos, o
campo, as margens, os filetes e o placar estao todos corretos. Nenhum
rastro de objeto, que era o risco que eu tinha levantado ao entregar a
v0.46.

A v0.46 rodou 1 592 quadros e saiu limpa pelo ESC. Isso **nao** inocenta
a v0.46: 1 592 quadros sao uns 50 segundos, e a falha veio depois de
uns 70 de jogo. A v0.46 pode nunca ter chegado la.

### A pilha, que era pequena e agora nao e

O Shell do AmigaOS da ao programa a pilha que o comando `stack` definiu,
e o padrao sao **4 096 bytes**. O quadro de `main()` sozinho ocupava
**2 328** deles, porque o frontend, o estado do jogo, a progressao e a
tabela de recordes eram variaveis locais comuns. Sobravam uns 1 700
para tudo que e chamado abaixo.

A unica diferenca entre a v0.46, que saiu limpa, e a v0.47, que caiu, e
a tabela de paleta — que **cresceu o `BN39_Renderer` em 256 bytes**, e
ele esta dentro do `BN_Frontend`, que estava na pilha. Uma pilha que
acaba no Amiga nao da falha: ela escreve por cima do que estiver
embaixo, e o programa morre depois, em outro lugar. Instrucao ilegal e
exatamente o que se ve quando um endereco de retorno foi por agua
abaixo.

Isso e **compativel**, nao provado. Nesta versao:

- as quatro estruturas grandes de `main()` sao `static`. O quadro caiu
  de **2 328 para 68 bytes**;
- `unsigned long __stack = 65536` pede 64 KiB ao startup do vbcc,
  qualquer que seja o Shell;
- o banner imprime `Stack: N bytes`, para a proxima leitura dizer com
  quanto o programa estava rodando.

### `Breaker safe`, para isolar a v0.46

Se a falha voltar com 64 KiB de pilha, a pilha esta descartada e o
suspeito passa a ser o codigo mais novo: o reparo da tela a partir do
ring, da v0.46.

`Breaker safe` copia o campo inteiro todo quadro, como a v0.45 fazia, e
nunca chama o reparo. E lento — volta para uns 600 e poucos de quadro —
mas nao executa nenhuma das linhas novas. **Uma falha que acontece em
modo seguro tambem nao e culpa desse codigo.**

### O que eu procurei e nao achei

Reli os limites do caminho de reparo. O destino de cada blit vai no
maximo ate o byte 7 679 de uma tela de 8 480, e a origem ate o 10 879
de um ring de 10 880; `bn38_ring_run()` impede a volta no meio de um
blit, e a lista de blocos recusa (forcando copia inteira) quando enche,
quando um objeto alcanca a faixa do placar, e quando um objeto caiu
pelo caminho da CPU. Nada disso saiu do lugar.

Tambem nao e a tabela de paleta em si: ela so e lida, com indice de um
`uint8_t` numa tabela de 256, e nao pode escrever em lugar nenhum.


## 2026-12-14 — A paleta vira tabela

`render_scanline()` resolvia a cor de cada pixel chamando
`bn39_pen_for_color()`, que percorria `color_value[]` comparando. A
pagina usa 59 cores, entao sao ate 59 comparacoes por pixel, 256 pixels
por linha de varredura — uns 7 500 por linha no caso medio e 15 000 no
pior. Isso acontece em toda linha nova que a rolagem traz, e nas 212
que o `bn_frontend_reset_scene()` desenha de uma vez.

A `bn39_palette_init()` agora monta junto a tabela inversa, 256 bytes
de byte-da-pagina para pen, com `BN39_PEN_NONE` onde o byte nao e cor
da pagina. A busca virou uma leitura.

```c
uint8_t idx = r->pen_of[pixels[x]];
if (idx == BN39_PEN_NONE) return 0;
```

`bn39_pen_for_color()` continua existindo com a mesma assinatura e a
mesma resposta, pela tabela. Ganhou uma condicao a mais: um renderizador
que ninguem construiu responde -1, como antes. Sem isso a tabela zerada
de uma `struct` em branco leria como pen 0 para toda cor, que e pior do
que o errado — e silencioso.

`tests/host/test_palette_table.c` segura a tabela contra a busca que ela
substituiu, nos 256 valores de byte: 59 cores e 197 nao-cores. Confere
tambem que cada pen volta para a cor de onde veio, e que o renderizador
em branco responde -1 nos 256.

Medido em 2026-12-14, antes: `scroll` 48,0 de media e **550,0** no pior
quadro, a maior parcela do pior quadro de todos. Depois, nao medido.


## 2026-12-14 — A media entrou no campo: 280 de 313

A1200 020/14 MHz, 1 592 quadros (34 tijolos, 16 rolagens):

```
frame mean    280 of 313 lines
frame worst  1231 of 313 lines
frames late   495 of 1592
frame parts    mean   worst  in worst frame  (lines)
  logic          4.6    80.0        6.4
  scroll        48.0   550.0      548.1
  copy         131.5   405.2      276.8
  audio          5.1    24.0        4.9
  hud           13.6   419.0      320.5
  object        77.5    99.1       74.5
memory        page fast strip fast sprites chip
field copies  495 of 1592 frames
hud rebuilds   36 of 1592 frames
```

**`copy` caiu de 421,8 para 131,5 e o quadro de 598 para 280** — pela
primeira vez o trabalho medio cabe no campo de 313 linhas. Os
atrasados cairam de todos os quadros para 495 de 1 592.

**O reparo nao custa nada de mensuravel.** A fase andou em 495 dos
1 592 quadros, 31,1%. Se os outros 69% custassem zero, a media seria
31,1% de 421,8 = **131,2**. Medido: **131,5**. Os catorze bloquinhos
que o Blitter devolve do ring desaparecem no arredondamento.

O `hud` tambem caiu, de 25,2 para 13,6, porque a tira so e recopiada
nos quadros que repintam a faixa.

Tres leituras do mesmo trabalho, com o relogio honesto:

```
v0.44  1 265 linhas = 81,0 ms   (a copia linha a linha)
v0.45    598 linhas = 38,3 ms   (copia em corridas)
v0.46    280 linhas = 17,9 ms   (copia so quando a fase anda)
```

**O problema agora e inteiramente o pico.** O pior quadro, 1 231,
e um que faz tres coisas caras de uma vez: `scroll` 548,1, `hud` 320,5
e `copy` 276,8. A media cabe; um quadro em tres nao.

E o `scroll` tem um suspeito com nome. O `render_scanline` resolve a
cor de **cada pixel** por `bn39_pen_for_color()`, que e uma busca
linear na paleta — ate 64 comparacoes por pixel, 256 pixels por linha
de varredura. Uma tabela de 256 bytes construida uma vez na
`bn39_palette_init()` troca isso por uma leitura. E o primeiro item.


## 2026-12-14 — Copiar o campo so quando a fase andou

A copia do ring e 421,8 das 598 linhas do quadro e move os mesmos
50 880 bytes toda vez, inclusive nos quadros em que o cenario esta
parado. E ele fica parado na maior parte do tempo: a origem do ring so
muda nos dezesseis passos de cada rolagem.

Num quadro em que a fase nao andou, a tela difere do ring **apenas onde
estavam os objetos do quadro anterior**. Isso e verdade porque os
objetos sao desenhados na tela e nunca no ring — o ring continua
guardando a figura que fica por baixo deles. Entao o frontend anota
onde cada sprite caiu e, no quadro seguinte, devolve aqueles poucos
blocos do ring para a tela pelo Blitter, em vez de copiar as 192
linhas.

Sao quatorze bloquinhos de duas palavras por dezesseis linhas em seis
planas, contra 46 080 bytes.

**Quando a copia inteira acontece assim mesmo**, que e o que mantem
isto correto:

- a origem do ring mudou (a fase andou);
- um tijolo foi apagado, que escreve no ring sem mexer na origem;
- a cena foi reiniciada;
- qualquer tela que nao seja o jogo desenhou por cima — menus, pausa,
  tabela de pontos, tela de carregamento. Todas passam por
  `screen_target()` ou `fill_planes()`, e as duas marcam a cena suja;
- a lista de blocos nao serve: encheu, um sprite caiu pelo caminho da
  CPU em vez do Blitter, ou um sprite alcancou a faixa do placar, que
  nao e cenario e portanto nao esta no ring.

O resumo passa a imprimir `field copies N of M frames`, que e o que diz
quanto isto comprou.

**As margens mudaram de dono.** Os 8 bytes de borda nas duas pontas de
cada linha eram escritos na tela depois de cada copia — 9 216 escritas
de byte por quadro — porque o `render_scanline` limpava a linha inteira
de 40 bytes antes de desenhar os 256 pixels da fase. Agora ele limpa so
os 32 bytes do campo, as margens sao escritas uma vez no ring quando o
frontend abre, e a copia as traz junto. Isso tira as 9 216 escritas do
quadro **e** e o que torna a tela reparavel a partir do ring: um sprite
na beirada direita do campo alcanca os bytes de margem.

Os dois filetes de borda em cima e embaixo do campo ficaram na tela e
nao no ring, porque eles nao andam com a fase. A raquete de baixo chega
na linha 191, entao o quadro que reparou a tela repinta os dois — 384
bytes.

Dois testes novos: `test_renderer_margins` poe uma marca nas margens,
manda desenhar as 212 linhas em duas fases do ring, e exige a marca de
volta; `test_ring_runs` ja segurava a copia em corridas.

Nao medido no alvo. O ganho depende de em que fracao dos quadros a fase
anda, que e justamente o que o contador novo vai dizer. Se andar em
todos, isto nao compra nada e tambem nao custa.


## 2026-12-14 — A leitura das corridas: o quadro caiu pela metade

A1200 020/14 MHz, 1 146 quadros (33 tijolos, 16 rolagens):

```
frame mean    598 of 313 lines
frame worst  1387 of 313 lines
frames late  1146 of 1146
frame parts    mean   worst  in worst frame  (lines)
  logic          4.7    23.5        5.9
  scroll        66.7   570.2      570.2
  copy         421.8   568.0      411.3
  audio          5.2    26.3        5.0
  hud           25.2   342.0      319.6
  object        74.6    97.3       75.0
memory        page fast strip fast sprites chip
hud rebuilds  35 of 1146 frames
```

**`copy` caiu de 999,7 para 421,8** e o quadro de 1 265 para 598. O
jogo passou de 12,4 para **26,1 quadros por segundo** no alvo.

Eram 1 134 chamadas de `CopyMem` a menos por quadro para 577,9 linhas
poupadas: **32,6 us por chamada, uns 457 ciclos a 14 MHz**. Era isso o
que estava caro. O codigo movia os mesmos bytes antes e depois.

O que sobra sao os bytes: 50 880 em 27,0 ms da **1,88 MB/s**, que e o
que uma copia Chip para Chip rende num 020 a 14 MHz dividindo o
barramento com seis bitplanes. Nao da para fazer essa copia mais
rapido. Da para nao fazer.

**E isso basta.** Tirando a copia, o quadro fica em **176 linhas** —
dentro do campo de 313, com folga. Os 50 Hz estao a uma mudanca de
distancia, e e a que o ROADMAP ja nomeia: apontar os bitplanes para o
ring em vez de copiar, com o Copper recarregando os ponteiros na linha
192 para a faixa do placar ficar parada enquanto o campo rola.

O resto do quadro, para quando chegar a hora: `object` 74,6 (o Blitter,
a etapa mais estavel da lista), `scroll` 66,7 de media mas 570,2 no
pior quadro, `hud` 25,2 com remontagens de 320 a 342.

Uma peca da copia que o Copper tambem leva junto, e que sozinha nao
valeria: as margens. Sao 8 bytes nas duas pontas de cada uma das 192
linhas em seis planas, 9 216 escritas de byte por quadro, porque o ring
nao guarda as margens e a copia traz lixo para la. Poderiam ser escritas
uma vez na linha do ring quando ela e desenhada, duas por rolagem em vez
de 1 152 por quadro.


## 2026-12-14 — A copia do ring em corridas, nao linha a linha

`blit_ring()` chamava `CopyMem` uma vez por linha por plana: 1 152
chamadas de biblioteca por quadro, mais o preenchimento das margens
numa funcao a parte por linha. Medido com o relogio consertado, essa
etapa custa 999,7 das 1 265 linhas do quadro — 79% dele — e os 50 880
bytes que ela move nao explicam isso sozinhos a 0,80 MB/s. As chamadas
explicam.

A janela da tela e contigua na memoria do ring ate correr para fora do
fim e recomecar na linha 0, entao a cópia inteira e **uma corrida ou
duas**, nunca 192 linhas soltas. `bn38_ring_run()` diz quantas linhas
seguidas cabem numa so, e o frontend copia por corrida:

```
1 152 CopyMem por quadro  ->  12 a 24
```

Junto, duas coisas pequenas que estavam na mesma forma:

- a banda lisa debaixo do campo eram 20 `memset` de 40 bytes por plana,
  e as linhas sao consecutivas na tela: virou um `memset` de 800;
- os dois filetes de borda em cima e embaixo do campo saiam de um
  `if (y == 0 || y == 191)` dentro do laco das 192 linhas, testado 192
  vezes para acertar duas; agora sao dois `memset` fora do laco.

As margens continuam por linha — sao 8 bytes em pontas opostas de cada
linha, nao da para juntar — mas sao 9 216 bytes por quadro contra os
46 080 da cópia.

`tests/host/test_ring_runs.c` segura as duas formas lado a lado em
todas as 272 origens que o ring pode ter, para a janela de 192 linhas
do jogo e a de 212 dos menus: 191 origens dobram e 81 nao, e as duas
copiam os mesmos bytes. Tambem confere que a corrida nunca passa do fim
do ring nem do que foi pedido, e que onde ela para e exatamente onde a
janela volta para a linha 0.

Nao medido no alvo ainda, e desta vez nao arrisco um numero: a conta de
quanto e chamada e quanto e memoria e justamente o que nao se sabe.


## 2026-12-14 — A copia do ring custa mil linhas, e sempre custou

Primeira leitura com o relogio que conta campos. A1200 020/14 MHz, 730
quadros (34 tijolos, 24 rolagens):

```
frame mean   1265 of 313 lines
frame worst  2003 of 313 lines
frames late   730 of 730
frame parts    mean   worst  in worst frame  (lines)
  logic          5.0    80.4        7.0
  scroll       150.8   560.7      556.7
  copy         999.7  1149.5     1052.2
  audio          5.3    23.8        4.4
  hud           30.0   323.8      307.4
  object        74.7    96.9       75.1
memory        page fast strip fast sprites chip
hud rebuilds  34 of 730 frames
```

**O `copy` custa 999,7 linhas — 3,2 campos — e e 79% do quadro.**

O relogio esta certo e o velho estava errado, e ha tres provas:

1. **As etapas curtas nao mudaram.** `logic` 5,0 antes e 5,0 agora,
   `audio` 5,3 e 5,3, `object` 73,4 e 74,7. So mudou o que passava de
   um campo. E essa a assinatura de um conserto certo.

2. **As leituras velhas do `copy` reconstroem.** O medidor velho dava
   `E mod 313`. Somando tres campos (939 linhas) as seis leituras:

   ```
   v0.38  54,4 ->  993,4      v0.41  37,0 ->  976,0
   v0.39  87,4 -> 1026,4      v0.42  50,1 ->  989,1
   v0.40  84,8 -> 1023,8      v0.43  48,4 ->  987,4
   ```

   Faixa 976 a 1026, em torno dos 999,7 medidos agora. O que parecia
   variacao selvagem de 37 a 87 sem o codigo mudar era uma unica
   grandeza estavel dobrada tres vezes.

3. **A fisica.** `blit_ring` toca 50 880 bytes por quadro. Em 48,4
   linhas isso seria 16,4 MB/s de copia para Chip RAM num 020 a
   14 MHz — impossivel, e eu cheguei a escrever que a conta "nao
   fechava" sem tirar a conclusao. Em 999,7 linhas da 0,80 MB/s, que e
   a ordem certa.

**O que cai com isso.** Tudo que eu disse desde a v0.41 sobre a media
caber no campo. Nao cabia: somando os tres campos dobrados, a media da
v0.43 era 1 194 e nao 255. **O jogo roda a uns 12 quadros por segundo
no alvo**, nao a 50 nem a 25, e sempre rodou. `730 of 730` atrasados e
a verdade, nao uma piora.

Tambem cai a leitura de ontem sobre os "picos de 312,4". Eu disse teto;
o mecanismo e um pouco outro, e o maximo de uma grandeza dobrada por
313 se aproxima de 313 quanto mais quadros se mede. A consequencia e a
mesma — aquele numero nao queria dizer nada.

**O que fica de pe.** As medias das etapas curtas, e portanto o
diagnostico do placar (v0.40) e dos objetos (v0.41): os dois eram caros
e ficaram baratos. So nao eram o maior pedaco. O `object` pelo Blitter
continua sendo a etapa mais estavel da lista, 74,7 de media e 96,9 de
pior.

**O maior pedaco sempre foi a copia do ring**, e os dois itens do
ROADMAP que a atacam — copiar em blocos grandes, e apontar os bitplanes
para o ring em vez de copiar — passam a ser os unicos que importam.


## 2026-12-14 — Um relogio que nao da a volta

O medidor media cada etapa pela posicao do feixe e corrigia a volta do
contador somando um campo quando a diferenca dava negativa. Isso so
funciona enquanto a etapa couber nas 313 linhas do campo; acima disso a
volta e indistinguivel do resto pequeno, e a etapa era lida como esse
resto. Foi assim que `scroll worst` deu **312,4** em duas partidas
diferentes, igual ate a decima — teto, nao medida.

Agora um servidor de VBlank conta os campos:

```c
static void __saveds bn_field_server(__reg("a1") volatile ULONG *fields)
{
    ++(*fields);
}
```

`AddIntServer(INTB_VERTB, ...)` com prioridade -60, ultimo da cadeia,
para nao atrasar nada do sistema; `RemIntServer()` no fechamento. Um
servidor volta com RTS e nao com RTE, entao a funcao e comum e nao
`__interrupt`, e o contador chega em `a1` como `is_Data` — o tratador
nao toca em global nenhum.

O `raster_tick()` passa a devolver `campos * 35 682 + posicao do feixe`,
lendo o contador dos dois lados da leitura do feixe e repetindo se ele
virou no meio. A correcao de volta saiu do `bn_frontend_stage_mark()`:
a subtracao e feita sem sinal, o que ja da a diferenca certa quando o
proprio contador de 32 bits vira — o que acontece a cada quarenta
minutos e nao atrapalha diferenca nenhuma.

Falta um caso: se algo segurar as interrupcoes, o servidor roda atrasado
e o feixe pode estar no campo seguinte enquanto a contagem ainda diz o
anterior. A leitura daria algumas linhas negativas, que sem sinal sao
quatro bilhoes. O relogio nunca anda para tras: um passo desses e
cobrado como tempo nenhum. Perde-se algumas linhas no unico caso em que
o relogio velho perdia um campo inteiro.

**Isto nao e otimizacao.** E o que faz as proximas medidas valerem: a
remontagem do placar e a rajada de rolagem passam de um campo, e ate
agora o medidor so sabia dizer isso. Tudo que foi decidido por media
continua de pe — nenhuma etapa estavel chega perto do teto — e tudo que
foi dito sobre picos desde 2026-12-14 precisa ser medido de novo.


## 2026-12-14 — A teoria da Chip RAM estava errada, e o medidor satura

Rodado no A1200 020/14 MHz, 496 quadros (23 tijolos, 13 rolagens):

```
frame mean    255 of 313 lines
frame worst   769 of 313 lines
frames late   185 of 496
frame parts    mean   worst  in worst frame  (lines)
  logic          5.0    24.9        5.5
  scroll        96.9   312.4      227.0
  copy          48.4   177.0      152.0
  audio          5.3    80.8        4.9
  hud           27.0   312.6      307.9
  object        73.4   106.0       72.0
memory        page fast strip fast sprites chip
hud rebuilds  23 of 496 frames
```

**A tira estava em Fast RAM o tempo todo.** A linha `memory` diz
`strip fast`, e `hud` nao melhorou: 22,7 para 27,0 de media entre as
duas leituras, e a remontagem continua custando o mesmo. O
`MEMF_PUBLIC` ja devolvia Fast RAM nesta maquina. Pedir `MEMF_FAST`
continua certo — tira a suposicao do caminho — mas nao comprou nada. A
minha explicacao de ontem para os 258 bytes por linha estava errada.

**E agora o motivo de ela parecer certa: o medidor satura.** Ele mede
cada etapa pela posicao do feixe e corrige a volta somando um campo
quando o valor da negativo. Uma etapa que passa de **um campo inteiro**
volta pelo contador e e lida como o resto pequeno — exatamente o erro
que a v0.39 corrigiu para o quadro somando as etapas, e que continua de
pe **dentro** de cada etapa.

A prova esta nas duas leituras: `scroll worst` deu **312,4** em
2026-12-14 com 449 quadros e **312,4** outra vez com 496 quadros. O
mesmo numero ate a decima, em partidas diferentes. Isso nao e medida, e
teto. E `hud worst` 312,6 esta no mesmo lugar.

Entao o que se sabe das remontagens e menos do que eu disse ontem:
**custam pelo menos um campo**, e o quanto passa disso o medidor nao
conta. A conta de "308 linhas" de ontem usava um numero saturado.
Idem para a rajada do `scroll`.

Pelo mesmo motivo o `frame worst` de 769 e um piso, nao o pior quadro:
ele e a soma de etapas das quais pelo menos duas estao saturadas.

O que continua firme: `object` e estavel (media 73,4, pior 106,0, e no
pior quadro 72,0, abaixo da media), e nenhuma etapa estavel chega perto
do teto, entao as medias nao estao contaminadas — so os picos.


## 2026-12-14 — Pedir Fast RAM, e dizer onde cada bloco caiu

A tira do placar e a pagina de 64 KiB saiam de
`AllocMem(MEMF_PUBLIC | MEMF_CLEAR)`. `MEMF_PUBLIC` nao pede memoria
rapida — so diz que a memoria pode ser compartilhada — e a medida de
hoje mostrou que as duas vinham de Chip:

- a copia da tira corria a 258 bytes por linha de varredura contra os
  1 015 da copia do ring, com blocos dezesseis vezes maiores;
- remontar a tira custava 308 linhas, tanto quanto desenhar o placar
  direto na tela custava antes de a tira existir.

Agora as duas pedem `MEMF_FAST`, com queda para `MEMF_PUBLIC` se a
maquina nao tiver Fast RAM. Nenhuma das duas e tocada pelos chips: a CPU
le a pagina e escreve a tira, e so a copia final vai para Chip RAM.

E o resumo passou a imprimir onde cada bloco caiu, pela `TypeOfMem()`:

```
memory        page fast strip fast sprites chip
```

Os tres sao o que importa: a pagina e a tira **tem** de ser Fast, e a
tabela de padroes dos sprites **tem** de ser Chip porque quem a busca e
o Blitter. A linha tambem confere o metodo: se `sprites` nao disser
`chip`, a leitura esta errada, nao a memoria.

O comentario que estava no codigo — *"Public memory, not Chip: reading
it out of Fast RAM is what makes the copy cheap"* — era suposicao minha
escrita como fato. Saiu.

Nao medido ainda. Se a tira estava mesmo em Chip, `hud` deve cair de
22,7 para perto de 7 e o pico de remontagem de 308 para uma fracao
disso; o quadro medio cairia uns 15 e o pior uns 250.


## 2026-12-14 — O pico tem nome: a tira do placar nao esta em Fast RAM

Rodado no A1200 020/14 MHz, 449 quadros (11 tijolos, 7 rolagens):

```
frame mean    220 of 313 lines
frame worst   684 of 313 lines
frames late   115 of 449
frame parts    mean   worst  in worst frame  (lines)
  logic          4.7    81.4        5.3
  scroll        64.7   312.4      245.9
  copy          50.1   195.9       46.4
  audio          5.0    13.9        5.5
  hud           22.7   309.0      308.3
  object        73.1   105.8       73.1
hud rebuilds  12 of 449 frames
```

As somas fecham: as medias dao 220,3 e a coluna do pior quadro da 684,5.

**O pior quadro e uma remontagem do placar com uma rolagem em cima:**
`hud` 308,3 mais `scroll` 245,9 sao 554 dos 684.

**E a remontagem custa um campo inteiro.** Com 12 remontagens em 449
quadros e `hud` medio 22,7, a conta sai: 12 x 308 = 3 696 das 10 192
linhas que o placar somou; as outras 6 496 em 437 quadros dao **14,9
linhas** para a copia pura.

Isso responde a pergunta que o contador foi posto para responder, e a
resposta e a pior das duas: **a tira nao esta em memoria rapida.**

- A copia pura faz 3 840 bytes em 14,9 linhas, 258 bytes por linha. A
  copia do ring faz 50 880 em 50,1, 1 015 bytes por linha. Quatro vezes
  pior por byte, e as copias da tira sao as *grandes* (640 bytes cada
  contra 40) — deveriam ser as melhores.
- A remontagem custa 308 linhas. Desenhar o placar direto na tela, em
  Chip RAM, custava 284,6 na v0.39. Desenhar na tira custa o mesmo.
  Se ela estivesse em Fast RAM nao custaria.

O `AllocMem(MEMF_PUBLIC | MEMF_CLEAR)` da tira — e o da pagina de 64 KiB,
de onde o desenho le os glifos — nao pediu Fast RAM, so pediu memoria
publica, e nesta maquina parece estar vindo Chip. O comentario no codigo
diz "Public memory, not Chip"; era suposicao minha, nao medida.

**O que o pico nao e.** `object` e a etapa mais estavel da lista: media
73,1, pior 105,8, e no pior quadro exatamente a media. O Blitter nao
produz picos. E `scroll` continua andando com a partida — 64,7 aqui com
7 rolagens em 449 quadros, 50,3 na leitura anterior com 12 em 944 — mas
agora sabemos que ele tambem estoura sozinho: pior 312,4.


## 2026-12-14 — O pico por etapa, e quantas vezes a tira e refeita

A media deixou de ser o problema: 190 das 313 linhas do campo. O que
sobrou foi o pico — o pior quadro em 677 e 19% dos quadros passando — e
o medidor nao dizia nada sobre ele. Guardava o pior do quadro inteiro e
mais nada.

O resumo agora tem tres colunas por etapa:

```
frame parts    mean   worst  in worst frame  (lines)
  logic          4.7    12.1        6.0
  ...
hud rebuilds  37 of 944 frames
```

- **mean**: o que a etapa custa num quadro medio, como antes.
- **worst**: o pior quadro unico que *aquela* etapa teve.
- **in worst frame**: o que a etapa custou dentro do **unico** pior
  quadro de todos. Essa coluna e a que soma: ela da o `frame worst`
  impresso acima, e e o retrato de um 677 — seis piores soltos nao
  seriam quadro nenhum.

Uma etapa pode fechar duas vezes no mesmo quadro (os objetos fecham uma
vez depois do rastro e da bola e outra depois das raquetes), entao o que
e comparado e a soma da etapa no quadro, nao cada trecho.

E `hud rebuilds`, que responde a conta que nao fechava: a tira copia
3 840 bytes em 20,7 linhas enquanto a copia do ring faz 50 880 em 37,0,
sete vezes o custo por byte. Ou a tira nao esta em Fast RAM, ou esta
sendo remontada muito mais vezes do que os poucos eventos de uma
partida explicam. O contador separa as duas.

Nada disto muda o jogo: so o que o resumo imprime no fim.


## 2026-12-14 — A leitura do Blitter: 167,6 para 73,3, e o quadro para 190

Rodado no A1200 020/14 MHz, 944 quadros de partida (25 tijolos, 12
rolagens):

```
frame mean    190 of 313 lines      object  73.3
frame worst   677 of 313 lines      scroll  50.3
frames late   182 of 944            copy    37.0
                                    hud     20.7
                                    audio    5.1
                                    logic    4.7
```

A soma das etapas da 191,1 e bate com a media. **`object` caiu de 167,6
para 73,3** e o quadro de 308 para 190 — bem dentro de um campo na
media.

**A minha conta estava errada por fator quatro.** Eu previ ~18 linhas
supondo que o Blitter corresse livre, uns 13 us por blit. Com seis
bitplanes em lores e busca de 16 bits, a DMA de bitplane toma seis de
cada oito fatias do barramento Chip durante as linhas visiveis, e o que
sobra para o Blitter e perto de um quarto do que supus. 73,3 e
consistente com isso. Quem manda no custo nao e o Blitter, e a largura
de banda que sobra dele.

**Nem todas as etapas se comparam entre leituras.** `scroll` foi de 26,7
para 50,3, mas esta partida teve 12 rolagens contra 3. E `copy` caiu de
84,8 para 37,0 **sem que o `blit_ring` mudasse uma linha** — a explicacao
provavel e que um quadro mais curto poe a copia dentro do apagamento
vertical, onde a CPU nao divide a Chip RAM com a DMA de bitplane, mas
isso nao esta provado. Entre estas duas leituras so `object` e `hud`
dizem alguma coisa, e mesmo esses andam com a posicao no campo.

**O problema mudou de lugar: agora e a variacao.** A media cabe no
campo, mas `182 of 944` quadros passam — 19%, proporcao maior que os 15%
da v0.40 — e o pior e 677, tres vezes e meia a media. O medidor so
guarda o pior do quadro inteiro, entao nao sabemos qual etapa produz o
pico.

**Uma conta que nao fecha:** `hud` copia 3 840 bytes em 20,7 linhas e
`copy` copia 50 880 em 37,0. Por byte, o placar e sete vezes mais caro.
Ou a tira nao esta em Fast RAM, ou ela esta sendo remontada muito mais
vezes do que os poucos eventos da partida justificam. Nao da para saber
sem contar as remontagens.


## 2026-12-13 — Os objetos pelo Blitter

`object` e 167,6 das 308 linhas do quadro, 54%. Nao e pixel a pixel: o
`bn_sprite_draw()` ja escreve tres bytes por linha por plana. Mas sao
16 linhas x 3 bytes x 6 planas = 288 leitura-modificacao-escrita em Chip
RAM por sprite, e um quadro tem ate quatorze sprites — os quatro do
rastro, os dois da bola, quatro por raquete.

O Blitter faz o mesmo como seis blits de duas palavras por dezesseis
linhas, um por plana, com o barrel shifter pondo o padrao na fronteira
de pixel. O canal B nao e usado: o sprite e um padrao de um bit pintado
numa pen, entao A e o padrao e C/D sao o destino. As minterms sao
`D = A + C` onde o bit da pen esta ligado e `D = (NAO A) . C` onde esta
desligado — zero em A deixa o destino intacto nas duas, que e o que
preserva os pedacos das duas palavras fora do sprite.

Os padroes ficam numa tabela de Chip RAM montada uma vez a partir da
pagina: 128 celulas de 64 bytes, cada linha do sprite alargada para duas
palavras com a segunda zerada. A segunda palavra zerada e o que garante
que o carry do barrel shifter para a primeira palavra de cada linha seja
zero.

**O que isto nao e:** `src/aga/bn_trail_blitter_bn22.*` e
`bn_blitter_bn23.*` estavam escritos e fora do build, e o ROADMAP dizia
que bastava liga-los. Nao bastava, e nao foram usados. Aquele codigo e
para uma tela de **quatro** planas com guarda-e-restaura do fundo sob
cada BOB; esta tela tem seis planas e redesenha tudo do ring a cada
quadro, entao nao ha nada a guardar. E `bn_blitter_jobs_bn23.c` usa
`__asm__ volatile` com variaveis de registrador do GCC, que o VBCC nao
aceita. O caminho novo e `src/aga/bn_sprite_blit_plan.c` (portavel) com
`src/amiga/bn_sprite_blit.c` (so Amiga).

A parte que da para provar na maquina de desenvolvimento esta separada
de proposito: o planejador calcula o endereco, o deslocamento, o numero
de linhas e o recorte, e `tests/host/test_sprite_blit_plan.c` roda esse
plano por um modelo do caminho A/C/D do Blitter e compara com o
`bn_sprite_draw()` byte a byte nas seis planas — 6 570 casos, todo x em
que a janela de duas palavras cabe, as bordas de cima e de baixo linha
por linha, e as posicoes que o jogo realmente usa. O modelo assume o que
o hardware faz com o shifter, as mascaras de primeira e ultima palavra e
as minterms; se alguma dessas estiver errada, a figura sai errada no
Amiga e certa aqui. O que o teste resolve sao os enderecos, o
deslocamento, a contagem de linhas e o recorte.

Um sprite cuja janela de duas palavras nao cabe na linha volta para o
`bn_sprite_draw()`, que recorta byte a byte como sempre. No jogo isso
nao acontece: o campo tem 256 pixels a partir do x 32 de uma tela de
320.

O Blitter e pedido ao sistema com `OwnBlitter()` e devolvido com
`DisownBlitter()`, uma vez para o rastro e a bola e outra para as
raquetes, com `WaitBlit()` antes de qualquer leitura ou escrita da CPU
nas mesmas planas — a copia do placar entra entre as duas.

Logo depois de pegar o Blitter, um blit de uma linha com A zerado passa
pelo shifter. O hold do canal A atravessa linhas e blits, e e disso que
o desenho depende: a segunda palavra de cada linha da celula e zero,
entao o que entra na primeira palavra da linha seguinte e zero. A unica
palavra sem antecessora nossa e a primeira do primeiro blit depois que o
Blitter voltou de quem o tinha, e o manual nao promete que o hold seja
limpo ao comecar um blit. Menos de um microssegundo, duas vezes por
quadro.

Nao medido ainda no alvo. Pela conta: ~84 blits de 32 palavras com tres
canais, uns 13 us cada, dao perto de 18 linhas contra as 167,6 de hoje.


## 2026-12-13 — A leitura da tira: o placar caiu de 284,6 para 20,5

Rodado no A1200 020/14 MHz, 478 quadros de partida (6 tijolos, 3 rolagens):

```
frame mean    308 of 313 lines      object 167.6
frame worst   821 of 313 lines      copy    84.8
frames late    71 of 478            scroll  26.7
                                    hud     20.5
                                    audio    4.9
                                    logic    4.4
```

A soma das etapas da 308,9 e bate com a media. **O placar caiu de 284,6
para 20,5 linhas** — 93% a menos — e o quadro foi de 561 para 308. Isso
e menos de um campo, entao os 50 Hz existem a maior parte do tempo; mas
`71 of 478` quadros ainda passam, e o pior ainda e 821. Esta na borda,
nao dentro.

O que a tira custa por quadro sao seis `CopyMem` de 640 bytes. Pela
proporcao com a copia do ring (61 440 bytes em 84,8 linhas) isso deveria
dar ~5,3 linhas, e deu 20,5. As refeituras da tira nao explicam a
diferenca: foram 9 eventos em 478 quadros, e cada refeitura agora
desenha em Fast RAM. A hipotese e que `AllocMem(MEMF_PUBLIC)` esteja
devolvendo Chip RAM nesta maquina, o que faria a copia ser Chip para
Chip. Nao foi conferido, e a 20,5 de 308 nao e mais o pedaco a atacar.

As etapas nao comparaveis entre versoes: `scroll` foi de 5,0 para 26,7
porque esta leitura teve 3 rolagens e a da v0.39 teve as suas; o custo
depende do que aconteceu na partida, nao da versao.

**O que sobrou:** `object` 167,6 (54% do quadro) e `copy` 84,8 (28%).
Juntos, 82%. O desenho da bola, do rastro e das duas raquetes pixel a
pixel e agora, de longe, o maior pedaco — e o blitter ja esta escrito e
fora do build.


## 2026-12-13 — O placar desenhado uma vez, nao sessenta

Medido no A1200 020/14 MHz, com as etapas ja separadas:

```
frame mean    561 of 313 lines      hud    284.6
frame worst   789 of 313 lines      object 175.3
frames late   154 of 155            copy    87.4
```

O quadro custa **1,8 campos**: o jogo roda a 25 fps no alvo, nao a 50, e
`154 of 155` nao e ruido de medicao, e todo quadro perdendo o campo. A
soma das seis etapas, 561,5, bate com a media de 561 — o medidor somado
da v0.39 esta honesto.

Metade disso era o placar. `bn_hud_draw` redesenhava tudo todo quadro:
os rotulos LEVEL/SCORE/BALLS/EB, o nivel, os seis digitos mais o zero
literal do `#C790`, os quatro ovais de bonus. Sao ~21 blocos de 8 linhas,
cada um escrevendo tres bytes por linha em seis planas de Chip RAM, com
leitura-modificacao-escrita em cada um — e quase nada disso muda de um
quadro para o outro.

Agora o frontend desenha a faixa **uma vez** numa tira de 16 linhas em
Fast RAM — o preenchimento da cor de borda que o `blit_ring` poe debaixo
do placar, e o placar por cima — e copia essa tira de 3 840 bytes para a
tela a cada quadro. A tira so e refeita quando o jogo muda o que ela
mostra: nivel, pontos, vidas, os quatro ovais, o campo de pontos apagado
do game over, ou a cor da borda.

O desenho continua o mesmo pixel por pixel, e isso esta testado:
`test_hud_strip` desenha o mesmo estado dos dois jeitos e compara as 16
linhas byte a byte, em todas as seis planas, incluindo o fundo — os
glifos se mascaram sozinhos, entao uma tira montada sobre o fundo errado
diferiria so entre as letras.

A faixa cabe nisso porque o mapa nao chega la: `BN39_FIELD_LINES` e 192 e
o placar fica em 195..210, dentro da banda lisa de cor de borda que o
`blit_ring` pinta com `memset`. Nada rola debaixo dele.

`bn_hud_draw_at()` e `bn_hud_blank_score_at()` sao os mesmos desenhos com
a linha de cima onde se pedir; `bn_hud_draw()` e `bn_hud_blank_score()`
continuam existindo e chamam esses com `BN_HUD_TOP_Y`.

Corrigido de passagem: `bn_hud_draw` lia `pens->top_upper` antes de
testar `pens` contra nulo.

## 2026-12-13 — Onde vao as 233 linhas: o placar e os objetos

Primeira leitura por etapa, A1200 020/14 MHz, 669 quadros:

```
frame mean    201 of 313 lines
frame worst   285 of 313 lines
frames late   0 of 669
frame parts   (lines of the mean, each stage in order)
  logic       4.0
  scroll      19.7
  copy        54.4
  audio       5.0
  sprite      149.7
```

**O meu palpite estava errado.** Eu tinha apontado a copia do ring como o
maior suspeito, por volume: 61 440 bytes lidos e escritos por quadro. Ela
custa 54,4 linhas — 23%. O desenho dos objetos em C custa **149,7
linhas, 64% do quadro**, quase o triplo. Oito formas de 16x16 nao valem
9,6 ms: o que custa e o jeito, um pixel de cada vez em seis planas, com
leitura e escrita em Chip RAM para cada uma. Sao ~12 000 ciclos de
leitura-modificacao-escrita por quadro.

A ordem do ROADMAP se inverte: **o blitter para os objetos vem antes dos
ponteiros de bitplane.**

### E a media de 201 estava mentindo

As cinco etapas somam **232,8** linhas, e a media impressa dizia 201. A
diferenca de 31,8 linhas por quadro, sobre 669 quadros, da exatamente
**68 campos inteiros de 313 linhas**.

Era o limite que ficou registrado em "A medida honesta" e que eu nao
tinha ligado a este numero: a media media o quadro como um unico trecho,
`raster_line()` final menos inicial, com volta em 313. Um quadro que
custasse mais que um campo inteiro voltava pelo contador e aparecia como
o resto pequeno — e, aparecendo pequeno, tambem nao cruzava o teste de
290 que conta os atrasados. Dai `frames late 0 of 669` num jogo que
estourava o campo em ~68 quadros, 10% deles.

Agora o quadro e a **soma das suas etapas**, e nenhuma etapa isolada
chega perto de um campo, entao nada se perde na volta. O numero pode
passar de 313: e um quadro que custou mais do que o campo que tinha.

### E o maior pedaco virou dois

`sprite` virou `hud` e `object`: o placar, que o `MOSTRA_PLACAR` redesenha
inteiro todo quadro e nao se move, separado do rastro, da bola e das duas
raquetes, que se movem. Se o placar for caro, ele nao deveria ser
redesenhado; se forem os objetos, o blitter resolve. Sao dois remedios
diferentes e ate agora estavam no mesmo numero.

Saiu tambem o `frame_start_line`: tres telas de menu ainda o escreviam
sem nunca ligar o relogio, lixo de antes do conserto do medidor.

## 2026-12-13 — Repartir o quadro em cinco etapas

As 191 linhas de 313 do A1200 real dizem que o quadro e caro e nao dizem
onde. Agora dizem. O relogio continua medindo o quadro inteiro, e por
dentro cada etapa fecha o seu pedaco:

| etapa | o que entra |
| --- | --- |
| `logic` | `bn_game_step` e `bn_game_logic_frame` — o jogo, sem Amiga nenhum |
| `scroll` | o apagamento do tijolo e `bn48_progression_frame`, que escrevem no ring |
| `copy` | `blit_ring()` — as seis planas do ring copiadas para a tela |
| `audio` | `bn_music_tick` e `bn_audio_update` |
| `sprite` | rastro, bola, placar e as duas raquetes, pixel a pixel em C |

Elas sao o quadro inteiro, em ordem, e somadas dao a media.

**A unidade mudou dentro do medidor.** Uma linha de raster e 64 us, grossa
demais para dividir um quadro: as etapas baratas leriam 0 ou 1 e nada no
meio. O byte baixo do `VHPOSR` e a posicao horizontal do feixe em clocks
de cor sobre dois, entao a linha PAL tem 114 tiques de 0,56 us. O bit V8
mora noutro registrador e o feixe pode cruzar a linha 255 entre as duas
leituras, entao `raster_tick()` le o V8 dos dois lados do `VHPOSR` e
tenta de novo se ele mexeu. O resumo imprime em decimos de linha, para
continuar comparavel com a media de 191.

O resumo final ganhou:

```
frame parts   (lines of the mean, each stage in order)
  logic       0.0
  scroll      0.0
  copy        0.0
  audio       0.0
  sprite      0.0
```

Sem mudanca de comportamento: so medida. Quadro sem relogio proprio — os
menus, a pausa — nao cobra etapa nenhuma, pela mesma razao que nao conta
quadro.

## 2026-12-13 — A medida de verdade: 191 linhas de 313

Leitura num A1200 **020 a 14 MHz, 2 MB chip + 2 MB fast**, que é a
máquina-alvo:

```
games         1
frames        148
frame mean    191 of 313 lines
frame worst   304 of 313 lines
frames late   2 of 148
```

**A conclusão de hoje de manhã estava errada, e a culpa é da máquina em
que eu li.** As leituras de 18 e 19 linhas vieram de um WinUAE com o
020 andando muito mais rápido que 14 MHz. Medi outra máquina e escrevi
no ROADMAP que o desenho em C "não é gargalo". No A1200 de verdade o
quadro custa **191 das 313 linhas — 61% do campo**, dez vezes o que eu
tinha anotado. O pior chega a 304, à beira do campo inteiro, e dois
quadros em 148 passaram de 290 e perderam o campo seguinte.

O jogo ainda roda a 50 Hz na média, mas com 39% de folga: qualquer
quadro mais carregado — mais tijolos a apagar, a rolagem andando —
cai para 25.

Os dois itens de desempenho do ROADMAP voltam a ser itens de
desempenho, não de arquitetura. O maior suspeito por volume é o
`bn_frontend_present()`: seis planas inteiras do ring copiadas para a
tela a cada quadro, **61 440 bytes lidos e 61 440 escritos pela CPU**.
É de longe o maior pedaço de trabalho do quadro, e o item que o elimina
por inteiro — apontar os bitplanes para a linha de origem do ring em vez
de copiar — passa a ser o primeiro da lista.

Antes de otimizar, falta medir por partes: hoje o relógio cobre o quadro
inteiro, de `bn_frontend_frame_begin` até o `wait_frame`, e não sei
quanto é cópia, quanto é sprite e quanto é rolagem.

Fica também a regra: **medida só vale com a configuração do WinUAE
anotada junto.**

## 2026-12-13 — A barra de espaço não é gatilho

A tela de opções fechava no instante em que a barra de espaço descia, e
a de recordes logo atrás. A barra de espaço virou gatilho por invenção
deste port, não por leitura do original.

`LE_GATILHO` (**A114**) chama `GTTRIG` com A=1 e depois com A=2 — as
duas portas de joystick — e **nunca com A=0**, que no MSX é a barra de
espaço. Quer dizer: no tipo de controle "teclado" não existe botão de
tiro nenhum. A barra chega ao programa só como a tecla #20 saindo do
`CHGET`.

E o que a `TELA_OPCOES` faz com a tecla #20 é instrutivo. **B435**
mascara a tecla com #1F antes da cadeia de casos, que compara com 1, 2,
3 ("A", "B", "C") e #1C-#1F (as setas). `#20 & #1F = 0`: a barra não
casa com caso nenhum, cai por **B510** até **B526**, e lá **B561** só
põe `TEMPORIZADOR` de volta em zero. Na tela de opções a barra de espaço
**adia** a saída, não escolhe nada. A saída está em **B5DA-B5E5**: a
tecla igual a #0D, ou o gatilho de joystick, que o `TECLA_OU_TIRO`
(A137-A142) converte em #0D.

Duas coisas mudaram:

- O tipo "teclado" não devolve mais gatilho (`src/amiga/bn_input.c`).
  Nada se perde: a bola nunca é sacada à mão — `JOGO_INIT` já a deixa
  lançada —, então o único gatilho que o jogo lê é o de uma porta de
  joystick.
- A tela de opções passou a ler **uma tecla por quadro** com
  `bn_input_take_any`, como o **B415** faz, e a despachar a cadeia de
  casos sobre ela. Com isso qualquer tecla apertada ali adia o tempo
  limite, como o B561 manda, e nenhuma sobra para a partida seguinte.

`tests/host/test_input_types.c` ganhou o caso: a barra de espaço
pressionada fica `held`, dá `fire == 0`, e continua sendo uma tecla que
o `ESPERA_TECLA` consome uma vez.

### A tela de recordes só pede nome acima de 2170

Não é defeito. **B281-B286**: se `REC_POSICAO >= 8` — ou seja, se a
pontuação não entrou na tabela — a tela escreve " HIGHSCORES" e chama
`ESPERA_TECLA` (**B339**), que sai em **qualquer** tecla, barra de
espaço inclusive. Só abaixo de 8 é que vem "YOUR NAME PLEASE" e o
`LE_NOME` (**B2CA**). A sétima colocação da tabela de fábrica é **2170**;
abaixo disso a tela é só a tabela, e uma tecla a dispensa.

## 2026-12-13 — A tela de recordes passava num piscar

O jogo acaba, a tela de Game Over aparece, e a tela dos recordes — a que
pede o nome — passa num piscar e volta para a abertura. A causa não está
nela: está no laço da partida.

`JOGO_LACO` chama `TECLA_OU_TIRO` (**B99B**) uma vez por quadro, logo
depois de `LOGICA_QUADRO`, e compara o resultado com #1B em **B99E**.
`TECLA_OU_TIRO` (A126) chama `LE_TECLA` (**A0F0**), e `LE_TECLA` é
`CHSNS` seguido de `CHGET`: ele **tira** um caractere do buffer de
teclado da BIOS. Ou seja, por mais teclas que se aperte durante a
partida, o buffer está **vazio** quando `VIDAS` chega a zero. E as duas
telas seguintes respondem a qualquer tecla — `ESPERA_TECLA` em **AF1D**
no Game Over e em **B339** nos recordes — então começam do nada e
esperam de verdade.

O port guarda as teclas numa fila de oito. O laço da partida tirava
dela só dois códigos, ESC e F1, pelo nome; a barra de espaço que saca a
bola e as setas que movem a raquete ficavam. No fim de uma partida a
fila estava cheia de teclas velhas, e o Game Over comia uma e a tela de
recordes comia a seguinte. Com um RETURN preso ali — sobra fácil da tela
de opções — a fila ainda fazia pior: nos recordes o #0D grava o nome
como "ANONYMOUS" e sai na hora.

O laço agora tira uma tecla por quadro, no mesmo ponto do `JOGO_LACO`, e
testa ESC (e o F1 do port) sobre ela. `tests/host/test_key_queue_drain.c`
roda 600 quadros de uma partida com as duas disciplinas: a antiga deixa
as oito presas, e as duas telas seguintes são despachadas por um #4F e
um #4E — setas apertadas durante o jogo. A nova deixa zero, e as duas
esperam.

## 2026-12-13 — A medida: 18 linhas de 313

> **Revogado no mesmo dia.** Esta leitura é de um WinUAE com o 020 bem
> mais rápido que os 14 MHz do A1200. No alvo o quadro custa 191 das 313
> linhas; ver "A medida de verdade: 191 linhas de 313" no topo. O que
> segue vale só para a parte do medidor — o conserto do `312` está certo.

Primeira leitura com a média no lugar:

```
frame mean    18 of 313 lines
frame worst   312 of 313 lines
frames late   1 of 1110
```

Dezoito linhas de 313 é 6% do campo — ~~o desenho dos sprites em C não
é gargalo nenhum~~. **Falso:** era outra máquina. Os arquivos
`bn_sprite_aga32_bn20`, `bn_sprite_runtime_bn21` e
`bn_trail_blitter_bn22` continuam fora do build, mas agora por não
estarem prontos, não por serem desnecessários.

E o `312` que teimava em aparecer era **a medida, não o jogo**. O
medidor contava todo quadro que passasse por `bn_frontend_wait_frame`,
e as telas de menu e a pausa chamam essa função só para marcar o passo:
elas nunca abrem um relógio com `bn_frontend_frame_begin`. Para esses
quadros `used` era a distância até o `frame_start_line` do que quer que
tivesse rodado por último — qualquer número entre nada e um campo
inteiro. Depois que a demonstração acaba, o ciclo de menus continua
somando no mesmo medidor até alguém sair, e bastava um desses para
cravar o pior quadro em 312 e o único atrasado.

Agora só conta quadro com relógio aberto. Os laços da partida e da
demonstração abrem o seu; o `present` abre um se ninguém abriu; menu e
pausa não entram mais na conta.

Fica registrado um limite que permanece: `used` é a diferença de
`raster_line()` com volta de 313, então um quadro que passe de um campo
inteiro **aparece pequeno**, não grande.

## 2026-12-13 — A música do jogo entrava atrasada

`MUS_TOCA_TITULO` (9259) e `MUS_TOCA_JOGO` (926C) são **as mesmas quatro
instruções** com operandos diferentes: `SOM_DESLIGA`, depois `MUS_INICIA`.
E `SOM_DESLIGA` (923F) escreve zero nos registradores 8, 9 e 10 do PSG —
os três volumes de canal — antes que uma nota da música nova seja lida.

No port só o caminho do título fazia isso. `bn_frontend_music_game`
trocava os ponteiros de sequência e mais nada, deixando de pé o estado
por voz da música anterior: `bn_music_start` é o `MUS_INICIA` e portanto
reinicia a posição **das vozes A e B apenas** (o original pula a C), e
não toca nos envelopes, nas durações nem nos efeitos de nenhuma delas. A
música do jogo então demorava segundos para se fazer ouvir por cima do
que ainda estava rodando — só os efeitos sonoros apareciam.

As duas funções passaram a ter a mesma forma, que é o que o original diz.

## As raquetes no attract: o original as deixa soltas

Verificado instrução por instrução, porque a expectativa não bate.

`DEMO_LACO` (B9FD-BA60) faz três coisas com as raquetes:

- **BA00-BA20**: se `RAQ1_X < #32`, `RAQ1_DX = 3`; se `RAQ1_X >= #C9`,
  `RAQ1_DX = -3`. A raquete de cima varre o campo sozinha.
- **BA25-BA2F**: `RAQ2_X = hi(BOLA_X)`. A de baixo é **grudada na bola**,
  por atribuição direta, a cada quadro.
- **BA34-BA3E**: `RAQ2_DX = hi(BOLA_VX)`.

O travamento entre as duas é o `LB97E`, e ele está **dentro do
`JOGO_LACO`**, não no `DEMO_LACO`. Então no attract do original as duas
raquetes andam mesmo independentes: a de cima varrendo, a de baixo
seguindo a bola.

E o eixo vertical: `RAQ1_DY` é escrito em exatamente dois lugares no
programa inteiro — **AACF** (`JOGO_INIT`, zero) e **B940** (`JOGO_LACO`,
do controle). `RAQ1_Y` em quatro — **AAC5** (#90 inicial), **9B00**
(`MOVE_RAQUETES`), e **994D**/**9916** (o bloco especial #20 que esconde
a raquete com #DC e o temporizador que a devolve a #90). Nenhum deles no
caminho da demonstração.

Logo, no attract a raquete de cima fica no #90 em que começou. O port faz
o mesmo. Mudar isso é possível, mas seria um acréscimo declarado, como a
pausa — não uma correção.

**Decidido em 2026-12-13: fica fiel.** O attract mantém as duas raquetes
soltas como o `DEMO_LACO` manda. Não mexer nisso em revisão futura: não é
defeito, é o original.

## 2026-12-13 — A medida honesta: média, pior e atrasados

A primeira leitura de verdade veio assim:

```
games 2, frames 2516
worst frame 312 of 313 lines
frames late 3
```

Três atrasados em 2516 quadros é 0,12% — o jogo segura os 50 Hz
praticamente o tempo todo. Mas o pior de 312 linhas tinha um artefato
meu dentro: antes do laço há um `present` que **não espera o retraço**,
então o relógio do primeiro quadro começava no meio do campo e media
lixo. Com duas partidas, isso explica dois dos três "atrasados".

Agora o laço da partida e o da demonstração pousam numa borda de campo
(`bn_frontend_wait_frame`) **antes** de zerar o medidor, de modo que o
meio-quadro inicial fica fora da conta.

E o pior sozinho não diz nada sobre frequência, então entrou a **média**.
O resumo de saída traz:

```
frame mean    NNN of 313 lines
frame worst   NNN of 313 lines
frames late   N of NNNN
```

É a média que decide se vale encarar o blitter.

## 2026-12-13 — Os dois eixos da raquete, e a medida que não aparecia

### A medida não saía

Eu só a imprimia no fim de uma partida concluída, e quem sai com ESC — ou
quem apenas assiste ao attract — nunca via número nenhum. Pior: a
demonstração não era medida de forma alguma. Agora `run_attract` começa o
relógio a cada quadro como o laço da partida, e o resumo de saída traz
sempre:

```
worst frame   NNN of 313 lines
frames late   N
```

### Os dois eixos

`MOVE_RAQUETES` (9AA7) trata as duas raquetes de modo diferente, e o
port já estava certo nisso:

- `RAQ2_X += RAQ2_DX`, preso em [#16, #E6] — 9AA7-9AC0
- `RAQ1_X += RAQ1_DX`, preso em [#16, #E6] — 9AC3-9ADC
- `RAQ1_Y += RAQ1_DY`, preso em **[#28, #A0]** — 9ADF-9B00, e pulado
  enquanto `RAQ1_Y` for o sentinela #DC

RAQ2 **não tem Y nenhum**: o `FISICA_BOLA` a testa contra a constante
**#B6** (9C85), e o `MOVE_RAQUETES` escreve só X nos quatro slots de
sprite dela (9B27-9B37), enquanto RAQ1 recebe os dois (9B03-9B25).

Então a raquete **de cima** é a RAQ1 — que o `JOGO_INIT` põe em #80,#90
(AABE-AAC5) — e é ela que anda nos dois eixos; a de baixo fica em #B6 e
só desliza. Com um jogador, o `LB97E` dá a ela o X da de cima.

E o `DEMO_LACO` **nunca escreve `RAQ1_DY`** — só `RAQ1_DX`, `RAQ2_X` e
`RAQ2_DX`. Durante a demonstração inteira a raquete de cima fica no #90
em que começou. Isso é do original, não omissão do port.

### O que de fato estava frouxo

O `LB97E` faz duas coisas (B97E-B981 põe o delta em `RAQ2_DX`, B984-B987
põe `RAQ1_X` em `RAQ2_X`) e o port as tinha separadas: o núcleo copiava a
posição e o `main` copiava o delta. Funciona enquanto o chamador cooperar
— e qualquer um que passasse um `dx2` próprio soltaria as duas raquetes,
porque elas recortam independentemente e, uma vez que uma encostasse numa
parede, ficariam apartadas para sempre. As duas metades passaram para o
núcleo.

`test_paddle_axes` prende tudo isso: os limites #28/#A0 e #16/#E6, os três
pixels por quadro, o sentinela #DC, o travamento com um jogador mesmo
recebendo `dx2` zero, e os 600 quadros de demonstração que deixam o Y
onde o `JOGO_INIT` o pôs.

## 2026-12-13 — Medir o quadro, e escrever os sprites por linha

Dois passos em direção ao item dos sprites, nesta ordem de propósito:
medir antes de otimizar, e otimizar o que é seguro antes de trocar de
arquitetura.

### O quadro agora é medido de ponta a ponta, e relatado

O medidor já existia — `worst_lines` e `late_frames`, em linhas de
varredura — mas tinha dois buracos. O relógio começava dentro do
`bn_frontend_present`, então **o passo do jogo, a lógica, o apagamento do
tijolo e o scroll ficavam fora da conta**; e os dois acessores
`bn_frontend_worst_lines`/`late_frames` nunca eram chamados por ninguém,
de modo que o número era calculado e jogado fora.

`bn_frontend_frame_begin()` começa o relógio no topo do laço da partida,
e o `present` só o inicia se ninguém o tiver feito. No fim de cada
partida sai:

```
  worst frame NNN of 313 lines, N frames late
```

313 é o campo PAL inteiro; "late" conta os quadros que passaram de 290
linhas, onde já não há margem para terminar antes do retraço e o
`WaitTOF` seguinte custa um campo inteiro.

### `bn_sprite_draw` escreve por linha

Uma linha de sprite são dezesseis pixels; depois que os três bits baixos
de x os deslocam, eles ocupam exatamente **três bytes** de um plano.
Escrever esses três bytes é todo o trabalho. A versão anterior fazia
leitura-modificação-escrita dos seis planos **para cada pixel aceso** —
num sprite 16x16 cheio são 1536 acessos a byte, contra 288 desta.

São 14 chamadas por quadro: quatro círculos de rastro, dois da bola e
quatro de cada raquete.

O desenho é idêntico, recorte incluído. As duas versões cortam bytes
inteiros e nunca pedaços de um: um byte de índice negativo só contém
pixels à esquerda da tela, e um em `row_bytes` ou além só pixels à
direita. `test_sprite_draw_rows` guarda o laço de pixel antigo na
íntegra e põe os dois lado a lado:

```
591976 positions compared, 522808 of them drew something
```

Planos comparados inteiros, byte a byte, com ruído semeado antes de cada
caso para exercitar também a metade da caneta que *apaga*.

### O que não foi feito

Não troquei para os sprites de hardware nem para o blitter.
`bn_sprite_aga32_bn20`, `bn_sprite_runtime_bn21` e
`bn_trail_blitter_bn22` continuam fora do build: são uma arquitetura
paralela, construída sobre o pipeline de assets `bn_sprite_assets_bn20`
em vez do `page` que o renderizador usa hoje, e o `bn22` apenas **monta**
jobs de blitter — nada ali escreve registrador nenhum. Adotá-los é trocar
a representação dos assets e ainda escrever o executor do blitter sob o
sistema operacional, que aqui fica de pé (Intuition). Nada disso é
testável nesta máquina. A medida acima é o que deve decidir se vale.

## 2026-12-13 — Pausa na F1 (acréscimo do port, não do original)

**O original não tem pausa.** Isto é um acréscimo deliberado deste port,
e fica marcado como tal no código, no cabeçalho e aqui.

O que o disassembly mostra:

- `JOGO_LACO` (B934-B9AF) faz três comparações e só três:
  `DOIS_JOGADORES != 0`, `VIDAS == 0` e `TECLA == #1B` (ESC). Nenhuma
  outra tecla é olhada durante a partida.
- `INT_JOGO` (9ED2) são onze chamadas — física, bônus, raquetes, efeitos,
  rastro, sprites, scroll, temporizador, música, som, animação — e
  nenhuma delas lê o teclado.
- O jogo instala o próprio tratador em `H.KEYI` (#FD9A, em A09E-A0A4) e
  **nunca consulta `INTFLG` (#FC9B)**, que é onde a BIOS deposita a tecla
  STOP. Sem essa leitura, STOP não produz efeito algum.
- `LE_TECLA` (A0F0) usa `CHSNS`/`CHGET` e devolve 0 quando não há tecla;
  quem o chama na partida é o `TECLA_OU_TIRO`, e o resultado só é
  comparado com #1B.

Listas de controles de MSX que atribuem F1/STOP à pausa descrevem a
convenção da BIOS e do BASIC, não este jogo. (A mesma fonte também
atribui as teclas 1/2/3/4 à tela de opções, e isso é falso: a
`TELA_OPCOES` compara #1C, #1D, #1E e #1F — as setas.)

### O acréscimo

`bn_frontend_pause()` na tecla **F1**. Não toca estado de jogo nenhum: o
laço da partida simplesmente deixa de chamar o passo, então o quadro fica
como está e a palavra é escrita por cima do campo, que o próximo
`bn_frontend_present` repinta ao sair. Paula continua sendo alimentada,
então a música segue tocando. F1 de novo retoma; ESC sai, como ele já
sairia (B99B-B9AC).

A palavra é escrita na codificação de texto do próprio original: o bit 7
é o que o `bn_font_text_code` (A36A-A391) transforma em maiúscula, então
"PAUSE" são os bytes #D0 #C1 #D5 #D3 #C5. Um 'P' simples sairia
minúsculo.

`test_pause_overlay` cobre justamente o que o frontend não deixa testar
— ele precisa de Intuition e de Paula para rodar:

```
D0 -> 50 ('P'), C1 -> 41 ('A'), D5 -> 55 ('U'), D3 -> 53 ('S'), C5 -> 45 ('E')
81 pixels, x 144..176, y 93..99
centred at 160, field centre 160
```

## 2026-12-13 — A demonstração não acaba quando as bolas acabam

`DEMO_LACO` (BA43-BA5D) pergunta duas coisas ao sair: houve tecla, e o
`TEMPORIZADOR` passou de #1E. Nunca olha `VIDAS`. Quem encerra por falta
de bolas é o `JOGO_LACO`, num único teste em **B98D** — `VIDAS == 0`, ou
ESC.

E `BOLA_PERDIDA` (9BCB) não encerra nada: toca o som da perda, tira uma
vida **a menos que o contador já esteja vazio** (9BE5 pula o `dec` no
zero, então ele satura em 0 em vez de dar a volta para #FF) e inverte a
bola nos dois eixos. A partida segue; a pausa de dois segundos é só a
prioridade do som, que o `FISICA_BOLA` respeita.

O port já era fiel ao `BOLA_PERDIDA`, mas aplicava o teste do `JOGO_LACO`
também na demonstração: `bn_game_logic_frame` levantava `game_over` e
`bn_game_step` passava a recusar o quadro. Agora o teste é do
`JOGO_LACO` e só dele — `bn_game_demo_begin()` o segura —, e a
demonstração joga com o contador em zero e a bola rebatendo na borda de
baixo até o próprio temporizador dela acabar.

`test_demo_endless` roda a mesma posição duas vezes, com as raquetes
estacionadas longe da bola, e compara os dois laços:

```
match: over at frame 1081, 0 lives, 5 balls lost
demo : over at frame 0, 0 lives, 83 balls lost
```

A partida acaba; a demonstração perde 83 bolas em 20000 quadros, não
acaba, e o contador fica em 0 em vez de dar a volta. O teste ainda
confirma que a física continua andando depois disso — `bn_game_step`
retorna cedo com `game_over`, então uma bola que se move prova que a
porteira nunca fechou.

## 2026-12-13 — O tijolo destruído fica destruído

Três defeitos relatados depois da v0.29.

### Meio tijolo sobrava na tela

A captura foi medida em pixels: o resíduo tem **16×8 pixels do Amiga**,
metade de um tijolo, a metade de cima. O apagamento não era o culpado —
`APAGAR_TIJOLO` apagou as duas metades, no lugar certo. A metade de cima
era **desenhada de novo depois**.

No original a fase inteira está na VRAM e o VDP só move a janela por
cima dela, então o que é apagado fica apagado. Este port desenha cada
linha de varredura sob demanda, a partir da página intacta, e uma linha
que entra pelo topo depois de um tijolo dela ter sido destruído trazia o
tijolo de volta. Acontece quando a bola acerta a metade de baixo de um
tijolo cuja metade de cima ainda está acima da borda da tela:
`ATINGE_TIJOLO` (9B54-9B5D) sobe uma linha e esvazia as duas.

Agora a linha que o scroll expõe vem da **grade de colisão viva** — o
`MAPA_TIJOLOS` do original — e não da página. O quarto certo do gráfico
vazio é recuperado do tile original: `#EE | (orig & #11)`, que dá os
mesmos #EE #EF / #FE #FF que `APAGAR_TIJOLO` escreve.

`test_brick_erase_live` roda uma partida inteira pelo laço de verdade e
cobra, a cada quadro e em cada uma das 1024 células, que uma célula
vazia no mapa mostre gráfico vazio na tela. Antes: 550 discordâncias em
12000 quadros. Agora: **0**.

### Ruído na tela de game over

`JOGO_LACO` termina com `jp MUS_TOCA_TITULO` (B9AF) e `DEMO_LACO` também
(BA60): ao sair da partida ou da demonstração o original **troca para a
música do título**, e é ela que toca sobre o game over e os recordes. O
port não trocava, e a sequência do jogo corria para fora do fim.
`bn_frontend_music_title()` faz a troca nos dois pontos.

### A demonstração que não acontecia

A tela de título mantinha um `BN_Input` próprio enquanto todas as outras
dividem o mesmo: uma tecla ficava pendurada na fila e era gasta pela
tela seguinte, encerrando a demonstração antes de ela começar.
`TECLA_OU_TIRO` lê a tecla do momento, sem fila — agora a tela de título
usa o estado comum e `menu_screen` o limpa antes de cada tela.

Suíte: 44/44. Binário: 136.500 bytes.

## 2026-12-13 — DEMO_FASES: a demonstração em quatro fases

`DEMO` (B9BE-B9E8) não começa na primeira fase. Ele lê `DEMO_FASES`
(B9B2) — quatro palavras, #1C38, #1A70, #1980 e #1CF0 — e põe a escolhida
em `NIVEL_VRAM` antes de chamar `JOGO_INIT`. Pela regra do placar,
`(#1F18 - NIVEL_VRAM) / 64 + 1`, são os níveis **12, 19, 23 e 9**, que é
exatamente o que o comentário do disassembly diz.

`DEMO_INDICE` (B9BA) é um **deslocamento em bytes**, não um número de
entrada: B9DC-B9E8 soma 2 e mascara com 6, então anda 0, 2, 4, 6 e volta.
A entrada é lida antes do passo, então a primeira demonstração de uma
sessão é a do #1C38. É um byte dos dados do programa e sobrevive a tudo,
inclusive às partidas — aqui é um `static` com o mesmo papel.

### O que isso exigiu

`NIVEL_VRAM` não é onde o desenho começa: o topo da janela é
`NIVEL_VRAM - 8`. `JOGO` (B91D) escreve #1F18, e `JOGO_INIT` (AA72) nunca
toca nele — só desenha dali. Então `bn_frontend_reset_scene_at()` recebe o
`NIVEL_VRAM` e subtrai os oito.

A grade de colisão era o problema real. Só a da primeira fase está
compilada (`bn_game_map_initial`), e no original ela nem existe como dado:
`DESENHA_LINHA` (A673) guarda em `MAPA_TIJOLOS` cada tile que pinta, então
a grade **é** a tela, por construção. `bn48_load_map()` faz o mesmo —
monta as 32 linhas a partir da página, pela mesma indireção
registro → bloco → tile que o renderizador usa.

O teste tranca os dois lados: `bn48_load_map` na linha da primeira fase
tem de reproduzir célula por célula a grade compilada, e em cada uma das
quatro fases toda célula tem de ser o tile que o renderizador vai
desenhar ali. As quatro têm 528, 480, 440 e 760 tijolos.

## 2026-12-13 — o ciclo dos menus, a raquete parada e o ponteiro do mouse

Quatro defeitos vistos no WinUAE. Três eram erros do port; o quarto era o
ciclo do attract nunca ter sido lido inteiro. Detalhes em
`analysis/docs/BN24.4.6-menu-cycle-audit.md`.

### O ponteiro do mouse

`SetPointer` estava declarada no vetor **-552** de `intuition.library`, que
é `AddClass`. O certo é **-270**. O sprite em branco era alocado em Chip
RAM, preenchido e nunca instalado, então o ponteiro do sistema ficava sobre
o jogo o tempo todo. `OpenScreen` (-198), `OpenWindow` (-204) e
`CloseWindow` (-72) estavam certos, o que escondeu o erro.

### A música parando no Game Over

As duas animações que esticam o texto esperavam quadros sem adiantar a
música. No MSX a interrupção toca por baixo de tudo; aqui quem toca é o
laço de quadros. Eram 122 quadros parados — os 2,4 segundos da animação.
Agora existe `menu_frame()`, que espera **e** adianta a música.

### A raquete de cima parada

`DEMO` semeia `RAQ1_DX = 3` em B9F5, antes do laço. `DEMO_LACO` só força a
direção abaixo de #32 e a partir de #C9; no meio mantém a anterior.
`bn_game_init` deixa a raquete em #80 com delta 0 — exatamente entre os
dois testes — então o port repetia zero para sempre e a raquete de cima
ficava parada no centro. `bn_game_demo_begin()` faz o que B9F5 faz.

### O ciclo do attract

`MENU_CICLO` (BAEE-BB90) tem cinco estados, e o terceiro é `DEMO` — que
**abre com a tela de opções**. Ela sai com RETURN ou com `TEMPORIZADOR >
#1E` (B5E8-B5FC); o port não tinha esse tempo-limite, então a tela não
podia entrar no ciclo. O vídeo de referência confirma: ela aparece entre a
tela de pontos e a demonstração.

Também faltavam: uma tecla em **qualquer** tela do ciclo começa uma
partida (e `JOGO` abre com as opções), e depois da partida o original volta
ao ciclo (BB90) em vez de começar outra. Uma tecla durante a demonstração é
a exceção — BB40 manda de volta para a tela de título.

### O espelhamento das raquetes

A regra de um jogador que gruda RAQ2 em RAQ1 está em LB97E, **dentro do
`JOGO_LACO` e em nenhum outro lugar**. O port a tinha posto em
`bn_game_step`, usado também pela demonstração, e compensava rodando a
demonstração com `DOIS_JOGADORES = 1` — o que ligava por tabela a troca de
jogador a cada 100 pontos de `LOGICA_QUADRO`, que a demonstração do
original nunca faz. Agora a demonstração roda com a bandeira em 0, como
`INICIO` a deixa, e uma bandeira `demo` diz qual laço está correndo.

### Continua fora

`DEMO_FASES`: o original sorteia um de quatro pontos de partida para a
demonstração (níveis 12, 19, 23 e 9); o port sempre começa na primeira
fase. E a demonstração do port termina quando as bolas acabam, porque
`bn_game_step` para a física e não sobraria nada para demonstrar.

## 2026-12-12 — a tela de carregamento: BREAK.TIT desmontado

A última das quatro pendências. Exigia desmontar um segundo programa, e o
desmonte saiu limpo: 363 instruções alcançáveis a partir da entrada #8B7E
declarada no cabeçalho BLOAD, nenhum salto indireto, nenhuma sobreposição,
nenhuma falha de decodificação.

### O que destravou

**O runtime do compilador de pilha está nos mesmos endereços do BREAK.PRG.**
`RT_PUSH_HL` em #8204, `RT_POP_HL` em #8213, `RT_MUL` em #82AB,
`RT_PUSH_L_A` em #8473, `RT_FILL` em #8519 — os nomes de `break_prg.sym`
servem sem alteração nenhuma. Os dois binários saem do mesmo compilador,
que emite a biblioteca numa base fixa. Daí em diante foi leitura direta.

### O que o BREAK.TIT faz

SCREEN **5** (não SCREEN 8), borda preta no R#7, e então
`COPY "BREAK.RFF" TO (0,768)` — a tela de carregamento é um **arquivo do
disco**, não código que desenha o logo, que era a suposição da auditoria
anterior. O arquivo vai para a página 3, um RLE o expande para a página 2,
16 cores são programadas uma a uma com `SETPLT`, e um `BLTVV` leva
256×190 de (0,517) para (0,14).

As entradas da SUB-ROM foram fixadas pelo **formato dos parâmetros**, não
por memória: #0191 recebe seis coordenadas e é VRAM→VRAM; #019D recebe um
ponteiro de nome e só um destino, sem tamanho, e é disco→VRAM.

`ACPAGE` seleciona o banco de 64 KB das rotinas de byte da BIOS. Com
`ACPAGE = 2` todos os endereços fecham de uma vez: #8000 lido é #18000 =
página 3, #0000 escrito é #10000 = página 2, e (0,517) é a página 2 na
linha 5. Sem essa peça os números não batiam.

### O RLE e o arquivo

`BREAK.RFF`: cabeçalho de quatro bytes do `COPY` de disco (256 pontos ×
52 linhas) e 6656 bytes de carga que não são pixels, e sim o fluxo. O RLE
é por byte — bit 7 repete, sete bits baixos mais um são o comprimento — e
aplicado ao arquivo do disco produz **25600 bytes exatos**, consumindo
6469 dos 6656. A conta fechar na unha é a prova do formato.

Das 16 cores a figura usa cinco: preto, amarelo e as três do relevo
vermelho do logo. As outras onze estão na tabela e não aparecem.

### No port

O fluxo compactado vai inteiro para `src/data/bn_rff_data.c` (6656 bytes
contra 24320 de imagem crua) e é descompactado em tempo de execução pelo
mesmo RLE, em `src/aga/bn_loading_screen.c` — reproduzir o original em vez
de contorná-lo, e de quebra ocupa menos. As 16 cores tomam as canetas
0-15 das 64 enquanto a tela está no ar; `apply_palette()` devolve as do
mapa antes que qualquer outra coisa seja desenhada.

O teste confere a conta do RLE, três cores contra a paleta, **cada pixel**
da figura chegando como a caneta de mesmo número, que nada foi escrito
fora da área, e as cinco cores que a imagem de fato usa.

### A única decisão que não é do original

O original mantém a tela no ar enquanto o drive lê `break.vd1`,
`break.vd2` e `break.prg`. Aqui não há o que esperar: a tela fica três
segundos e qualquer tecla ou o gatilho a corta.

### Fora

Nada mais da lista do usuário. O que resta no ROADMAP é de outra natureza:
fidelidade do modo demo, dois jogadores, sprites por blitter, o áudio por
Copper, a pausa e a taxa de quadros nunca medida.

## 2026-12-12 — o placar de recordes e a digitação do nome

`TELA_RECORDES` (B121), a última das quatro pendências que dava para fazer
sem desmontar um segundo programa.

### O arquivo

`REC_SALVA` (9426) grava dois blocos de 128 bytes direto de `REC_ASSINATURA`
(#927F): o SCORES.BRK é uma imagem crua da memória do programa. Decodificado
contra o arquivo do disco original, byte a byte:

| offset | o que é |
|---:|---|
| 0 | a assinatura, dois bytes |
| 2 | `REC_PONTOS`, nove entradas de 16 bits; [0] é o #FFFF que a inserção persegue |
| 18 | `REC_NOMES`, oito ponteiros para dentro da própria imagem |
| 34 | os oito registros de nome, de 16 em 16: capacidade, tamanho, caracteres |

`REC_PONTOS` só tem oito posições, então escrever [8] cai em cima de
`REC_NOMES[0]`. O original faz exatamente isso em toda inserção que começa
na posição 7, e o arquivo do próprio disco carrega o resultado: no offset 18
está 196 — a pontuação que acabou de cair da tabela — onde deveria haver um
ponteiro. Nunca é lido como ponteiro, porque a tabela é desenhada das
posições 1 a 7, então o port grava o mesmo valor ali. Um arquivo que ele
salva é um arquivo que o original carrega.

O teste decodifica o SCORES.BRK do disco, confere as sete entradas (29000 do
"TFHFony", 15200 do "Loves", "MSX", "Music", "Food", "and", "Boobies"), e
reencoda para os mesmos 256 bytes, o atropelo incluído.

### A digitação

`LE_NOME` (A4A1) tem um defeito que foi reproduzido: em A544 o teste é
`cp #5A` seguido de `jp nc`, então o **'Z' maiúsculo** cai no ramo errado,
perde #20 e sai como ':'. As outras 25 maiúsculas ganham #80 e saem certas.

`TXT_APAGA_CURSOR` (A493), apesar do nome que o disassembly lhe deu, é quem
**desenha** o cursor: imprime o caractere #DF, que a dobra de caixa da fonte
transforma em '_', e recua para o próximo caractere cair por cima.

A entrada precisou de um mapa de códigos crus do teclado da Amiga para
caracteres (`bn_input_ascii`), com shift para maiúsculas — o único lugar do
jogo que lê texto.

### A fonte estava uma coluna à direita

O título e a tela de pontos imprimem com espaçamento 7 e 8 e fundo
transparente, e nunca mostraram o problema. A `TELA_RECORDES` imprime "Your
name please" com `TXT_ESPACO` = 6 **e fundo opaco** (`TXT_COR_FUNDO` = 1,
B145, que é como `LE_NOME` apaga um caractere imprimindo um espaço por
cima). `IMPRIME_CHAR` monta uma caixa de 10 de largura e escreve a caixa
inteira, então a caixa seguinte cai nas colunas 6 a 9 desta.

Meus glifos começavam na coluna 1 das oito, e portanto terminavam na coluna
6 da caixa — a que é coberta. Resultado: 'o' saía 'c', 'm' saía 'r', 'p'
saía 'f'. A fonte do BIOS começa na coluna 0. O gerador agora desloca cada
glifo uma coluna à esquerda quando a coluna 0 está livre, e a frase ficou
legível. Conferido contra a gravação, lado a lado.

### Também

- `ESPERA_TECLA` (A14B) **não** espera sem fim: zera `TEMPORIZADOR` e, quando
  passa de #1E, responde como se Return tivesse sido apertado. As esperas do
  port travavam para sempre; agora desistem no mesmo tempo. É isso que deixa
  o ciclo de attract atravessar essas telas sozinho.
- Com isso, os estados 4 e 5 da tabela de `MENU_CICLO` entraram: depois da
  demonstração vêm o Game Over e o placar com `PONTOS` zerado — zero não toma
  posição nenhuma, então a tela só mostra a tabela e passa.
- `bn_text` ganhou fundo opaco; o desenho da tela está em
  `src/aga/bn_scores_screen.c`, onde o host consegue ver, com PPM por estágio.

### Continua fora

A tela de carregamento. BREAK.TIT é um segundo programa Z80 (#8200-#8C00,
exec #8B7E, 2561 bytes), do mesmo compilador de pilha, com runtime próprio e
sem cadeias ASCII — o logo é desenhado por código.


## 2026-12-12 — a moldura cinza, a tela de pontos e o Game Over que cresce

Quatro pendências foram apontadas sobre a BN24.4.13: a tela de carregamento,
o attract mode sem as telas de explicação, a falta da animação de Game Over e
do placar de recordes, e a moldura cinza em volta da área de jogo. Três
entraram; o que ficou de fora está dito no fim.

### A moldura cinza

A tela da Amiga tem 320 pixels e a imagem do original tem 256, centrada em
x=32. As 32 colunas de cada lado estavam **pretas**, com uma linha de 1 pixel
em COR_BORDA na beirada. No MSX esse espaço é a borda do monitor, uma área
lisa na cor #49 — e é isso que a gravação mostra. `fill_margins()` agora
pinta as duas margens nos dois caminhos de blit, em todas as 212 linhas.

De quebra, as réguas horizontais em y=0 e y=191 estavam erradas: o código só
as pintava nos planos cujo bit de `pen_border` era 1, deixando os outros com
o conteúdo da imagem. Isso não dá COR_BORDA, dá uma mistura. Agora o `memset`
é incondicional e cada plano escreve o seu bit.

### TELA_PONTOS (ABD7), a tela que faltava no attract

`MENU_CICLO` (BAEE-BB90) percorre uma tabela de telas: título, **tela de
pontos**, demonstração, e volta. A do meio nunca tinha sido feita.

O fundo é mapa, como o das opções. `NIVEL_VRAM` é #1F60 e a janela começa
**oito linhas de mapa antes** — a mesma relação do título (#1F80/#1F78) e das
opções (#1FC0/#1FB8). Com a base #1F58 as cinco faixas de blocos de amostra
caem em y #20, #40, #60, #80 e #A0, na altura exata das cinco linhas de texto
que a rotina imprime em x #69. Com a base #1F60 caíam em #00..#60 e faltava
uma faixa: foi assim que a conta se fechou.

Os três `COPY_VRAM` do laço (ACAF-AD00) parecem um embaralhamento por uma
tira de rascunho em (0,#E0), mas somados dão uma coisa só: os quatro blocos
de 16 pixels de cada faixa **giram uma posição para a direita**, o último
virando o primeiro, a cada 8 vblanks. A tira fica em x #20..#5F da imagem,
que com BN_FIELD_X vira x 64..127 da tela — bytes inteiros, oito deles — então
aqui o giro é byte andando na linha.

Para decidir a ordem dos parâmetros li `RT_PUSH_L_A` (8473) em vez de adivinhar:
ele empilha HL e depois A, numa pilha que cresce para baixo, então A sai
primeiro. Com isso `COPY_PARAMS` (A1B9) lê SX, SY, NX, NY, DX, DY e tudo fecha.

O texto usa `TXT_ALTO_LIGA` — altura dobrada, diferente do título. Isso levou
`bn_text` a ganhar um `BN_TextStyle` com os globais que o original ajusta
antes de imprimir: `TXT_COR`, `TXT_COR_SOMBRA`, `TXT_ALTO`, `TXT_ESPACO` e
`TXT_SOMBRA`.

### A animação de Game Over

`TELA_GAME_OVER` (AEB4) imprime "Game Over" em ciano #E3 sobre #04, altura
dobrada, espaçamento 6, com `TXT_SOMBRA` = #FF — contorno nos oito vizinhos,
não só à direita e abaixo. Depois chama ANIM_GAME_OVER_1, _2, _1, _2, _1.

Os comentários do disassembly sobre as duas **estão trocados**: AD44 diz que
amplia na horizontal e copia linhas de #E0 de largura; AE08 diz vertical e
copia colunas de 1 pixel. Os parâmetros e a gravação concordam entre si e
contra os comentários.

Cada passo escreve a linha a distância d do centro nas duas linhas a 2d, com
d contando para trás — é isso que impede um destino de cair sobre uma origem
ainda por ler, e é por isso que o original conta para trás. Medido no host: a
palavra sai de 53x14 e chega a 212x112, exatamente 4x a largura e 8x a altura,
sem encostar na moldura.

Está em `src/aga/bn_game_over_anim.c`, em cima do `bn_planar_copy_rect` que já
existia, para poder ser testado no host; o frontend só pagina os passos. E
roda direto no bitmap da tela, como o original roda direto na VRAM: o
crescimento precisa ser visto acontecendo — a gravação pega quadros com o
texto antigo ainda de pé entre duas cópias esticadas de si mesmo.

### Uma ferramenta para enxergar

O ponto cego do projeto sempre foi este: a suíte do host testa números e a
coisa que o jogador vê nunca é vista. `tools/render_screen.c` renderiza
qualquer trecho do mapa para PPM pelo mesmo pipeline da Amiga, e os dois
testes novos escrevem PPM quando recebem um caminho. Foi assim que a base
#1F58 apareceu e que a animação foi conferida contra a gravação.

### O que não entrou

- **A tela de carregamento.** `AUTOEXEC.BAS` faz `BLOAD "break.tit",R` antes
  dos gráficos, então a arte está em BREAK.TIT. O arquivo **não é imagem**: é
  um segundo programa Z80 (carrega em #8200-#8C00, executa em #8B7E, 2561
  bytes), compilado pelo mesmo compilador de pilha e com runtime próprio — o
  byte mais comum é #CD, `call`, e não há uma cadeia ASCII nele. O logo é
  desenhado por código. Decodificar isso é desmontar um segundo programa.
- **O placar de recordes.** `TELA_RECORDES` (B121) são ~240 linhas: mapa
  #1FA0, a tabela `REC_PONTOS` ordenada, o campo de digitação do nome, e
  SCORES.BRK lido e gravado por FCB via BDOS. É tarefa própria.


## 2026-12-11 — animação da bola durante a perda de vida

- Corrigido o relógio de animação dos seis quadros da bola: ele agora avança
  em todos os quadros do laço de jogo, inclusive durante a pausa de 100 quadros
  do som de perda de vida (`SOM_PRIORIDADE == #3C`). Antes, `ball_physics()`
  retornava antecipadamente nessa pausa e impedia a troca dos padrões da bola.
- A apresentação continua usando os seis padrões originais da bola. A região
  inferior permanece encoberta pelo HUD na posição de saída, preservando o
  efeito visual de meia bola; não foi introduzido desenho de bola completa nem
  removido o ciclo de cores.
- Adicionado teste de regressão que verifica a sequência cíclica durante toda
  a pausa, sem deslocar a bola nem descontar vidas adicionais.
- Testes host: 34 aprovados, 0 falhas. `src/amiga` não é compilado pela suíte
  host. VBCC e WinUAE não estão disponíveis neste ambiente; build do alvo e
  conferência visual no A1200 continuam pendentes.

## 2026-12-11 — primeira integração da tela Game Over

- Adicionada `bn_frontend_game_over()`: reconstrói o mapa original `#1F40`
  (viewport começando em `#1F38`), renderiza as 20 linhas inferiores que não
  fazem parte do campo de jogo e apresenta o texto inicial no ponto original
  (#64,#60), usando a cor aproximada de `#E3`.
- O fluxo principal deixa de piscar o placar congelado e passa a chamar a nova
  tela. A confirmação de reinício usa o dispositivo configurado em J1 e exige
  soltar e pressionar novamente, evitando que o FIRE da última jogada pule a
  tela. ESC também permite sair.
- **Ainda incompleto:** o texto usa a fonte gráfica compartilhada atual, não
  reproduz ainda `TXT_ALTO_LIGA`/a codificação especial original, e as rotinas
  `ANIM_GAME_OVER_1/2` de expansão por `COPY_VRAM` ainda não foram portadas.
  Portanto, esta é a primeira integração do fundo e do ponto de entrada, não a
  reprodução integral da animação original.
- Testes host: 33 aprovados, 0 falhas. O conjunto host não compila `src/amiga`;
  compilação VBCC e validação no WinUAE continuam pendentes.

Entradas por data, não por número de etapa. O histórico BN01–BN48.1 está
preservado em `analysis/changelogs/`.

## 2026-12-10 — a fonte, e o texto da tela de título

A `CGTABL` (#0004) é a fonte da BIOS e **não está no `BREAK.PRG`**: o
programa só guarda o ponteiro e deixa a ROM dar os glifos. Era o que
bloqueava a `TELA_TITULO`, a `TELA_PONTOS` e a `TELA_RECORDES`.

### A fonte é desenhada, não extraída

`tools/gen_font_text.py` tem os 96 glifos de #20 a #7F em arte ASCII, uma
letra por bloco, para que dê para ler e corrigir cada uma. **É a única parte
visível deste port que não vem dos dados originais** — e por isso está numa
ferramenta separada, não enterrada numa tabela de bytes.

Tudo o mais sobre o texto é do original, e foi lido do assembly.

### O mapeamento de caixa

`IMPRIME_CHAR` (A369-A391) faz, antes de indexar a fonte:

```
if c & #80:  c -= #60
if c & #40:  c ^= #20
```

Os textos são gravados em MAIÚSCULAS e o bit 7 marca as que **ficam**
maiúsculas; o resto desce. O próprio comentário do assembly dá o exemplo:
`#C3 'O' 'P'` = "Cop". E `"BY " #C3 "." #CB "RAMER"` = "by C.Kramer".

### A composição

| | |
|---|---|
| caixa | 10×10, glifo 8×8 em (1,1) — `TXT_EXPANDE` A26D |
| sombra | direita, baixo e baixo-direita, só onde há fundo — `TXT_CONTORNO` A28C com `TXT_SOMBRA`=0 (AF82) |
| cores | texto `#FC`, sombra `#1C`, fundo `#00` transparente — `TXT_CORES` AF8A |
| avanço | `TXT_ESPACO` = 7 (AF99): um a menos que o glifo |
| posições | (#2C,#18) (#5A,#22) (#33,#A7) (#3D,#B1) |

`#FC` é GRB332 `111 111 00` — **amarelo**; `#1C` é `000 111 00` — vermelho.
Na gravação o texto parece todo vermelho, mas ampliando dá para ver o miolo
amarelo com o contorno vermelho. A leitura estava certa.

### Uma divergência que a paleta impôs

`#1C` **não está** nas 64 cores da página — a tela de título é amarela e
azul, sem vermelho puro. Eu caía em preto, que ficava errado. Agora caio na
cor mais próxima (caneta 52), pela mesma distância que as caixas XOR da tela
de opções já usavam; os dois passaram a chamar um `pen_nearest` só.

### E a onda apaga o texto

A onda do logo desliza colunas inteiras da imagem, o texto incluído, então
ele é reposto a cada passe. O original não precisa: ele imprime na VRAM uma
vez e as cópias trabalham nas linhas do logo.

### Testes

`tests/host/test_text.c`: o caso "Cop" e o "by C.Kramer" do assembly; toda
letra com bit 7 vira a maiúscula e sem ele a minúscula; dígitos, espaço e
pontuação passam intactos; a tabela cobre #20..#7F e nada fora dela desenha;
toda letra que as telas do original imprimem tem glifo; e nenhum glifo
encosta na coluna 7, senão com avanço 7 as letras colariam e a sombra à
direita não teria onde ficar.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 111 304
bytes. Suíte host: 33 testes, todos passam.

**Destravado, não feito:** a `TELA_PONTOS` e a `TELA_RECORDES` agora têm a
fonte de que precisavam, mas são telas com lógica própria e continuam no
`ROADMAP`.

## 2026-12-10 — o rastro da bola e a onda do logo

Duas coisas que o usuário viu na gravação e faltavam aqui. As duas estavam
no assembly o tempo todo — `RASTRO_BOLA` é inclusive a **quinta chamada de
`INT_JOGO`**, e eu a tinha lido sem implementar.

### O rastro (`RASTRO_BOLA`, 9DDB)

A cada quatro quadros um dos quatro slots recebe a posição da bola e o
padrão `#48`; em seguida **todos** os quatro padrões avançam de quatro, o
recém-posto incluído. É por isso que o círculo mais novo na tela é `#4C` e
nunca `#48`, e o mais velho é `#58` justo antes de o slot voltar a ser
usado: os visíveis são sempre `#4C`, `#50`, `#54` e `#58`, cada vez menores.

Os sprites 18-21 usam **cores 9 e 13 alternadas** — o mesmo azul e ciano
das raquetes. E no modo elevador não há rastro (9DDB-9DDF), que é também
quando a bola em si fica escondida.

### A onda do logo (`TELA_TITULO`, B03D-B0FF)

O logo é parte do mapa; o que o move é uma corrida de cópias de bloco na
VRAM. A chave estava em `COPY_PARAMS` (A1B9), e **o comentário dela está
trocado**: ela desempilha `SX, SY, NX, NY, DX, DY` nessa ordem, não a que
anuncia. Decodificado certo, cada cópia é de 32 de largura por 16 de altura
e o movimento é **vertical**:

```
sobe  (B04E)  de (x, #40+n) para (x, #30+n)
desce (B083)  de (x, #80-n) para (x, #90-n)      n = 0,#10,..,#50
```

Uma coluna de 32 pixels desliza 16 para cima ou para baixo, seis blocos de
cada vez. Depois a coluna anda 32 (`#10`..`#D0`, voltando ao `#10`) e a
direção inverte — então o logo ondula sem nunca "limpar", que é exatamente
o que a gravação mostra. Seis vblanks entre passes (B0EE-B0FF).

A descida vai de baixo para cima de propósito: assim um bloco nunca é lido
depois de já ter sido sobrescrito.

Simulei a onda no host a partir do mapa em #1F78 e o movimento bate com a
gravação quadro a quadro em caráter — colunas deslizando na vertical, a
estrutura em blocos preservada.

### Testes

`tests/host/test_ball_trail.c`: o primeiro círculo só sai no quarto tique;
nasce em `#4C`; depois de dezesseis tiques os quatro estão na tela e são
exatamente `#4C`, `#50`, `#54` e `#58`, todos diferentes; nenhum padrão
escapa da faixa em 4000 tiques; os slots giram 1, 2, 3, 0; o círculo fica
onde a bola **estava**; e no elevador não há rastro nenhum.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 108 200
bytes. Suíte host: 32 testes, todos passam.

**Ainda falta no título:** os quatro textos (`Copyright 1987 Radarsoft`,
`by C.Kramer`, `Wait for demonstration`, `Hit any key to play`). Confirmei
que `IMPRIME_STR` chama `IMPRIME_CHAR`, que lê `CGTABL` em #0004 — a fonte
da BIOS, que este port não tem. É o mesmo bloqueio da `TELA_PONTOS`.

## 2026-12-10 — a gravação do original corrige a tela de opções

O usuário gravou o original rodando. Em 108 segundos ela deu o título, a
tela de opções, a partida e o game over — e corrigiu duas coisas que eu
tinha errado por não ter visto a tela de verdade.

### A caixa de seleção é um contorno, não um bloco

`SUB_C9` é a rotina gráfica `#00C9` da SubROM, e eu assumi retângulo cheio.
A gravação mostra o contrário: o ícone escolhido mantém as próprias cores e
só ganha uma moldura de um pixel. `LOGOPR = 3` continua XOR, mas só nas
quatro arestas.

### A tela usa as 212 linhas, não as 192 do campo

O pipeline preenche 192 linhas porque é tudo que uma fase mostra: abaixo
vem a faixa da borda e o placar. O menu não tem placar e ocupa a tela
inteira — a fileira de tijolos de baixo mora nas linhas de mapa #1FD0 e
#1FD1, e eu estava cortando as duas.

### E os padrões

`CONTROLE_J1`, `CONTROLE_J2` e `DOIS_JOGADORES` são todos `db #00` em
#923C-#923E: teclado para os dois jogadores, um jogador. A gravação mostra
exatamente isso — as duas caixas vermelhas sobre o losango de setas, a
ciano sobre a figura sozinha. Eu tinha posto gamepad 2 como padrão.

### O que a gravação confirmou

Pondo a minha renderização ao lado do quadro dela, no mesmo estado: os
ícones, as cores, as divisórias pontilhadas e as três caixas caem todos no
mesmo lugar. O losango do primeiro ícone é um diamante de quatro setas —
teclado, como o `GTSTCK 0` dizia.

O placar também: `LEVEL:01 SCORE:000100` / `BALLS:04 EB: @ @ @ @` na faixa
cinza, com `BALLS` começando em 04 depois da primeira perda de uma reserva
de 5, e os óvalos de bônus como círculos cheios quando apagados.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 107 312
bytes. Suíte host: 31 testes, todos passam.

## 2026-12-10 — a tela de opções: teclado, gamepad e mouse

O usuário pediu a tela de opções para escolher o controle. Ela existia no
original (`TELA_OPCOES`, B3F2, a primeira coisa que `JOGO` chama) e este
port nunca a teve.

### Ela não precisa de fonte

O comentário do assembly resolve o que eu achava bloqueado:

> *sem texto impresso: as palavras e os desenhos fazem parte do mapa
> (NIVEL_VRAM #1FC0); as seleções são caixas em XOR*

É por isso que esta tela pode existir enquanto a `TELA_PONTOS` ainda não
pode: aquela imprime letras pela `CGTABL` da BIOS, que falta; esta é um
trecho do mapa como qualquer fase. Renderizei #1FB8 com o próprio renderer
do port e a tela inteira apareceu — os ícones, as palavras, o `RETURN`.

### Os cinco tipos, e as três categorias

`LE_CONTROLE` (B8A7) despacha em `CTRL_TIPO`:

| tipo | rotina | o que é |
|---|---|---|
| 0 | `LE_JOYSTICK`, `PORTA_STICK` 0 | **teclado** — `GTSTCK 0` lê as setas |
| 1, 2 | `LE_JOYSTICK`, portas 1 e 2 | **gamepad** |
| 3, 4 | `LE_MOUSE1` / `LE_MOUSE2` | **mouse** |

O que separa mouse de joystick não é a porta: `LE_JOYSTICK` dá sempre ±3,
enquanto `LIMITA_MOUSE` (B807) deixa passar o deslocamento real limitado a
±8. **O mouse é proporcional.**

### Teclado: pelo IDCMP, não pelo CIA

Escrevi primeiro a leitura direta do registrador de deslocamento do CIA-A,
e depois percebi que estaria errada: o port abre uma Screen da Intuition com
o sistema vivo, e a `input.device` é dona do teclado — faz o handshake e
limpa as flags do CIA. Um segundo leitor disputaria os bytes e atrapalharia
o sistema. Agora o frontend abre uma janela backdrop sem bordas só para
receber `IDCMP_RAWKEY`, e repassa os códigos. São os mesmos códigos crus,
com o bit 7 marcando a soltura.

### A geometria das caixas

Três rotinas que empilham `(y2, x2, y1, x1)`:

```
OPC_DESENHA_MODO B3C2  x = DOIS_JOGADORES*#1C + #28..#3E,  y = #11..#3E
OPC_DESENHA_J1   B34F  x = CONTROLE_J1 *#20 + #44..#63,    y = #42..#7E
OPC_DESENHA_J2   B38B  x = CONTROLE_J2 *#20 + #44..#63,    y = #82..#BE
```

O XOR usa `COR_LOGOP` `#1C` (vermelho) nos controles e `#E3` (verde e azul)
no número de jogadores. **Divergência registrada:** a página usa só 64 das
256 cores do SCREEN 8, então um XOR pode cair numa cor sem caneta; nesses
casos tomo a mais próxima em vez de largar o destaque. O original tinha as
256 e nunca precisou disso.

### Teclas

`A` um ou dois jogadores, `B` e `C` o controle de cada jogador (ciclando
0..4), `RETURN` ou tiro joga, `ESC` sai. As setas ajustavam a imagem pelo
registrador 18 do VDP; o display AGA já está centrado, então são aceitas e
ignoradas.

### Testes

`tests/host/test_input_types.c`: as setas dão ±3, o botão de cada porta, o
mouse proporcional, o limite de ±8 nos dois sentidos, e a volta do contador
de 8 bits (#FE → #02 é +4, não −252).

`tests/host/test_options_boxes.c` confere a geometria **contra a arte**:
renderiza #1FB8 e exige que cada caixa caia sobre um desenho. A prova de que
as contas estão certas ao pixel veio sozinha — os dois ícones de joystick
medem 260 e 263 pixels de tinta, os dois de mouse 373 e 376: diferem
exatamente nos poucos pixels do algarismo 1 ou 2.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 107 236
bytes. Suíte host: 31 testes, todos passam.

**Não verificado numa Amiga:** não tenho como rodar o executável. A tela e
as caixas eu conferi renderizando; o teclado por IDCMP, o mouse e o segundo
gamepad só o WinUAE pode confirmar.

## 2026-12-10 — a jogabilidade: quatro divergências contra INT_JOGO

O usuário disse que a mecânica estava diferente do original e a jogabilidade
quebrada. Em vez de adivinhar, auditei o quadro inteiro contra o assembly.
A primeira descoberta foi estrutural: **`LOGICA_QUADRO` não chama a física**.
O jogo real está na interrupção, `INT_JOGO` (9ED2), nesta ordem:

```
FISICA_BOLA  BONUS_ANIMA  MOVE_RAQUETES  EFEITOS_TEMPO  RASTRO_BOLA
SPRITES_PARA_VRAM  SCROLL_PASSO  TEMPORIZADOR_TICK  MUS_TICK  SOM_TICK
```

### 1. A raquete andava 2 pixels por quadro; o original anda 3

`LE_JOYSTICK` (B860) converte `GTSTCK` em `CTRL_DX`/`CTRL_DY` de exatamente
`#03` ou `#FD` — **três**, nos dois eixos. Este port dava ±2 no horizontal e
±1 no vertical.

E a bola anda **2** por quadro (`BOLA_INVERTE_*` atribui `#FE00`/`#0200`,
velocidade fixa). Uma raquete limitada a 2 **nunca ganha da bola**. Medido
com a mesma raquete seguidora, variando só a velocidade:

| raquete | resultado em 60 000 quadros |
|---|---|
| ±1 | game over em 7 780 quadros, 7 perdas |
| ±2 (o que havia) | **game over em 3 472 quadros, 5 perdas** |
| ±3 (o original) | **60 000 quadros, 0 perdas, 5 vidas, 411 tijolos** |
| ±4 | idêntico a ±3 |

Era literalmente injogável, e por um único byte.

### 2. A espera de saque era invenção

`BOLA_PERDIDA` (9BCB) toca o som `#3C` com duração `#64` e tira uma vida;
`FISICA_BOLA` (9C4E-9C53) então **retorna enquanto `SOM_PRIORIDADE` valer
`#3C`**. A pausa são os 100 ticks do som, e depois a bola volta a andar de
onde parou, já invertida nos dois eixos. Não existe "aperte fire para
sacar": o estado preso `lost_ball` e `bn_game_serve()` eram uma invenção da
BN46, e deixavam a partida parada à espera de um controle que o jogo nunca
pediu. `lost_ball` passa a marcar só o quadro em que a vida caiu.

O mecanismo já existia no port — `bn_sfx_ball_lost` sempre teve prioridade
`#3C` e duração 100, e `bn_sound_tick` já a liberava. Bastava usá-lo.

### 3. As raquetes moviam antes da física

`MOVE_RAQUETES` é a **terceira** chamada de `INT_JOGO`, depois de
`FISICA_BOLA`. A bola colide contra as posições com que o quadro começou,
enquanto os deltas são os da leitura deste quadro — é assim que o "efeito"
da raquete entra. O port movia primeiro.

`bn_game_step` agora é `ball_physics()` → `move_paddles()` →
`bn_game_effects_tick()`, espelhando a interrupção.

### 4. O modo elevador não pulava as raquetes

9C47-9C4B: com `MODO_ELEVADOR` ligado, `FISICA_BOLA` salta direto para 9C8D,
pulando o teste da pausa **e** as duas colisões. O port as chamava sempre.

### E o fim de jogo

`JOGO_LACO` (B98D) testa `VIDAS == 0` **depois** de `LOGICA_QUADRO`, não
dentro de `BOLA_PERDIDA`: o quadro em que a última vida cai termina normal.
Movido para `bn_game_logic_frame`.

### Confirmado como correto

Vale registrar o que a auditoria *não* achou errado: o estado inicial
(`JOGO_INIT` AA72 — 5 vidas, largura `#18`, bola em `#8000`/`#0090` caindo a
+2/+2, raquetes em `#80`), os limites de `MOVE_RAQUETES` (`#16`..`#E6` e
`#28`..`#A0`), a janela de `COLISAO_RAQUETE` (`x - COL_X` em `[-8,+19]`,
`COL_Y - y` em `[4,11]`), as velocidades ±1/±2/±3 dos action blocks e o
trava de um jogador (`RAQ2_X = RAQ1_X`) já conferiam byte a byte.

### Testes

Novo `tests/host/test_ball_lost_pause.c`: a pausa mede **exatamente 100
quadros**, a vida não cai duas vezes na mesma pausa, e o fim de jogo só vem
por `bn_game_logic_frame`. Os dois testes do estado inventado
(`test_serve.c`, `test_bn46_serve_wait.c`) saíram. E
`test_bn47_paddle_motion.c` ganhou o teste que importa: uma raquete que
segue a bola na velocidade que o decodificador dá tem de manter a bola viva
por 20 000 quadros sem perder uma vida — a ±2 ele falha.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 103 792
bytes. Suíte host: 29 testes, todos passam.

## 2026-12-09 — o mapa de colisão passa a rolar com a imagem

O defeito maior que restava, e a causa de "o cenário não se comporta
diferente" e de boa parte de "a jogabilidade não está implementada".

### Como o original garante que não divergem

`DESENHA_LINHA` (A673) faz duas coisas de uma vez: pinta uma fileira da fase
e, através de `DESENHA_8_TILES` (A5F4), **grava cada índice de tile que pinta
em `MAPA_TIJOLOS`**. O scroll a chama duas vezes por janela (B762, B790). Os
dois andam juntos por construção, não por disciplina.

E `VERIFICA_CELULA` (9C00-9C1B) mostra que o buffer é um **anel**:

```
l = (BOLA_X_INT & #F8) >> 3
c = (BOLA_Y_INT + MAPA_DESLOC_Y) & #F8      ; oito bits: dá a volta
hl = l + (c << 2)                            ; 32 bytes por fileira
h = (h & 3) | #CC
```

A colisão com tijolo (9CAE-9CDE) reusa o mesmo `hl` com `inc`/`dec`, então
**todos** os acessos passam pelo mesmo índice circular.

### O que mudou

- `g->map` virou o anel de 32 fileiras que sempre deveria ter sido.
  `bn_game_map_row()` faz a conta do 9C00; `bn_game_tile_at()` passou a
  envolver a fileira; `hit_brick` aceita o tijolo 2x2 cruzando a emenda.
- `bn_game_set_map_row()` substitui uma fileira por 32 índices de tile — o
  que `DESENHA_8_TILES` faz enquanto desenha.
- `bn48_progression_frame` alimenta as duas fileiras novas quando arma a
  janela, das linhas de mapa `topo-1` e `topo-2`, exatamente as que o
  pipeline vai desenhar ao longo dos 16 passos.

### Medido, antes e depois

Uma partida automática, com a raquete seguindo a bola:

| | antes | depois |
|---|---|---|
| tijolos destruídos | 14 em 20000 quadros | **69 em 3084** |
| pontos | 200 | **1170** |
| janelas de scroll | 0 | **37** (74 linhas de mapa) |
| blocos especiais | 0 | **1** |
| quadros em elevador | 0 | **200** |
| nível no placar | 1 | **2** |

Antes, a bola podia peloteiar vinte mil quadros contra a abertura da fase sem
que nada avançasse: os tijolos que apareciam na tela não existiam para ela.

### Teste

Novo `tests/host/test_map_scrolls.c`: para cada uma das 24 fileiras visíveis,
o buffer de colisão tem de conter os tiles da linha de mapa que o renderer
mostra ali — conferido ao início e depois de cada uma de 12 janelas, ou seja
depois de o campo inteiro ter sido substituído. Mais um teste de ponta a
ponta que joga 5000 quadros e exige que a fase tenha avançado e tijolos
tenham caído.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 103 964
bytes. Suíte host: 30 testes, todos passam.

## 2026-12-09 — a raquete era atravessável

O usuário relatou três defeitos: a bola passa através das raquetes, o cenário
não se comporta diferente, e a jogabilidade não está implementada. O primeiro
tinha uma causa única e provável no host.

### O teste de direção estava invertido

```
9A4C  ld a,(BOLA_VY_INT)
9A4F  and 080h
9A51  jp nz,L9A57          ; bit 7 ligado (subindo): pula a inversao
9A54  call BOLA_INVERTE_Y  ; bit 7 limpo (descendo): inverte
```

O bit 7 ligado é velocidade negativa, a bola subindo — então o quique
acontece quando ela **desce** sobre a raquete. O port tinha
`if(g->ball_vy<0) invert_y(g)`: invertia só se a bola já estivesse subindo,
o que nunca acontece na chegada. A raquete nunca foi sólida.

Um probe mostrou a bola indo de 152 a 196 sem desviar, em qualquer posição
horizontal — 196 é o limiar de bola perdida. Depois da correção ela volta em
172 dentro da raquete e passa fora dela, na janela exata que
`COLISAO_RAQUETE` calcula: `x - RAQ_X` em `[-8, +19]`.

### Mais duas divergências no mesmo trecho

`FISICA_BOLA` (9C54-9C8A) chama `COLISAO_RAQUETE` **sem guarda** sobre a
direção da bola — o teste de direção é interno à rotina. O port envolvia as
duas chamadas num `if(ball_vy>=0)`, o que, além de redundante depois da
correção, suprimia o efeito do movimento da raquete sobre a bola quando ela
sobe. Guarda removida.

E `VERIFICA_CELULA` é chamada **depois** das raquetes (9C8D), não antes.
Ordem corrigida.

### O que a medição revelou

Com a raquete sólida, simulei 20000 quadros com uma raquete que segue a bola:
14 tijolos destruídos, 214 quiques, nenhuma bola perdida, 2906 quadros
pedindo scroll. A bola para em y=137 porque a raquete de cima a pega — a
janela dela é y em [133,140]. A física funciona.

Mas `g->map` só é escrito na inicialização e ao destruir um tijolo. **O mapa
de colisão não rola com a imagem.** No original `DESENHA_8_TILES` grava cada
tile em `MAPA_TIJOLOS` enquanto o desenha, então os dois andam juntos por
construção. Aqui a imagem rola e o mapa fica. Registrado no `ROADMAP.md` como
o defeito maior que resta.

### Teste

Novo `tests/host/test_paddle_bounce.c`: a bola volta em toda a largura da
raquete, passa fora dela, e o movimento da raquete chega à bola. O teste
precisou aprender uma lição do próprio defeito — `BOLA_PERDIDA` também
inverte Y, então a perda tem de ser testada antes do quique ou ela se
disfarça de quique, que foi exatamente como o defeito se escondeu.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 103 640
bytes. Suíte host: 29 testes, todos passam.

## 2026-12-09 — o som na Amiga: a troca de forma de onda não reiniciava o DMA

O usuário ouviu a v0.16 e descreveu: *"barulhento, fora de tom e ritmo"*.
Três sintomas, meia dúzia de causas possíveis, e eu estaria chutando.

### Medir em vez de adivinhar

Sintetizei em WAV exatamente o que o modelo manda para a Paula — mesmas
notas, mesma conversão de período, mesmo ruído do LFSR, mesma tabela de
volume, mesmos 50 Hz. Isso parte o problema em dois: se o WAV soasse errado
do mesmo jeito, o erro estaria no player; se soasse certo, no backend.

O usuário ouviu: **muito melhor**. Então o player e a conversão estão bons.

### A causa

Ao mover uma voz entre o quadrado e o ruído eu só trocava `AUDxLC` e
`AUDxLEN`, contando que a Paula pegasse no fim do bloco. Mas o bloco de ruído
tem 4096 bytes e, no seu período, isso é **185 ms — nove quadros**. Depois de
cada percussão a voz continuava no ruído muito além do que a música pedia; e
nesse meio-tempo eu já havia escrito o período *da nota* nela, então o ruído
tocava na frequência de uma nota grave.

Um erro só, e dava os três sintomas ao mesmo tempo.

A troca de fonte agora para o DMA daquele canal, escreve ponteiro, tamanho e
período, e liga de novo — e o período novo entra junto, para a forma de onda
nova nunca tocar por um instante na taxa da antiga.

### Uma medição que faltava

Desde a v0.9 a bola e as raquetes são desenhadas pixel a pixel na CPU. Se um
quadro passar de 20 ms o `WaitTOF` espera o próximo e tudo cai para 25 Hz —
o que também soaria fora de ritmo, por outro motivo. Eu não tinha como
afirmar nada, então o programa passou a medir: lê a linha de raster no começo
do trabalho e antes de esperar, e informa no fim a pior ocupação em linhas de
313 e quantos quadros passaram de 290.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 103 644
bytes. Suíte host: 28 testes, todos passam.

## 2026-12-09 — a música

`MUS_INICIA` (8D0A), `MUS_TICK` (8CA7), `MUS_PROX_NOTA` (8A83) e
`MUS_EFEITOS` (8B74) transcritos. As duas músicas tocam.

### O player

Três vozes. A cada quadro `MUS_TICK` roda os efeitos de cada voz ativa e, a
cada `MUS_TEMPO` quadros, dá um passo; uma nota dura `(duração+1)` passos.

- **Sequência**: endereços de padrão de 16 bits; byte alto `#00` volta ao
  começo, `#01` termina a música.
- **Padrão**: pares (nota, controle) terminados por nota 0. Controle: bits
  0-4 duração, 5-7 instrumento.
- **Instrumento**, 8 bytes: `[0]` passo de glissando nos bits 4-7, `[1]` bits
  do mixer da nota (`#07` ruído, `#38` tom, `#00` os dois), `[2]` subida do
  volume (`#0F` começa cheio e só cai), `[3]` espera entre quedas, `[6]`
  arpejo, `[7]` efeitos.
- **Efeitos**: bit 0 alterna a oitava, 1 desce um semitom **a cada quadro**
  (é um deslize, não um degrau), 2 pisca o ruído, 3 pisca o tom, 4 glissando
  para cima, 5 inverte o mixer da voz depois de 4 quadros.

Um detalhe que só aparece lendo com cuidado: `MUS_TOCA_NOTA` **grava a nota
de volta** na voz. É por isso que a oitava alternada se cancela quadro a
quadro em vez de subir sem parar, e é por isso que o semitom abaixo desliza.

Os dados ficam inteiros em `bn_music_rom`, com os endereços Z80 originais,
porque sequências, padrões e instrumentos apontam uns para os outros. O
player endereça por `rom[addr - BN_MUSIC_ROM_BASE]`.

### O ruído

A Paula não tem gerador de ruído, mas o do AY é um LFSR de 17 bits com
derivações nos bits 0 e 3 — determinístico. `src/game/bn_noise.c` o reproduz
e renderiza numa amostra, então é o ruído do chip, não um substituto.

Dois ajustes práticos: o registro semeado com 1 abre numa longa sequência de
zeros, que num laço curto vira um baque, então a amostra começa 1024 passos
adiante; e o laço tem 4096 bytes para a sua própria periodicidade cair perto
de 5 Hz em vez dos 43 Hz que 512 bytes dariam.

### Três vozes, não duas

`MUS_INICIA` dá à música do jogo só os canais A e B, *"o C fica para os
efeitos sonoros"*. Com o canal dedicado aos efeitos que você sugeriu, aqui a
música do jogo toca com as três vozes. É melhor que o original sem mudar uma
nota — e foi a sua sugestão que abriu essa porta.

### O artigo do Arnaud Carré

Você mandou https://arnaud-carre.github.io/2026-05-15-ym-fast-emu/ no meio do
trabalho. Ele valida a abordagem — três canais da Paula com onda quadrada e
período/volume por quadro — e usa o quarto canal em modulação de volume para
o **envelope de hardware** do YM. Essa parte não se aplica: o envelope do
Breaker é software, calculado em `MUS_EFEITOS` e escrito no registro de
volume, que é exatamente o que `AUDxVOL` faz. As listas de Copper que ele usa
para chegar a 0% de CPU ficaram registradas como caminho futuro.

### Volume

As 16 posições do AY são ~3 dB cada, e a da Paula é linear, então o volume
passa por uma tabela de `64 * 2^((v-15)/2)`.

### Testes

Novo `tests/host/test_music.c`: as duas músicas rodando 400 passos, a
abertura do jogo conferida nota a nota contra o padrão `#8FFD` (doze B1, dois
D2, dois D#2, quatro passos cada), o envelope subindo a 15 e caindo, o mixer
alcançando tom e ruído, o glissando nos dois sentidos, o LFSR maximal e
balanceado, e 2000 passos de cada música sem o player sair dos trilhos.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 103 328
bytes. Suíte host: 28 testes, todos passam. **Nada disto foi ouvido.**

## 2026-12-09 — música: a tabela de notas e o formato

Primeiro passo da música. O que dá para verificar agora está verificado; o
player em si é o próximo.

### A tabela de notas

`TAB_NOTAS` (#897E) tem um período de tom do PSG por semitom. Extraída por
`tools/gen_music_notes.py`, que **se recusa a gerar** se a tabela não passar
em três conferências: 96 semitons, razão entre semitons consecutivos a menos
de 0,02 de `2^(1/12)`, e a nota 57 a menos de 1 Hz de 440.

O resultado: temperamento igual com razão média 1,05960 contra 1,05946
teóricos, e **nota 57 = 440,40 Hz** com o clock de 1,7897725 MHz do PSG. Ou
seja a nota 0 é um Dó0 de 16,34 Hz — o comentário do disassembly a chama de
"Dó 1", diferença de convenção de oitava.

Isso vale além da música: a mesma constante de clock sustenta a conversão de
período dos efeitos sonoros que já estão tocando. Duas rotas independentes
chegando ao mesmo clock é a melhor confirmação que eu podia ter sem ouvir.

### O formato, lido e registrado

`MUS_INICIA` (8D0A) revela o cabeçalho: três ponteiros de sequência, três de
tabela de instrumentos, um de arpejo. Título é tempo 4 com os canais A B C;
jogo é tempo 3 com A e B. O estado por canal são 29 bytes documentados campo
a campo no disassembly, e `MUS_EFEITOS` (8B74) faz envelope, arpejo e seis
efeitos selecionados por bits do instrumento.

Tudo isso está no `ROADMAP.md` para o próximo incremento ser transcrição, não
descoberta.

### Teste

Novo `tests/host/test_music_notes.c`: períodos estritamente decrescentes,
temperamento igual, oitava como dobro exato, a nota 57 em 440 Hz, todas as 96
notas convertendo para períodos que a Paula consegue tocar, e o lá de 440
sobrevivendo à conversão com menos de 1% de erro.

`bn_audio_period_for()` ganhou uma cópia para o host em
`tests/host/bn_audio_period_host.c`, já que o original vive no arquivo que
precisa das bibliotecas da Amiga. `test_sound.c` recalcula a mesma fórmula de
forma independente, então as duas não podem divergir em silêncio.

Verificado: `BUILD.BAT` código 0 sem avisos reais.
Suíte host: 27 testes, todos passam. **Ainda não toca música.**

## 2026-12-09 — um canal da Paula só para os efeitos

Sugestão do usuário depois de ouvir a v0.13: com quatro canais, dar um
exclusivo aos efeitos e deixar três para a música. O comentário de
`MUS_INICIA` mostra que isso conserta uma limitação do original:

```
; título: tempo 4, canais A B C; jogo: tempo 3, canais A B (o C fica
; para os efeitos sonoros)
```

No MSX a música do jogo toca com **duas** vozes, não três, porque o canal C
pertence aos efeitos. Só a música do título usa os três. Com um canal da
Paula dedicado, a música do jogo poderá tocar com as três vozes que o título
tem — melhor que o original, sem mudar uma nota.

- Os efeitos passaram dos canais 0 e 1 para o canal 3 sozinho.
- `BN_AUDIO_MUSIC_CHAN_A/B/C` reservam 0, 1 e 2.
- O DMA ligado e desligado é só o do canal dos efeitos, então ligar a música
  depois não vai derrubá-los.

### O preço

Um canal da Paula toca de um lado só, e o 3 é da esquerda. Até a música
ocupar os outros, os efeitos vêm só da esquerda — antes vinham dos dois,
porque eu usava dois canais. É uma constante, `BN_AUDIO_SFX_CHANNEL`.

`test_sound.c` ganhou a verificação do orçamento de canais: os quatro são
distintos e somam exatamente os quatro da Paula.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 98 616 bytes.
Suíte host: 26 testes, todos passam.

## 2026-12-09 — efeitos sonoros

`SOM_TOCA` (9628) e `SOM_TICK` (95F1) são uma voz só, o canal C do PSG, com
quatro variáveis:

```
SOM_PRIORIDADE  um som só é trocado por outro de prioridade >= a atual
SOM_FREQ        período atual, escrito nos registros 4 e 5
SOM_DFREQ       somado ao período a cada quadro - é o caráter inteiro destes
                efeitos, todos varreduras
SOM_DURACAO     quadros restantes; em zero, volume 0 e prioridade 0
```

`SOM_TOCA` liga o volume 15 na hora mas **não** grava o período: isso só
acontece no `SOM_TICK` seguinte, como o comentário do original diz.

### Os dezessete sons

Extraí os parâmetros de todas as 17 chamadas direto da listagem, com os
comentários do próprio original — a bola quicando na vertical e na
horizontal, o action block, os quatro bônus completos, um bloco bônus, a
raquete voltando à largura, cada ponto de bônus somado, a raquete
reaparecendo, os três tijolos especiais, o scroll no elevador, o tijolo
destruído, a bola perdida, e a troca de jogadores.

Esse último é instrutivo: prioridade `#2D`, período 0, variação 0 — o
comentário o chama de *"silêncio" com prioridade*. Não é um som; é uma
reserva de prioridade que **impede** outros sons por 40 quadros.

### Na Paula

`src/amiga/bn_audio.c` toca uma onda quadrada de 8 bytes em Chip RAM, nos
canais 0 e 1 (o original é mono, e dois canais dão os dois lados).

A conversão de período: o PSG dá `1789772,5 / (16p)` Hz e a Paula dá
`3546895 / (8q)` Hz, então `q = p * 3,9636`, calculado como `(p * 1015) >> 8`
— sem divisão de 32 bits. Nos períodos que estes efeitos usam o erro fica
**abaixo de 0,1%**. Oito bytes em vez de dezesseis justamente para o agudo
não encostar no período mínimo da Paula.

Período 0 ou 1 é ultrassônico no MSX, inaudível. São tocados como silêncio em
vez de serem truncados para um apito — que é o que faz o "silêncio com
prioridade" funcionar como o original.

### Testes

Novo `tests/host/test_sound.c`: a regra de prioridade incluindo o empate que
o `cp b` permite, a varredura quadro a quadro ao longo de toda a duração, o
silenciamento e a liberação da prioridade no fim, o wrap de 16 bits de uma
variação negativa, os 12 bits que chegam ao chip, a tabela dos efeitos, a
conversão de período conferida contra as frequências reais dos dois chips, e
o núcleo disparando som ao destruir um tijolo.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 98 644 bytes.
Suíte host: 26 testes, todos passam. **Nada disto foi ouvido.**

## 2026-12-09 — tela de título

`TELA_TITULO` (AF6D):

```
AF73  ld hl,01F80h
AF76  ld (NIVEL_VRAM),hl
AF79  call TELA_INIT
AF7C  call DESENHA_FASE
```

O logo **é parte do mapa** — nenhum asset novo, nenhuma fonte. Como
`DESENHA_FASE` desenha `v = NIVEL_VRAM - 8 + k`, a tela começa na linha
`#1F78`, e o mesmo pipeline que desenha a fase desenha o título.

- `BN_TITLE_MAP_LINE` (`#1F78`) e `bn_frontend_title()`: monta o ring nessa
  base, mostra a janela inteira e espera. Fire começa a partida, o botão do
  mouse sai.
- `blit_full()` copia as 212 linhas direto do ring, sem a faixa da borda e
  sem placar — uma tela de menu quer a janela toda.
- `bn40_pipeline_init()` voltou a preparar as 212 linhas; no jogo o frontend
  cobre as últimas 20 com a faixa, então nada mudou lá.

### O que não sai

As quatro linhas que o original imprime por cima do logo —
`COPYRIGHT 1987 RADARSOFT`, `BY C.KRAMER`, `WAIT FOR DEMONSTRATION`,
`HIT ANY KEY TO PLAY` — passam por `IMPRIME_STR` e a fonte do BIOS. Mesma
barreira da tabela de recordes.

De passagem ficou mapeado onde estão os outros menus, todos desenháveis do
mesmo jeito: `#1F40` o fundo de "Game Over", `#1F60` os recordes, `#1FA0` a
entrada de nome, `#1FC0` as opções.

### Teste

Novo `tests/host/test_title.c`: a região renderiza e tem conteúdo, é
diferente da fase, `#1F78 + 8 == #1F80`, e a base fica na faixa `#1F40`-`#1FC0`
que o comentário de `NIVEL_VRAM` reserva aos menus.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 97 356 bytes.
Suíte host: 25 testes, todos passam.

## 2026-12-09 — o sistema de bônus, e os tijolos passam a valer o que valem

Os quatro círculos `EB:` do placar eram decoração fixa. Para dar sentido a
eles foi preciso implementar `TIJOLO_EFEITO` (99D0), que estava inteiro por
fazer — e descobrir que **o placar estava errado desde sempre**.

### Tijolo comum vale `TIJOLO_TIPO >> 5`

```
99D3  and 080h    ret nz          ; parede: nada
99D9  and 008h    jp nz,especial
99E1  srl a x5                    ; type >> 5
99F1  add hl,bc   ld (PONTOS),hl  ; PONTOS += isso
```

O port dava **um** ponto por tijolo. O original dá `type >> 5` aqui mais o
ponto que `LOGICA_QUADRO` acrescenta depois do apagamento — que é exatamente
o que o comentário em `PONTOS` dizia e eu não tinha ligado: *"o +1 vem de
LOGICA_QUADRO; na tela aparece x10: 10, 20, 30, 40"*.

### Os blocos especiais

Por `TIJOLO_TIPO & #0E`:

| | bloco | efeito |
|---|---|---|
| `#08` | `BLOCO_ACAO_A` | seta: o eixo da seta fica rápido, o outro lento |
| `#0A` | `BLOCO_ACAO_B` | seta diagonal: os dois eixos ficam rápidos |
| `#0C` | `BLOCO_ESPECIAL` | 25 pontos, raquete escondida, ou largura ±8 |
| `#0E` | `BLOCO_BONUS` | acende um dos quatro ovais |

Os ajudantes de velocidade `vx_direita`/`vy_cima`/etc já existiam no núcleo
desde a BN33, usados só pela colisão com a raquete. Faltavam os lentos (±1),
que os blocos-seta usam no eixo contrário.

### Os ovais

`BLOCO_BONUS` (9809) acende por XOR, um índice por `TIJOLO_TIPO & #60`, cada
um com a sua cor de sprite: 10 vermelho, 12 verde, 9 azul, 14 amarelo. Com os
quatro acesos a soma dá `#2D` e vem **uma vida extra** mais um pisca de 100
quadros (`BONUS_ANIMA`, 97D3), no fim do qual os quatro apagam. Enquanto o
pisca corre, novos blocos de bônus são ignorados.

Os ovais no placar agora saem na sua cor quando acesos e em preto quando
apagados — que é o que o original faz, escrevendo cor 0 no sprite.

### Pens sem aperto

Cinco das seis cores que faltavam **já estavam na paleta do mapa**: `#00F`,
`#0FF`, `#FF0`, `#FFF` e `#000`, todas exatas. Só o vermelho `#F00` e o verde
`#0F0` precisaram de pen próprio. `resolve_pens()` procura cada cor na paleta
antes de gastar um pen, e o aperto que eu tinha registrado na entrada
anterior desapareceu.

### Uma peculiaridade reproduzida

Ao pagar um ponto de bônus, `EFEITOS_TEMPO` (98EE) incrementa **só o byte
baixo** de `PONTOS`. Um ponto pago com o byte baixo em `#FF` custa 256.
Reproduzido de propósito, com comentário e teste.

### Testes

Novo `tests/host/test_bonus.c`: os pontos por tipo varrendo os 128 valores de
tijolo comum, as oito direções dos dois blocos-seta, os três efeitos
especiais com os limites de largura, o XOR dos ovais, a vida extra na soma
`#2D`, o pisca sendo ignorado e apagando tudo no fim, e `bn_game_init()`
zerando todo o estado novo.

`test_restart` afirmava que 600 quadros de um jogo novo não chegavam ao game
over. Com os blocos especiais em pé isso deixou de valer — um `#2C` esconde a
raquete e a partida pode acabar rápido. Passou a exigir que a bola esteja em
jogo e que o pipeline não perca sincronia.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 97 032 bytes.
Suíte host: 24 testes, todos passam.

## 2026-12-09 — o campo tem 192 linhas, e o placar fica na faixa da borda

Observação do usuário sobre o original: *"o placar fica em uma área sem o
fundo do jogo, toda cinza, como as bordas"*. Está certo, e o assembly
confirma: `TELA_INIT` (A806) faz `COR_BORDA(#49)`, e essa cor já está na
paleta do mapa — pen 44, `#445`, um cinza-azulado.

Eu desenhava a fase nas 212 linhas e punha o placar por cima dela. O certo é:

- a fase ocupa as **192** primeiras linhas, 24 fileiras de tiles;
- abaixo vem uma faixa lisa na cor `#49`;
- o placar fica nessa faixa, em `y = 195`.

A geometria das raquetes fecha o 192 sem margem de dúvida: `RAQ2` é fixa em
`Y = #B6` = 182, e `MOVE_RAQUETES` põe seus sprites de `Y-6` a `Y+9` — ou
seja terminando exatamente em **191**, a última linha do campo.

### A contradição da cor era minha

Eu tinha registrado que a linha de baixo do placar "deveria" ser preta pela
tabela do VDP e pelo comentário de `MOSTRA_PLACAR`, mas saía invisível, e
tinha divergido para branco culpando uma troca de cor em tempo de execução
que nunca encontrei. Não havia troca nenhuma: eu desenhava a faixa errada.
Preto sobre a fase é invisível; preto sobre `#445` lê bem.

A linha voltou a `pens.bottom = ` cor 0, e nenhum pen novo foi gasto — `#49`
e `#00` já estão na paleta do mapa, procurados com `bn39_pen_for_color()` na
abertura.

- `BN39_FIELD_LINES` (192) e `BN39_BORDER_COLOR` (`#49`) no renderer.
- `bn40_pipeline_init()` prepara 192 linhas.
- `blit_ring()` copia o campo e preenche a faixa.
- `test_scroll_direction` compara as linhas do campo; `test_hud` passou a
  exigir que o placar esteja dentro da faixa e que `#B6 - 6 + 16 == 192`.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 95 468 bytes.
Suíte host: 23 testes, todos passam.

## 2026-12-09 — a bola e as raquetes são os sprites do original

Os retângulos lisos saíram. `src/aga/bn_sprites.c` lê os padrões da tabela de
sprites da página — a mesma `#C000 + p*8` que os rótulos do placar usam — e
desenha como o original posiciona.

### Raquetes

`MOVE_RAQUETES` (9AA7) guarda, para a raquete 1:

```
9B03  ld a,(RAQ1_X)   9B06  sub 006h    -> slots 0 e 4
9B0E  add a,010h                        -> slots 1 e 5
9B16  ld a,(RAQ1_Y)   9B19  sub 006h    -> os quatro
```

Duas meias de 16x16 em `X-6` e `X+10`, contíguas, em `Y-6`, e tudo duas vezes:
camada de trás nos slots 4-7, da frente nos 0-3. `RAQ_POSICIONA` (988F)
escolhe os padrões pela largura — trás `A` e `A+4`, frente `A+#20` e `A+#24`,
com `A` = 0 larga, 8 normal, `#10` estreita.

### Bola

Slots 16 e 17 na mesma posição, `X-6` e `Y-6`. O slot 17 tem o padrão fixo
`#40`; o 16 anima `#60`..`#74`. Como o VDP ignora os dois bits baixos do
identificador de padrão (BN-20), os seis quadros distintos são `#60`, `#64`,
`#68`, `#6C`, `#70` e `#74` — e `ball_frame` do núcleo já percorre 0..5.

### Cores e ordem

`SPRITES_INIT` (A82E) atribui por `SPRITE_COR`: raquetes cor 13 sobre 9,
bola cor 10 sobre 14. Pela paleta de sprites do jogo isso é `#0FF` sobre
`#00F` e `#F00` sobre `#FF0` — as raquetes ciano e a bola vermelha da
captura do original.

No MSX o slot menor fica na frente, então a pintura vai do fundo para a
frente: bola (16-17), placar (8-15), raquetes (0-7).

Os cinco pens livres (o mapa usa 59 cores) passaram a ser exatamente essas
cinco cores de sprite. Consequência: não sobrou pen para o preto que a tabela
do VDP dá à linha de baixo do placar — registrado no `ROADMAP.md`.

### Detalhes que o original impõe

- A bola começa em `Y = 0`, então `Y - 6` é negativo: o desenho recorta.
- `RAQ1_Y = #DC` é o sentinela de raquete escondida; nesse caso ela não sai.
- Em `MODO_ELEVADOR` a bola some, como BN-18 descreve.

### Testes

Novo `tests/host/test_sprites.c`: o padrão desenhado bate pixel a pixel com
`bn39_sprite_row()` e nada vaza para fora do 16x16; o recorte aguenta
posições negativas e além das bordas; a raquete põe as duas meias em `X-6` e
`X+10` com a camada da frente por cima da de trás; os seis quadros da bola e
o retorno ao primeiro para um quadro fora de faixa; e 5000 quadros de jogo
mantendo `ball_frame` dentro dos seis.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 95 184 bytes.
Suíte host: 23 testes, todos passam.

## 2026-12-09 — o placar é um sprite, não um retângulo

Uma captura do port rodando mostrou uma **caixa preta** em volta de
`LEVEL:01 SCORE:000040`, e a linha de baixo ausente.

### Transparência

Um sprite do MSX é transparente onde o bit do padrão é 0. Eu mascarava pela
célula inteira, então cada rótulo pintava um retângulo preto por cima da fase.
A máscara passou a ser o próprio padrão: dentro do glifo o pixel assume a cor
do pen, fora dele o fundo fica como está.

Nada precisa ser apagado, porque o frontend reblita o ring sob a faixa a cada
quadro. A consequência é que o placar não apaga mais o que estava embaixo — o
que quebrou três casos do teste que desenhavam duas vezes no mesmo lugar sem
limpar. Corrigidos, e o motivo está escrito lá.

### A linha de baixo estava lá, invisível

`BALLS:03  EB: ● ● ● ●` era desenhada o tempo todo, em preto sobre um fundo
escuro. Confirmei repintando o pen e renderizando a cena real.

A cor vem do dado: a tabela do VDP para os slots 8-15 dá cor 0 às linhas 8-15,
e o comentário de `MOSTRA_PLACAR` diz que as vidas são "desenhada em preto:
cor 0 com o bit TP do R8". Mas a captura do jogo real mostra essa linha
claramente legível. As duas coisas não fecham, então o jogo deve trocar essa
cor em tempo de execução, e eu não rastreei onde.

**Divergência consciente:** a linha sai em branco, porque uma linha invisível
é um defeito qualquer que seja a procedência. É uma constante só —
`pens.bottom` em `bn_frontend.c` — e o `ROADMAP.md` registra o valor
armazenado e como voltar a ele.

### Teste

Novo `test_background_survives`: desenha o placar sobre um fundo cheio e
exige que nada fora dos bits do glifo mude, que fora da faixa em x nada mude,
e que as linhas imediatamente acima e abaixo dos 16 pixels fiquem intactas.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 93 668 bytes.
Suíte host: 22 testes, todos passam.

## 2026-12-09 — a tela tem 212 linhas, e o placar é o do original

Uma captura do jogo original mostrou duas coisas que eu tinha lido errado: o
placar tem **letras** e fica numa faixa própria, não onde eu o pus.

### A tela tem 212 linhas, não 256

`SPRITES_PLACAR` (A9BF) define oito sprites 16x16, todos em
`Y = #BE + 5 = #C3 = 195`, com X em 60, 76, 92, 116, 132, 148, 164 e 180.
`195 + 16 = 211`. Some-se a raquete de baixo em `#B6` = 182 e o limite
superior da de cima em `#A0` = 160: tudo fecha em **212**, que é a altura do
SCREEN 8 no MSX2 — e `VDP_INIT` (A75D) não toca o R#9, então o bit LN fica no
padrão do BIOS.

Este port desenhava 256. Eram 44 linhas que o original nunca mostra de uma
vez, e é por isso que o campo parecia esticado no vídeo e o placar em `y=248`
caía fora da borda. Não era configuração do WinUAE: era altura errada.

- `BN39_VISIBLE_LINES` (212) no renderer, com a âncora no assembly.
- `bn40_pipeline_init()` prepara essa janela em vez de 256 linhas.
- `BN_SCREEN_H` passa a ser `BN39_VISIBLE_LINES`; a tela aberta, o blit e o
  desenho dos objetos seguem junto.

### O placar

A faixa de 16 pixels carrega **duas linhas de texto**: um padrão de sprite
16x16 tem 32 bytes, e um caractere escrito em +0 cai no topo-esquerda, +8
base-esquerda, +16 topo-direita, +24 base-direita. É assim que um único
sprite mostra o nível em cima e as vidas embaixo — `MOSTRA_PLACAR` escreve
`#C640` e `#C648`, oito bytes de diferença.

| slot | padrão | X | linha de cima | linha de baixo |
|---|---|---|---|---|
| 8, 9 | #C0, #C4 | 60, 76 | `LEVEL:` | `BALLS:` |
| 10 | #C8 | 92 | dígitos do nível | dígitos das vidas |
| 11, 12 | #E0, #E4 | 116, 132 | `SCORE:` | `EB:` e círculo |
| 13, 14, 15 | #E8, #EC, #F0 | 148, 164, 180 | dígitos dos pontos | três círculos |

**Eu estava errado ao dizer que palavras eram impossíveis.** Isso vale para
`TELA_PONTOS` e os menus, que usam a fonte do BIOS. Não vale para o placar:
os rótulos e os círculos são bitmaps fixos na tabela de padrões de sprite da
própria página, em `#C000 + p*8` (BN-20) — e `#C000 + #C8*8 = #C640` bate
exatamente com o endereço que `MOSTRA_PLACAR` escreve, o que ancora tudo.

- Novo `bn39_sprite_row()`: uma linha de um padrão 16x16 da página.
- `bn_hud` reescrito com a geometria do original, desenhando os rótulos e os
  círculos a partir dos dados e só gerando os dígitos.
- Cores da tabela do VDP para os slots 8-15, lida de
  `analysis/assets/msx_sprite_initial_colors.bin`: linhas 0-3 cor 14 `#FF0`,
  4-7 cor 15 `#FFF`, 8-15 cor 0 `#000`. A linha de cima é amarela sobre
  branca; a de baixo é preta. Pens 59, 62 e 63 (o mapa usa 59 cores).
- **Zeros à esquerda.** `RT_STR_NUM` (8838) emite um dígito para cada potência
  de dez por subtração repetida — cinco dígitos, com zeros. Eu preenchia com
  branco. Agora `SCORE:001160` e `BALLS:03` saem como no original.

### O desenho não podia ser alinhado a byte

As posições do original são 60, 76, 92, 116... todas **4 módulo 8**, porque um
sprite do MSX fica em qualquer pixel. Meu desenho só sabia escrever um byte
alinhado, e o placar inteiro falhava silenciosamente — todas as chamadas
devolviam 0. Agora cada escrita passa por uma janela mascarada de três bytes.

### Testes

`tests/host/test_hud.c` reescrito: o deslocamento desfeito na leitura, as duas
tonalidades por linha de glifo, o preenchimento com zeros, o estouro virando
noves, os rótulos conferidos contra `bn39_sprite_row()` da página, as duas
âncoras `#C000 + #C8*8 == #C640` e `+ #E8*8 == #C740`, e a geometria
(`BN_HUD_Y == #C3`, cabe em 212, abaixo da raquete de baixo, slots 4 módulo 8).
`test_scroll_direction` passou a comparar as 212 linhas visíveis.

O build pegou de novo duas funções do frontend que um patch meu removeu, e um
aviso de parâmetro sem uso.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 93 688 bytes.
Suíte host: 22 testes, todos passam.

## 2026-12-09 — a posição inicial da bola está correta

### A suspeita era minha, e estava errada

`bn_game_init()` põe `ball_y = 0x0090`, cuja parte inteira é 0 — a bola começa
no topo da tela enquanto as raquetes estão em `0x90` e `0xB6` abaixo. Eu
levantei isso como possível `0x9000` trocado por `0x0090`. Não é. O original:

```
AAA6  ld hl,08000h    AAA9  ld (BOLA_X),hl    -> X = #80.00
AAAC  ld hl,00090h    AAAF  ld (BOLA_Y),hl    -> Y = #00.90
```

e o comentário acima de `JOGO_INIT` diz em palavras: *"bola em (#80,#00) com
velocidade (+2,+2)"*. `BOLA_X`/`BOLA_Y` são pares 8.8 com a fração no byte
baixo (`BOLA_X` #9229, `BOLA_X_INT` #922A), então `#0090` é y = 0 mais 144/256
de pixel. A bola cai do topo sobre as raquetes — o que combina com a direção
de scroll corrigida: a fase desce, a bola é empurrada um pixel por passo
(`BOLA_Y++` em `SCROLL_PASSO`) e tem de subir de novo.

Conferi o bloco inteiro do `JOGO_INIT` campo por campo e **todos** batem:
vidas 5 (AA9C), `RAQ_LARGURA` #18 (AAA1), velocidade `#0200`/`#0200` (AAB2,
AAB8), `RAQ1_X` #80 (AABE), `RAQ1_Y` #90 (AAC3), deltas zerados (AAC8-AACF),
`PODE_ROLAR` 0 (AAD2), `APAGAR_TIJOLO` 0 (AAD7), `PONTOS` 0 (AADC).

Novo `tests/host/test_game_init.c` trava tudo isso com o endereço do assembly
em cada asserção, e diz no cabeçalho para não "corrigir" `ball_y` para
`0x9000`.

### Terceira confirmação da linha de origem

`JOGO` (B91A) faz `ld hl,01F18h; ld (NIVEL_VRAM),hl` em B91D/B920 antes de
chamar `JOGO_INIT`. É a terceira confirmação independente de que a fase 1 tem
`NIVEL_VRAM = #1F18`, e portanto que o topo do viewport é `#1F10`.

### Uma divergência real, achada no caminho

`JOGO_LACO` B984-B987, no modo de um jogador:

```
B984  ld a,(RAQ1_X)
B987  ld (RAQ2_X),a
```

A raquete de baixo recebe a **posição** da de cima todo quadro, antes de
`MOVE_RAQUETES`. Este port espelhava só o `dx`. As duas limitam-se
independentemente em `#16..#E6`, então depois de qualquer uma encostar numa
parede sozinha ficariam separadas para sempre. Alinhado com uma linha em
`bn_game_step`, guardada por `!two_players`.

Hoje elas já estavam sempre iguais (o frontend manda `dx2 = dx`), então **isso
não muda nada visível**. O que muda é que a invariante do original passa a ser
garantida em vez de emergente.

`test_bn31_core` exercitava as duas raquetes em direções opostas com um
jogador só — um estado que o original não consegue produzir. Passou para o
modo de dois jogadores, onde elas são de fato independentes e o teste continua
cobrindo os dois clamps.

### Duas divergências registradas e não corrigidas

Ambas só afetam o modo de dois jogadores, que não existe no frontend:
`PROX_TROCA` começa em 0 no original (troca no primeiro quadro, já que a
condição é `PONTOS >= PROX_TROCA`) contra 100 aqui; e `JOGADOR_VEZ` começa em
1 contra 0 aqui, com a mesma alternância e o rótulo invertido. Estão no
`ROADMAP.md` junto do item de dois jogadores.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 92 728 bytes.
Suíte host: 22 testes, todos passam.

## 2026-12-09 — o scroll corria ao contrário

### O item pedido não existe

"Transição de fase" estava mal formulado no roadmap. O comentário em
`NIVEL_VRAM` descreve a fase:

```
; posição na fase: a linha do topo da tela é NIVEL_VRAM-8 (diminui quando a tela sobe).
; A fase é uma tira vertical única de ~7960 linhas de tiles (#1F18 até 0), com
; "THE END" perto do fim; os menus usam #1F40-#1FC0, acima da fase.
; Nível mostrado = (#1F18 - NIVEL_VRAM) / 64 + 1 (um nível = 64 linhas = 512 pixels).
```

Não há fases para carregar: é uma subida contínua de ~7960 linhas, e o
"nível" é só a posição, um a cada 64 linhas, até 124. O placar passou a
seguir a posição ao vivo (`NIVEL_VRAM` = topo do viewport + 8) em vez de
mostrar 1 fixo.

### O problema de verdade

`LOGICA_QUADRO` B737-B790, por janela de scroll:

```
B73E  RT_SUB        NIVEL_VRAM - 1
B747  ld (NIVEL_VRAM),hl
B762  call DESENHA_LINHA    y = MAPA_DESLOC_Y - 8,  v = NIVEL_VRAM - 8
B76C  RT_SUB        NIVEL_VRAM - 1
B775  ld (NIVEL_VRAM),hl
B790  call DESENHA_LINHA    y = MAPA_DESLOC_Y - 16, v = NIVEL_VRAM - 8
B795  ld (PODE_ROLAR),a     #FF: libera os 16 passos
```

Duas linhas de tile novas desenhadas **acima** do topo antigo, `NIVEL_VRAM`
decrementado em cada uma, e `SCROLL_PASSO` decrementa o R#23 do VDP, então a
imagem desce e o conteúdo novo entra por cima.

O núcleo já estava certo: `bn_game_scroll_step()` decrementa `SCROLL_Y` e
`MAPA_DESLOC_Y` e **incrementa** `BOLA_Y` — a bola desce a tela enquanto a
fase desce por ela. Ele foi auditado contra o assembly; o renderer não.

O renderer estava invertido nas três pontas:

| | antes | agora |
|---|---|---|
| linha de mapa por passo | avançava | recua (`retreat()`) |
| origem do ring | `+= delta` | `+= rows - delta` |
| linha nova entra em | `screen_y = 255` | `screen_y = 0` |

`physical = (origin + screen_y) mod rows`, então só com a origem recuando é
que o conteúdo aparece mais abaixo na tela.

### Travado por teste

Novo `tests/host/test_scroll_direction.c`:

- depois de um passo, cada uma das 255 linhas antigas tem de estar exatamente
  uma linha abaixo — compara as 256 linhas visíveis de um plano inteiro antes
  e depois;
- a linha que chega em `screen_y = 0` tem de ser a de um pixel acima na tira,
  comparada contra uma renderização independente da mesma linha de origem;
- uma janela de 16 pixels tem de subir exatamente duas linhas de tile, que é
  o que `LOGICA_QUADRO` prepara por janela;
- o nível do placar tem de subir conforme a tira é escalada.

Quatro testes antigos — `bn38`, `bn40`, `bn41`, `bn48` — afirmavam a direção
errada (`origin_row == 1` após um passo, `== 16` após dezesseis, linha de mapa
subindo). Agora afirmam 271, 256 e a linha descendo, com o motivo no
comentário.

**Nada disto foi visto rodando.** É a mudança mais visível de toda esta série
e a primeira coisa a conferir no WinUAE.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 92 692 bytes.
Suíte host: 21 testes, todos passam.

## 2026-12-09 — placar na tela, game over e reinício

### O placar do original

`MOSTRA_PLACAR` (9586) desenha pontos, nível e vidas em padrões de sprite do
MSX, e **só números** — não há rótulos a reproduzir. Detalhes que vieram do
assembly:

- os pontos levam um `"0"` literal anexado (`#C790`), que é por que o placar
  lê 10, 20, 30: `PONTOS` conta tijolos e o display multiplica por dez;
- nível e vidas passam por `RT_STR_NUM` e `RT_STR_RIGHT` com largura 2, ou
  seja alinhados à direita em duas colunas;
- o nível é `(#1F18 - NIVEL_VRAM) >> 6` e depois `RT_INC`.

Esse último resolve a dúvida que ficou aberta na entrada anterior: a fase 1
tem **`NIVEL_VRAM = #1F18`**, e `DESENHA_FASE` desenha `v = NIVEL_VRAM - 8 + k`,
isto é `#1F10..#1F2F`. Confirma, por um caminho independente, a linha de
origem corrigida — e que as fases ficam 64 linhas de mapa umas das outras.

### A fonte é do próprio jogo

`VRAM_CARACTERE` (9459) lê oito bytes de `0x9056 + código*8`. Para os códigos
ASCII dos dígitos isso cai no rótulo `FONTE_DIGITOS`, `#91D6`: dez glifos 8x8,
80 bytes. Para letras cai em cima de código, não de fonte.

- Novo `tools/gen_font_digits.py` extrai os dez glifos do `BREAK.PRG` e gera
  `src/data/bn_font_digits.c`, verificando que o glifo `0` é o padrão
  esperado `3E 73 73 73 73 73 3E 00`.
- Novo `src/aga/bn_hud.c/.h`: desenha dígito, número alinhado à direita e o
  placar inteiro, num alvo planar qualquer. Na Amiga o alvo são os bitplanes
  da tela, não o ring, então o placar não rola com a fase.
- O placar fica em `y=248`, abaixo da raquete de baixo (`0xB6`), sem cobrir
  área de jogo.

Sem `/` nem `%` no módulo, de propósito: o VBCC emite `__lmodu`/`__ldivu` para
divisão de 32 bits sem sinal e o link não os tem. Os dígitos saem por
subtração repetida de potências de dez. **Eu escrevi `value % 10u` na primeira
versão e o build local pegou** — é a classe de erro que custou a iteração
BN45 inteira.

### Game over e reinício

- `bn_frontend_reset_scene()` reconstrói ring e viewport a partir do início da
  fase, sem mexer na tela nem nas alocações; é o `DESENHA_FASE` do reinício.
- No game over o campo congela, os pontos piscam e fire começa um jogo novo.
  O botão esquerdo do mouse continua saindo.
- O original iria para `TELA_PONTOS`, que precisa da fonte do BIOS; está
  registrado no `ROADMAP.md` como o que falta.

### Testes

- Novo `tests/host/test_hud.c`: os glifos são os bytes originais, cada dígito
  desenhado byte a byte, planos fora da cor ficam limpos, alinhamento à
  direita com preenchimento, zero, valor maior que o campo virando noves,
  os guardas, 101 valores varridos até cinco dígitos, o nível de
  `MOSTRA_PLACAR`, e o placar completo com o "0" anexado.
- Novo `tests/host/test_restart.c`: joga até o game over (555 quadros, 6
  tijolos, 4 scrolls), reinicia e compara o estado inteiro contra um estado
  novo construído do mesmo jeito. Os dois structs recebem o mesmo
  preenchimento antes, para o padding em volta de `lives`/`score` não entrar
  na comparação.

Durante isso o build pegou um erro de link real — `bn_frontend_wait_frame` e
`bn_frontend_error` tinham sido removidos por um patch meu. Antes esse erro
teria viajado num ZIP.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 92 688 bytes.
Suíte host: 20 testes, todos passam. Não executado no WinUAE.

## 2026-12-09 — a física e a tela voltam a ser o mesmo nível

### O bloqueador anterior estava mal diagnosticado

Eu havia concluído que `bn_game_map_initial` era um nível feito à mão, porque
procurei seus bytes em `BREAK.VD1`, `BREAK.VD2` e na página interleaved e não
achei. O teste estava errado: a grade **não** é armazenada contígua, ela é
montada pela indireção registro -> bloco -> tile. Procurar os bytes não podia
encontrá-la.

O comentário de `DESENHA_LINHA` (A673) no assembly original dá a unidade:

```
; A linha v usa o registro em #8000 + ((v & #7FF8) >> 1) e a linha (v & 7)
; de cada um dos 4 blocos
```

`v` é **linha de mapa**, não linha de pixel. Com essa leitura,
`bn_game_map_initial` bate **1024/1024** com os tiles do renderer nas linhas
`#1F10..#1F2F` — exatamente as 32 que `DESENHA_FASE` (A707) desenha, e
exatamente o que o comentário de procedência do arquivo sempre dizia. E
`#1F10` é a **única** base entre as 8192 possíveis que bate.

O mapa estava certo desde o começo. O errado era o renderer.

### A causa real

`bn40_pipeline_init()` recebia `0x1F10` como `source_pixel_y`, um endereço de
pixel de 15 bits, e fazia `>> 3` para obter a linha de mapa — chegando em
`0x3E2`. O fundo vinha de uma parte completamente diferente do nível. A bola
quicava em tijolos que não estavam na tela.

A representação também não tinha como estar certa: a linha de mapa `0x1F10`
em pixels é `0xF880`, que não cabe na máscara de 15 bits que o campo usava.

- `BN40_ScrollPipeline` agora carrega `source_map_line` (13 bits) e
  `source_pixel_row` (0..7), e avança um par por passo de scroll.
- `bn40_pipeline_init()` recebe uma linha de mapa. O header diz, com o motivo,
  para não passar endereço de pixel.
- Novo `bn39_tile_at()`: a busca de tile do original, agora pública e usada
  tanto pelo renderer quanto pelos testes, para existir uma só definição de
  "qual tile está nesta célula". `bn39_render_map_scanline()` passou a usá-la.
- `BN39_MAP_LINE_MASK` documenta os 13 bits (registros #000-#3FF).
- Comentário de procedência de `bn_game_map_initial.h` restaurado, agora com a
  verificação e com a explicação de por que a busca por bytes falha.

### Testes

- Novo `tests/host/test_map_matches_screen.c`, o travamento: 1024/1024
  células, unicidade da base `#1F10`, o pipeline começando nela, e toda célula
  de tijolo do mapa lógico desenhada com tile de tijolo (`< #80`, a faixa de
  tijolos do original).
- `test_bn40`, `test_bn41` e `test_bn48` afirmavam `source_pixel_y == 0x1F11`,
  `0x1F20` e `0x1F30` — o modelo errado, em que um passo de scroll somava 1 à
  linha de mapa. Agora afirmam o par: 1 passo = `(#1F10, 1)`, 16 passos =
  `(#1F12, 0)`, 32 passos = `(#1F14, 0)`.
- `test_brick_erase_render` apaga um tijolo 2x2 real tirado do mapa lógico, em
  vez de uma posição qualquer com conteúdo, e exige que ele não pareça vazio
  antes do apagamento.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 89 824 bytes.
Suíte host: 18 testes, todos passam. Não executado no WinUAE.

## 2026-12-09 — apagamento visual do tijolo e pontuação

### Feito

`LOGICA_QUADRO` (B798-B803) não soma ponto no impacto: `ATINGE_TIJOLO` esvazia
as quatro células lógicas e liga `APAGAR_TIJOLO`, dois `COPY_VRAM` apagam as
metades visuais, e só então `PONTOS` incrementa. O lado do renderer dessa
ordem não existia, então o placar ficava em 0 para sempre.

- Novo `src/aga/bn_brick_erase.c/.h`. Apaga as duas metades 16x8 com os tiles
  `#EE #EF` (em cima) e `#FE #FF` (embaixo) — os mesmos pares que os dois
  `COPY_VRAM` em B7C4 e B7F7 copiam, e com o mesmo mascaramento de 8 bits em
  `(TIJOLO_Y + 8) & #FF`.
- O original copia de `(#138,#70)` e `(#138,#F0)` da VRAM linear. Esta porta
  resolve o fundo por tabelas mapa/bloco/tile e não tem VRAM linear, então os
  mesmos pares de tile são resolvidos pela tabela de padrões. Os pixels são
  os mesmos.
- `bn39_pen_for_color()` passou a ser público, para o apagamento converter
  cor de origem em pen sem duplicar a busca na paleta.
- `bn_frontend_erase_pending_brick()` e, no loop, o ack condicionado:
  `bn_game_commit_brick_erase()` só é chamado quando o apagamento devolve 1.
- O apagamento roda **antes** do passo de scroll: `TIJOLO_Y` é uma linha de
  tela do quadro em que a bola bateu, e um passo de scroll moveria a origem
  do ring debaixo dela.
- Novo `tests/host/test_brick_erase_render.c`: verifica os pixels das duas
  metades contra os tiles esperados, que nada fora dos dois bytes por linha
  de plano se mexe, que as linhas acima e abaixo do tijolo ficam intactas, os
  guardas de entrada, e a ordem da pontuação — 200 quadros sem ack mantêm
  `score` em 0 e `brick_erase_pending` em 1.

Verificado: `BUILD.BAT` código 0 sem avisos reais, `Breaker` com 89 640 bytes.
Suíte host: 17 testes, todos passam.

### Encontrado ao validar: o mapa da física não é o fundo desenhado

Para confiar nas coordenadas do apagamento eu comparei a grade lógica com os
tiles que o renderer resolve. Elas não correspondem:

- a linha 0 de `bn_game_map_initial` não existe em `BREAK.VD1`, `BREAK.VD2`
  nem na página interleaved, apesar de o comentário do arquivo afirmar que a
  grade foi gerada do original no viewport `#1F10-#1F2F`;
- varrendo as 4096 linhas de origem possíveis, a melhor concordância é
  744/1024 células (72,7%) e nenhuma linha casa exatamente;
- em `0x1F10`, de onde o pipeline parte, são 300/1024 (29,3%).

O comentário de procedência em `src/game/bn_game_map_initial.h` foi corrigido
para registrar isso. O apagamento em si está correto e testado; o que não dá
para garantir é que exista um tijolo desenhado onde ele apaga. Virou o
bloqueador no topo do `ROADMAP.md`, com os dois caminhos possíveis.

## 2026-12-09 — reestruturação: um jogo, um build, um repositório

Nada de lógica de jogo mudou nesta entrada. O que mudou foi o que estava
impedindo o projeto de avançar.

### Build do alvo corrigido

O pacote anterior (BN48.1, nomeado "Build Fix") não compilava. A causa não era
a que o BN48.1 tentou corrigir:

```
error 248 in line 4 of "..\game\bn_game_core.h":
file 'bn_game_map_initial.h' not found
```

O VBCC não resolve `#include "../dir/arquivo.h"` relativo ao arquivo que
inclui, como o GCC faz. Os dois includes relativos dentro de `src/`
(`bn_scroll_aga37.h` → `../game/bn_game_core.h` e
`bn_game_progression_bn48.h` → `../aga/bn_scroll_pipeline_bn40.h`) quebravam
toda a cadeia no alvo, e a suíte do host, sendo GCC, nunca podia ver isso.

- Todo header do projeto agora é incluído por nome simples e encontrado pelos
  `-I` do `BUILD.BAT`. Nenhum include relativo permanece em `src/`.
- `BUILD.BAT` existe uma vez, na raiz, e gera `Breaker`.
- Verificado: `vc +aos68k -cpu=68020 -O2`, saída limpa, código 0,
  `Breaker` com 87 824 bytes.

### O jogo saiu de `tests/`

O frontend Amiga — abrir a tela, paleta, loop de 50 Hz, joystick, desenho,
serviço da bola — vivia copiado dentro de `tests/amiga_bn44`, `bn46`, `bn47` e
`bn48`, 996 linhas duplicadas, uma cópia nova por etapa, e nenhum executável
chamado `Breaker`.

- Novo `src/amiga/bn_frontend.c/.h`: tela, paleta, ring em Chip RAM, entrada.
- Novo `src/amiga/bn_main.c`: o loop do jogo, 79 linhas, sem limite de quadros
  (as demos paravam em 1500 ou 4500) e com saída pelo botão do mouse.
- `bn_joystick_decode_bn47.h` → `src/amiga/bn_joystick.h`, símbolo
  `bn47_decode_joy1dat` → `bn_decode_joy1dat`.
- O serviço da bola saiu do frontend e virou `bn_game_serve()` em
  `src/game/bn_game_core.c`, onde é regra de jogo e pode ser testado.
  Novo `tests/host/test_serve.c` cobre a saída do estado de espera, a recusa
  após game over e o fato de a espera não custar vida.
- As demos antigas foram preservadas em `analysis/legacy-demos/`.

### Dados do mapa viraram uma translation unit

`bn41_vd1.inc` e `bn41_vd2.inc` declaravam `static const unsigned char[32768]`
e eram incluídos direto: cada unidade que os incluía carregava 64 KB próprios.

- `src/data/bn_map_data.c/.h` com `bn_map_vd1` / `bn_map_vd2` externos.
- Os `.inc` agora contêm apenas os bytes.

### Suíte do host

Eram 15 scripts `.sh` quase idênticos, um por teste, cada um repetindo a lista
de fontes à mão — a mesma duplicação do lado dos testes.

- Um `tests/host/run_all.sh` compila e roda todos, aceita filtro por nome e
  respeita `$CC`.
- 16 testes passam com GCC 16.2, `-std=c99 -Wall -Wextra -Werror`
  (os 15 anteriores mais `test_serve`).

### Repositório e processo

- Repositório Git inicializado. O projeto deixa de viajar como ZIP.
- `analysis/` reúne e congela o assembly original, 33 documentos, 42
  relatórios, 24 ferramentas Python e os changelogs BN01–BN48.1.
- `ROADMAP.md` substitui a numeração BN: a lista agora é de funcionalidades do
  jogo que faltam, cada uma verificável jogando.
- Removidos do pacote: `bn_game_core.h.tmp` (0 bytes), `tools_bn25_placeholder`
  (0 bytes), `.pytest_cache/`, `tools/__pycache__/`.

### Pendente de verificação

`Breaker` compila mas **não foi executado no WinUAE**. O comportamento em tela
precisa da sua validação. O frontend é uma promoção do código do BN48, que você
já tinha validado rodando, com duas mudanças de comportamento intencionais:
o loop não tem mais limite de quadros, e a saída é pelo botão esquerdo do mouse.

## 2026-12-11 — Game Over: primitive planar COPY_VRAM

- Added `bn_planar_copy_rect()`, the six-bitplane AGA equivalent of the original
  `COPY_VRAM` block-copy primitive. It accepts pixel coordinates, checks source
  and destination bounds, and selects a safe traversal direction for overlapping
  copies (horizontal and vertical).
- Added host regression coverage for rightward and downward overlap, six-plane
  pixel preservation, and invalid bounds. Added the module to `BUILD.BAT`.
- Host regression suite: 34 passed, 0 failed.
- This is the low-level copy primitive only. The five original Game Over
  expansion passes are not yet wired to it; the original Z80 stack expressions
  still need to be translated into exact source/destination rectangles. The
  current Game Over text renderer also remains a placeholder for the original
  `TXT_ALTO_LIGA` BIOS-font path.
- No VBCC/VASM/VLINK toolchain is available in this runtime; target build and
  WinUAE validation remain pending.

## 2026-12-11 — Fix fire/quit routing and brick collision coordinates

- Corrected the frontend quit signal: CIAA PRA bit 6 is the port-1 fire line
  (including the left mouse button), not a quit request. Quit is now driven by
  Intuition `IDCMP_CLOSEWINDOW`; ESC remains the keyboard quit command.
- Added `IDCMP_CLOSEWINDOW` to the backdrop window and record that event while
  draining the Intuition message port. A configured mouse/gamepad fire input
  can therefore be used on the Game Over screen without being mistaken for quit.
- Matched `ATINGE_TIJOLO`'s two-step lookup: after stepping left from a
  right-half tile, read bit 4 from that left cell to decide whether to step up.
  The prior C translation incorrectly reused bit 4 from the original hit cell.
- Corrected the visual erase Y coordinate to convert the physical 32-row map
  ring back to screen space by subtracting `MAPA_DESLOC_Y` modulo 256.
- Added a regression case for a lower-right collision with a non-zero map
  offset, including the four logical cells cleared and the expected screen Y.
- Host regression suite: 34 passed, 0 failed. Amiga target build and WinUAE
  validation remain pending; this environment does not provide VBCC/VASM/VLINK.

## BN24 follow-up — field frame and in-game music routing

- `blit_ring()` now draws the original border-colour outline around the full
  256x192 playfield (left/right edges and top/bottom rules), while retaining
  the border-colour HUD band below it.
- `bn_frontend_music_game()` now starts the game score with
  `BN_MUSIC_GAME_CHANNELS` (PSG voices A+B), rather than the title's A+B+C
  mask. The original game routine reserves channel C for sound effects.
- Host suite: 34 passed. This does not validate the Amiga target build or
  WinUAE presentation/audio. Brick-removal residue remains under investigation;
  no unverified collision or map changes were made in this revision.

## 2026-12-11 — Game Over: accept any fresh key

- The original `TELA_GAME_OVER` ends its expansion sequence in `ESPERA_TECLA`,
  which accepts a keyboard key rather than requiring the configured gameplay
  fire control. The Amiga wait loop now accepts any fresh raw keyboard press,
  as well as the selected controller/mouse fire input; ESC still quits.
- Clear stale key events on entry so the launch press that caused the final
  life cannot immediately dismiss Game Over.
- Added host coverage for consuming queued key presses in order.
- This change fixes the wait/input behavior only. The five `COPY_VRAM`
  expansion passes remain unported in the source and are not claimed as done.

## 2026-12-11 — Game Over: accept any fresh key

- The original `TELA_GAME_OVER` ends its expansion sequence in `ESPERA_TECLA`,
  which accepts a keyboard key rather than requiring the configured gameplay
  fire control. The Amiga wait loop now accepts any fresh raw keyboard press,
  as well as the selected controller/mouse fire input; ESC still quits.
- Clear stale key events on entry so the launch press that caused the final
  life cannot immediately dismiss Game Over.
- Added host coverage for consuming queued key presses in order.
- This change fixes the wait/input behavior only. The five `COPY_VRAM`
  expansion passes remain unported in the source and are not claimed as done.

## BN24.4.7 — Attract Mode controller parity

- Replaced the approximate Attract Mode steering with the operations present in `DEMO_LACO` (B9FD–BA43) in the untouched original disassembly.
- The upper paddle now retains its horizontal direction between the original `#32` and `#C9` thresholds, and changes to `+3` / `-3` only at the original thresholds.
- The lower paddle receives the integer part of `BOLA_VX` as `RAQ2_DX`; its horizontal position is assigned from the integer part of `BOLA_X` by the native game step, matching the original assignments.
- Removed the invented 64-frame direction flip and proportional `±2` tracking controller.
- No normal-game paddle, collision, speed, boundary, or physics code was changed.
- Host regression suite: 35 passed, 0 failed. Amiga/WinUAE runtime validation remains required.

## BN24.4.8 — Attract Mode: RAQ2 position follows the ball

- Corrected `DEMO_LACO` translation: the lower paddle's `RAQ2_X` is assigned
  the integer byte of `BOLA_X` every demo frame. Previously the native loop
  only copied `BOLA_VX` into `RAQ2_DX`, causing the lower paddle to drift by
  velocity instead of tracking the ball's horizontal position.
- Moved the original demo-controller translation into the host-testable game
  core (`bn_game_demo_control`) and added boundary/retained-direction tests.
- Preserved normal player input and physics; this helper is called only by
  `run_attract()`.
- Validation: host suite 36 passed, 0 failed. VBCC target build and WinUAE
  playback have not yet been run.

## BN24.4.9 — pointer and title-audio transition correction

- Corrected the Intuition `SetPointer()` declaration to the documented
  register interface: window, pointer data, height, X offset and Y offset.
  Removed the spurious fourth data-register argument and set both offsets
  to zero. The pointer image remains a transparent 16-pixel sprite; mouse
  input polling is unchanged.
- Before starting title music, explicitly stop the previous music state,
  push silence to Paula through `bn_audio_update()`, reinitialize the music
  sequencer, and then start the title score. This prevents residual game/demo
  voices from overlapping the title sequence.
- No gameplay physics or paddle movement changed.
- Host regression suite: 36 passed, 0 failed.
- VBCC target build and WinUAE visual/audio validation remain required.

## BN24.4.10 — actual pointer ABI and hard music handoff

- Fixed SetPointer ABI: height, width, X offset, Y offset are passed in D0-D3.
  The blank pointer is explicitly 1x16 pixels with zero offsets. The prior
  BN24.4.9 call omitted width, so it did not request the intended pointer.
- Added `bn_audio_music_silence()`: stops DMA on all three Paula music voices,
  writes volume zero, clears cached periods/volumes and invalidates source
  tracking so the next title song restarts each sample pointer cleanly.
- Title transition now hard-silences Paula before reinitializing and starting
  the title sequence. No gameplay logic or paddle movement changed.
- Host regression suite does not compile `src/amiga`; VBCC and WinUAE tests
  are still required.

## BN24.4.11 — Chip-RAM pointer and complete Paula handoff

- Root cause of the visible mouse pointer: the blank Intuition sprite was a
  static C object and was not guaranteed to be in Chip RAM. SetPointer's
  sprite DMA cannot fetch a pointer image from Fast RAM. The frontend now
  allocates the four-word transparent sprite with `AllocMem(MEMF_CHIP |
  MEMF_CLEAR)`, passes that buffer to SetPointer, and frees it only after the
  backdrop window closes.
- Root cause of residual sound: the previous transition silenced only the
  three music channels. The game sound effect uses Paula channel 3 and could
  continue looping into the title. Added `bn_audio_silence_all()` to disable
  DMA on all four channels, zero AUDxVOL/AUDxLEN/AUDxDAT, and invalidate all
  music voice caches before the title score starts.
- Title transition now invokes the all-channel hard silence before resetting
  and starting the title music. No gameplay physics or paddle code changed.
- Host regression suite: 36 passed, 0 failed.
- VBCC build and WinUAE pointer/audio validation remain required.

## BN24.4.12 — reapply blank pointer when backdrop becomes active

- The BN24.4.11 blank pointer was installed immediately after `OpenWindow()`.
  Intuition documentation specifies that `SetPointer()` only changes the
  displayed pointer immediately for the active window; for an inactive window
  the custom pointer is deferred until activation.
- Added `IDCMP_ACTIVEWINDOW` to the backdrop window's IDCMP mask and reapply
  the Chip-RAM blank sprite when that activation message arrives. The initial
  `SetPointer()` call remains as an early attempt; the activation event is the
  authoritative reapplication.
- Mouse input polling and game controls are unchanged.
- Host regression suite: 36 passed, 0 failed. This suite does not compile the
  Amiga frontend; VBCC and WinUAE validation are still required.

## BN24.4.13 — SFX DMA re-arm and valid blank pointer data

- Fixed the regression where game sound effects disappeared after a title/demo
  handoff. `bn_audio_silence_all()` intentionally stops all four Paula DMA
  channels; the SFX updater now detects that channel 3 is stopped and reloads
  its Chip-RAM square-wave sample, length and period before restoring volume.
  Music channels retain their existing independent restart path.
- Fixed the invisible Intuition pointer data allocation. The prior buffer held
  only four words and omitted the two leading sprite control words. It now
  allocates the full six-word stream (control pair, one transparent image row,
  terminator pair) in Chip RAM, and frees the matching 12-byte allocation.
- Removed the unused `games` counter and `(void)games` expression in
  `bn_main.c`; this was the source of VBCC warning 153 reported by the user.
- Host regression suite: 36 passed, 0 failed.
- No VBCC/VASM/VLINK toolchain or WinUAE is installed in this environment;
  target compilation and pointer/audio hardware validation remain pending.
- Gray architectural frame, copyright/loading sequence, original Game Over
  animation/high-score entry, and half-visible animated ball pause remain
  unimplemented in this revision.
