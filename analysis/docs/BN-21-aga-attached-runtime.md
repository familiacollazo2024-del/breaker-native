# BN-21 — runtime de pares AGA anexados de 32 pixels

## Objetivo

A BN-21 liga o encoder de fluxos AGA de 32 pixels da BN-20 a um runtime de quatro objetos. Cada objeto ocupa um par de canais AGA anexados (canal par + canal ímpar):

| Par | Objeto lógico | Canais |
|---|---|---|
| 0 | Raquete esquerda | 0/1 |
| 1 | Raquete direita | 2/3 |
| 2 | Bola | 4/5 |
| 3 | Explosão | 6/7 |

Todos os canais usam o formato de 32 pixels da BN-20, pois a largura de fetch de sprites é global. O canal ímpar recebe ATTACH; o par não recebe.

## API adicionada

- `src/aga/bn_sprite_runtime_bn21.h`
- `src/aga/bn_sprite_runtime_bn21.c`

`bn21_runtime_init()` recebe quatro pares de buffers e um buffer vazio compartilhado. Os oito fluxos de sprite e o buffer vazio precisam estar alinhados a quatro bytes, ter capacidade suficiente e residir em Chip RAM no Amiga. O estado do runtime e o scratch de 512 bytes podem ficar em Fast RAM.

`bn21_build_frame()`:

1. Aplica a largura da raquete e a paleta correspondente a `JOGADOR_VEZ` usando a tabela extraída do programa original.
2. Compõe as duas raquetes, bola e explosão em um scratch 32×16.
3. Codifica cada objeto no respectivo par de fluxos DMA.
4. Escreve POS/CTL, incluindo ATTACH somente no canal ímpar.
5. Para objetos invisíveis, aponta ambos os canais para o fluxo vazio compartilhado.
6. Publica a tabela de oito endereços de 32 bits para `bn_aga_write_sprite_pointers()` somente quando o quadro foi construído sem erro.

As coordenadas recebidas são coordenadas de feixe (beam-space) de 9 bits, não coordenadas relativas à janela visível. A conversão de coordenadas do jogo para o feixe permanece responsabilidade da camada de vídeo, pois a viewport final ainda não foi definida.

A fila `bn21_trail_queue_*()` guarda até quatro pedidos de BOB para os rastros originais (slots 18–21). Ela não inicia o Blitter nem escreve registradores; o escalonador Blitter será uma etapa posterior.

## Memória

Com altura fixa de 16 linhas, cada canal usa 144 bytes. A alocação mínima de buffers DMA para os quatro pares é:

- 8 fluxos × 144 bytes = 1.152 bytes de Chip RAM;
- fluxo vazio compartilhado = 16 bytes de Chip RAM;
- total reservado para os fluxos = **1.168 bytes de Chip RAM**.

O scratch de composição é 32×16 = 512 bytes e pode ficar em Fast RAM. O runtime mantém oito ponteiros de 32 bits e quatro entradas de fila BOB; não exige alocação dinâmica.

A conta acima não inclui bitplanes, Copper lists, áudio, mapas, buffers de BOB ou alinhamento/fragmentação do alocador geral.

## Limites deliberados

- Não programa FMODE, BPLCON4, DMAEN ou Copper; esses registradores continuam sob responsabilidade do inicializador de vídeo.
- Não espera VBlank nem garante uma janela segura para alterar SPRxPT. O chamador deve sincronizar a escrita dos ponteiros.
- Não define viewport nem faz conversão de coordenadas do jogo.
- Não desenha os rastros; apenas mantém a fila de pedidos ao futuro compositor Blitter.
- Não implementa multiplexação vertical por Copper.
- Não inclui o placar: seus slots MSX 8–15 usam cores por linha, incluindo preto opaco, e permanecem fora deste runtime.

## Validação

A suíte Python completa compila os três módulos C relevantes com GCC no host (`-std=c99 -Wall -Wextra -Werror`) e executa um harness que verifica inicialização, publicação dos oito ponteiros, ocultação por fluxo vazio, ATTACH no canal ímpar, fila de quatro rastros e rejeição de coordenada fora do limite.

**145 testes aprovados.** Esta validação não equivale à montagem VASM nem à execução em WinUAE. Nenhum executável Amiga foi produzido nesta etapa.

## Alvo

68020 a 14 MHz, chipset AGA, 2 MB Chip RAM obrigatórios e 4 MB Fast RAM opcionais. OCS/ECS estão fora do escopo.
