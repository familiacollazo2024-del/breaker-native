# BN-19 — gerenciador lógico de sprites para Amiga AGA

## Alvo de hardware fixado

- Motorola 68020 a 14 MHz.
- Chipset AGA; OCS/ECS não são alvos de compatibilidade.
- 2 MB de Chip RAM obrigatórios.
- 4 MB de Fast RAM opcionais; o jogo deve funcionar sem Fast RAM.

A resolução, o modo de bitplanes, a janela de exibição e a paleta final ainda não foram congelados. A BN-19 não assume coordenadas de tela Amiga a partir das coordenadas MSX.

## O que vem do Breaker original

A tabela de atributos MSX tem 128 bytes, divididos em 32 registros de quatro bytes: Y, X, padrão e quarto byte reservado. `SPRITES_PARA_VRAM` transmite somente os slots 0–29 (120 bytes). O primeiro grupo, slots 0–21, recebe `SCROLL_Y`; slots 22–29 são copiados sem esse ajuste. Os slots 30–31 não entram no commit original.

O workaround `D8 -> D7` pertence ao protocolo da lista de sprites do VDP/MSX. O importador nativo não o replica: no AGA, a visibilidade será explícita e não será inferida de um marcador do VDP.

A BN-18 identificou grupos funcionais de slots, mas os slots 22–27 não têm escritores explícitos identificados na varredura estática. Por isso, o importador os preserva como registros 22–27, mas não os torna visíveis automaticamente.

## Estruturas implementadas

`BN_SpriteManager` mantém 32 slots lógicos. Cada slot guarda coordenadas lógicas, índice de padrão, byte reservado, flags e endereço de dados gráficos em Chip RAM. O endereço é um valor de 32 bits porque a rotina de DMA precisa receber um endereço Amiga válido; o código não tenta validar se o endereço realmente pertence à Chip RAM.

A importação da shadow table:

1. Lê 30 registros de quatro bytes.
2. Aplica `SCROLL_Y` apenas aos slots 0–21.
3. Preserva o quarto byte de cada registro.
4. Mantém a visibilidade como decisão explícita do game state.
5. Deixa os slots 30–31 inativos.

## Alocação inicial dos oito canais AGA

A primeira política é intencionalmente simples e determinística:

- percorre slots visíveis em ordem crescente;
- os primeiros oito que tenham imagem AGA em Chip RAM e não estejam forçados para software recebem canais físicos;
- objetos restantes entram na lista ordenada de candidatos ao Blitter;
- canais sem objeto recebem o endereço de um sprite vazio válido em Chip RAM.

A ordem crescente dos slots é uma baseline para preservar a ordem de prioridade original. Ainda não é uma prova de paridade visual entre o VDP e o AGA. A composição de objetos de hardware e Blitter precisa manter uma política comum de z-order, a ser especificada numa etapa posterior.

Esta alocação é por quadro, não um escalonador por linha de varredura. Reuso dinâmico de canais com Copper, sprites anexados AGA e multiplexação vertical não estão implementados.

## Formato gráfico implementado

O encoder recebe 256 índices de pixel (16×16), cada um entre 0 e 3, e gera dois planos de 16 bits por linha. O pixel mais à esquerda ocupa o bit 15. O stream clássico contém:

- POS: 1 word;
- CTL: 1 word;
- 16 linhas × 2 words: 64 bytes;
- terminador: 2 words zero.

Total: 72 bytes. O buffer final deve residir em Chip RAM antes de ser apontado pelos registradores de sprite. A função de cabeçalho recebe coordenadas de beam de 9 bits; não recebe coordenadas lógicas do jogo.

A codificação atual é 2bpp (quatro índices de cor). A seleção da paleta AGA, sprites anexados para 4bpp, conversão dos padrões MSX para os assets nativos e ajuste de viewport permanecem pendentes.

## Rotina de registradores

`src/aga/bn_sprite_aga.s` exporta `bn_aga_write_sprite_pointers` com ABI customizada:

- A0 aponta para oito endereços de 32 bits;
- A1 aponta para a base dos registradores custom (`$DFF000`);
- escreve os pares SPRxPTH/L de `$DFF120` a `$DFF15E`;
- clobbers D0, D1, D7, A0 e A1.

O chamador deve sincronizar a atualização com uma janela segura de vídeo. A rotina não espera VBlank, não habilita DMA, não cria Copper lists e não valida Chip RAM. Os oito ponteiros devem ser válidos, inclusive os canais não utilizados.

## Arquivos

- `src/core/bn_sprite_manager.h`
- `src/core/bn_sprite_manager.c`
- `src/aga/bn_sprite_aga.s`
- `tools/sprite_manager_bn19.py`
- `reports/sprite_manager_bn19.json`
- `reports/sprite_manager_bn19_summary.md`
- `tests/test_sprite_manager_bn19.py`

## Validação

- 5/5 grupos de âncoras estáticas do `reference/break_prg.asm` verificados.
- Suíte Python completa: 128 testes aprovados.
- `gcc -std=c99 -Wall -Wextra -Werror -fsyntax-only` passou para `bn_sprite_manager.c` no host.
- O teste GCC valida somente a sintaxe C genérica; não valida o compilador/ABI Amiga.
- O Assembly 68020 não foi montado com VASM.
- Não houve execução no WinUAE nem em hardware real.

## Próximas dependências

1. Recuperar/converter os bitmaps dos padrões MSX e as cores de `SPRITE_COR`.
2. Definir o mapeamento de coordenadas lógicas para a janela AGA escolhida.
3. Implementar o backend de Blitter e sincronização de DMA/Copper.
4. Validar z-order quando hardware sprites e Blitter coexistirem.
5. Medir custo de CPU/Chip RAM no 68020 a 14 MHz com 2 MB Chip RAM.


## Superseded AGA data path (BN-20)

The 16×16, 72-byte sprite stream described above remains as a legacy encoder/reference. The target rendering path is now the AGA 32-pixel global fetch mode with attached pairs, generated by `src/aga/bn_sprite_aga32_bn20.c` and `src/aga/bn_sprite_assets_bn20.c`. The 32px format and source asset conversion are documented in `docs/BN-20-aga-sprite-assets.md`.
