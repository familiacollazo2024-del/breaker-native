# BN-08 — rastreamento interprocedural conservador

## Objetivo

Cruzar chamadas diretas `CALL`/`RST` do decoder BN-05 com os contratos de pilha revisados no BN-07. O relatório distingue os efeitos da pilha de hardware Z80 (`SP`) dos efeitos da pilha virtual de dados (`DE`).

## Resultado desta versão

- 4.963 instruções decodificadas como entrada.
- 1.118 sítios de chamada direta `CALL`/`RST`.
- 401 chamadas para destinos com contrato VM revisado.
- 717 chamadas cujo efeito sobre `DE` permanece desconhecido.
- 177 destinos diretos distintos.
- 29 especificações de micro-operação derivadas dos contratos revisados.

## Regra central

Uma instrução `CALL` guarda o endereço de retorno na pilha de hardware Z80: `SP` diminui dois bytes. Isso não significa que a pilha virtual `DE` também mudou. O delta virtual só é atribuído quando existe contrato revisado para o destino chamado.

## Atribuição do chamador

O arquivo de símbolos não fornece uma tabela completa e formal de limites de funções. Por isso, `caller_nearest_symbol` indica somente o rótulo de símbolo mais próximo anterior ao sítio da chamada. Não deve ser tratado como prova de que o rótulo é o início da função que contém a chamada.

## Micro-operações

O JSON contém 29 especificações declarativas para possíveis lowering nativos. São metadados de assinatura/efeito, não código Assembly 68020. Ainda é necessário validar efeitos de registradores, flags, memória, aliasing, interrupções e comportamento de cada rotina antes de gerar código executável.

## Limitações

- Somente chamadas diretas com destino explícito são analisadas.
- Chamadas indiretas, saltos computados e retornos não convencionais permanecem fora do grafo de chamadas.
- Rotinas sem contrato não recebem delta presumido.
- Esta etapa não prova equilíbrio global da pilha `DE`, nem resolve profundidade de entrada, junções de caminhos ou recursão.
- Os 401 sítios conhecidos são sítios de chamada para rotinas com contrato; não significam que o estado da pilha do chamador foi provado.
- Não foi gerado nem montado código 68020.

## Reprodução

```bash
python tools/stack_trace_bn08.py --symbols src/original/break_prg.sym --decode reports/raw_decode_bn05.json --contracts reports/rt_contracts_bn07.json --json reports/stack_trace_bn08.json --summary reports/stack_trace_bn08_summary.md
python -m unittest discover -s tests -p 'test_*.py'
```
