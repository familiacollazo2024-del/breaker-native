# BN-13 — contratos manuais de ABI Z80

## Objetivo

Transformar a leitura da desmontagem original em contratos explícitos para as primitivas de runtime mais frequentes. A BN-12 apresentava efeitos locais de instruções; esta etapa diferencia alterações transitórias de registradores dos valores realmente observáveis na saída da rotina.

## Escopo revisado

Foram documentadas dez entradas: `RT_PUSH_HL`, `RT_PUSH_A`, `RT_POP_HL`, `RT_CFETCH`, `RT_ADD`, `RT_SUB`, `RT_PUSH_L_A`, `RT_PUSH_HL_A`, `RT_PUSH_HL_BC` e `RT_PUSH_A_HL`.

A rotina `RT_PUSH_L_A` é uma entrada de alias: executa `LD H,0` em `8473` e cai diretamente no corpo de `RT_PUSH_HL_A` em `8475`. Portanto, não deve ser tratada como uma rotina independente com corpo separado.

## Convenção

- `DE` aponta para a pilha virtual descendente, com células de 16 bits little-endian.
- `SP` é a pilha de retorno do Z80. O `CALL`/`RET` não altera por si só o delta da pilha virtual `DE`.
- Delta positivo significa push: `DE` diminui.
- Delta negativo significa pop: `DE` aumenta.

## Distinção importante

A BN-12 mede escritas locais. Uma rotina pode usar `DE` ou `HL` temporariamente e restaurar seu valor antes do retorno. Os contratos BN13 descrevem entradas, saídas e registradores preservados/clobbered no limite observável da rotina, após revisão manual das instruções no intervalo documentado.

## Validação cruzada

`tools/routine_abi_bn13.py` cruza os contratos com os símbolos, o inventário BN12 e os contratos de profundidade BN11. Qualquer símbolo ausente ou delta divergente interrompe a geração do relatório.

## Limitações

- Apenas as dez entradas listadas têm contratos manuais nesta etapa.
- Não há ainda contrato completo para todas as rotinas de jogo, BIOS ou SubROM.
- Os efeitos de memória são semânticos; não há análise completa de alias ou regiões.
- Esta etapa não traduz nem valida código 68020.

## Reprodução

```bash
python tools/routine_abi_bn13.py --contracts reference/manual_register_contracts_bn13.json --effects reports/routine_effects_bn12.json --stack-contracts reports/rt_contracts_bn11.json --symbols reference/break_prg.sym --json reports/routine_abi_bn13.json --summary reports/routine_abi_bn13_summary.md
python -m pytest -q
```
