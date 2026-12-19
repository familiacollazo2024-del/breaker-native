# BN-10 — efeito dos resumos inferidos na análise DE

- Contratos inferidos adicionados: 67
- Blocos alcançados: 83
- Blocos consistentes: 15
- Blocos inconsistentes: 0
- Blocos inconclusivos: 68

## Comparação com BN-09

| Métrica | BN-09 | BN-10 |
|---|---:|---:|
| Consistentes | 3 | 15 |
| Inconsistentes | 0 | 0 |
| Inconclusivos | 80 | 68 |

## Por entrada

| Entrada | Alcançados | Consistentes | Inconsistentes | Inconclusivos |
|---|---:|---:|---:|---:|
| `BAB6` | 44 | 2 | 0 | 42 |
| `9ED2` | 20 | 0 | 0 | 20 |
| `9EF3` | 8 | 2 | 0 | 6 |
| `97D3` | 9 | 9 | 0 | 0 |
| `8A3E` | 1 | 1 | 0 | 0 |
| `8A62` | 1 | 1 | 0 | 0 |

A redução de inconclusivos é um avanço da análise estática, não uma prova completa de equilíbrio da pilha. Os resumos inferidos dependem de fronteiras heurísticas e devem ser revisados antes de servirem como contrato definitivo.
