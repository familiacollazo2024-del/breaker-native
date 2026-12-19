# BN-11 — auditoria das modificações de DE

## Por que esta etapa foi necessária

A BN-10 inferia delta zero para rotinas que não chamavam outras rotinas, desde que todos os caminhos chegassem a `RET`. Isso não era suficiente: o corpo de uma rotina pode modificar a pilha virtual diretamente por `EX DE,HL`, `DEC HL` seguido de gravações, ou outras operações sobre os registradores que contêm o ponteiro. A análise BN-10 não interpretava essas instruções como efeito de pilha. Portanto, ausência de chamadas não significa ausência de efeito sobre `DE`.

A BN-11 adiciona um filtro conservador. Se um bloco alcançado contém uma instrução que pode alterar `DE` — troca com `HL`, escrita em `D`/`E`/`DE`, incremento/decremento, `POP DE`, `EXX` ou transferência em bloco — a inferência automática é recusada. Leituras e gravações por `(DE)` isoladamente não são tratadas como mudança do próprio ponteiro.

## Revisão manual de dez rotinas

A tabela `reference/manual_contracts_bn11.json` registra os contratos e a evidência do `reference/break_prg.asm` (cópia exata de `Breaker Amiga/src/break_prg.asm` do pacote original):

| Endereço | Rotina | Delta | Efeito |
|---|---|---:|---|
| 8473 | RT_PUSH_L_A | +2 | Empilha L como célula e depois A como célula |
| 8475 | RT_PUSH_HL_A | +2 | Empilha HL e depois A |
| 8481 | RT_PUSH_HL_BC | +2 | Empilha HL e depois BC |
| 848C | RT_PUSH_A_HL | +2 | Empilha A e depois HL |
| 8498 | RT_INC | 0 | Incrementa a célula do topo in-place |
| 84A2 | RT_ADD2 | 0 | Soma 2 à célula do topo |
| 84A4 | RT_ADD_A | 0 | Soma A à célula do topo |
| 84A7 | RT_ADD_BC | 0 | Soma BC à célula do topo |
| 84C1 | RT_SUB_A | 0 | Subtrai A da célula do topo |
| 84C4 | RT_SUB_BC | 0 | Subtrai BC da célula do topo |

As quatro rotinas `RT_PUSH_*` escrevem quatro bytes abaixo do antigo `DE`, ou seja, duas células little-endian de 16 bits. As rotinas aritméticas modificam a célula existente e restauram `DE`, sem alterar a profundidade.

## Resultado

- 169 entradas candidatas.
- 39 contratos revisados disponíveis como sementes: 29 da BN-07 e 10 da revisão manual BN-11.
- 32 rotinas adicionais inferidas automaticamente após o filtro.
- 26 inferências que seriam aceitas sem o filtro foram rejeitadas por modificações de `DE` não modeladas.
- 104 rotinas permaneceram inconclusivas.
- A análise de fluxo dos seis pontos de entrada encontrou 12 blocos consistentes, 71 inconclusivos e nenhum conflito.

A BN-11 reduz a cobertura em relação à BN-10, mas elimina inferências que confundiam manipulação direta de `DE` com delta zero. A queda de 15 para 12 blocos consistentes é deliberada: a prioridade é não declarar correto o que ainda não foi modelado.

## Limitações

- O filtro é conservador, mas não é um interpretador Z80 completo; outras formas de alterar o ponteiro ainda podem exigir revisão.
- Os dez contratos manuais foram revisados contra o assembly original fornecido, mas ainda não foram comparados com execução instrumentada no MSX.
- Os resumos não descrevem efeitos completos sobre flags, memória, registradores nem chamadas indiretas.
- Nada nesta etapa gera ou valida código 68020.

## Reprodução

```bash
python tools/routine_summaries_bn11.py --ir reports/ir_bn06.json --raw reports/raw_decode_bn05.json --contracts reports/rt_contracts_bn07.json --manual reference/manual_contracts_bn11.json --symbols reference/break_prg.sym --contracts-out reports/rt_contracts_bn11.json --json reports/routine_summaries_bn11.json --summary reports/routine_summaries_bn11_summary.md
python tools/vm_stack_dataflow_bn11.py --ir reports/ir_bn06.json --contracts reports/rt_contracts_bn11.json --summaries reports/routine_summaries_bn11.json --json reports/vm_stack_dataflow_bn11.json --summary reports/vm_stack_dataflow_bn11_summary.md
python -m pytest -q
```
