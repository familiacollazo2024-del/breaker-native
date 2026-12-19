# BN19 — gerenciador lógico de sprites para Amiga AGA

## Alvo fixo

- Motorola 68020 a 14 MHz.
- Chipset AGA exclusivamente; OCS/ECS fora do escopo.
- 2 MB Chip RAM obrigatórios; 4 MB Fast RAM opcionais.
- Não há requisito de Fast RAM para o funcionamento.

## Estrutura

- 32 slots lógicos preservados; slots 0–29 importáveis da tabela original.
- 4 bytes por registro de origem: Y, X, padrão e reservado.
- A importação aplica `SCROLL_Y` somente aos slots 0–21, conforme o fonte Z80.
- Não reproduz a correção MSX `D8 -> D7`: AGA não usa o marcador de fim de lista do VDP.
- Slots 30–31 permanecem reservados e não são importados.
- Visibilidade é explícita; Y fora de uma faixa presumida não esconde automaticamente o objeto.

## Alocação AGA inicial

- Até oito objetos visíveis com dados de sprite em Chip RAM podem ocupar canais físicos.
- A alocação percorre slots em ordem crescente para preservar a ordem de prioridade original como baseline.
- Objetos forçados para software, sem imagem AGA, ou além dos oito canais entram na lista ordenada de candidatos ao Blitter.
- Canais não utilizados recebem o endereço de um sprite vazio válido em Chip RAM; ponteiro zero não é presumido seguro.
- O fallback Blitter é uma lista de candidatos; o compositor Blitter ainda não foi implementado.

## Formato de sprite

- Fonte lógica: 16×16 pixels, índices de paleta 0–3.
- Codificação: dois planos de 16 bits por linha, bit 15 à esquerda.
- Buffer clássico: POS + CTL + 16 linhas (dois words) + terminador: 72 bytes.
- A função de cabeçalho recebe coordenadas do beam Amiga, não coordenadas do jogo.
- Conversão de cores AGA, sprites anexados de 4bpp, viewport e sincronização de DMA permanecem para etapas posteriores.

## Auditoria do original

Âncoras verificadas: **5/5**.
A tabela de origem tem 128 bytes; o commit original transfere 120 bytes (30 registros). Os oito bytes finais não são enviados.

## Arquivos BN19

- `src/core/bn_sprite_manager.h` — estruturas e ABI do gerenciador.
- `src/core/bn_sprite_manager.c` — importação, visibilidade, alocação de canais e lista Blitter.
- `src/aga/bn_sprite_aga.s` — escrita dos oito ponteiros de sprite AGA em registradores custom.
- `tools/sprite_manager_bn19.py` — modelo Python e auditoria do fonte.
- `reports/sprite_manager_bn19.json` — resultados estruturados.
- `tests/test_sprite_manager_bn19.py` — testes do modelo.

## Validação e limites

- Testes Python validam importação, scroll, alocação, formato 2bpp e campos POS/CTL.
- `gcc -fsyntax-only` valida apenas a sintaxe C no host, não a ABI do compilador Amiga.
- O Assembly 68020 não foi montado com VASM.
- Não houve execução no WinUAE nem teste em hardware real.
- Não há ainda Copper list, DMA enable/disable, Blitter compositor ou assets gráficos convertidos.
