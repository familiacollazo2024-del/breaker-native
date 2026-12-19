#ifndef BN_PLANAR_COPY_H
#define BN_PLANAR_COPY_H

#include <stdint.h>
#include "bn_hud.h"

/* COPY_VRAM (A1DE) equivalent for the six AGA bitplanes. Coordinates are
 * pixels in the 320-pixel Amiga bitmap. Overlapping rectangles behave like
 * the MSX VDP block copy: source pixels are preserved by choosing a safe
 * traversal direction. Returns 0 for an invalid/out-of-bounds rectangle. */
int bn_planar_copy_rect(const BN_PlanarTarget *target,
                        int src_x, int src_y, int dst_x, int dst_y,
                        unsigned width, unsigned height);

/* One column of pixels written into two columns at once.
 *
 * The Game Over animation's wide half copies the same source column into
 * two neighbouring columns, which as two bn_planar_copy_rect calls reads
 * that column twice: three Chip touches a row a plane, twice over. Here
 * the row is read once and written twice, which is the whole of the
 * saving - two thirds of the work instead of all of it.
 *
 * The read of a row happens before both of its writes, so a destination
 * may be the source column itself (the d = 0 step is exactly that).
 * Returns 0 for an invalid or out-of-bounds column. */
int bn_planar_copy_column_pair(const BN_PlanarTarget *target,
                               int src_x, int dst_x0, int dst_x1,
                               int y, unsigned height);

#endif
