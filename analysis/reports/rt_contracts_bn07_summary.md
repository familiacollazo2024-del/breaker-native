# BN-07 — contratos da máquina de pilha

- Símbolos runtime: 79
- Contratos revisados: 29
- Rotinas com chamadas diretas: 50

## Modelo de pilha

- `DE` aponta para o byte baixo da célula de dados no topo.
- Cada célula contém 16 bits little-endian.
- A pilha de dados cresce para baixo: empilhar uma célula faz `DE -= 2`.
- `SP` é independente e contém endereços de retorno de `CALL`/`RET`.
- Ordem das assinaturas: elemento mais antigo à esquerda; topo à direita.

## Contratos revisados

- `RT_PUSH_HL` (`8204`): (— -- HL); Δ células +1; chamadas diretas 43.
- `RT_PUSH_A` (`820B`): (— -- zero_extend(A)); Δ células +1; chamadas diretas 145.
- `RT_POP_HL` (`8213`): (top -- HL); Δ células -1; chamadas diretas 40.
- `RT_POP_A` (`821A`): (top -- A=low_byte(top)); Δ células -1; chamadas diretas 0.
- `RT_CSTORE` (`821E`): (value address -- —); Δ células -2; chamadas diretas 3.
- `RT_STORE` (`822B`): (value address -- —); Δ células -2; chamadas diretas 4.
- `RT_CFETCH` (`823B`): (address -- zero_extend(memory[address])); Δ células +0; chamadas diretas 30.
- `RT_FETCH` (`8246`): (address -- little_endian_word(memory[address])); Δ células +0; chamadas diretas 1.
- `RT_ADD` (`8253`): (a b -- (a+b) & 0xFFFF); Δ células -1; chamadas diretas 25.
- `RT_SUB` (`8263`): (a b -- (a-b) & 0xFFFF); Δ células -1; chamadas diretas 18.
- `RT_OR` (`8275`): (a b -- a | b); Δ células -1; chamadas diretas 8.
- `RT_XOR` (`8284`): (a b -- a ^ b); Δ células -1; chamadas diretas 1.
- `RT_AND` (`8293`): (a b -- a & b); Δ células -1; chamadas diretas 14.
- `RT_NOT` (`82A2`): (value -- value ^ 0xFFFF); Δ células +0; chamadas diretas 0.
- `RT_MUL` (`82AB`): (a b -- (a*b) & 0xFFFF); Δ células -1; chamadas diretas 6.
- `RT_DIV` (`82FE`): (dividend divisor -- unsigned_quotient); Δ células -1; chamadas diretas 0.
- `RT_MOD` (`8306`): (dividend divisor -- unsigned_remainder); Δ células -1; chamadas diretas 3.
- `RT_POP_TEST` (`830E`): (value -- —); Δ células -1; chamadas diretas 28.
- `RT_CMP` (`8315`): (a b -- a); Δ células -1; chamadas diretas 6.
- `RT_TRUE` (`8352`): (top -- 0xFFFF); Δ células +0; chamadas diretas 0.
- `RT_FALSE` (`8358`): (top -- 0x0000); Δ células +0; chamadas diretas 0.
- `RT_SHL` (`8406`): (value count -- 0 if count==0 or count>=16 else (value << count) & 0xFFFF); Δ células -1; chamadas diretas 2.
- `RT_SHR` (`8418`): (value count -- 0 if count==0 or count>=16 else value >> count); Δ células -1; chamadas diretas 2.
- `RT_HIBYTE` (`842A`): (value -- value >> 8); Δ células +0; chamadas diretas 2.
- `RT_LOBYTE` (`8433`): (value -- value & 0xFF); Δ células +0; chamadas diretas 0.
- `RT_FILL` (`8519`): (byte quantity address -- —); Δ células -3; chamadas diretas 3.
- `RT_MOVE` (`8569`): (destination quantity source -- —); Δ células -3; chamadas diretas 4.
- `RT_ARRAY_GET` (`887C`): (index base -- word_at(base+2*index)); Δ células -1; chamadas diretas 10.
- `RT_ARRAY_SET` (`889D`): (value index base -- —); Δ células -3; chamadas diretas 3.

## Rotinas ainda sem contrato

- `RT_DIVMOD` (`82D0`), chamadas diretas: 1.
- `RT_STRCMP` (`8322`), chamadas diretas: 0.
- `RT_EQ` (`835E`), chamadas diretas: 7.
- `RT_NE` (`8367`), chamadas diretas: 2.
- `RT_LT` (`8370`), chamadas diretas: 3.
- `RT_GT` (`8379`), chamadas diretas: 6.
- `RT_GE` (`8384`), chamadas diretas: 1.
- `RT_LE` (`838D`), chamadas diretas: 0.
- `RT_STR_EQ` (`8398`), chamadas diretas: 0.
- `RT_STR_NE` (`83A1`), chamadas diretas: 0.
- `RT_STR_LT` (`83AA`), chamadas diretas: 0.
- `RT_STR_GE` (`83B3`), chamadas diretas: 0.
- `RT_STR_GT` (`83BC`), chamadas diretas: 0.
- `RT_MIN` (`83D4`), chamadas diretas: 1.
- `RT_MAX` (`83E4`), chamadas diretas: 0.
- `RT_ABS` (`83F4`), chamadas diretas: 0.
- `RT_STRLIT` (`845F`), chamadas diretas: 16.
- `RT_PUSH_L_A` (`8473`), chamadas diretas: 154.
- `RT_PUSH_HL_A` (`8475`), chamadas diretas: 16.
- `RT_PUSH_HL_BC` (`8481`), chamadas diretas: 10.
- `RT_PUSH_A_HL` (`848C`), chamadas diretas: 32.
- `RT_INC` (`8498`), chamadas diretas: 7.
- `RT_ADD2` (`84A2`), chamadas diretas: 3.
- `RT_ADD_A` (`84A4`), chamadas diretas: 22.
- `RT_ADD_BC` (`84A7`), chamadas diretas: 3.
- `RT_DEC` (`84B3`), chamadas diretas: 0.
- `RT_SUB_A` (`84C1`), chamadas diretas: 12.
- `RT_SUB_BC` (`84C4`), chamadas diretas: 2.
- `RT_MUL2` (`84D2`), chamadas diretas: 0.
- `RT_MUL_A` (`84F8`), chamadas diretas: 7.
- `RT_MUL_HL` (`84FE`), chamadas diretas: 0.
- `RT_CASE` (`8504`), chamadas diretas: 17.
- `RT_TMP_B` (`8512`), chamadas diretas: 0.
- `RT_TMP1` (`8513`), chamadas diretas: 0.
- `RT_TMP2` (`8515`), chamadas diretas: 0.
- `RT_TMP3` (`8517`), chamadas diretas: 0.
- `RT_MOVE_DESC` (`8541`), chamadas diretas: 1.
- `RT_MOVE_ASC` (`8559`), chamadas diretas: 1.
- `RT_STR_PTR` (`85A0`), chamadas diretas: 3.
- `RT_STR_SET` (`85B8`), chamadas diretas: 4.
- `RT_STR_RIGHT` (`86E7`), chamadas diretas: 2.
- `RT_STR_LEFT` (`873A`), chamadas diretas: 1.
- `RT_CHR` (`874C`), chamadas diretas: 0.
- `RT_VAL` (`876E`), chamadas diretas: 0.
- `TAB_POT10` (`8830`), chamadas diretas: 0.
- `RT_STR_NUM` (`8838`), chamadas diretas: 4.
- `RT_DATA_PTR` (`88CA`), chamadas diretas: 0.
- `RT_READ_STR` (`88CC`), chamadas diretas: 0.
- `RT_READ_WORD` (`88F4`), chamadas diretas: 0.
- `RT_READ_BYTE` (`8906`), chamadas diretas: 0.

## Limitações

- Contracts marked reviewed cover the declared stack behavior; they are not full register/flag/memory-effect summaries.
- RT_DIVMOD, string routines, DATA readers, and many helper routines intentionally remain unknown.
- Indirect calls and computed control transfers may not appear in call_count.
- No 68020 code is emitted by this analyzer.
