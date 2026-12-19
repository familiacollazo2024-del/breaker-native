# BN-08 — análise interprocedural da pilha

- Instruções decodificadas: 4963
- Chamadas diretas CALL/RST: 1118
- Chamadas com contrato VM revisado: 401
- Chamadas com efeito VM desconhecido: 717
- Destinos diretos distintos: 177
- Especificações de micro-operação: 29

## Separação obrigatória das pilhas

- `CALL` altera `SP` em -2 bytes para guardar o endereço de retorno.
- `CALL` não altera por si só a pilha virtual apontada por `DE`.
- O delta de `DE` vem do contrato da rotina chamada; sem contrato, permanece desconhecido.

## Efeitos por destino direto

| Destino | Chamadas | Delta VM (células) | Desconhecidas |
|---|---:|---:|---:|
| `0041 ` | 1 | desconhecido | 1 |
| `0044 ` | 6 | desconhecido | 6 |
| `0093 ` | 1 | desconhecido | 1 |
| `009C ` | 1 | desconhecido | 1 |
| `009F ` | 1 | desconhecido | 1 |
| `00D5 ` | 1 | desconhecido | 1 |
| `00D8 ` | 2 | desconhecido | 2 |
| `00DB ` | 6 | desconhecido | 6 |
| `0156 ` | 1 | desconhecido | 1 |
| `015F ` | 5 | desconhecido | 5 |
| `8204 RT_PUSH_HL` | 43 | 1 | 0 |
| `820B RT_PUSH_A` | 145 | 1 | 0 |
| `8213 RT_POP_HL` | 40 | -1 | 0 |
| `821E RT_CSTORE` | 3 | -2 | 0 |
| `822B RT_STORE` | 4 | -2 | 0 |
| `823B RT_CFETCH` | 30 | 0 | 0 |
| `8246 RT_FETCH` | 1 | 0 | 0 |
| `8253 RT_ADD` | 25 | -1 | 0 |
| `8263 RT_SUB` | 18 | -1 | 0 |
| `8275 RT_OR` | 8 | -1 | 0 |
| `8284 RT_XOR` | 1 | -1 | 0 |
| `8293 RT_AND` | 14 | -1 | 0 |
| `82AB RT_MUL` | 6 | -1 | 0 |
| `82D0 RT_DIVMOD` | 1 | desconhecido | 1 |
| `8306 RT_MOD` | 3 | -1 | 0 |
| `830E RT_POP_TEST` | 28 | -1 | 0 |
| `8315 RT_CMP` | 6 | -1 | 0 |
| `835E RT_EQ` | 7 | desconhecido | 7 |
| `8367 RT_NE` | 2 | desconhecido | 2 |
| `8370 RT_LT` | 3 | desconhecido | 3 |
| `8379 RT_GT` | 6 | desconhecido | 6 |
| `8384 RT_GE` | 1 | desconhecido | 1 |
| `83D4 RT_MIN` | 1 | desconhecido | 1 |
| `8406 RT_SHL` | 2 | -1 | 0 |
| `8418 RT_SHR` | 2 | -1 | 0 |
| `842A RT_HIBYTE` | 2 | 0 | 0 |
| `845F RT_STRLIT` | 16 | desconhecido | 16 |
| `8473 RT_PUSH_L_A` | 154 | desconhecido | 154 |
| `8475 RT_PUSH_HL_A` | 16 | desconhecido | 16 |
| `8481 RT_PUSH_HL_BC` | 10 | desconhecido | 10 |
| `848C RT_PUSH_A_HL` | 32 | desconhecido | 32 |
| `8498 RT_INC` | 7 | desconhecido | 7 |
| `84A2 RT_ADD2` | 3 | desconhecido | 3 |
| `84A4 RT_ADD_A` | 22 | desconhecido | 22 |
| `84A7 RT_ADD_BC` | 3 | desconhecido | 3 |
| `84C1 RT_SUB_A` | 12 | desconhecido | 12 |
| `84C4 RT_SUB_BC` | 2 | desconhecido | 2 |
| `84F8 RT_MUL_A` | 7 | desconhecido | 7 |
| `8504 RT_CASE` | 17 | desconhecido | 17 |
| `8519 RT_FILL` | 3 | -3 | 0 |
| `8541 RT_MOVE_DESC` | 1 | desconhecido | 1 |
| `8559 RT_MOVE_ASC` | 1 | desconhecido | 1 |
| `8569 RT_MOVE` | 4 | -3 | 0 |
| `85A0 RT_STR_PTR` | 3 | desconhecido | 3 |
| `85B8 RT_STR_SET` | 4 | desconhecido | 4 |
| `86E7 RT_STR_RIGHT` | 2 | desconhecido | 2 |
| `873A RT_STR_LEFT` | 1 | desconhecido | 1 |
| `8838 RT_STR_NUM` | 4 | desconhecido | 4 |
| `887C RT_ARRAY_GET` | 10 | -1 | 0 |
| `889D RT_ARRAY_SET` | 3 | -3 | 0 |
| `8A3E MUS_TOCA_NOTA` | 5 | desconhecido | 5 |
| `8A62 MUS_MIXER_SET` | 3 | desconhecido | 3 |
| `8A6E MUS_SILENCIO` | 1 | desconhecido | 1 |
| `8A83 MUS_PROX_NOTA` | 1 | desconhecido | 1 |
| `8B74 MUS_EFEITOS` | 1 | desconhecido | 1 |
| `8CA7 MUS_TICK` | 2 | desconhecido | 2 |
| `8D03 PSG_WRITE` | 1 | desconhecido | 1 |
| `90A0 BDOS_OCULTO` | 3 | desconhecido | 3 |
| `90B3 PROT_LE_SETOR` | 1 | desconhecido | 1 |
| `90D9 PROTECAO` | 1 | desconhecido | 1 |
| `9146 BDOS_SETDTA` | 1 | desconhecido | 1 |
| `918A FCB_PREPARA` | 2 | desconhecido | 2 |
| `91A8 ARQ_ABRE` | 1 | desconhecido | 1 |
| `91BB ARQ_LE` | 2 | desconhecido | 2 |
| `91C3 ARQ_GRAVA` | 2 | desconhecido | 2 |
| `91CB ARQ_CRIA` | 1 | desconhecido | 1 |
| `923F SOM_DESLIGA` | 2 | desconhecido | 2 |
| `9259 MUS_TOCA_TITULO` | 1 | desconhecido | 1 |
| `926C MUS_TOCA_JOGO` | 2 | desconhecido | 2 |
| `93E9 REC_CARREGA` | 1 | desconhecido | 1 |
| `9426 REC_SALVA` | 1 | desconhecido | 1 |
| `9459 VRAM_CARACTERE` | 1 | desconhecido | 1 |
| `948C VRAM_PREENCHE8` | 8 | desconhecido | 8 |
| `954D VRAM_TEXTO` | 3 | desconhecido | 3 |
| `9586 MOSTRA_PLACAR` | 1 | desconhecido | 1 |
| `95F1 SOM_TICK` | 1 | desconhecido | 1 |
| `9628 SOM_TOCA` | 12 | desconhecido | 12 |
| `9658 TEMPORIZADOR_TICK` | 2 | desconhecido | 2 |
| `9674 BOLA_INVERTE_Y` | 5 | desconhecido | 5 |
| `969D BOLA_INVERTE_X` | 2 | desconhecido | 2 |
| `96C6 VX_LENTO` | 2 | desconhecido | 2 |
| `96DB VY_LENTO` | 2 | desconhecido | 2 |
| `96F0 VX_DIREITA` | 4 | desconhecido | 4 |
| `9705 VX_ESQUERDA` | 4 | desconhecido | 4 |
| `971A VY_BAIXO` | 4 | desconhecido | 4 |
| `972F VY_CIMA` | 4 | desconhecido | 4 |
| `9744 BLOCO_ACAO_A` | 1 | desconhecido | 1 |
| `9785 BLOCO_ACAO_B` | 1 | desconhecido | 1 |
| `97D3 BONUS_ANIMA` | 1 | desconhecido | 1 |
| `9809 BLOCO_BONUS` | 1 | desconhecido | 1 |
| `988F RAQ_POSICIONA` | 3 | desconhecido | 3 |
| `98AE EFEITOS_TEMPO` | 1 | desconhecido | 1 |
| `9928 BLOCO_ESPECIAL` | 1 | desconhecido | 1 |
| `9A29 COLISAO_RAQUETE` | 2 | desconhecido | 2 |
| `9A82 INICIA_SCROLL` | 2 | desconhecido | 2 |
| `9AA7 MOVE_RAQUETES` | 1 | desconhecido | 1 |
| `9B3B ATINGE_TIJOLO` | 4 | desconhecido | 4 |
| `9BCB BOLA_PERDIDA` | 2 | desconhecido | 2 |
| `9BF2 VERIFICA_CELULA` | 1 | desconhecido | 1 |
| `9C47 FISICA_BOLA` | 1 | desconhecido | 1 |
| `9DDB RASTRO_BOLA` | 1 | desconhecido | 1 |
| `9E2F SPRITES_PARA_VRAM` | 2 | desconhecido | 2 |
| `9E7C SCROLL_PASSO` | 1 | desconhecido | 1 |
| `9EFF ESPERA_VBLANK` | 6 | desconhecido | 6 |
| `9F1A HOOK_DESLIGA` | 2 | desconhecido | 2 |
| `9F38 VPOKE` | 1 | desconhecido | 1 |
| `9F99 VRAM_INIT_F880` | 1 | desconhecido | 1 |
| `A028 SPRITE_COR` | 32 | desconhecido | 32 |
| `A064 VDP_ESCREVE` | 5 | desconhecido | 5 |
| `A070 VDP_LE_SALVO` | 1 | desconhecido | 1 |
| `A08F RESET_PILHA` | 6 | desconhecido | 6 |
| `A0A9 INT_LIGA_MENU` | 5 | desconhecido | 5 |
| `A0E6 COR_BORDA` | 1 | desconhecido | 1 |
| `A0F0 LE_TECLA` | 1 | desconhecido | 1 |
| `A114 LE_GATILHO` | 1 | desconhecido | 1 |
| `A126 TECLA_OU_TIRO` | 6 | desconhecido | 6 |
| `A14B ESPERA_TECLA` | 3 | desconhecido | 3 |
| `A199 SCREEN` | 1 | desconhecido | 1 |
| `A1B9 COPY_PARAMS` | 1 | desconhecido | 1 |
| `A1DE COPY_VRAM` | 17 | desconhecido | 17 |
| `A202 GRP_PARAMS` | 2 | desconhecido | 2 |
| `A23A TXT_CORES` | 4 | desconhecido | 4 |
| `A24D TXT_ALTO_LIGA` | 2 | desconhecido | 2 |
| `A253 TXT_ALTO_DESLIGA` | 2 | desconhecido | 2 |
| `A259 TXT_EXPANDE_LINHA` | 2 | desconhecido | 2 |
| `A26D TXT_EXPANDE` | 1 | desconhecido | 1 |
| `A28C TXT_CONTORNO` | 1 | desconhecido | 1 |
| `A309 IMPRIME_CHAR` | 3 | desconhecido | 3 |
| `A3F6 IMPRIME_STR` | 15 | desconhecido | 15 |
| `A427 TXT_POS` | 14 | desconhecido | 14 |
| `A461 SUB_C9` | 6 | desconhecido | 6 |
| `A46E SUB_CD` | 1 | desconhecido | 1 |
| `A480 TXT_RECUA` | 3 | desconhecido | 3 |
| `A48B TXT_CURSOR` | 2 | desconhecido | 2 |
| `A493 TXT_APAGA_CURSOR` | 3 | desconhecido | 3 |
| `A4A1 LE_NOME` | 1 | desconhecido | 1 |
| `A5B0 NIVEL_ENDERECO` | 4 | desconhecido | 4 |
| `A5CA VRAM_LE` | 2 | desconhecido | 2 |
| `A5F4 DESENHA_8_TILES` | 1 | desconhecido | 1 |
| `A673 DESENHA_LINHA` | 3 | desconhecido | 3 |
| `A707 DESENHA_FASE` | 6 | desconhecido | 6 |
| `A75D VDP_INIT` | 1 | desconhecido | 1 |
| `A79D SPRITE_DEF` | 17 | desconhecido | 17 |
| `A7F6 TELA_INIT` | 6 | desconhecido | 6 |
| `A82E SPRITES_INIT` | 1 | desconhecido | 1 |
| `A9BF SPRITES_PLACAR` | 1 | desconhecido | 1 |
| `AA72 JOGO_INIT` | 2 | desconhecido | 2 |
| `AAED SE_TEMPO_ESPERA` | 3 | desconhecido | 3 |
| `ABD7 TELA_PONTOS` | 1 | desconhecido | 1 |
| `AD44 ANIM_GAME_OVER_1` | 3 | desconhecido | 3 |
| `AE08 ANIM_GAME_OVER_2` | 2 | desconhecido | 2 |
| `AEB4 TELA_GAME_OVER` | 2 | desconhecido | 2 |
| `AF6D TELA_TITULO` | 1 | desconhecido | 1 |
| `B121 TELA_RECORDES` | 2 | desconhecido | 2 |
| `B345 OPC_DESENHA_J1` | 3 | desconhecido | 3 |
| `B381 OPC_DESENHA_J2` | 3 | desconhecido | 3 |
| `B3B8 OPC_DESENHA_MODO` | 3 | desconhecido | 3 |
| `B3F2 TELA_OPCOES` | 2 | desconhecido | 2 |
| `B603 LOGICA_QUADRO` | 2 | desconhecido | 2 |
| `B807 LIMITA_MOUSE` | 4 | desconhecido | 4 |
| `B820 LE_MOUSE1` | 1 | desconhecido | 1 |
| `B840 LE_MOUSE2` | 1 | desconhecido | 1 |
| `B860 LE_JOYSTICK` | 3 | desconhecido | 3 |
| `B8A7 LE_CONTROLE` | 2 | desconhecido | 2 |
| `B91A JOGO` | 1 | desconhecido | 1 |
| `B9BB DEMO` | 1 | desconhecido | 1 |
| `F37D ` | 2 | desconhecido | 2 |

## Limitações

- Caller attribution uses the nearest preceding symbol annotation; it is not proven function-boundary analysis.
- Only direct CALL/RST targets are included; indirect and computed transfers remain unresolved.
- Unknown callee contracts are not assigned a guessed VM stack delta.
- This is not a whole-program DE balance proof: incoming stack depth and path-sensitive joins are not solved.
- Micro-op specifications are metadata only; no 68020 machine code is emitted.
- SP's -2-byte CALL effect is separate from VM DE effect and must not be combined.
