# BN-22 — compositor de BOBs para os rastros MSX

## Objetivo e limite desta etapa

A BN-22 transforma os pedidos de rastro BN-21 em uma lista ordenada de operações Blitter para um bitmap AGA planar de quatro planos. O módulo prepara descritores de registradores e ponteiros; **não escreve diretamente nos registradores do Blitter**. O dispatcher de hardware, espera por conclusão e sincronização com o quadro ficam para a integração de vídeo posterior.

O alvo permanece 68020 a 14 MHz, AGA, 2 MB Chip RAM obrigatórios e 4 MB Fast RAM opcionais. OCS/ECS não fazem parte do projeto.

## Arquivos

- `src/aga/bn_trail_blitter_bn22.h`
- `src/aga/bn_trail_blitter_bn22.c`
- `tests/test_trail_blitter_bn22.py`

## Formato de tela e memória

`BN22_Screen` descreve quatro bitplanes separados, com linhas de `row_bytes` bytes. A largura deve ser múltipla de 16; cada plano e os buffers de save-under precisam estar em Chip RAM e alinhados em palavra. O runtime, a lista de jobs, as máscaras e as imagens temporárias podem ficar em Fast RAM.

Cada um dos quatro rastros tem quatro buffers de save-under, um por bitplane, com 64 bytes reservados por plano (16 linhas × até dois words). Para os quatro rastros, o save-under consome 1.024 bytes de Chip RAM. O runtime mantém máscara e quatro planos de imagem temporários por rastro (320 bytes por rastro), sem alocação dinâmica.

A composição usa a máscara do padrão MSX original e mapeia as cores originais 9 e 13 para os pens AGA recuperados na BN-20. O objeto mede 16×16. Se X é alinhado a 16 pixels, a operação usa um word por linha; caso contrário, usa dois words e a imagem é pré-deslocada em memória para não depender do barrel shifter do Blitter.

## Operações geradas

Para cada rastro novo ou movido, são geradas quatro cópias de save-under (uma por plano) e quatro operações cookie-cut. Para cada rastro removido ou movido, primeiro são geradas quatro restaurações. A ordem global do plano é:

1. Restaurar todos os rastros antigos que mudaram ou desapareceram.
2. Salvar o fundo nas posições novas.
3. Desenhar os novos BOBs com `D = (A & B) | (~A & C)` (`BLTCON0` com minterm `0xCA` e canais A/B/C/D ativos).

A cópia usa minterm `0xF0` com A e D ativos. `BLTSIZE` é 16 linhas por um ou dois words, conforme o alinhamento horizontal. Os modulos A/B/C/D são calculados por job a partir do stride real da tela e do stride de quatro bytes dos buffers temporários.

Para evitar que uma restauração apague outro BOB ou que o save-under capture um objeto já desenhado, a etapa rejeita retângulos sobrepostos. Não há clipping parcial: os retângulos precisam caber integralmente na tela. A política pode ser substituída por redraw de fundo ou composição em camadas numa etapa futura.

## API

- `bn22_init()` valida o bitmap e recebe os buffers de save-under.
- `bn22_plan_frame()` recebe os pedidos BN-21, valida slots 18–21, cores 9/13, limites, duplicatas e sobreposição, e gera a lista sequencial.
- `bn22_jobs()` expõe os descritores na ordem exata de execução.
- `bn22_commit_frame()` só deve ser chamado depois de todos os jobs terem terminado com sucesso; então confirma a nova posição lógica dos rastros.

Um rastro novo gera oito jobs; um rastro inalterado gera zero; um rastro removido gera quatro; um rastro movido gera doze (restauração, save-under e desenho). O máximo de 48 jobs cobre quatro rastros movidos no mesmo quadro.

## Validação

A suíte completa passou com **146 testes Python**. O teste BN-22 compila os módulos com GCC host em `-std=c99 -Wall -Wextra -Werror` e executa um harness que verifica os ponteiros, minterms, modulos, tamanho do Blitter, movimento, remoção, objetos inalterados, alinhamento horizontal, borda direita e rejeição de sobreposição.

Isso valida a geração dos descritores, não a execução física do Blitter. Não houve montagem VASM, escrita real em registradores AGA nem teste WinUAE nesta etapa. Nenhum executável Amiga foi produzido.
