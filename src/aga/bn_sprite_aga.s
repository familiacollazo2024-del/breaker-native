; Breaker Native BN-21 — AGA sprite pointer upload
;
; Target: 68020 @ 14 MHz, AGA, 2 MB Chip RAM (4 MB Fast RAM optional).
; OCS/ECS compatibility is explicitly out of scope.
;
; Custom ABI (not a compiler-generated C ABI):
;   A0 = address of eight consecutive 32-bit Chip-RAM sprite pointers.
;        Every entry must point to a valid sprite stream in Chip RAM. Supply
;        the address of a transparent/blank stream for unused channels.
;   A1 = custom register base ($DFF000).
;   Clobbers D0, D1, D7, A0, A1. No stack arguments; returns with RTS.
;
; Writes SPR0PTH/L through SPR7PTH/L ($DFF120..$DFF15E). Call only during a
; display-safe synchronization window; this routine does not wait for VBlank,
; enable DMA, build Copper lists, or validate Chip-RAM address ranges.

        section code,code
        xdef    bn_aga_write_sprite_pointers

bn_aga_write_sprite_pointers:
        lea     $0120(a1),a1
        moveq   #7,d7
.bn_sprite_ptr_loop:
        move.l  (a0)+,d0
        move.w  d0,d1
        swap    d0
        move.w  d0,(a1)             ; SPRxPTH
        move.w  d1,2(a1)            ; SPRxPTL
        lea     8(a1),a1            ; next sprite pointer register pair
        dbf     d7,.bn_sprite_ptr_loop
        rts

        end
