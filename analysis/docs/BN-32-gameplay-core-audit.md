# BN32 — auditoria do núcleo lógico e segunda raquete

## Objetivo

Corrigir divergências encontradas ao comparar o núcleo C BN31 com as instruções Z80 reais em `reference/break_prg.asm`. Esta revisão não afirma que o jogo completo já esteja integrado.

## Correções feitas

- `MOVE_RAQUETES` (9AA7) movimenta separadamente `RAQ2_X` e `RAQ1_X`; ambos usam limites inclusivos `#16..#E6`.
- `RAQ1_Y=#DC` é sentinela de raquete escondida: a rotina original não atualiza sua coordenada Y nesse estado.
- `FISICA_BOLA` testa a raquete superior (se visível) e a inferior em `Y=#B6`; a inferior usa `RAQ2_X` e `RAQ2_DX`, não a posição da primeira.
- `BOLA_INVERTE_X/Y` escolhe a velocidade oposta `±#0200` conforme o sinal do byte inteiro. BN31 estava mantendo o sentido; corrigido.
- `VX_DIREITA`, `VX_ESQUERDA`, `VY_BAIXO` e `VY_CIMA` foram transcritas com seus valores `±#0100/±#0300`.
- Foram removidas condições de colisão retangulares e perda de bola que não estavam demonstradas no trecho de `FISICA_BOLA` usado pelo BN31. O original depende da consulta à VRAM e da rotina `BOLA_PERDIDA`; isso precisa ser integrado com o estado completo da fase antes de ser simulado.

## API de entrada

`BN_GameInput` agora contém `dx/dy` para a raquete 1 e `dx2` para a raquete 2. A origem dos controles (teclado/joystick) ainda será ligada ao runtime Amiga.

## Testes

`sh tests/host/test_bn31_core.sh` compila com `-std=c99 -Wall -Wextra -Werror` e verifica as duas raquetes, limites, sentinela `#DC` e proteção do acesso ao mapa. Resultado esperado: `BN32_CORE_AUDIT_TEST: PASS`.

## Pendências explícitas

- Traduzir integralmente o laço `LOGICA_QUADRO`/`JOGO_LACO`, incluindo a sequência real de `MOVE_RAQUETES`, `FISICA_BOLA`, `BOLA_PERDIDA`, `VERIFICA_CELULA`, `INICIA_SCROLL` e `MOSTRA_PLACAR`.
- Reproduzir a semântica de endereçamento VRAM/mapa em vez de tratar a janela 32×32 como um mapa completo.
- Implementar todos os blocos especiais e a rotina de pontuação/efeitos `TIJOLO_EFEITO`.
- Ligar o estado a `BN21`/AGA e ao ciclo de quadro Amiga; ainda não existe executável integrado nesta revisão.
