# BN41 — Original Gameplay Renderer + Scroll Smoke Test

## Goal

Deliver a user-buildable Amiga executable target that visually exercises the original gameplay map renderer and the BN38/BN39/BN40 planar scroll pipeline on the requested A1200/68020/AGA target.

## Added

- `tests/amiga_bn41/BN41_OriginalGameplayScrollTest.c`: Amiga custom-screen smoke test (320x256x6).
- Embedded original 32 KiB VD1 and VD2 payloads, with the 7-byte MSX BLOAD headers removed, in `bn41_vd1.inc` and `bn41_vd2.inc`.
- Runtime reconstruction of the original 64 KiB SCREEN 8 page.
- Palette extraction from original tile patterns and RGB12 installation into the AGA screen.
- Six 272-row Chip-RAM planar ring planes.
- Initial viewport render from source pixel line `#1F10` through BN40.
- Sixteen one-pixel scroll steps, copying each ring frame into the OS-managed screen bitmap for visible verification.
- `BUILD.BAT` using the project's VBCC `+aos68k` configuration.
- Host integration test that verifies the actual embedded original data, 59-color palette, initial viewport and 16 scroll steps.

## Validation

- BN31–BN40 host regression scripts: PASS.
- BN41 host integration test, GCC C99 with `-Wall -Wextra -Werror`: PASS.
- Amiga/VBCC build and WinUAE execution: NOT YET RUN in this environment (VBCC/WinUAE are not installed here).

## Scope boundary

BN41 is a visual renderer/scroll integration smoke test, not a complete playable Breaker game. It does not yet connect the game-core physics, paddle input, original sprite runtime, sound, or a Copper/bitplane-pointer DMA scroll backend. The visible scroll uses CPU row copies to the OS screen bitmap, deliberately favoring a simple, inspectable test path.
