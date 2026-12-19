# BN-12 — inventário de efeitos locais de registradores

- Rotinas candidatas: 169
- Efeitos locais completos: 49
- Incompletas: 120
- Rotinas com instruções desconhecidas: 20
- Rotinas com chamadas sem contrato revisado: 97
- Chamadas diretas no programa: 1118

## Alvos prioritários

| Endereço | Símbolo | Chamadas | Escritas locais | Flags | Memória | Completo |
|---|---|---:|---|---|---|---|
| `8473` | RT_PUSH_L_A | 154 | H | — | — | não |
| `820B` | RT_PUSH_A | 145 | D, E, H, L | — | RW | sim |
| `8204` | RT_PUSH_HL | 43 | D, E, H, L | — | RW | sim |
| `8213` | RT_POP_HL | 40 | D, E, H, L | — | R | sim |
| `848C` | RT_PUSH_A_HL | 32 | D, E, H, L | — | RW | sim |
| `A028` | SPRITE_COR | 32 | A, B, C, D, E, H, L | C, H, N | RW | não |
| `823B` | RT_CFETCH | 30 | A, D, E, H, L | C, H, N, P/V, S, Z | RW | sim |
| `830E` | RT_POP_TEST | 28 | A, D, E, H, L | C, H, N, P/V, S, Z | R | sim |
| `8253` | RT_ADD | 25 | B, C, D, E, H, L | C, H, N | RW | sim |
| `84A4` | RT_ADD_A | 22 | B, C | — | — | não |
| `8263` | RT_SUB | 18 | A, B, C, D, E, H, L | C, H, N, P/V, S, Z | RW | não |
| `8504` | RT_CASE | 17 | A, B, C, D, E, H, L | C, H, N, P/V, S, Z | R | não |
| `A1DE` | COPY_VRAM | 17 | A, D, E, H, IX, L | — | RW | não |
| `A79D` | SPRITE_DEF | 17 | A, B, C, D, E, H, L | — | RW | não |
| `845F` | RT_STRLIT | 16 | A, B, C, D, E, H, L | C, H, N | RW | sim |
| `8475` | RT_PUSH_HL_A | 16 | D, E, H, L | — | RW | sim |
| `A3F6` | IMPRIME_STR | 15 | A, D, E, H, L | H, N, P/V, S, Z | RW | não |
| `8293` | RT_AND | 14 | A, B, C, D, E, H, L | C, H, N, P/V, S, Z | RW | sim |
| `A427` | TXT_POS | 14 | A, D, E | — | RW | sim |
| `84C1` | RT_SUB_A | 12 | B, C | — | — | não |
| `9628` | SOM_TOCA | 12 | A, B, C | C, H, N, P/V, S, Z | RW | sim |
| `8481` | RT_PUSH_HL_BC | 10 | D, E, H, L | — | RW | sim |
| `887C` | RT_ARRAY_GET | 10 | B, C, H, L | C, H, N | RW | não |
| `8275` | RT_OR | 8 | A, B, C, D, E, H, L | C, H, N, P/V, S, Z | RW | sim |
| `948C` | VRAM_PREENCHE8 | 8 | A, B, C | C, H, N, P/V, S, Z | RW | não |
| `835E` | RT_EQ | 7 | A, D, E | — | RW | não |
| `8498` | RT_INC | 7 | D, E, H, L | H, N, P/V, S, Z | RW | sim |
| `84F8` | RT_MUL_A | 7 | — | — | W | não |
| `82AB` | RT_MUL | 6 | A, B, C, D, E, H, L | C, H, N, P/V, S, Z | RW | sim |
| `8315` | RT_CMP | 6 | A, B, C, D, E, H, L | C, H, N, P/V, S, Z | R | não |
| `8379` | RT_GT | 6 | A, D, E | — | RW | não |
| `9EFF` | ESPERA_VBLANK | 6 | A | — | RW | não |
| `A08F` | RESET_PILHA | 6 | A, D, E | — | RW | não |
| `A126` | TECLA_OU_TIRO | 6 | A | — | RW | não |
| `A461` | SUB_C9 | 6 | D, E, IX | — | RW | não |
| `A707` | DESENHA_FASE | 6 | A, H, L | C, H, N, P/V, S, Z | RW | não |
| `A7F6` | TELA_INIT | 6 | A, H, L | — | RW | não |
| `8A3E` | MUS_TOCA_NOTA | 5 | A, B, C, H, IX, L | C, H, N, P/V, S, Z | RW | não |
| `9674` | BOLA_INVERTE_Y | 5 | A, B, C, D, E, H, L | C, H, N, P/V, S, Z | RW | não |
| `A064` | VDP_ESCREVE | 5 | B, C, D, E, H, L | — | R | não |

## Limitações

- Routine boundaries are candidate boundaries derived from direct CALL targets and program entries, not proven function boundaries.
- The report inventories direct local effects; it is not a complete interprocedural calling convention. Existing reviewed contracts cover VM stack depth only, not register/flag clobbers.
- The existing decoder has unsupported ED forms; they remain explicitly unknown.
- A candidate-preserved register is not a preservation guarantee unless local_effects_complete is true.
- Indirect calls, computed jumps, self-modifying code, and hardware-specific side effects are not fully modeled.
- No 68020 code is generated or validated by this analysis.
