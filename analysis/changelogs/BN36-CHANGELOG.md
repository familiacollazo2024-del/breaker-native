# BN36 — Vertical scroll state machine

## Source reference

Translated from the original `break_prg.asm` routines:
- `INICIA_SCROLL` at `9A82`: starts a 16-step scroll only when `PODE_ROLAR` is set and `SCROLL_CONTA` is zero.
- `SCROLL_PASSO` at `9E7C`: decrements the remaining count, clears `PODE_ROLAR` on completion, decrements `SCROLL_Y`, increments the integer part of `BOLA_Y` except in elevator mode, and decrements `MAPA_DESLOC_Y`.
- `TELA_INIT` at `A7F6`: resets map offset and scroll counter and initializes `SCROLL_Y` to `#FF`.

## Changes

- Added `scroll_allowed`, `scroll_y`, `scroll_count`, `map_offset_y`, and `scroll_steps_done` to `BN_GameState`.
- Added `bn_game_set_scroll_allowed()`, `bn_game_start_scroll()`, and `bn_game_scroll_step()`.
- Scroll requests remain separate from scroll activation. The AGA renderer must first prepare the entering map row and then enable `scroll_allowed`, matching the original `PODE_ROLAR` handshake.
- Each accepted scroll consists of exactly 16 one-pixel steps.
- `scroll_y` and `map_offset_y` use intentional unsigned 8-bit wraparound.
- Ball Y is advanced by one integer pixel per step except while `mode_elevator` is active.

## Validation

Host tests use GCC C99 with `-Wall -Wextra -Werror`:
- BN32 core audit: PASS
- BN33 original physics: PASS
- BN34 deferred brick erase: PASS
- BN35 player switch: PASS
- BN36 scroll state machine: PASS

ZIP integrity checked after packaging. No VBCC/VASM build or WinUAE execution was performed.

## Remaining integration

This revision implements the game-side scroll state only. It does not yet move AGA bitplanes, update Copper display-window registers, prepare entering rows, or connect the renderer's row-ready signal. `scroll_allowed` must not be enabled until that renderer work is complete. The original long map/ring-buffer addressing is also still pending.
