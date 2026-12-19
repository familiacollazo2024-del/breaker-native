# BN-20 — recuperação e conversão dos sprites para AGA

## Fontes originais

- BREAK.VD1: 32775 bytes; SHA-256 `bee3db34cc0e2d0072ee8a11b2f8af13ef7f8cc234e45fdafa707088291905e4`.
- BREAK.VD2: 32775 bytes; SHA-256 `427e6d68a605229e1d3484855bb81e938ffb4e80714b5021e4cd02634f689b78`.
- BREAK.PRG: 15112 bytes; SHA-256 `4e66c02fee54d9fb00e3254179d54c03681a2f417ad481a19d9e15b35d4f186e`.
- Padrões extraídos da página lógica SCREEN 8, intervalo `0xC000–0xC7FF`.
- 64 máscaras 16×16 recuperadas; 16 linhas de 16 bits por padrão.

## Conversão AGA

- AGA 32px sprite fetch: `FMODE.SPR_FMODE = 01` (bits 15–14).
- Cada canal fornece 2 bitplanes; um par attached produz 4bpp (15 cores + transparência).
- Cada canal 32px: 4 palavras por linha, cabeçalho/terminador de 4 palavras.
- Tamanho por canal: `16 + 8*altura` bytes; 144 bytes para 16 linhas e 152 para 17 linhas.
- Ponteiros de dados precisam estar alinhados a 4 bytes.
- Mapeamento de cores fonte: 13→1, 9→2, 14→3, 6→4, 10→5; pen 0 permanece transparente.

## Composição

- Cada raquete: quatro slots MSX (duas metades × frente/fundo) combinados em uma imagem 32×16.
- A troca de cores por `JOGADOR_VEZ` foi recuperada das 16 chamadas dinâmicas de `SPRITE_COR` e exportada como duas variantes de paleta.
- Bola: slots 16/17 combinados em 32×16, com seis quadros distintos.
- Explosão: slots 28/29 combinados em 32×16, preservando o deslocamento traseiro de +1,+1; os oito padrões têm coluna direita e linha inferior transparentes, portanto não há corte de pixels.
- Rastro: quatro máscaras individuais 32×16, prontas para o subsistema BOB/Blitter.
- Placar: mantido como caminho separado, pois os glifos são reescritos dinamicamente.

## Ressalvas

- A largura de 32 pixels em FMODE é global para todos os canais; os oito canais precisam usar o formato expandido.
- Este estágio gera dados e rotinas de composição, não inicializa ainda Copper/DMA nem agenda os canais por quadro.
- O código C foi verificado no host; a montagem VASM/68020 e a execução WinUAE continuam pendentes.
- Não há suporte OCS/ECS: o alvo permanece 68020 14 MHz + AGA + 2 MB Chip RAM; Fast RAM de 4 MB é opcional.

## Validação BN20

- 14 testes BN20 adicionados; suíte completa: **144 testes aprovados**.
- GCC host: `-std=c99 -Wall -Wextra -Werror` passou para os módulos C BN20 e o gerenciador legado.
- Harness C compilado e executado: conferiu bytes dos streams DMA, POS/CTL, ATTACH, FMODE, BPLCON4, alinhamento, limites e composição dos objetos.
- VASM/68020 e WinUAE ainda não executados.
