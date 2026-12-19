#ifndef BN_MAP_DATA_H
#define BN_MAP_DATA_H

/* Original Breaker MSX map pages, taken verbatim from the BLOAD files
 * BREAK.VD1 and BREAK.VD2 with their 7-byte headers removed.
 * bn39_reconstruct_page() interleaves the two 32 KiB payloads into the
 * 64 KiB SCREEN 8 page the renderer reads. */

#define BN_MAP_VD_BYTES 32768u

extern const unsigned char bn_map_vd1[BN_MAP_VD_BYTES];
extern const unsigned char bn_map_vd2[BN_MAP_VD_BYTES];

#endif
