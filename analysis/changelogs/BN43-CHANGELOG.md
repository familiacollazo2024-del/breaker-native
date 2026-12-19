# BN43 — VBCC modulo-runtime fix

## Cause
The BN38 planar ring used `% r->rows` on 16-bit values. VBCC lowered this
operation to a runtime long-modulo helper (`__lmods`), which was not available
in the configured Amiga link environment. This caused the BN41 link failure
reported by the user.

## Change
Replaced both modulo operations in `bn_scroll_ring_bn38.c` with bounded
conditional subtraction. The bounds are guaranteed by the API:
- `rows >= 272`, `delta <= 16`, and `origin_row < rows` in `bn38_ring_sync`;
- `screen_y < 256` and `origin_row < rows` in `bn38_ring_physical_row`.
Thus each sum can cross the ring boundary at most once. No division or modulo
runtime helper is required.

## Validation
Host regression tests are run with GCC C99. VBCC and WinUAE are not available
in this environment; the user must rerun `tests/amiga_bn41/BUILD.BAT` to verify
the target linker no longer requests `__lmods`.
