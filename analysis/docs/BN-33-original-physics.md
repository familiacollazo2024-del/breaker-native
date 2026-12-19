# BN33 — integração dos limites físicos e do modo elevador

## Base no disassembly

Esta revisão amplia `src/game/bn_game_core.c` a partir das rotinas originais:

- `VERIFICA_CELULA` (`9BF2`): consulta a célula sob a bola e interpreta `#ED` como entrada no modo elevador e `#FD` como saída.
- `FISICA_BOLA` (`9C47`): não executa colisões com raquetes quando o modo elevador está ativo; verifica a raquete 1 (se `RAQ1_Y != #DC`) e a raquete 2 em `Y=#B6`; testa as células vizinhas nos sentidos de VX e VY.
- `BOLA_PERDIDA` (`9BCB`): decrementa uma vida se houver vidas restantes e inverte Y e X usando as rotinas originais.
- Limites verticais (`9D35–9D76`): solicita scroll quando a bola sobe acima de `#28`, inverte no limite superior `#08` e perde a bola ao descer até `#C4`.
- A posição 8.8 só é atualizada depois das verificações físicas, conforme `9D76–9D89`.

## Mudanças no código

`BN_GameState` agora contém `mode_elevator` e `scroll_requested`. O primeiro preserva o estado de `MODO_ELEVADOR`; o segundo é uma solicitação para a futura camada de vídeo executar o scroll. A camada de vídeo ainda não implementa `SCROLL_PASSO`/`DESENHA_LINHA`, portanto o mapa não rola nesta revisão.

A física de bola perdida decrementa vidas e marca `game_over` quando chega a zero, refletindo a saída do laço `JOGO_LACO` após a atualização do quadro. O campo `lost_ball` é um sinal de evento por quadro.

## Testes

`tests/host/test_bn33_physics.sh` compila com `-std=c99 -Wall -Wextra -Werror` e cobre: perda de bola com vidas restantes, última vida, inversão nos limites superiores, solicitação de scroll e entrada/saída do modo elevador.

O teste anterior `test_bn31_core.c` também continua passando.

## Limites desta revisão

- Não foram implementados ainda `SCROLL_PASSO`, `INICIA_SCROLL` completo, `LOGICA_QUADRO`, `APAGAR_TIJOLO`/atualização visual dos blocos, pontuação e efeitos especiais integralmente.
- `scroll_requested` apenas comunica a solicitação; não altera o bitmap nem o mapa de fase.
- O código continua sendo núcleo host-testável; não existe executável Amiga integrado nesta revisão.
- Não houve compilação VBCC/VASM nem execução no WinUAE.
