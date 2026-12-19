; Breaker Native — BN-03 memory/runtime primitives
; Target: Motorola 68020 / Amiga 1200 AGA
;
; ABI:
;   A5 = base of a 64 KiB Z80 address-space image
;   A6 = descending native data stack; points to top word
;   stack cells are native big-endian words; Z80 memory remains byte-addressed
;   D0-D3/A0-A2 are volatile; A5/A6 preserved
;
; Z80 word values stored in the emulated address space are LITTLE-ENDIAN.
; No 68020 word access is made to emulated Z80 memory: byte accesses avoid
; both endianness errors and odd-address faults.
;
; Stack argument order is written bottom -> top, matching the original
; compiler stack. These routines consume arguments exactly as documented.

        section code,code
        xdef    bn_rt_cstore
        xdef    bn_rt_store
        xdef    bn_rt_cfetch
        xdef    bn_rt_fetch
        xdef    bn_rt_fill
        xdef    bn_rt_move
        xdef    bn_rt_array_get
        xdef    bn_rt_array_set

; ( value address -- )
; top = address, below = value
bn_rt_cstore:
        move.w  (a6)+,d0           ; address
        move.w  (a6)+,d1           ; value
        andi.l  #$0000FFFF,d0
        movea.l a5,a0
        adda.l  d0,a0
        move.b  d1,(a0)
        rts

; ( value address -- ) store a 16-bit Z80 word, little-endian.
bn_rt_store:
        move.w  (a6)+,d0           ; address
        move.w  (a6)+,d1           ; value
        andi.l  #$0000FFFF,d0
        movea.l a5,a0
        adda.l  d0,a0
        move.b  d1,(a0)            ; low byte
        addq.w  #1,d0              ; 16-bit Z80 address wraps at $FFFF
        movea.l a5,a0
        adda.l  d0,a0
        lsr.w   #8,d1
        move.b  d1,(a0)            ; high byte
        rts

; ( address -- byte ) replace address cell with zero-extended byte.
bn_rt_cfetch:
        moveq   #0,d0
        move.w  (a6),d0
        andi.l  #$0000FFFF,d0
        movea.l a5,a0
        adda.l  d0,a0
        moveq   #0,d1
        move.b  (a0),d1
        move.w  d1,(a6)
        rts

; ( address -- word ) replace address cell with little-endian word.
bn_rt_fetch:
        moveq   #0,d0
        move.w  (a6),d0
        andi.l  #$0000FFFF,d0
        movea.l a5,a0
        adda.l  d0,a0
        moveq   #0,d1
        move.b  (a0),d1
        addq.w  #1,d0
        movea.l a5,a0
        adda.l  d0,a0
        moveq   #0,d2
        move.b  (a0),d2
        lsl.w   #8,d2
        or.w    d2,d1
        move.w  d1,(a6)
        rts

; ( byte quantity address -- )
; top = address, then quantity, then byte value.
bn_rt_fill:
        move.w  (a6)+,d0           ; address
        move.w  (a6)+,d1           ; quantity
        move.w  (a6)+,d2           ; byte value (low 8 bits used)
        andi.l  #$0000FFFF,d0
        movea.l a5,a0
        adda.l  d0,a0
        tst.w   d1
        beq.s   .fill_done
.fill_loop:
        move.b  d2,(a0)
        addq.w  #1,d0              ; Z80 HL wraps at $FFFF
        movea.l a5,a0
        adda.l  d0,a0
        subq.w  #1,d1
        bne.s   .fill_loop
.fill_done:
        rts

; ( destination quantity source -- )
; memmove semantics. Source/destination ranges must not wrap across $FFFF.
; The original chooses backward copy iff destination is above source and
; starts inside the source range; otherwise it copies forward.
bn_rt_move:
        move.w  (a6)+,d0           ; source
        move.w  (a6)+,d1           ; quantity
        move.w  (a6)+,d2           ; destination
        andi.l  #$0000FFFF,d1
        tst.w   d1
        beq.s   .move_done
        andi.l  #$0000FFFF,d0
        andi.l  #$0000FFFF,d2
        move.l  d0,d3
        add.l   d1,d3              ; source_end (exclusive)
        cmp.l   d0,d2
        bls.s   .move_forward      ; destination <= source
        cmp.l   d3,d2
        bhs.s   .move_forward      ; destination >= source_end

        ; Overlap with destination inside source: copy backwards.
        movea.l a5,a0
        adda.l  d0,a0
        adda.l  d1,a0
        subq.l  #1,a0
        movea.l a5,a1
        adda.l  d2,a1
        adda.l  d1,a1
        subq.l  #1,a1
.move_back_loop:
        move.b  (a0)-,d3
        move.b  d3,(a1)-
        subq.w  #1,d1
        bne.s   .move_back_loop
        rts

.move_forward:
        movea.l a5,a0
        adda.l  d0,a0
        movea.l a5,a1
        adda.l  d2,a1
.move_fwd_loop:
        move.b  (a0)+,d3
        move.b  d3,(a1)+
        subq.w  #1,d1
        bne.s   .move_fwd_loop
.move_done:
        rts

; ( index base -- base[index] ) array elements are 16-bit little-endian words.
; top = base, below = index.
bn_rt_array_get:
        move.w  (a6)+,d0           ; base
        move.w  (a6)+,d1           ; index
        lsl.w   #1,d1
        add.w   d1,d0              ; 16-bit Z80 address arithmetic
        andi.l  #$0000FFFF,d0
        movea.l a5,a0
        adda.l  d0,a0
        moveq   #0,d1
        move.b  (a0),d1
        addq.w  #1,d0
        movea.l a5,a0
        adda.l  d0,a0
        moveq   #0,d2
        move.b  (a0),d2
        lsl.w   #8,d2
        or.w    d2,d1
        move.w  d1,-(a6)
        rts

; ( value index base -- )
; top = base, then index, then value.
bn_rt_array_set:
        move.w  (a6)+,d0           ; base
        move.w  (a6)+,d1           ; index
        move.w  (a6)+,d2           ; value
        lsl.w   #1,d1
        add.w   d1,d0
        andi.l  #$0000FFFF,d0
        movea.l a5,a0
        adda.l  d0,a0
        move.b  d2,(a0)
        addq.w  #1,d0
        movea.l a5,a0
        adda.l  d0,a0
        lsr.w   #8,d2
        move.b  d2,(a0)
        rts

        end
