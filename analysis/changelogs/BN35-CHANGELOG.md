# Breaker Native BN35

- Added native state for `DOIS_JOGADORES`, `JOGADOR_VEZ`, controller ownership
  exchange, and `PROX_TROCA`.
- Added `bn_game_set_two_players()` and `bn_game_logic_frame()` based on
  original `LOGICA_QUADRO` B606–B64E.
- Kept score threshold processing separate from physics, matching the original
  main-loop call structure.
- Added host regression test for player changes at each 100-point threshold.

Validation: GCC C99 with `-Wall -Wextra -Werror`; no Amiga cross-build or
WinUAE execution performed.
