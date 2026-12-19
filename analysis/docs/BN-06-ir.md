# BN-06 — representação intermediária Z80 (IR) conservadora

## Objetivo

Transformar o resultado do decoder BN-05 numa representação explícita dos efeitos observáveis de cada instrução, além de particionar o fluxo alcançado em blocos básicos. Esta é uma camada de análise anterior à tradução para 68020; não é um emulador, uma prova formal nem um gerador de código nativo.

## Ferramentas

- `tools/z80_ir_bn06.py`: lê `reports/raw_decode_bn05.json` e gera a IR JSON e um resumo Markdown.
- `tools/z80_raw_decode_bn05.py`: decoder binário mantido no pacote. BN-06 também completa a família de opcodes de acumulador `RLCA`, `RRCA`, `RLA`, `RRA`, `DAA`, `CPL`, `SCF` e `CCF`, que estava sem mnemônico na versão anterior. Os oito opcodes foram cobertos por teste; `RST` permanece decodificado como chamada.

## Conteúdo da IR

Para cada instrução alcançada, o JSON contém:

- PC, bytes, tamanho, mnemônico, operandos, fluxo e destino;
- conjuntos de registradores lidos e escritos;
- flags lidas e escritas;
- indicadores de leitura/escrita de memória;
- delta de pilha conhecido para `PUSH`, `POP`, `CALL`, `RST`, `RET`, `RETI` e `RETN`;
- indicação `semantics_known` e nota para efeitos ainda não modelados.

Também contém uma partição em blocos básicos, com endereço inicial/final, quantidade de instruções, tipo de saída e sucessores identificados no CFG.

## Resultado gerado

- 4.963 instruções na IR.
- 1.773 blocos básicos.
- 4.897 instruções com efeitos modelados em nível de família.
- 66 instruções ED mantidas explicitamente conservadoras/desconhecidas.
- 25 testes aprovados na execução inicial; os testes adicionais de efeitos de ADD/ADC elevam o total para 27.

Os números de cobertura não significam equivalência semântica completa. `semantics_known` significa que a ferramenta possui uma regra de efeitos de família para a instrução, não que todos os detalhes do Z80 estejam formalmente verificados.

## Limitações importantes

1. A análise de operandos é conservadora e depende da forma textual emitida pelo decoder.
2. Os efeitos de `CALL`/`RST` incluem o push do endereço de retorno; efeitos do callee em registradores e memória ainda não são propagados interproceduralmente.
3. Memória é classificada como leitura/escrita, mas endereços efetivos, aliasing e dependências entre regiões ainda não são resolvidos.
4. Flags são descritas por família. Nuances de flags não documentadas e casos específicos de instruções prefixadas ainda exigem validação.
5. As 66 instruções `ED` sem semântica suportada continuam explícitas como desconhecidas; não são traduzidas silenciosamente.
6. A partição de blocos é construída sobre o CFG alcançado pelo BN-05. Saltos indiretos sem destino conhecido continuam fora do fluxo resolvido.
7. Nenhum Assembly 68020 é gerado nesta etapa. Ainda não foi feita montagem VASM nem execução em WinUAE.

## Reproduzir

```bash
python tools/z80_raw_decode_bn05.py --bin src/original/BREAK.PRG --json reports/raw_decode_bn05.json --asm reports/reachable_bn05.asm
python tools/z80_ir_bn06.py --input reports/raw_decode_bn05.json --json reports/ir_bn06.json --summary reports/ir_bn06_summary.md
python -m pytest -q tests
```

## Próxima etapa — BN-07

A próxima etapa deve aprofundar a semântica interprocedural do runtime de pilha do Breaker: identificar chamadas às rotinas `RT_*`, descrever seus contratos de entrada/saída, modelar o ponteiro DE e distinguir a pilha de dados da pilha de retorno do Z80. Em paralelo, devem ser reduzidos os efeitos desconhecidos das instruções ED antes de qualquer geração automática de 68020.
