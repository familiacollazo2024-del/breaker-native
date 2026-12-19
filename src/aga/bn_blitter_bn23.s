; Breaker Native BN-23 — single-job AGA Blitter dispatcher
; Target: 68020 / 14 MHz / AGA only.
;
; Custom ABI (not compiler ABI):
;   A0 = pointer to BN22_BlitJob compiled for 32-bit Amiga pointers.
;   A1 = custom register base ($DFF000).
;   D0,D1,A2 are clobbered. Returns after this job completes.
; All job pointers MUST reference Chip RAM. Caller must serialize access to
; the Blitter and call only when the display/frame policy permits writes.
;
; BN22_BlitJob 32-bit offsets:
;   A/B/C/D pointers 0/4/8/12; CON0/CON1 16/18;
;   A/B/C/D modulos 20/22/24/26; BLTSIZE 28.

        section code,code
        xdef    bn23_blitter_run_job

DMACONR         equ     $0002
BLTCON0         equ     $0040
BLTCON1         equ     $0042
BLTAFWM         equ     $0044
BLTALWM         equ     $0046
BLTCPTH         equ     $0048
BLTBPTH         equ     $004C
BLTAPTH         equ     $0050
BLTDPTH         equ     $0054
BLTSIZE         equ     $0058
BLTCMOD         equ     $0060
BLTBMOD         equ     $0062
BLTAMOD         equ     $0064
BLTDMOD         equ     $0066

bn23_blitter_wait:
        move.w  DMACONR(a1),d0
        btst    #14,d0                  ; BBUSY
        bne.s   bn23_blitter_wait
        rts

bn23_blitter_run_job:
        bsr.s   bn23_blitter_wait
        move.w  16(a0),BLTCON0(a1)
        move.w  18(a0),BLTCON1(a1)
        move.w  #$FFFF,BLTAFWM(a1)
        move.w  #$FFFF,BLTALWM(a1)

        move.l  0(a0),d0                ; A pointer
        move.w  d0,d1
        swap    d0
        move.w  d0,BLTAPTH(a1)
        move.w  d1,BLTAPTH+2(a1)
        move.l  4(a0),d0                ; B pointer
        move.w  d0,d1
        swap    d0
        move.w  d0,BLTBPTH(a1)
        move.w  d1,BLTBPTH+2(a1)
        move.l  8(a0),d0                ; C pointer
        move.w  d0,d1
        swap    d0
        move.w  d0,BLTCPTH(a1)
        move.w  d1,BLTCPTH+2(a1)
        move.l  12(a0),d0               ; D pointer
        move.w  d0,d1
        swap    d0
        move.w  d0,BLTDPTH(a1)
        move.w  d1,BLTDPTH+2(a1)

        move.w  20(a0),BLTAMOD(a1)
        move.w  22(a0),BLTBMOD(a1)
        move.w  24(a0),BLTCMOD(a1)
        move.w  26(a0),BLTDMOD(a1)
        move.w  28(a0),BLTSIZE(a1)      ; starts operation; always last
        bsr     bn23_blitter_wait
        rts

        end
