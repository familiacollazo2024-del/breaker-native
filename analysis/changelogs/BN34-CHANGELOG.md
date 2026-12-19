# Breaker Native BN34 — Deferred Brick Erase

- Added original deferred-brick erase state (`APAGAR_TIJOLO`, `TIJOLO_X/Y`, `TIJOLO_TIPO`).
- Brick collision now marks the 2×2 map cells empty immediately but does not award score immediately.
- Added `bn_game_commit_brick_erase()` to mirror `LOGICA_QUADRO` after the renderer confirms both visual halves have been erased.
- A pending erase blocks subsequent brick hits, matching `ATINGE_TIJOLO`.
- Added a focused host test and documentation based on the original disassembly.
- No VBCC/VASM or WinUAE validation performed.
