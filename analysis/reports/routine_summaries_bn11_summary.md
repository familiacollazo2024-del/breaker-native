# BN-11 — auditoria dos efeitos sobre DE

- Rotinas candidatas: 169
- Contratos revisados BN-07: 39
- Contratos manuais BN-11: 10
- Inferências automáticas rejeitadas por escrita/troca de DE: 26
- Rotinas ainda inferidas automaticamente: 32
- Rotinas inconclusivas: 104
- Chamadas diretas: 1118

## Contratos revisados nesta etapa

| Endereço | Rotina | Delta (células) | Base da revisão |
|---|---|---:|---|
| `8473` | `RT_PUSH_L_A` | +2 | ( -- zero_extend(L), zero_extend(A) ) |
| `8475` | `RT_PUSH_HL_A` | +2 | ( -- HL, zero_extend(A) ) |
| `8481` | `RT_PUSH_HL_BC` | +2 | ( -- HL, BC ) |
| `848C` | `RT_PUSH_A_HL` | +2 | ( -- zero_extend(A), HL ) |
| `8498` | `RT_INC` | +0 | ( value -- value+1 ) |
| `84A2` | `RT_ADD2` | +0 | ( value -- value+2 ) |
| `84A4` | `RT_ADD_A` | +0 | ( value -- value+A ) |
| `84A7` | `RT_ADD_BC` | +0 | ( value -- value+BC ) |
| `84C1` | `RT_SUB_A` | +0 | ( value -- value-A ) |
| `84C4` | `RT_SUB_BC` | +0 | ( value -- value-BC ) |

## Alvos prioritários

| Endereço | Símbolo | Chamadas | Estado | Delta DE |
|---|---|---:|---|---:|
| `8473` | RT_PUSH_L_A | 154 | reviewed_seed | 2 |
| `820B` | RT_PUSH_A | 145 | reviewed_seed | 1 |
| `8204` | RT_PUSH_HL | 43 | reviewed_seed | 1 |
| `8213` | RT_POP_HL | 40 | reviewed_seed | -1 |
| `848C` | RT_PUSH_A_HL | 32 | reviewed_seed | 2 |
| `A028` | SPRITE_COR | 32 | inconclusive | ? |
| `823B` | RT_CFETCH | 30 | reviewed_seed | 0 |
| `830E` | RT_POP_TEST | 28 | reviewed_seed | -1 |
| `8253` | RT_ADD | 25 | reviewed_seed | -1 |
| `84A4` | RT_ADD_A | 22 | reviewed_seed | 0 |
| `8263` | RT_SUB | 18 | reviewed_seed | -1 |
| `A79D` | SPRITE_DEF | 17 | inconclusive | ? |
| `A1DE` | COPY_VRAM | 17 | inconclusive | ? |
| `8504` | RT_CASE | 17 | inconclusive | ? |
| `8475` | RT_PUSH_HL_A | 16 | reviewed_seed | 2 |
| `845F` | RT_STRLIT | 16 | inconclusive | ? |
| `A3F6` | IMPRIME_STR | 15 | inconclusive | ? |
| `8293` | RT_AND | 14 | reviewed_seed | -1 |
| `A427` | TXT_POS | 14 | inconclusive | ? |
| `84C1` | RT_SUB_A | 12 | reviewed_seed | 0 |
| `9628` | SOM_TOCA | 12 | inferred | 0 |
| `8481` | RT_PUSH_HL_BC | 10 | reviewed_seed | 2 |
| `887C` | RT_ARRAY_GET | 10 | reviewed_seed | -1 |
| `8275` | RT_OR | 8 | reviewed_seed | -1 |
| `948C` | VRAM_PREENCHE8 | 8 | inferred | 0 |
| `8498` | RT_INC | 7 | reviewed_seed | 0 |
| `84F8` | RT_MUL_A | 7 | inconclusive | ? |
| `835E` | RT_EQ | 7 | inconclusive | ? |
| `8315` | RT_CMP | 6 | reviewed_seed | -1 |
| `A126` | TECLA_OU_TIRO | 6 | inconclusive | ? |
| `8379` | RT_GT | 6 | inconclusive | ? |
| `82AB` | RT_MUL | 6 | reviewed_seed | -1 |
| `A7F6` | TELA_INIT | 6 | inconclusive | ? |
| `A707` | DESENHA_FASE | 6 | inconclusive | ? |
| `0044` | — | 6 | not_analyzed | ? |
| `9EFF` | ESPERA_VBLANK | 6 | inferred | 0 |
| `A08F` | RESET_PILHA | 6 | inconclusive | ? |
| `A461` | SUB_C9 | 6 | inconclusive | ? |
| `00DB` | — | 6 | not_analyzed | ? |
| `8A3E` | MUS_TOCA_NOTA | 5 | inferred | 0 |
| `9674` | BOLA_INVERTE_Y | 5 | inconclusive | ? |
| `015F` | — | 5 | not_analyzed | ? |
| `A064` | VDP_ESCREVE | 5 | inconclusive | ? |
| `A0A9` | INT_LIGA_MENU | 5 | inferred | 0 |
| `822B` | RT_STORE | 4 | reviewed_seed | -2 |

## Interpretação

A BN-10 aceitava delta zero em rotinas que manipulavam DE diretamente, porque o analisador não modelava instruções Z80 arbitrárias sobre esse registrador. A BN-11 fecha essa lacuna de segurança: qualquer escrita, incremento/decremento, troca ou transferência que possa alterar DE em um caminho alcançado invalida a inferência automática. Contratos manuais explícitos são exceções documentadas e revisáveis.

O delta de uma rotina é apenas o efeito líquido sobre a profundidade da pilha de dados. Não substitui a revisão de valores, flags, memória, registradores nem a tradução 68020.

## Limitações

- Symbol labels are not assumed to be reliable function boundaries.
- Candidate-boundary crossing is deliberately conservative and can reject valid shared-tail or local-label control flow.
- Indirect/computed calls and jumps are not summarized.
- Only direct VM-DE effects from reviewed contracts or inferred routine summaries are applied.
- Automatic inference is invalidated when reachable code may modify DE; manually reviewed contracts remain explicit exceptions.
- A summary is not a proof of semantic correctness of the original disassembly or of native 68020 lowering.
- The analysis does not decode arbitrary DE register arithmetic as VM stack movement.
