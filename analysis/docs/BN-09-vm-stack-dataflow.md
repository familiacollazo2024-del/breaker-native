# BN-09 — fluxo de dados da pilha virtual DE

## Objetivo

BN-09 introduz uma análise de fluxo de dados por blocos básicos para acompanhar o delta relativo da pilha virtual de dados do Breaker. Cada ponto de entrada recebe uma profundidade simbólica independente: não presumimos que a pilha esteja vazia.

## Resultado sobre os seis pontos de entrada

A execução atual alcançou 83 blocos no total (somando os seis pontos de entrada). Desses, 3 têm estado consistente e 80 são inconclusivos. Nenhum bloco foi classificado como inconsistente nesta execução.

| Entrada | Blocos alcançados | Consistentes | Inconsistentes | Inconclusivos |
|---|---:|---:|---:|---:|
| `BAB6` | 44 | 0 | 0 | 44 |
| `9ED2` | 20 | 0 | 0 | 20 |
| `9EF3` | 8 | 0 | 0 | 8 |
| `97D3` | 9 | 1 | 0 | 8 |
| `8A3E` | 1 | 1 | 0 | 0 |
| `8A62` | 1 | 1 | 0 | 0 |

O resultado não é uma prova de equilíbrio da pilha. A maioria dos caminhos entra em rotinas do jogo que ainda não possuem contrato de efeito interprocedural. O analisador propaga esse desconhecimento como inconclusivo, sem inventar um delta.

## Regras de análise

- Um `CALL`/`RST` com contrato revisado aplica o delta virtual documentado apenas ao caminho de continuação do chamador.
- A aresta para o destino da chamada não é tratada como fluxo normal do chamador.
- Uma chamada sem contrato torna a profundidade de saída desconhecida.
- Junções com mais de uma profundidade conhecida são classificadas como inconsistentes.
- Laços que geram mais de `max_offsets` profundidades distintas são alargados para inconclusivos.
- Cada entrada tem sua própria profundidade simbólica inicial.
- O campo `effects.stack_delta` da IR não é usado: ele descreve efeitos da pilha física Z80 (`SP`), não a pilha virtual (`DE`).

## Por que o analisador não interpreta cada escrita em DE como empilhamento

O disassembly mostra que `DE` também é usado como registrador temporário e ponteiro geral em partes do código. Uma escrita em `DE` não prova, isoladamente, que a pilha virtual mudou. Por isso, nesta etapa, só os contratos revisados das rotinas da máquina virtual contribuem com deltas.

## Arquivos novos

- `tools/vm_stack_dataflow_bn09.py`
- `reports/vm_stack_dataflow_bn09.json`
- `reports/vm_stack_dataflow_bn09_summary.md`
- `docs/BN-09-vm-stack-dataflow.md`
- `tests/test_vm_stack_dataflow_bn09.py`

## Limitações conhecidas

- Chamadas para rotinas do jogo sem resumo de pilha continuam tornando o caminho inconclusivo.
- Não há ainda síntese interprocedural automática dos efeitos das rotinas do jogo.
- Saltos indiretos e fluxo dependente de dados não são resolvidos por esta análise.
- Os estados são deltas relativos à profundidade simbólica de entrada, não valores absolutos do registrador DE.
- Não foi gerado nem montado Assembly 68020.
- A validação foi feita com testes Python; execução no WinUAE continua pendente.

## Reprodução

```bash
python tools/vm_stack_dataflow_bn09.py --ir reports/ir_bn06.json --contracts reports/rt_contracts_bn07.json --json reports/vm_stack_dataflow_bn09.json --summary reports/vm_stack_dataflow_bn09_summary.md
python -m pytest -q tests
```
