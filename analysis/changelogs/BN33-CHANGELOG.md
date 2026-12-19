# Breaker Native BN33

Continuação do núcleo lógico BN32 com tradução adicional de rotinas físicas do disassembly original.

- `VERIFICA_CELULA`: suporte ao estado `MODO_ELEVADOR` acionado por `#ED` e liberado por `#FD`.
- `FISICA_BOLA`: preserva a ordem de verificação de raquetes, célula atual, vizinhos horizontal/vertical e atualização final da posição.
- `BOLA_PERDIDA`: decremento de vida e inversões Y/X na ordem original.
- Limites verticais: limiar de scroll `#28`, limite superior `#08` e perda no limite inferior `#C4`.
- Novos campos `mode_elevator` e `scroll_requested` em `BN_GameState`.

Validação: `tests/host/test_bn33_physics.sh` e o teste host BN32 anterior passaram com GCC C99 `-Wall -Wextra -Werror`. ZIP validado. Não compilado com VBCC/VASM e não testado no WinUAE.
