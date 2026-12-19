# BN35 — Two-player score threshold and paddle ownership

## Source correspondence

This increment translates the score-triggered ownership change in the original
`LOGICA_QUADRO` routine (`B606–B64E`): when `DOIS_JOGADORES` is nonzero and
`PONTOS >= PROX_TROCA`, it toggles `JOGADOR_VEZ`, exchanges the controller
assignments `CONTROLE_J1`/`CONTROLE_J2`, and advances `PROX_TROCA` by 100.

The native core now exposes `bn_game_set_two_players()` and
`bn_game_logic_frame()`. The latter is deliberately separate from
`bn_game_step()`: the original main loop calls `LOGICA_QUADRO` after the
interrupt-driven physics and rendering work. The caller should invoke it once
per logical game frame, after any renderer acknowledgement of deferred brick
erasure.

## State contract

- `two_players`: native equivalent of `DOIS_JOGADORES`.
- `player_turn`: native equivalent of `JOGADOR_VEZ` (0 or 1).
- `controller_swap`: records the original controller assignment exchange.
- `next_player_switch`: native equivalent of `PROX_TROCA`, counted in internal
  points (the displayed score appends a zero).

`controller_swap` is an ownership/configuration signal for the input adapter;
this increment does not read Amiga joystick hardware or change the existing
`BN_GameInput` interpretation. The AGA/input integration must apply this flag
when mapping physical controllers to the two paddles.

## Validation

Host tests cover disabled mode, the 100-point threshold, repeated thresholds,
large score advances (one switch per `LOGICA_QUADRO` call, as in the source),
and disabling two-player mode. This does not constitute VBCC/VASM or WinUAE
validation.
