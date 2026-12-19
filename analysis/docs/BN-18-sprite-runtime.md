# BN18 — inventário dos slots e atualização dinâmica de sprites

## Objetivo

A BN17 recuperou o formato de quatro bytes por registro e a extensão do commit para 30 registros. A BN18 identifica os grupos funcionais, os escritores dinâmicos e a distinção entre índice do slot de atributos e índice do padrão gráfico usado por `SPRITE_COR`.

## Mapa dos 32 slots

| Slots | Grupo | Uso documentado |
|---:|---|---|
| 0–7 | Raquetes | Quatro sprites por raquete, duas camadas sobrepostas |
| 8–15 | Placar | Oito sprites posicionados por `SPRITES_PLACAR` |
| 16–17 | Bola | Dois sprites sobrepostos; o primeiro anima |
| 18–21 | Rastro | Quatro registros em anel |
| 22–27 | Sem uso | Não há escritores explícitos identificados para estes slots |
| 28–29 | Explosão | Dois sprites adjacentes, com animação de padrão |
| 30–31 | Fora do commit | Existem na shadow table de 128 bytes, mas não são enviados por `SPRITES_PARA_VRAM` |

O intervalo 22–27 é descrito como sem uso nos comentários da tabela e não aparece entre os escritores simbólicos diretos encontrados. Isso não é uma prova formal contra qualquer escrita indireta não identificada.

## Raquetes — slots 0–7

`MOVE_RAQUETES` atualiza os oito registros. Para a raquete 1, slots 0 e 4 compartilham X = `RAQ1_X - 6`, enquanto slots 1 e 5 compartilham X = `RAQ1_X + 0x10`. Os quatro recebem Y = `RAQ1_Y - 6`. A raquete 2 usa a mesma organização nos slots 2, 6 e 3, 7.

`RAQ_POSICIONA` modifica os bytes de padrão:

- slots 4 e 6: `A`;
- slots 5 e 7: `A + 4`;
- slots 0 e 2: `A + 0x20`;
- slots 1 e 3: `A + 0x24`.

O comentário original indica A = 0 para raquete larga, 8 para normal e `0x10` para estreita. Os valores são bytes Z80 e operações aritméticas podem dar wrap modulo 256.

## Placar — slots 8–15

`SPRITES_PLACAR` contém oito chamadas estáticas de `SPRITE_DEF` para os slots 8 a 15. `MOSTRA_PLACAR` prepara os conteúdos de pontos, nível e vidas através de `VRAM_TEXTO`. A BN18 não reconstrói os bitmaps completos dos padrões do placar.

## Bola — slots 16–17

`FISICA_BOLA` grava a mesma posição nos dois registros: X = `BOLA_X_INT - 6` e Y = `BOLA_Y_INT - 6`. O padrão do slot 16 é armazenado em `D94FD` e percorre `0x60` a `0x76`, em passos de dois, invertendo direção conforme o bit 0 de `CONTA_QUIQUES`. O slot 17 usa o padrão `0x40` definido na inicialização.

Ao ativar `MODO_ELEVADOR`, os dois bytes Y recebem `0xC8`, ocultando a bola.

## Rastro — slots 18–21

`RASTRO_BOLA` avança `RASTRO_INDICE` em quatro e aplica a máscara `0x0C`, selecionando ciclicamente os quatro registros a partir de `SPR_RASTRO` (`0x9503`). O registro selecionado recebe Y/X da bola menos seis e padrão `0x48`. Em seguida, os quatro bytes de padrão recebem +4. Portanto, o padrão recém-escrito termina em `0x4C` nesse mesmo ciclo.

No modo elevador, os quatro bytes Y recebem `0xC8`.

## Explosão — slots 28–29

Ao atingir um tijolo, o slot 28 recebe `TIJOLO_Y`, `TIJOLO_X` e padrão `0x40`. O slot 29 recebe Y e X acrescidos de um e o mesmo padrão inicial. `ANIMA_SPRITES` incrementa os dois padrões em dois até `0x5C`, quando interrompe a atualização.

## Cores de padrões: `SPRITE_COR`

A rotina `SPRITE_COR` recebe `(cor, n)`, onde `n` é **índice do padrão gráfico**, não índice do slot da tabela de atributos. Ela calcula `0xF800 + 16*n` e preenche 16 bytes: duas sequências de oito bytes.

Chamadas iniciais em `SPRITES_INIT`:

| Padrão | Cor |
|---:|---:|
| 0, 1, 2, 3 | 13 |
| 4, 5, 6, 7 | 9 |
| 16 | 10 |
| 17 | 14 |
| 28 | 14 |
| 29 | 10 |
| 18, 20 | 9 |
| 19, 21 | 13 |

As chamadas em `B676`–`B70F` reconfiguram as cores dos padrões 0–7 em dois arranjos alternativos. Elas não indicam, por si só, que o índice do padrão seja o número do slot.

## Commit para VRAM

A shadow table possui 128 bytes (32 registros). `SPRITES_PARA_VRAM` envia os slots 0–29, totalizando 120 bytes. Os slots 0–21 recebem a transformação de Y por `SCROLL_Y`; slots 22–29 são copiados sem essa transformação. Slots 30–31 não são enviados.

## Modelos Python

`tools/sprite_runtime_bn18.py` inclui modelos de:

- posições das duas raquetes, incluindo wrap de byte;
- seleção e envelhecimento dos quatro padrões de rastro;
- animação ping-pong do padrão da bola;
- progressão e parada do padrão da explosão.

Esses modelos representam a leitura do assembly; não executam o Z80 nem simulam o VDP. Nenhuma montagem VASM ou execução WinUAE foi realizada nesta etapa.
