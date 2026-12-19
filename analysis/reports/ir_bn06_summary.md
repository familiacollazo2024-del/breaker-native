# BN-06 — IR Z80 conservadora

- Instruções: 4963
- Blocos básicos: 1773
- Semântica modelada: 4897
- Conservadora/desconhecida: 66

## Efeitos por classe

- `ADD`: 40
- `ADD A`: 49
- `AND`: 76
- `CALL`: 1118
- `CP`: 98
- `DEC`: 99
- `DI`: 14
- `DJNZ`: 5
- `ED`: 66
- `EI`: 13
- `EX`: 69
- `INC`: 274
- `JP`: 382
- `JR`: 1
- `LD`: 2221
- `LDDR`: 2
- `NOP`: 3
- `OR`: 72
- `OUT`: 28
- `OUTI`: 7
- `POP`: 52
- `PUSH`: 51
- `RET`: 133
- `RL`: 9
- `RLC`: 5
- `RR`: 2
- `RRC`: 2
- `SCF`: 1
- `SET`: 1
- `SLA`: 16
- `SRL`: 22
- `SUB`: 22
- `XOR`: 10

## Limitações

- Operand parsing is conservative and is not a complete Z80 semantic specification.
- CALL/RST effects include stack push but callee register and memory effects are unknown.
- Memory addresses are classified as read/write but aliasing and exact address expressions are not resolved.
- Flags are modeled at instruction-family level; undocumented flag nuances are not certified.
- This IR is not yet suitable as a direct input to a 68020 code generator.

## Exemplos de semântica ainda não modelada

- `826D` `ED 42` — undecoded/unsupported ED opcode
- `82E7` `ED 42` — undecoded/unsupported ED opcode
- `831F` `ED 42` — undecoded/unsupported ED opcode
- `84CA` `ED 42` — undecoded/unsupported ED opcode
- `850F` `ED 42` — undecoded/unsupported ED opcode
- `858F` `ED 42` — undecoded/unsupported ED opcode
- `8858` `ED 42` — undecoded/unsupported ED opcode
- `8A53` `ED 41` — undecoded/unsupported ED opcode
- `8A5D` `ED 41` — undecoded/unsupported ED opcode
- `8A69` `ED 41` — undecoded/unsupported ED opcode
- `8A74` `ED 41` — undecoded/unsupported ED opcode
- `8A79` `ED 41` — undecoded/unsupported ED opcode
- `8A7E` `ED 41` — undecoded/unsupported ED opcode
- `8C95` `ED 41` — undecoded/unsupported ED opcode
- `8C9D` `ED 41` — undecoded/unsupported ED opcode
- `93F6` `ED 42` — undecoded/unsupported ED opcode
- `9461` `ED 79` — undecoded/unsupported ED opcode
- `9467` `ED 79` — undecoded/unsupported ED opcode
- `946A` `ED 79` — undecoded/unsupported ED opcode
- `9471` `ED 79` — undecoded/unsupported ED opcode
- `9484` `ED 79` — undecoded/unsupported ED opcode
- `9494` `ED 79` — undecoded/unsupported ED opcode
- `949A` `ED 79` — undecoded/unsupported ED opcode
- `949D` `ED 79` — undecoded/unsupported ED opcode
- `94A4` `ED 79` — undecoded/unsupported ED opcode
- `94AA` `ED 79` — undecoded/unsupported ED opcode
- `9E3C` `ED 79` — undecoded/unsupported ED opcode
- `9E42` `ED 79` — undecoded/unsupported ED opcode
- `9E44` `ED 59` — undecoded/unsupported ED opcode
- `9E48` `ED 51` — undecoded/unsupported ED opcode
