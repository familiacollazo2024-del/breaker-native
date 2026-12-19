# BN-12 — inventário conservador de efeitos locais

## Objetivo

A BN-11 tornou a análise de `DE` mais segura, mas ainda não havia um inventário sistemático de quais registradores, flags e regiões abstratas de memória cada rotina toca. A BN-12 cria esse inventário para orientar a futura convenção de chamadas do núcleo 68020.

## Método

- Usa os blocos básicos e instruções da IR BN-06.
- Analisa cada entrada candidata derivada de chamadas diretas e entradas do programa.
- Reúne leituras/escritas locais de registradores, flags e memória.
- Corrige explicitamente o efeito de `EX DE,HL`, que não estava representado nos efeitos da IR.
- Reconhece `EXX` e instruções de cópia em bloco `LDI/LDD/LDIR/LDDR` como modificadoras de pares e memória.
- Não percorre o corpo do callee durante a análise do caller. Uma chamada sem contrato revisado torna o perfil incompleto.
- Lista registradores sem escrita local como candidatos a preservados; isso só pode ser tratado como preservação ABI quando `local_effects_complete` for verdadeiro.

## Interpretação

O relatório separa `local_register_writes` de `candidate_preserved_registers`. Não se deve usar a segunda lista como contrato definitivo quando há chamadas sem resumo, instruções desconhecidas, fronteiras ambíguas ou ausência de retorno alcançável.

## Limitações

Os limites de rotina são heurísticos. O decoder ainda deixa algumas instruções ED sem semântica. Chamadas indiretas, saltos computados e efeitos completos de hardware permanecem fora do escopo. Esta etapa não traduz nem valida código 68020.

## Reprodução

```bash
python tools/routine_effects_bn12.py --ir reports/ir_bn06.json --raw reports/raw_decode_bn05.json --contracts reports/rt_contracts_bn11.json --symbols reference/break_prg.sym --json reports/routine_effects_bn12.json --summary reports/routine_effects_bn12_summary.md
python -m pytest -q
```
