# BN-07 — contratos da máquina de pilha do Breaker

## Objetivo

Separar formalmente a pilha de dados da máquina virtual da pilha de retorno do Z80 e registrar contratos de entrada/saída das rotinas runtime que já puderam ser revisadas diretamente no disassembly original.

## Modelo confirmado pelo código original

- `DE` é o ponteiro da pilha de dados de 16 bits.
- A pilha cresce para baixo. `RT_PUSH_HL` troca `DE`/`HL`, decrementa duas vezes e grava os bytes do valor; portanto, o novo `DE` aponta para o byte baixo da célula superior.
- Células são little-endian na memória Z80: byte baixo no endereço `DE`, byte alto em `DE+1`.
- `RT_POP_HL` lê esses dois bytes e avança `DE` em dois.
- `SP` é a pilha de hardware usada por `CALL`, `RET`, `PUSH` e `POP` do Z80. Ela é distinta da pilha de dados apontada por `DE`.
- `CALL`/`RET` não alteram por si só o número de células da pilha de dados; a rotina chamada pode fazê-lo.

## Contratos

O relatório `reports/rt_contracts_bn07.json` contém os contratos revisados, chamadas diretas encontradas e rotinas que permanecem sem contrato. As assinaturas usam ordem da base para o topo: `(a b -- resultado)` significa `a` abaixo de `b`, sendo `b` o topo.

Os contratos são deliberadamente conservadores. Só rotinas cuja semântica de pilha foi revisada no código ou está explicitamente documentada nas anotações são marcadas `reviewed`. Outras rotinas permanecem `unknown`, mesmo que o nome sugira sua função.

## Ferramenta

`tools/rt_contracts_bn07.py` cruza `break_prg.sym` com o decoder BN-05 para contar `CALL`/`RST` diretos por endereço e produzir JSON e resumo Markdown.

## Validação

Os testes verificam a distinção `DE`/`SP`, direção da pilha, endianess, efeitos de operações selecionadas e a regra de não inferir contratos ausentes. São testes do analisador Python; não substituem montagem Z80/68020 nem execução em WinUAE.

## Próximo passo — BN-08

Expandir os contratos com rastreamento interprocedural de `DE`, identificando rotinas chamadoras e verificando se cada chamada deixa a pilha virtual balanceada. Só depois disso gerar micro-operações nativas para o subconjunto comprovado.
