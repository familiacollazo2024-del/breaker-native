# Breaker Native — BN-22

BN-11 revisa a segurança das inferências de profundidade da pilha virtual `DE`. A BN-10 podia concluir delta zero para uma rotina que não chamava outras rotinas, mesmo quando o corpo manipulava `DE` diretamente. Agora, qualquer caminho alcançado que contenha uma instrução potencialmente modificadora de `DE` bloqueia a inferência automática, salvo quando existe contrato manual revisado.

## Resultado

- 169 entradas candidatas analisadas.
- 29 contratos BN-07 e 10 contratos manuais BN-11 disponíveis como sementes.
- 32 rotinas adicionais inferidas após o filtro.
- 26 inferências rejeitadas por possível modificação de `DE` não modelada.
- 104 rotinas inconclusivas.
- Análise de seis entradas: 12 blocos consistentes, 0 inconsistentes e 71 inconclusivos.

A BN-11 é mais conservadora que a BN-10. A cobertura menor é intencional: não aceitar um delta zero quando o código pode alterar diretamente o ponteiro da pilha.

## Arquivos novos

- `reference/break_prg.asm` — cópia exata do assembly Z80 original fornecido.
- `reference/manual_contracts_bn11.json` — dez contratos revisados contra esse assembly.
- `tools/routine_summaries_bn11_core.py` — motor BN-10 com filtro de escrita/troca de `DE`.
- `tools/routine_summaries_bn11.py` — integração dos contratos manuais e geração do relatório.
- `tools/vm_stack_dataflow_bn11.py` — reaplicação dos contratos e resumos filtrados.
- `reports/rt_contracts_bn11.json` — contratos BN-07 + BN-11.
- `reports/routine_summaries_bn11.json` e resumo Markdown.
- `reports/vm_stack_dataflow_bn11.json` e resumo Markdown.
- `docs/BN-11-de-mutation-audit.md` — metodologia, evidências e limitações.
- `tests/test_routine_summaries_bn11.py` — testes do filtro e dos contratos manuais.

## Reproduzir

```bash
python tools/routine_summaries_bn11.py --ir reports/ir_bn06.json --raw reports/raw_decode_bn05.json --contracts reports/rt_contracts_bn07.json --manual reference/manual_contracts_bn11.json --symbols reference/break_prg.sym --contracts-out reports/rt_contracts_bn11.json --json reports/routine_summaries_bn11.json --summary reports/routine_summaries_bn11_summary.md
python tools/vm_stack_dataflow_bn11.py --ir reports/ir_bn06.json --contracts reports/rt_contracts_bn11.json --summaries reports/routine_summaries_bn11.json --json reports/vm_stack_dataflow_bn11.json --summary reports/vm_stack_dataflow_bn11_summary.md
python -m pytest -q
```

## Validação

A validação desta etapa é estática e baseada em testes Python. Não foi montado Assembly 68020 e não houve execução no WinUAE. A revisão manual dos dez contratos foi feita contra os trechos correspondentes do `Breaker Amiga/src/break_prg.asm` fornecido.

## BN-12 — efeitos locais de registradores

A BN-12 acrescenta um inventário conservador dos efeitos locais de 169 rotinas candidatas: registradores lidos/escritos, flags, memória e atividade da pilha de retorno Z80. O relatório separa registradores potencialmente preservados de garantias reais de preservação. Como os contratos BN-11 descrevem apenas a pilha virtual `DE`, qualquer rotina com chamadas permanece incompleta para efeitos de registradores/flags até existir um contrato específico do callee.

- 49 rotinas com efeitos locais completos dentro do modelo atual.
- 120 rotinas incompletas.
- 20 rotinas contêm instruções com semântica ainda desconhecida.
- 97 rotinas têm chamadas sem contrato de efeitos de registradores/flags.
- `EX DE,HL`, `EXX` e cópias em bloco têm tratamento explícito.
- 66 testes Python aprovados.

Arquivos BN-12: `tools/routine_effects_bn12.py`, `reports/routine_effects_bn12.json`, `reports/routine_effects_bn12_summary.md`, `docs/BN-12-register-effects.md` e `tests/test_routine_effects_bn12.py`.

Reproduzir:

```bash
python tools/routine_effects_bn12.py --ir reports/ir_bn06.json --raw reports/raw_decode_bn05.json --contracts reports/rt_contracts_bn11.json --symbols reference/break_prg.sym --json reports/routine_effects_bn12.json --summary reports/routine_effects_bn12_summary.md
python -m pytest -q
```

A análise é estática. Não houve montagem VASM nem execução no WinUAE.


## BN-13 — contratos manuais de ABI de registradores

A BN-13 revisa manualmente dez primitivas de runtime no assembly original. O objetivo é distinguir escritas transitórias observadas no inventário BN-12 dos valores efetivamente preservados ou retornados no limite da rotina.

- 10 contratos manuais registrados; 10/10 nomes conferidos com a tabela de símbolos.
- 10/10 entradas possuem registro correspondente no inventário BN-12.
- 0 divergências de delta em relação aos contratos de pilha BN-11.
- `RT_PUSH_L_A` documentada como entrada de alias/fall-through para `RT_PUSH_HL_A`.
- 72 testes Python aprovados.

Arquivos BN-13: `reference/manual_register_contracts_bn13.json`, `tools/routine_abi_bn13.py`, `reports/routine_abi_bn13.json`, `reports/routine_abi_bn13_summary.md`, `docs/BN-13-manual-routine-abi.md` e `tests/test_routine_abi_bn13.py`.

Reproduzir:

```bash
python tools/routine_abi_bn13.py --contracts reference/manual_register_contracts_bn13.json --effects reports/routine_effects_bn12.json --stack-contracts reports/rt_contracts_bn11.json --symbols reference/break_prg.sym --json reports/routine_abi_bn13.json --summary reports/routine_abi_bn13_summary.md
python -m pytest -q
```

Os contratos são limitados às dez entradas listadas e não constituem a ABI completa do jogo. A validação é estática; não houve montagem VASM nem execução no WinUAE.

## BN14 — contratos de vídeo, sprites, texto e áudio

A BN14 acrescenta uma auditoria source-anchored de seis rotinas: `SPRITE_COR`, `COPY_VRAM`, `SPRITE_DEF`, `IMPRIME_STR`, `SOM_TOCA` e `SPRITES_PARA_VRAM`. Consulte `docs/BN-14-device-contracts.md` e `reports/device_contracts_bn14_summary.md`.

Para regenerar o relatório a partir da listagem original anotada:

```bash
python tools/device_contracts_bn14.py
```

O teste automatizado verifica âncoras de instruções e consistência dos contratos manuais. Não é emulador Z80 nem validação de hardware MSX/Amiga.

## BN-15 — contratos funcionais de texto, sprites, áudio e SubROM

A BN-15 aprofunda a análise de `IMPRIME_CHAR`, `SPRITES_PARA_VRAM`, `SOM_TICK`, `COPY_PARAMS` e da fronteira BIOS `EXTROM`. Os contratos são verificados por âncoras ordenadas no assembly original, com ressalvas explícitas para semânticas ainda desconhecidas. Consulte `docs/BN-15-functional-contracts.md` e `reports/functional_contracts_bn15_summary.md`.

Para regenerar os relatórios:

```bash
python tools/functional_contracts_bn15.py
python -m pytest -q
```

A BN-15 não é emulador Z80. Não houve montagem VASM nem execução no WinUAE.

## BN-16 — especificação inicial dos subsistemas nativos

A BN-16 transforma as descobertas BN14/BN15 em modelos de referência executáveis para texto, sprites e áudio. O relatório `reports/native_subsystems_bn16.json` registra a auditoria das âncoras e as ressalvas. A documentação detalhada está em `docs/BN-16-native-subsystems.md`.

Principais resultados:

- Texto: formaliza a transformação do caractere codificado e o cálculo `CGTABL + caractere*8`; os bytes exatos da fonte BIOS ainda precisam ser recuperados.
- Sprites: o modelo inicial BN16 foi corrigido pela BN17 para 22×4 + 8×4 = 120 bytes transmitidos; a shadow table permanece com 128 bytes.
- Sprites: registra uma divergência ainda não resolvida entre o escritor `SPRITE_DEF` (passo de 2 bytes, três bytes escritos), o leitor `SPRITES_PARA_VRAM` (strides 4 e 5) e o comentário `4n`. Não definir uma estrutura nativa até rastrear os escritores/leitores e os índices.
- Áudio: implementa modelos de `SOM_TOCA`/`SOM_TICK`, incluindo prioridade, wrap de 8/16 bits, duração zero e sequência de escritas PSG.
- 100 testes Python aprovados na suíte completa.

Para regenerar o relatório e executar os testes:

```bash
python tools/native_subsystems_bn16.py
python -m pytest -q
```

A validação é estática e usa modelos de referência Python; não executa Z80, VDP ou PSG. Não houve montagem VASM nem execução no WinUAE.

## BN-17 — recuperação do layout real da tabela de sprites

A BN-17 resolve a divergência aparente registrada na BN-16. `RT_SHL` desloca pelo número de bits indicado na pilha; `SPRITE_DEF` fornece 2, logo calcula `index * 4`, não `index * 2`. A rotina grava Y, X e padrão nos três primeiros bytes do registro de quatro bytes. As 18 chamadas estáticas encontradas usam índices 0–17.

A BN-17 também reconta o commit para VRAM considerando que `OUTI` e `DJNZ` decrementam B, mas somente `OUTI` emite um byte. O primeiro laço envia 22×4=88 bytes; o segundo envia 8×4=32 bytes. Total: 30 registros/120 bytes. Os oito bytes restantes da tabela de 128 bytes não são transmitidos por `SPRITES_PARA_VRAM`.

Arquivos novos: `tools/sprite_layout_bn17.py`, `reports/sprite_layout_bn17.json`, `reports/sprite_layout_bn17_summary.md`, `docs/BN-17-sprite-layout.md` e `tests/test_sprite_layout_bn17.py`. O modelo BN16 `sprite_commit()` também foi corrigido para emitir 120 bytes.

Reproduzir:

```bash
python tools/sprite_layout_bn17.py
python -m pytest -q
```

A etapa é análise estática com testes Python; não executa Z80/VDP, não monta VASM e não executa no WinUAE.

## BN-18 — inventário dos slots e atualização dinâmica de sprites

A BN-18 aprofunda a estrutura recuperada na BN-17 e separa os **slots da tabela de atributos** dos **índices dos padrões gráficos** usados por `SPRITE_COR`.

- Mapeia os 32 slots em grupos: raquetes 0–7, placar 8–15, bola 16–17, rastro 18–21, slots 22–27 sem escritores explícitos encontrados, explosão 28–29 e slots 30–31 fora do commit.
- Recupera as fórmulas de posição e padrão das raquetes, incluindo as duas camadas sobrepostas.
- Documenta a animação da bola, o anel de quatro registros do rastro e a progressão da explosão.
- Identifica que `SPRITE_COR` recebe cor e índice de padrão; escreve 16 bytes em `0xF800 + 16*n`. Não é um índice de slot OAM.
- Analisa 43 escritas simbólicas diretas, 7 referências de leitura, 18 chamadas estáticas de `SPRITE_DEF` e 32 chamadas de `SPRITE_COR`.
- Acrescenta modelos Python de posições das raquetes, atualização do rastro e animações da bola/explosão.
- 114 testes Python aprovados na suíte completa.

Arquivos BN-18: `tools/sprite_runtime_bn18.py`, `reports/sprite_runtime_bn18.json`, `reports/sprite_runtime_bn18_summary.md`, `docs/BN-18-sprite-runtime.md` e `tests/test_sprite_runtime_bn18.py`.

Reproduzir:

```bash
python tools/sprite_runtime_bn18.py
python -m pytest -q
```

A análise continua estática e baseada no assembly anotado. Os modelos Python não executam Z80 nem emulam o VDP. Não houve montagem VASM nem execução no WinUAE.

## BN-19 — gerenciador de sprites AGA nativo

A BN-19 fixa a implementação no alvo escolhido: **68020 a 14 MHz, AGA, 2 MB Chip RAM e 4 MB Fast RAM opcionais**. OCS/ECS não fazem parte do escopo.

A etapa cria o primeiro gerenciador lógico de 32 slots, importa os 30 registros efetivamente enviados pelo jogo original, aplica o scroll somente aos slots 0–21 e deixa a visibilidade explícita. Implementa uma política inicial de alocação dos oito canais físicos AGA, com os demais objetos visíveis direcionados a uma lista ordenada de candidatos ao Blitter. Também adiciona um encoder 16×16 2bpp para o formato clássico de sprite Amiga (72 bytes) e uma rotina Assembly 68020 para atualizar os oito pares de ponteiros SPRxPTH/L.

A política de alocação ainda é uma baseline por quadro: não há multiplexação vertical via Copper, compositor Blitter, sprites anexados 4bpp, conversão final dos padrões MSX ou paleta AGA definida. Ver `docs/BN-19-aga-sprite-manager.md`.

- 5/5 grupos de âncoras do assembly original verificados.
- 128 testes Python aprovados.
- `gcc -fsyntax-only` passou para o módulo C no host.
- Assembly VASM e execução WinUAE ainda não realizados.


## BN-20 — recuperação de padrões e sprites AGA de 32 pixels

A BN-20 incorpora `BREAK.VD1` e `BREAK.VD2`, reconstrói a página SCREEN 8 e extrai as 64 máscaras 16×16 da região `0xC000–0xC7FF`. Também recupera as 32 chamadas a `SPRITE_COR`, incluindo as duas variantes de cor das raquetes controladas por `JOGADOR_VEZ`.

O novo caminho AGA usa fetch global de 32 pixels (`FMODE.SPR_FMODE = 01`) e pares attached de quatro bitplanes. As composições exportadas são: duas raquetes 32×16, bola 32×16, explosão 32×16 com deslocamento traseiro (+1,+1) preservado e quatro canvases de rastro para o futuro BOB/Blitter. O placar permanece separado por usar glifos dinâmicos e cores por linha.

O codificador `bn_sprite_aga32_bn20.c` gera os dois streams DMA por par, com 144 bytes por canal para altura 16, cabeçalhos POS/CTL e alinhamento de 4 bytes. A seleção final do banco AGA permanece configurável. A BN20 também corrige o bit VSTOP[8] do cabeçalho clássico, que antes colidia com ATTACH.

Arquivos: `tools/aga_sprite_assets_bn20.py`, `src/aga/bn_sprite_assets_bn20.c/.h`, `src/aga/bn_sprite_aga32_bn20.c/.h`, `assets/`, `reports/aga_sprite_assets_bn20.json` e `docs/BN-20-aga-sprite-assets.md`.

Reproduzir: `python tools/aga_sprite_assets_bn20.py` e `python -m pytest -q`.

A validação BN20 inclui 144 testes Python aprovados, compilação GCC host com `-Wall -Wextra -Werror` e harness C executável para o formato DMA; não houve montagem VASM nem execução WinUAE. O alvo continua exclusivamente 68020 14 MHz + AGA + 2 MB Chip RAM, com 4 MB Fast RAM opcionais.

## BN-21 — runtime AGA de quatro pares anexados

A BN-21 acrescenta `src/aga/bn_sprite_runtime_bn21.c/.h`: quatro pares anexados AGA de 32 pixels para raquetes, bola e explosão. O runtime prepara os fluxos DMA, atualiza os cabeçalhos POS/CTL, publica os oito ponteiros SPR0–SPR7 e oculta objetos usando um fluxo vazio compartilhado. As cores das raquetes acompanham `JOGADOR_VEZ` conforme os dados extraídos do executável MSX original. Uma fila fixa de até quatro pedidos de BOB recebe os rastros, sem ainda executar o Blitter.

A reserva mínima é 1.168 bytes de Chip RAM para os oito fluxos de 144 bytes e o fluxo vazio de 16 bytes; o scratch de composição de 512 bytes pode ficar em Fast RAM. O runtime não programa DMA/Copper nem sincroniza VBlank: essas tarefas permanecem com a camada de vídeo. Ver `docs/BN-21-aga-attached-runtime.md`.

- 145 testes Python aprovados, incluindo compilação GCC host com `-Wall -Wextra -Werror` e execução do harness C BN21.
- Não houve montagem VASM nem execução no WinUAE; nenhum executável Amiga foi produzido.

## BN-22 — compositor de BOBs Blitter para os rastros

A BN-22 transforma a fila BN-21 dos slots MSX 18–21 em uma lista ordenada de jobs para um bitmap AGA planar de quatro planos. O compositor gera save-under, restauração e cookie-cut com máscara, incluindo pré-deslocamento horizontal para objetos em posições não alinhadas a 16 pixels. Rastro inalterado não gera trabalho; rastros movidos são restaurados antes de qualquer nova captura de fundo. Retângulos sobrepostos são rejeitados para preservar a integridade do save-under.

Arquivos: `src/aga/bn_trail_blitter_bn22.c/.h`, `docs/BN-22-trail-blitter-compositor.md` e `tests/test_trail_blitter_bn22.py`.

A BN-22 gera descritores Blitter, mas ainda não escreve registradores de hardware nem espera a conclusão DMA; o dispatcher AGA será integrado à camada de vídeo. O teste host compila com `-std=c99 -Wall -Wextra -Werror` e verifica minterms, ponteiros, modulos, alinhamento, movimento, remoção e sobreposição. A suíte completa contém 146 testes aprovados. Não houve montagem VASM nem execução WinUAE.

## BN-23 — dispatcher físico do Blitter AGA

A BN-23 acrescenta `src/aga/bn_blitter_bn23.s` e `src/aga/bn_blitter_jobs_bn23.c`, um dispatcher síncrono que executa os jobs BN-22 em ordem, espera `BBUSY`, programa os registradores do Blitter e escreve `BLTSIZE` por último. Corrige também a ordem dos operandos cookie-cut para `D=(A&B)|(~A&C)`, com A=máscara, B=imagem e C=tela.

A memória DMA agora é separada do staging de CPU: `mask_dma` e `image_dma[]` devem ser buffers Chip RAM fornecidos pelo chamador. A tela e save-under também permanecem em Chip RAM. O dispatcher só executa em m68k; no host retorna `-127`. A documentação e o roteiro de primeiro teste estão em `docs/BN-23-aga-blitter-dispatcher.md`.

A validação host executou 146 testes Python e compilou/executou o harness C com GCC. Isso não monta o assembly nem valida registradores AGA; VASM e WinUAE ainda são necessários para a prova final.

## BN-24 — teste físico independente do Blitter AGA

A BN-24 acrescenta `tests/amiga_bn24/BN24_BlitterTest.c`, um executável CLI independente do jogo. Ele aloca operandos em Chip RAM e testa no hardware/emulador uma cópia A->D e o minterm cookie-cut `D=(A&B)|(~A&C)`, conferindo os resultados por leitura da memória. Inclui `BUILD.BAT` para VBCC `+aos68k` e instruções de execução.

Escopo deliberadamente limitado: esta prova verifica registradores e minterms básicos do Blitter; ainda não integra o dispatcher BN23, o compositor BN22, o save-under, o sincronismo de tela ou os sprites BN21. O ambiente atual não possui VBCC/VASM nem WinUAE, portanto a compilação e execução no alvo permanecem pendentes. Consulte `tests/amiga_bn24/README.md`.


## BN25 — teste visual com arte original

A pasta `tests/amiga_bn25` contém um teste independente que abre uma tela Intuition 320×256 em 16 cores, exibe a tela de título original do Breaker e movimenta um BOB diagnóstico de 16×16 com restauração do fundo via Blitter. A imagem original foi convertida de 512×424 (escala 2×) para 256×212 em quatro bitplanes. Consulte `tests/amiga_bn25/README.md`. O BOB circular é apenas um padrão de diagnóstico; não é apresentado como sprite original do jogo.


## BN31 — integração inicial do núcleo de jogo

Veja `docs/BN-31-game-core-integration.md` e `src/game/`. O núcleo C usa o mapa de colisão extraído dos dados originais e preserva coordenadas/velocidades 8.8.

## BN33 — física vertical, perda de bola e modo elevador

A BN33 amplia o núcleo lógico com as rotinas originais `VERIFICA_CELULA`, `BOLA_PERDIDA` e os limites verticais de `FISICA_BOLA`. O modo elevador é ativado pela célula `#ED` e desativado por `#FD`; enquanto ativo, a bola permanece parada e o núcleo sinaliza `scroll_requested` para a camada de vídeo. A bola perde uma vida ao alcançar o limite inferior `#C4` em movimento descendente; a rotina inverte Y e X e encerra a partida quando as vidas chegam a zero. O limite superior `#08` também é tratado e o limiar `#28` gera uma solicitação de scroll.

Consulte `docs/BN-33-original-physics.md`. Testes host: `tests/host/test_bn33_physics.sh` e `tests/host/test_bn31_core.c`, ambos compilados com GCC C99, `-Wall -Wextra -Werror`. O scroll visual, o laço `LOGICA_QUADRO` completo e a atualização AGA ainda não estão integrados. Sem compilação VBCC/VASM ou teste WinUAE nesta revisão.

## BN34 — remoção diferida de tijolos e pontuação

A BN34 traduz a separação original entre `ATINGE_TIJOLO` (marca as quatro células vazias e ativa `APAGAR_TIJOLO`) e `LOGICA_QUADRO` (apaga as duas metades visuais, limpa a pendência e só então incrementa `PONTOS`). O núcleo mantém `TIJOLO_X`, `TIJOLO_Y` e `TIJOLO_TIPO` para a futura camada de renderização e expõe `bn_game_commit_brick_erase()` como confirmação após o apagamento AGA. Isso evita pontuar no impacto ou contar duas vezes enquanto a remoção anterior ainda está pendente.

Consulte `docs/BN-34-deferred-brick-erase.md`. Testes host BN34, BN33 e BN32 passam com GCC C99 e `-Wall -Wextra -Werror`. A confirmação DMA/Blitter real ainda não está conectada; não houve compilação VBCC/VASM nem execução WinUAE.

## BN35 — Two-player score switching

BN35 adds the original `LOGICA_QUADRO` score threshold behavior: in two-player
mode, paddle ownership and controller assignment toggle when the internal
score reaches `PROX_TROCA`, then the threshold advances by 100 points. See
`docs/BN-35-player-switch.md` and `BN35-CHANGELOG.md`. The Amiga input adapter
still needs to apply the `controller_swap` state to physical controller input.

## BN36 — Vertical scroll state machine

BN36 adds the original 16-step vertical-scroll state machine (`INICIA_SCROLL` / `SCROLL_PASSO`) to the native game core. The renderer must prepare the entering row before calling `bn_game_set_scroll_allowed(..., 1)`; the core deliberately does not pretend that the AGA bitplanes or Copper have already scrolled. See `BN36-CHANGELOG.md` and `tests/host/test_bn36_scroll.c`.

## BN37 — AGA scroll adapter

BN37 introduces `src/aga/bn_scroll_aga37.*`, a read-only display contract for the BN36 16-step scroll state. It exposes the fine vertical phase, remaining steps, entering logical line and elevator state. It intentionally does not pretend that AGA hardware scrolling is already active: vertical movement still requires the Copper/bitplane backend and the original map-row renderer. See `docs/BN-37-aga-scroll-adapter.md` and `tests/host/test_bn37_scroll_adapter.c`.

## BN38 — Six-plane planar ring buffer

BN38 adds the CPU-side circular row store consumed by a future AGA display backend. It manages six independent planar buffers, maps visible rows through a wrapped origin, and synchronizes that origin with the native 8-bit scroll counter. It requires at least 272 rows per plane. It does not yet program Copper, bitplane pointers or DMA, and entering rows must be rendered by the caller before presentation. See `docs/BN-38-planar-ring-scroll.md` and `tests/host/test_bn38_scroll_ring.c`.

# BN-39 — Original SCREEN 8 Line Renderer

BN-39 adds `src/aga/bn_line_renderer_bn39.c/.h`. It reconstructs the original
MSX2 64 KiB SCREEN 8 page from the interleaved VD1/VD2 payloads, derives the
AGA RGB12 palette from the original tile patterns, expands a four-block map
record into a 256-pixel scanline, and packs that line into the six-plane BN-38
circular buffer centered in a 320-pixel display row. This is CPU-side line
rendering only: Copper, DMA, beam synchronization, and full scrolling-frame
integration remain future work. Run `tests/host/test_bn39_line_renderer.sh`
for its GCC C99 regression test.

## BN40 — Original-map planar scroll pipeline

BN40 connects the BN39 SCREEN 8 line renderer to the BN38 planar ring. It
initializes the 256-line viewport from a caller-provided original source line,
then consumes each completed one-pixel `SCROLL_PASSO` by advancing the ring and
rendering the newly exposed bottom row. BN38 phase synchronization now handles
the original decrementing 8-bit `SCROLL_Y` counter as well as incrementing
adapters. This remains CPU-side preparation: AGA Copper/bitplane register
programming, DMA and beam synchronization are not implemented. See
`docs/BN-40-scroll-pipeline.md` and run
`tests/host/test_bn40_scroll_pipeline.sh`.

## BN41 — Original gameplay renderer + scroll smoke test

BN41 adds `tests/amiga_bn41/BUILD.BAT` and `BN41_OriginalGameplayScrollTest.c`. It embeds the original `BREAK.VD1`/`BREAK.VD2` payloads, reconstructs the original SCREEN 8 page, renders the initial gameplay viewport through BN39/BN40 into six Chip-RAM ring planes, and displays sixteen one-pixel scroll steps on a 320x256x6 AGA screen. Build with VBCC `+aos68k` from `tests/amiga_bn41`. This is a visual renderer/scroll smoke test, not yet the complete playable game; controls, physics, sprite runtime, sound and Copper/DMA scrolling remain to be integrated.


## BN42 — VBCC C89 compatibility correction

Corrected the declaration-order error in `bn_line_renderer_bn39.c` reported by the first BN41 VBCC build. See `BN42-CHANGELOG.md`. The `stdint.h` 64-bit typedef diagnostics remain warnings only.

## BN43 — VBCC modulo-runtime fix

BN43 removes the `% rows` operations from the BN38 planar ring. VBCC had
emitted an unresolved `__lmods` runtime reference during BN41 linking. Since
ring dimensions and screen coordinates are bounded (`rows >= 272`, scroll
step <= 16, screen Y < 256), conditional subtraction implements the same
wraparound without division/modulo helpers. Re-run `tests/amiga_bn41/BUILD.BAT`
on the target VBCC installation; host regressions passing does not substitute
for a target link or WinUAE run.

## BN44 — Live gameplay-core integration

BN44 adds the first Amiga-side integration test that runs the original native game core (`bn_game_init`, `bn_game_step`, `bn_game_logic_frame`) over the authentic first-level gameplay viewport. The test uses joystick port 2 to move the lower paddle and draws the ball/paddle as six-plane software overlays. It is a live integration milestone, not a finished game: original DMA sprites, visible brick erase, and in-game scrolling remain to be connected. See `tests/amiga_bn44/README.md`.


## BN45 — VBCC unsigned modulo fix

Removed the remaining unsigned modulo operation from `bn_game_step()` that caused VBCC to emit unresolved `__lmodu`. The six-frame ball animation now uses increment-and-wrap logic. See `BN45-CHANGELOG.md`.

## BN46 — WinUAE Live Gameplay Stabilization

BN46 addresses issues visible in the user's successful BN44 WinUAE run: the
lower paddle is now rendered and follows player-one horizontal input in
one-player mode; lost-ball state persists until the frontend serves again; and
paddles remain controllable during the serve wait. See `BN46-CHANGELOG.md` and
`tests/amiga_bn46/`.

## BN47 — Joystick Direction Decode Fix

BN47 corrects the Amiga `JOY1DAT` quadrature decoding used by the BN46
frontend. See `BN47-CHANGELOG.md` and `tests/amiga_bn47/README.md`.
Run `tests/host/test_bn47_joystick_decode.sh` for the host-side decoder test.
Build the Amiga test with `tests/amiga_bn47/BUILD.BAT`.

## BN48 — Vertical Gameplay Progression

BN48 connects the physics scroll request to the 16-step `SCROLL_PASSO` state
and the BN40 original-map scanline pipeline. See `BN48-CHANGELOG.md` and
`tests/amiga_bn48/` for the WinUAE build target. The Amiga build has not yet been
validated with VBCC/WinUAE; host regression tests pass.

## BN48.1 build correction

If using the BN48.1 package, the Amiga build script no longer lists a nonexistent `bn_joystick_decode_bn47.c` file. The BN47 joystick decoder is header-only and is compiled through `bn_joystick_decode_bn47.h`, included by the BN48 test source. No gameplay logic changed in this correction. See `BN48.1-CHANGELOG.md`.
