# Breaker Native — BN-04: decoder orientado pelo listing e CFG

## O que foi implementado

`tools/z80_cfg_bn04.py` lê o disassembly anotado e constrói um grafo de fluxo de controle conservador. Cada registro usa o endereço e a sequência de bytes do comentário do listing; o comprimento anotado valida a continuidade entre registros. O analisador reconhece instruções de fluxo (`JP`, `JR`, `CALL`, `DJNZ`, `RST`, `RET`, `RETI`, `RETN`, `HALT`) e instruções lineares conhecidas.

Entradas padrão: `9ED2`, `9EF3`, `97D3`, `8A3E`, `8A62` e `BAB6`. `CALL` e `RST` geram arestas tanto para o destino como para a continuação. Saltos condicionais geram arestas para os dois caminhos. Retornos e `HALT` encerram o bloco.

## Limites importantes

Isto ainda não é um decoder de bytes crus nem um tradutor 68020. O fonte existente contém regiões `DB` que representam bytes opacos, dados inline e trechos não decodificados. Esses registros são barreiras: o fluxo não atravessa uma região `DB` por suposição. Saltos indiretos, retornos dinâmicos, tabelas de salto e efeitos interprocedurais não são resolvidos. A contagem de alcançabilidade é, portanto, uma aproximação baseada no listing e nas entradas configuradas.

O relatório JSON registra cobertura, classes, arestas, destinos ausentes e barreiras alcançadas. Nenhum opcode desconhecido é convertido ou tratado como NOP.

## Executar

```bash
python tools/z80_cfg_bn04.py --asm src/original/break_prg.asm --sym src/original/break_prg.sym --json reports/cfg_bn04.json --summary reports/cfg_bn04_summary.md
python tests/test_cfg_bn04.py
```

A etapa seguinte deve resolver as regiões de bytes opacos usando a fonte binária original e/ou melhorar a decodificação; só depois faz sentido emitir Assembly 68020 automaticamente.
