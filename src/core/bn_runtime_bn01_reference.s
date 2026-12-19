; -----------------------------------------------------------------------------
; Breaker Native - runtime aritmetico inicial Z80 -> Motorola 68020
; Fonte de referencia: Breaker Amiga/src/break_prg.asm
; Primitivas originais: RT_PUSH_HL..RT_SHR (#8204..#8429)
;
; ABI desta implementacao:
;   A6 = ponteiro da pilha de dados (separado da pilha de chamadas A7)
;   A6 aponta para a palavra do topo.
;   PUSH: pre-decrementa A6; POP: pos-incrementa A6.
;   Cada celula e uma word 68000 big-endian.
;   D0-D3 e A0-A2 sao temporarios; A6 deve ser preservado pelas rotinas.
;
; IMPORTANTE:
;   - Esta e a primeira fatia do runtime, nao o runtime completo.
;   - Operacoes de memoria Z80 (CFETCH/FETCH/CSTORE/STORE), strings,
;     arrays, FILL/MOVE e chamadas BIOS/VDP ainda exigem a camada de memoria.
;   - Comparacoes sao unsigned, conforme os comentarios e os desvios Z80.
;   - A multiplicacao conserva os 16 bits inferiores, como a rotina original.
; -----------------------------------------------------------------------------

        section code,code
        xdef    bn_stack_init
        xdef    bn_push_d0
        xdef    bn_push_d1
        xdef    bn_pop_d0
        xdef    bn_rt_add
        xdef    bn_rt_sub
        xdef    bn_rt_and
        xdef    bn_rt_or
        xdef    bn_rt_xor
        xdef    bn_rt_not
        xdef    bn_rt_mul
        xdef    bn_rt_div
        xdef    bn_rt_mod
        xdef    bn_rt_divmod
        xdef    bn_rt_cmp_u16
        xdef    bn_rt_eq
        xdef    bn_rt_ne
        xdef    bn_rt_lt
        xdef    bn_rt_gt
        xdef    bn_rt_ge
        xdef    bn_rt_le
        xdef    bn_rt_true
        xdef    bn_rt_false
        xdef    bn_rt_inc
        xdef    bn_rt_dec
        xdef    bn_rt_shl
        xdef    bn_rt_shr
        xdef    bn_rt_hibyte
        xdef    bn_rt_lobyte

; A0 = inicio da pilha de dados; A1 = limite superior (endereco exclusivo).
; A6 inicia no limite superior. A primeira palavra empilhada fica em -2(A6).
bn_stack_init:
        move.l  a1,a6
        rts

; D0/D1 -> pilha de dados.
bn_push_d0:
        move.w  d0,-(a6)
        rts
bn_push_d1:
        move.w  d1,-(a6)
        rts
bn_pop_d0:
        move.w  (a6)+,d0
        rts

; ( a b -- a+b ) - equivalente semantico a RT_ADD (#8253).
bn_rt_add:
        move.w  (a6)+,d0           ; b
        add.w   d0,(a6)             ; a += b
        rts

; ( a b -- a-b ) - RT_SUB (#8263): subtrai o topo do valor abaixo.
bn_rt_sub:
        move.w  (a6)+,d0           ; b
        sub.w   d0,(a6)             ; a -= b
        rts

; Operacoes bit a bit de 16 bits.
bn_rt_and:
        move.w  (a6)+,d0
        and.w   d0,(a6)
        rts
bn_rt_or:
        move.w  (a6)+,d0
        or.w    d0,(a6)
        rts
bn_rt_xor:
        move.w  (a6)+,d0
        eor.w   d0,(a6)
        rts
bn_rt_not:
        not.w   (a6)
        rts

; ( a b -- a*b ), resultado modulo 65536 - RT_MUL (#82AB).
bn_rt_mul:
        move.w  (a6)+,d0           ; multiplicador b
        move.w  (a6),d1             ; multiplicando a
        mulu.w  d0,d1
        move.w  d1,(a6)             ; conserva low word
        rts

; Divisao unsigned 16/16. Entrada: a abaixo, divisor b no topo.
; Saida de bn_rt_divmod: quociente em D0, resto em D1; pilha contem a celula a.
; Divisor zero: reproduz o resultado do algoritmo Z80 shift/subtract:
; quociente $FFFF e resto igual ao dividendo.
bn_rt_divmod:
        move.w  (a6)+,d0           ; divisor
        move.w  (a6),d1             ; dividendo
        tst.w   d0
        beq.s   .div_zero
        divu.w  d0,d1               ; D1 = resto:quociente
        move.w  d1,d0               ; D0 = quociente
        swap    d1
        move.w  d1,d1               ; low word = resto
        rts
.div_zero:
        move.w  d1,d0
        not.w   d0                  ; $FFFF
        rts

bn_rt_div:
        bsr.s   bn_rt_divmod
        move.w  d0,(a6)
        rts

bn_rt_mod:
        bsr.s   bn_rt_divmod
        move.w  d1,(a6)
        rts

; ( a b -- compare(a,b) )
; Consome b, deixa a no topo e retorna CCR de CMP.W (a - b).
; Os wrappers abaixo devem ser chamados diretamente, sem instrucoes que alterem
; CCR entre a comparacao e o branch/set.
bn_rt_cmp_u16:
        move.w  (a6)+,d0           ; b
        move.w  (a6),d1             ; a
        cmp.w   d0,d1               ; flags de a-b
        rts

; Comparacoes Z80 retornam -1 (true) ou 0 (false), unsigned.
bn_rt_eq:
        bsr.s   bn_rt_cmp_u16
        seq     d1
        ext.w   d1
        move.w  d1,(a6)
        rts
bn_rt_ne:
        bsr.s   bn_rt_cmp_u16
        sne     d1
        ext.w   d1
        move.w  d1,(a6)
        rts
bn_rt_lt:
        bsr.s   bn_rt_cmp_u16
        scs     d1                  ; carry = borrow em CMP unsigned
        ext.w   d1
        move.w  d1,(a6)
        rts
bn_rt_gt:
        bsr.s   bn_rt_cmp_u16
        bhi     .gt_true
        clr.w   (a6)
        rts
.gt_true:
        move.w  #$FFFF,(a6)
        rts
bn_rt_ge:
        bsr.s   bn_rt_cmp_u16
        bcc     .ge_true
        clr.w   (a6)
        rts
.ge_true:
        move.w  #$FFFF,(a6)
        rts
bn_rt_le:
        bsr.s   bn_rt_cmp_u16
        bls     .le_true
        clr.w   (a6)
        rts
.le_true:
        move.w  #$FFFF,(a6)
        rts

bn_rt_true:
        move.w  #$FFFF,(a6)
        rts
bn_rt_false:
        clr.w   (a6)
        rts

; Incremento/decremento modular de 16 bits.
; Ao contrario do Z80, ADDQ/SUBQ afetam CCR; nao exportamos esses flags.
bn_rt_inc:
        addq.w  #1,(a6)
        rts
bn_rt_dec:
        subq.w  #1,(a6)
        rts

; ( valor n -- valor << n ) e ( valor n -- valor >> n ) logico.
; No Z80, n vem do registrador B (byte baixo); contagens >=16 zeram a word.
bn_rt_shl:
        move.w  (a6)+,d0
        andi.w  #$00FF,d0
        move.w  (a6),d1
        cmpi.w  #16,d0
        bhs.s   .shl_zero
        lsl.w   d0,d1
        move.w  d1,(a6)
        rts
.shl_zero:
        clr.w   (a6)
        rts

bn_rt_shr:
        move.w  (a6)+,d0
        andi.w  #$00FF,d0
        move.w  (a6),d1
        cmpi.w  #16,d0
        bhs.s   .shr_zero
        lsr.w   d0,d1
        move.w  d1,(a6)
        rts
.shr_zero:
        clr.w   (a6)
        rts

; ( v -- v >> 8 ) e ( v -- v & $00FF ).
bn_rt_hibyte:
        move.w  (a6),d0
        lsr.w   #8,d0
        move.w  d0,(a6)
        rts
bn_rt_lobyte:
        andi.w  #$00FF,(a6)
        rts

        end
