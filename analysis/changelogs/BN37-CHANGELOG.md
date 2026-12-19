# BN37 — AGA scroll adapter

- Added `BN_ScrollAGA37`, a read-only snapshot of the BN36 scroll state for the AGA renderer.
- Added wrapped source-line calculation and host regression tests.
- Kept logical game state separate from physical display state.
- No Copper list, bitplane memory, Blitter transfer, or AGA hardware register programming is claimed in this revision.
