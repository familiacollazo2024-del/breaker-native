# Breaker Native — BN-02: análise de liveness de flags

## Escopo desta entrega

Esta etapa adiciona um analisador estático conservador para o disassembly anotado
`break_prg.asm` e seu mapa `break_prg.sym`. O analisador calcula `live_in` e
`live_out` para S, Z, H, PV, N e C, usando um grafo de fluxo construído a partir
dos endereços e destinos nomeados.

## Execução

```bash
python tools/z80_flag_liveness.py src/original/break_prg.asm src/original/break_prg.sym
python tests/test_flag_liveness.py
```

Saídas padrão:
- `flag_liveness.json`: registro por endereço, instrução, sucessores e flags vivos.
- `flag_liveness_summary.md`: resumo de cobertura e limitações.

## Premissas importantes

- `LD`, `PUSH`/`POP` comuns e `INC rr`/`DEC rr` de 16 bits não alteram flags.
- `INC r`/`DEC r` alteram S/Z/H/PV/N, preservando C.
- `ADC`/`SBC` usam C; instruções de rotação pelo carry também usam C.
- `CALL` ainda não possui resumo interprocedural: é uma fronteira conservadora.
- Retornos, saltos indiretos e instruções/dados opacos são tratados de forma
  conservadora para não descartar flags potencialmente necessárias.
- Este analisador não é ainda um tradutor completo nem valida o código 68020.
  A etapa seguinte é acrescentar resumos por rotina e o seletor de templates.

## Modelo de memória escolhido para o tradutor 68020

A próxima fase adotará a imagem plana de 64 KB do Z80 em RAM, apontada por A5.
Os pares BC/DE/HL/IX/IY ficarão em words de registradores de dados com a metade
superior zerada, conforme a especificação fornecida. A conversão de endianness
será adiada até que uma estrutura/tabela seja comprovadamente estática e só de
leitura; a referência inicial permanece little-endian.

## Observação sobre o runtime BN-01

O arquivo BN-01 anterior é um protótipo independente, ainda não validado no VASM
nem diferencialmente contra as rotinas Z80. Não deve ser integrado ao jogo até
que cada primitiva seja conferida contra o código real em `src/original`.
