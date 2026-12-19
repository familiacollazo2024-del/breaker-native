# Relatório de liveness de flags — Breaker

- Instruções/registros analisados: **5725**
- Registros opacos/desconhecidos: **366**
- Desvios JP/JR/DJNZ: **430**
- Destinos externos/não resolvidos: **4**
- Destinos fora dos endereços decodificados: **1**

## Frequência das instruções

| Instrução | Quantidade |
|---|---:|
| ld | 2375 |
| call | 1216 |
| jp | 423 |
| db | 359 |
| inc | 326 |
| ret | 145 |
| dec | 110 |
| cp | 100 |
| add | 89 |
| out | 84 |
| ex | 76 |
| and | 76 |
| or | 72 |
| pop | 60 |
| push | 57 |
| sub | 22 |
| srl | 22 |
| sla | 16 |
| di | 15 |
| ei | 14 |
| nop | 12 |
| xor | 10 |
| sbc | 9 |
| rl | 9 |
| outi | 7 |
| djnz | 5 |
| rlc | 5 |
| rr | 2 |
| jr | 2 |
| rrc | 2 |
| scf | 1 |
| lddr | 1 |
| ldir | 1 |
| set | 1 |
| in | 1 |

## Frequência em live_out

| Flag | Instruções onde está viva |
|---|---:|
| S | 4167 |
| Z | 4229 |
| H | 4062 |
| PV | 4153 |
| N | 4062 |
| C | 4271 |

## Limitações desta execução

- O grafo é construído a partir dos endereços e rótulos do disassembly anotado.
- Chamadas ainda não usam resumos interprocedurais de flags.
- RET, saltos indiretos e dados/opcodes não reconhecidos são tratados conservadoramente.
- Este relatório orienta a tradução; não certifica equivalência executável.
