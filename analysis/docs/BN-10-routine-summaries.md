# BN-10 — recuperação conservadora de rotinas e contratos VM

## Objetivo

A BN-09 mostrou que a análise por pontos de entrada permanecia inconclusiva quando encontrava chamadas a rotinas de jogo sem contrato. A BN-10 introduz uma tentativa conservadora de resumir essas rotinas: recuperar candidatos a entrada, percorrer seus blocos até os retornos e calcular o delta líquido da pilha virtual `DE`.

## Método

- Entradas candidatas: destinos de `CALL` direto encontrados na decodificação BN-05, mais entradas do programa.
- Sementes: contratos BN-07 marcados como revisados.
- Chamadas internas: não se percorre o corpo do destino como continuação do chamador; aplica-se o delta conhecido do resumo do destino na continuação do `CALL`.
- Inferência: só é aceita quando todos os caminhos de retorno alcançados têm delta conhecido e idêntico.
- Iteração: resumos inferidos tornam-se disponíveis para a rodada seguinte, até ponto fixo ou limite de iterações.
- Limite de rotina: se o fluxo entra em outro endereço candidato, o resumo é invalidado como inconclusivo.
- Pilha Z80 `SP`: efeitos de `CALL`, `RET`, `PUSH` e `POP` não são confundidos com a pilha virtual `DE`.

## Interpretação e cautelas

Os candidatos são heurísticos. Um destino de chamada direta é uma boa pista de entrada, mas não prova sozinho a existência de uma função isolada. Símbolos do arquivo `.sym` também podem nomear rótulos locais, dados ou pontos de compartilhamento. Por isso, a análise não usa nomes de símbolos como prova de fronteira.

A regra de fronteira é intencionalmente conservadora: pode rejeitar rotinas válidas que compartilham caudas ou saltam para rótulos internos que também recebem chamadas externas. O estado `inconclusive` significa ausência de prova suficiente, não necessariamente erro no programa original.

Os resultados não validam a semântica completa do Z80, não demonstram equilíbrio global da pilha e não constituem código nativo 68020. A análise também não interpreta aritmética arbitrária sobre `DE` como operação de pilha virtual.

## Artefatos

- `tools/routine_summaries_bn10.py`: analisador.
- `reports/routine_summaries_bn10.json`: dados detalhados por rotina.
- `reports/routine_summaries_bn10_summary.md`: resumo legível e alvos prioritários.
- `tests/test_routine_summaries_bn10.py`: testes sintéticos de retornos, chamadas, caminhos divergentes e fronteiras.

## Resultado desta execução

A análise encontrou 169 entradas candidatas: 29 contratos revisados estavam disponíveis como sementes, 67 rotinas adicionais receberam delta inferido e 79 permaneceram inconclusivas. A síntese exigiu quatro iterações de ponto fixo.

Ao reaplicar os 67 resumos inferidos à análise BN-09 dos seis pontos de entrada, os blocos consistentes passaram de 3 para 15 e os inconclusivos caíram de 80 para 68. Não apareceu conflito de profundidade. Isso é uma melhoria de cobertura, mas ainda depende da hipótese de fronteiras candidatas e não certifica os efeitos de todas as rotinas.

## Reprodução

```bash
python tools/routine_summaries_bn10.py --ir reports/ir_bn06.json --raw reports/raw_decode_bn05.json --contracts reports/rt_contracts_bn07.json --symbols reference/break_prg.sym --json reports/routine_summaries_bn10.json --summary reports/routine_summaries_bn10_summary.md
python tools/vm_stack_dataflow_bn10.py --ir reports/ir_bn06.json --contracts reports/rt_contracts_bn07.json --summaries reports/routine_summaries_bn10.json --json reports/vm_stack_dataflow_bn10.json --summary reports/vm_stack_dataflow_bn10_summary.md
python -m pytest -q
```
