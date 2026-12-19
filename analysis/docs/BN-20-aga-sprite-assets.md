# BN-20 — recuperação dos padrões e preparação dos sprites AGA

## Alvo fixo

- Motorola 68020 a 14 MHz.
- Chipset AGA exclusivamente.
- 2 MB de Chip RAM obrigatórios.
- 4 MB de Fast RAM opcionais.
- OCS/ECS não são plataformas-alvo.

## 1. Fontes originais recuperadas

O pacote BN19 continha `BREAK.PRG`, mas ainda não carregava `BREAK.VD1` e `BREAK.VD2`. A BN20 acrescenta cópias exatas dos dois arquivos em `reference/`.

Cada VD possui um cabeçalho de 7 bytes seguido por 0x8000 bytes. O decodificador intercala os bytes de `BREAK.VD1` nas posições pares e os bytes de `BREAK.VD2` nas posições ímpares para reconstruir a página lógica SCREEN 8. Os padrões de sprites estão no intervalo `0xC000–0xC7FF` dessa página.

O intervalo contém 0x800 bytes: 256 blocos 8×8, agrupados em 64 máscaras de 16×16. Para um padrão VDP `p` (alinhado em quatro), cada linha é reconstruída a partir de:

- metade esquerda: `pattern_bytes[p*8 + y]`;
- metade direita: `pattern_bytes[p*8 + 16 + y]`;
- palavra de máscara: `(left << 8) | right`.

Os dois bits inferiores do identificador do padrão são ignorados pelo VDP; por isso o índice é normalizado com `p & 0xFC`.

## 2. Cores e prioridade

Os padrões são máscaras monocromáticas. As cores estão separadas na tabela de atributos do VDP, em `0x1F800 + 16*slot`, com 16 bytes por slot.

A rotina `SPRITE_COR` preenche as 16 linhas de um slot com a cor recebida. O placar usa uma tabela distinta em `0x9F89`, repetida nos slots 8–15: quatro linhas de cor 14, quatro de cor 15 e oito de cor 0.

A BN20 recupera 32 chamadas estáticas a `SPRITE_COR` no `BREAK.PRG`:

- 16 chamadas de inicialização;
- 16 chamadas da troca dinâmica de cores controlada por `JOGADOR_VEZ`.

As duas variantes de cor das raquetes estão exportadas em `bn_msx_paddle_colors_by_turn`:

| Condição | RAQ1 (frente/fundo) | RAQ2 (frente/fundo) |
|---|---|---|
| `JOGADOR_VEZ == 0` | 14 / 6 | 13 / 9 |
| `JOGADOR_VEZ != 0` | 13 / 9 | 14 / 6 |

Para os objetos móveis, as cinco cores de origem utilizadas são 13, 9, 14, 6 e 10. A paleta AGA de sprites atribui-lhes os pens 1–5; pen 0 permanece transparente:

| Cor MSX | Pen AGA | Uso |
|---:|---:|---|
| 13 | 1 | Frente da raquete na variante ativa |
| 9 | 2 | Fundo da raquete / rastro |
| 14 | 3 | Frente da raquete alternativa / bola de fundo / explosão |
| 6 | 4 | Fundo da raquete alternativa |
| 10 | 5 | Frente da bola / fundo da explosão |

O relatório também contém a conversão da paleta original de 3 bits por componente para RGB4 de 12 bits.

## 3. Formato AGA escolhido para os objetos principais

A BN20 prepara sprites AGA de 32 pixels de largura. `FMODE.SPR_FMODE` usa o valor `01` nos bits 15–14. A largura de busca é global para os oito canais; por isso todas as listas DMA, inclusive as imagens de 16 pixels, usam o formato de 32 pixels e deixam a metade direita transparente quando necessário.

Cada canal fornece dois bitplanes. Um par attached (0/1, 2/3, 4/5 ou 6/7) combina os quatro planos em um pixel de 4 bits: 15 pens visíveis e pen 0 transparente. O canal par fornece os dois bits inferiores e o canal ímpar os dois bits superiores. O bit ATTACH é aplicado ao CTL do canal ímpar.

Formato de cada canal com fetch de 32 pixels:

- cabeçalho: quatro palavras `POS, 0, CTL, 0`;
- cada linha: quatro palavras `DATA_A0, DATA_A1, DATB_A0, DATB_A1`;
- terminador: quatro palavras zero.

O tamanho por canal é `16 + 8*altura` bytes: 144 bytes para 16 linhas e 152 bytes para 17 linhas. Os buffers DMA precisam residir em Chip RAM e estar alinhados a quatro bytes.

`bn_aga_sprite32_encode_attached()` grava as duas listas em big-endian, verifica a capacidade, o alinhamento e os valores de pen (0–15). `bn_aga_sprite32_set_position()` escreve os cabeçalhos POS/CTL correspondentes, com ATTACH somente no canal ímpar. A função não habilita DMA nem configura Copper.

`bn_aga_fmode_set_sprite32()` altera somente os bits de largura de sprite do FMODE. `bn_aga_bplcon4_set_sprite_banks()` preserva os bits superiores e recebe os bancos de sprites par/ímpar como parâmetros; a seleção final do banco de cores continua deliberadamente configurável.

## 4. Composição recuperada do jogo

### Raquetes

Os quatro slots MSX de cada raquete (duas metades, cada uma com frente e fundo) são combinados em um objeto de 32×16. A máscara da frente tem prioridade sobre a máscara do fundo. O padrão usado depende de `RAQ_POSICIONA`:

| Largura | Metade esquerda (frente/fundo) | Metade direita (frente/fundo) |
|---|---|---|
| Larga (`A=0`) | `0x20 / 0x00` | `0x24 / 0x04` |
| Normal (`A=8`) | `0x28 / 0x08` | `0x2C / 0x0C` |
| Estreita (`A=0x10`) | `0x30 / 0x10` | `0x34 / 0x14` |

### Bola

Os slots 16/17 são combinados em um objeto 16×16 colocado na metade esquerda do canvas de 32 pixels. Há seis quadros distintos: `0x60`, `0x64`, `0x68`, `0x6C`, `0x70` e `0x74`; o padrão de fundo é `0x40`. A máscara da frente tem prioridade.

### Explosão

Os slots 28/29 usam o mesmo padrão de `0x40` a `0x5C`, em oito quadros, mas o segundo slot é deslocado em (+1,+1). A BN20 aplica esse deslocamento na composição e verifica todos os oito padrões: a última coluna e a última linha de cada máscara são transparentes. Assim, nenhum pixel opaco é cortado e a composição cabe em um canvas de 16×16 dentro do fetch de 32 pixels.

### Distribuição inicial dos pares attached

A primeira distribuição física proposta é:

| Par AGA | Objeto lógico |
|---|---|
| 0/1 | Raquete 1, 32×16 |
| 2/3 | Raquete 2, 32×16 |
| 4/5 | Bola, 16×16 dentro do fetch de 32 px |
| 6/7 | Explosão, 16×16 dentro do fetch de 32 px |

Os quatro pares usam a mesma paleta attached de 16 pens selecionada pelo banco OSPRM; os cinco tons necessários aos objetos móveis cabem nessa paleta. Os quatro rastros ficam como BOBs/objetos do Blitter, evitando exceder os oito canais físicos. Esta é uma distribuição inicial, ainda não um escalonador por linha ou uma validação visual em hardware.

### Rastro e placar

Os slots 18–21 são quatro objetos separados, com padrões iniciais `0x4C`, `0x50`, `0x54` e `0x58` e cores alternadas 9/13. A BN20 produz seus canvases indexados 32×16 para a futura conversão BOB/Blitter; não os atribui a canais físicos neste estágio.

O placar (slots 8–15) é mantido como caminho separado: os glifos são reescritos dinamicamente e usam cores por linha. Além disso, a metade inferior usa cor MSX 0 como preto opaco, enquanto pen 0 de um sprite Amiga é sempre transparente. Não é correto tratá-lo como parte da folha estática de padrões.

## 5. Organização de arquivos

- `reference/BREAK.VD1`, `reference/BREAK.VD2`: dados originais de gráficos.
- `assets/msx_sprite_pattern_bytes.bin`: 0x800 bytes de padrões originais reconstruídos.
- `assets/msx_sprite_masks_16x16.bin`: máscaras em linhas de 16 bits big-endian.
- `assets/msx_sprite_initial_colors.bin`: tabela inicial de cores (32×16 bytes).
- `assets/msx_sprite_palette_rgb4.bin`: paleta RGB4 derivada.
- `assets/aga_sprite_composites_bn20.png`: prévia visual dos objetos compostos.
- `src/aga/bn_sprite_assets_bn20.c/.h`: máscaras e composição de raquetes, bola, explosão e rastro.
- `src/aga/bn_sprite_aga32_bn20.c/.h`: codificador de listas DMA AGA 32px attached e helpers FMODE/BPLCON4.
- `reports/aga_sprite_assets_bn20.json`: dados completos, hashes e chamadas de cor.

Regerar dados e C gerado:

```bash
python tools/aga_sprite_assets_bn20.py
python -m pytest -q
```

## 6. Correção de cabeçalho herdada da BN19

A auditoria da BN20 encontrou um erro na rotina anterior `bn_sprite_set_beam_header()` e no modelo Python `pack_sprite_header()`: o bit alto de VSTOP estava sendo colocado no bit 7, reservado para ATTACH. O bit correto de VSTOP[8] é o bit 1 de CTL; VSTART[8] permanece no bit 2 e HSTART[0] no bit 0. A BN20 corrige ambos e adiciona um teste C executável no host.

## 7. Limitações de validação

- A extração dos dados e os modelos de composição são reproduzíveis a partir dos arquivos originais.
- Os módulos C foram compilados com GCC no host usando `-std=c99 -Wall -Wextra -Werror`.
- Um harness C executou o codificador, conferiu bytes do fluxo DMA, alinhamento, cabeçalhos, FMODE, BPLCON4 e as rotinas de composição.
- Não foi feita montagem VASM do assembly 68020, nem execução no WinUAE ou hardware real.
- Ainda falta integrar alocação Chip RAM, Copper, ativação de DMA, sincronização de atualização dos ponteiros, compositor BOB/Blitter e renderer do placar.
