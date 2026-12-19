# BN-11 — análise de fluxo da pilha virtual DE

- Contratos manuais BN-11: 10
- Resumos automáticos filtrados adicionados: 32
- Blocos alcançados: 83
- Blocos consistentes: 12
- Blocos inconsistentes: 0
- Blocos inconclusivos: 71

## Comparação

| Métrica | BN-09 | BN-10 | BN-11 |
|---|---:|---:|---:|
| Consistentes | 3 | 15 | 12 |
| Inconsistentes | 0 | 0 | 0 |
| Inconclusivos | 80 | 68 | 71 |

## Por entrada

| Entrada | Alcançados | Consistentes | Inconsistentes | Inconclusivos |
|---|---:|---:|---:|---:|
| `BAB6` | 44 | 0 | 0 | 44 |
| `9ED2` | 20 | 0 | 0 | 20 |
| `9EF3` | 8 | 1 | 0 | 7 |
| `97D3` | 9 | 9 | 0 | 0 |
| `8A3E` | 1 | 1 | 0 | 0 |
| `8A62` | 1 | 1 | 0 | 0 |

A BN-11 prioriza correção sobre cobertura: é esperado que a quantidade de blocos inconclusivos aumente em relação à BN-10 quando uma inferência anterior não tinha modelado modificações reais de DE. Nenhum delta é presumido a partir de uma simples ausência de chamadas.
