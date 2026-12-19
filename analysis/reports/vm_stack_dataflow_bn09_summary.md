# BN-09 — análise de fluxo da pilha virtual DE

- Blocos alcançados (soma por ponto de entrada): 83
- Blocos consistentes: 3
- Blocos inconsistentes: 0
- Blocos inconclusivos: 80

## Resultados por entrada

| Entrada | Blocos | Consistentes | Inconsistentes | Inconclusivos | Chamadas sem contrato |
|---|---:|---:|---:|---:|---:|
| `BAB6` | 44 | 0 | 0 | 44 | 19 |
| `9ED2` | 20 | 0 | 0 | 20 | 10 |
| `9EF3` | 8 | 0 | 0 | 8 | 3 |
| `97D3` | 9 | 1 | 0 | 8 | 5 |
| `8A3E` | 1 | 1 | 0 | 0 | 0 |
| `8A62` | 1 | 1 | 0 | 0 | 0 |

## Interpretação

- Consistente: todas as trajetórias conhecidas chegam com o mesmo delta relativo à profundidade simbólica de entrada.
- Inconsistente: existem trajetórias conhecidas que chegam ao mesmo bloco com deltas diferentes.
- Inconclusivo: ao menos uma trajetória contém chamada sem contrato, profundidade não limitada ou informação insuficiente.
- A análise não presume que a pilha esteja vazia na entrada.

## Limitações

- Only reviewed direct CALL/RST contracts contribute a known VM-stack delta.
- Calls to game routines without summaries poison the continuation state as inconclusive.
- Call-target edges are not traversed as caller fallthrough; callee bodies require separate summaries.
- The IR stack_delta field models Z80 hardware SP effects and is deliberately not used as VM DE delta.
- Raw DE register writes are not automatically interpreted as VM stack movement; DE can be a temporary/general register in generated code.
- A path-dependent set of more than max_offsets distinct depths is widened to inconclusive.
- This is not yet a complete interprocedural proof of stack balance or safety.
