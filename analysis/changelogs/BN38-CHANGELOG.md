# BN38 — Planar ring scroll

- Added six-plane circular row storage for the 256-line viewport plus 16 rows of headroom.
- Added scroll-counter synchronization with 8-bit wrap handling and bounded per-update delta.
- Added safe visible-row address resolution per plane.
- Added host tests for initialization, row addressing, wrap-safe movement and invalid inputs.
- No AGA register, Copper or Blitter programming is claimed in this revision.
