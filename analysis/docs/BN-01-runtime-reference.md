# BN-01 — Runtime 68020 inicial

## Fonte auditado

`Breaker Amiga/src/break_prg.asm`, runtime original entre `#8204` e `#8429`.
O `LEIAME.md` do projeto confirma que `DE` aponta para uma pilha de dados de
palavras de 16 bits, iniciada em `#DF00`, e que o programa principal começa em
`#BAB6`.

## Decisao de ABI

- `A6` e o ponteiro da pilha de dados do runtime convertido.
- `A7` permanece exclusivamente como pilha de chamadas 68020.
- `A6` aponta para a palavra do topo.
- `PUSH` usa pre-decremento; `POP` usa pos-incremento.
- As palavras convertidas ficam em big-endian nativo do 68020.
- `D0-D3` e `A0-A2` sao temporarios.

A pilha original Z80 guarda cada celula como byte baixo seguido de byte alto.
A nova pilha usa words big-endian, portanto os valores devem ser convertidos na
importacao de dados ou na camada de memoria; nao se deve apontar A6 diretamente
para a antiga area de pilha Z80.

## Rotinas implementadas nesta primeira fatia

| Rotina nova | Rotina Z80 de referencia | Estado |
|---|---|---|
| `bn_stack_init` | inicializacao conceitual da pilha DE | implementada |
| `bn_push_d0`, `bn_push_d1`, `bn_pop_d0` | `RT_PUSH_HL`, `RT_PUSH_A`, `RT_POP_HL`, `RT_POP_A` (adaptacao ABI) | implementadas |
| `bn_rt_add` | `RT_ADD` `#8253` | implementada |
| `bn_rt_sub` | `RT_SUB` `#8263` | implementada |
| `bn_rt_and/or/xor/not` | `RT_AND/OR/XOR/NOT` | implementadas |
| `bn_rt_mul` | `RT_MUL` `#82AB` | implementada, low word |
| `bn_rt_divmod/div/mod` | `RT_DIVMOD/DIV/MOD` `#82D0` | implementadas para unsigned 16/16 |
| `bn_rt_cmp_u16` | `RT_CMP` `#8315` | implementada |
| `bn_rt_eq/ne/lt/gt/ge/le` | `RT_EQ..RT_LE` | implementadas, unsigned |
| `bn_rt_true/false` | `RT_TRUE/RT_FALSE` | implementadas |
| `bn_rt_inc/dec` | `RT_INC/RT_DEC` | implementadas |
| `bn_rt_shl/shr` | `RT_SHL/RT_SHR` | implementadas, contagem byte |
| `bn_rt_hibyte/lobyte` | `RT_HIBYTE/RT_LOBYTE` | implementadas |

## Pontos ainda pendentes

1. Validar sintaxe e relocacoes com `vasmm68k_mot` no ambiente de build do usuario.
2. Criar testes automatizados de equivalencia para todas as primitivas.
3. Auditar `RT_ABS`, `RT_CASE`, strings, arrays e primitivas de memoria.
4. Criar a memoria virtual/endereco logico que substituira os enderecos Z80 de 16 bits.
5. Fazer a analise de uso real das primitivas pelo programa principal, separando rotinas nao utilizadas.

## Observacoes de semantica

- As comparacoes documentadas no disassembly sao unsigned e retornam `-1` ou `0`.
- `RT_ADD` e `RT_SUB` operam modularmente em 16 bits.
- `RT_MUL` conserva os 16 bits inferiores.
- `RT_SHL/RT_SHR` usam o byte baixo da contagem; contagens de 16 ou mais zeram
  a palavra no modelo de 16 bits.
- O divisor zero no algoritmo Z80 de divisao por shift/subtract resulta em
  quociente `$FFFF` e resto igual ao dividendo; a implementacao inicial preserva
  esse comportamento.
- O 68020 nao possui os flags P/V e H do Z80. Esta fatia nao tenta simular flags
  que o runtime original nao expoe por sua interface de pilha.
