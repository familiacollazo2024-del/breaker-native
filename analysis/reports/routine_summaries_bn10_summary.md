# BN-10 — recuperação conservadora de rotinas e contratos VM

- Rotinas candidatas: 169
- Contratos revisados usados como sementes: 29
- Rotinas com delta inferido: 67
- Rotinas inconclusivas: 79
- Chamadas diretas: 1118
- Iterações de ponto fixo: 4

## Alvos prioritários

| Endereço | Símbolo | Chamadas | Estado | Delta DE |
|---|---|---:|---|---:|
| `8473` | RT_PUSH_L_A | 154 | inconclusive | ? |
| `820B` | RT_PUSH_A | 145 | reviewed_seed | 1 |
| `8204` | RT_PUSH_HL | 43 | reviewed_seed | 1 |
| `8213` | RT_POP_HL | 40 | reviewed_seed | -1 |
| `848C` | RT_PUSH_A_HL | 32 | inferred | 0 |
| `A028` | SPRITE_COR | 32 | inferred | -1 |
| `823B` | RT_CFETCH | 30 | reviewed_seed | 0 |
| `830E` | RT_POP_TEST | 28 | reviewed_seed | -1 |
| `8253` | RT_ADD | 25 | reviewed_seed | -1 |
| `84A4` | RT_ADD_A | 22 | inconclusive | ? |
| `8263` | RT_SUB | 18 | reviewed_seed | -1 |
| `A79D` | SPRITE_DEF | 17 | inferred | -2 |
| `A1DE` | COPY_VRAM | 17 | inconclusive | ? |
| `8504` | RT_CASE | 17 | inferred | 0 |
| `8475` | RT_PUSH_HL_A | 16 | inferred | 0 |
| `845F` | RT_STRLIT | 16 | inferred | 0 |
| `A3F6` | IMPRIME_STR | 15 | inconclusive | ? |
| `8293` | RT_AND | 14 | reviewed_seed | -1 |
| `A427` | TXT_POS | 14 | inferred | 0 |
| `84C1` | RT_SUB_A | 12 | inconclusive | ? |
| `9628` | SOM_TOCA | 12 | inferred | 0 |
| `8481` | RT_PUSH_HL_BC | 10 | inferred | 0 |
| `887C` | RT_ARRAY_GET | 10 | reviewed_seed | -1 |
| `8275` | RT_OR | 8 | reviewed_seed | -1 |
| `948C` | VRAM_PREENCHE8 | 8 | inferred | 0 |
| `8498` | RT_INC | 7 | inferred | 0 |
| `84F8` | RT_MUL_A | 7 | inconclusive | ? |
| `835E` | RT_EQ | 7 | inferred | -1 |
| `8315` | RT_CMP | 6 | reviewed_seed | -1 |
| `A126` | TECLA_OU_TIRO | 6 | inconclusive | ? |
| `8379` | RT_GT | 6 | inferred | -1 |
| `82AB` | RT_MUL | 6 | reviewed_seed | -1 |
| `A7F6` | TELA_INIT | 6 | inconclusive | ? |
| `A707` | DESENHA_FASE | 6 | inconclusive | ? |
| `0044` | — | 6 | not_analyzed | ? |
| `9EFF` | ESPERA_VBLANK | 6 | inferred | 0 |
| `A08F` | RESET_PILHA | 6 | inferred | 0 |
| `A461` | SUB_C9 | 6 | inconclusive | ? |
| `00DB` | — | 6 | not_analyzed | ? |
| `8A3E` | MUS_TOCA_NOTA | 5 | inferred | 0 |

## Limitações

- Symbol labels are not assumed to be reliable function boundaries.
- Candidate-boundary crossing is deliberately conservative and can reject valid shared-tail or local-label control flow.
- Indirect/computed calls and jumps are not summarized.
- Only direct VM-DE effects from reviewed contracts or inferred routine summaries are applied.
- A summary is not a proof of semantic correctness of the original disassembly or of native 68020 lowering.
- The analysis does not decode arbitrary DE register arithmetic as VM stack movement.
