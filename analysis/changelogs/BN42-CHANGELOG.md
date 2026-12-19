BN42 — VBCC C89 compatibility correction

Fixed the actual BN41 compiler failure reported by the user. In bn39_palette_init(),
local declarations that followed executable statements were moved to the start of
the loop block. Removed the unused green temporary and retained the same GGGRRRBB
to RGB12 conversion. No game logic, source data, palette ordering, or rendering
semantics were intentionally changed.

The VBCC warning 47 messages for 64-bit typedefs in stdint.h are warnings, not the
reported fatal errors. The six fatal errors were caused by the declaration placement
in bn_line_renderer_bn39.c.

Validation in this environment: source patch inspected; host GCC regression tests
and archive integrity checked. VBCC and WinUAE are not available here, so a successful
Amiga build is not claimed.
