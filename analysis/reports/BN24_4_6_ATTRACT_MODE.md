# BN24.4.6 — Attract Mode (initial native implementation)

## Changes

- The title screen now observes its “WAIT FOR DEMONSTRATION” instruction:
  after 1,500 PAL frames (30 seconds), it enters an automatic demonstration.
- Keyboard input or controller fire during the title skips the idle interval and
  opens the existing options screen. ESC/close still quits.
- The demonstration uses the real native game core, scroll progression,
  brick-erasure renderer, scoreboard and frame pacing rather than a canned
  animation. It runs with two computer-controlled paddles: the upper paddle
  patrols horizontally and the lower paddle tracks the ball.
- A keyboard key or controller fire exits the demonstration into options;
  ESC/close quits. When the demo game ends, another demo stage is initialized.

## Known gaps (not claimed as a full original port)

- The original `TELA_PONTOS` presentation screen has not yet been ported.
- The original `DEMO_FASES` four-entry level rotation is not yet reproduced;
  the native demonstration currently starts from the native initial stage.
- The original upper-paddle patrol uses the source's exact threshold/direction
  logic; this implementation is a deterministic approximation.
- The original timer semantics and complete title → points → options/demo →
  title cycle still need a source-level parity pass.

## Validation

`sh tests/host/run_all.sh`: 35 passed, 0 failed. These are host tests and do
not compile Amiga-specific `src/amiga` code or validate AGA/WinUAE behavior.
A VBCC build and WinUAE test remain required.
