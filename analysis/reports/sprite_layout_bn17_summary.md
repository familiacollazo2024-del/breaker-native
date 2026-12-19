# BN17 — recuperação do layout real da tabela de sprites

## Correção principal da BN16

`SPRITE_DEF` não usa `index * 2`. A rotina empilha o valor 2 como quantidade de deslocamentos e chama `RT_SHL`. O próprio `RT_SHL` documenta `(valor n -- valor<<n)` e executa `SLA E / RL D` repetidamente usando B como contador. Portanto, o endereço é `SPR_ATRIB + (index << 2)`, isto é, `index * 4`.

A rotina grava exatamente três bytes por registro: Y, X e padrão. O quarto byte permanece reservado/não escrito por `SPRITE_DEF`. Isso concorda com o comentário original `Y, X, padrão, - (4n)`.

## Chamadas estáticas encontradas

- Chamadas diretas: **18**
- Índices estáticos distintos: **[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17]**
- Cobertura de 0 a 17: **True**

| CALL/JUMP | Índice |
|---:|---:|
| `A923` | 0 |
| `A934` | 1 |
| `A945` | 4 |
| `A956` | 5 |
| `A967` | 2 |
| `A978` | 3 |
| `A989` | 6 |
| `A99A` | 7 |
| `A9AB` | 16 |
| `A9BC` | 17 |
| `A9D2` | 8 |
| `A9E8` | 9 |
| `A9FE` | 10 |
| `AA14` | 11 |
| `AA2A` | 12 |
| `AA40` | 13 |
| `AA56` | 14 |
| `AA6C` | 15 |

## Inventário de escritas simbólicas

A tabela começa em `0x94BB` e TELA_INIT preenche **128 bytes** com `0xDB`.
Os escritores diretos encontrados atingem os campos Y, X e padrão de registros de 4 bytes. Os offsets são interpretados por `índice = offset // 4` e `campo = offset % 4`.

| Offset | Sprite | Campo | Símbolo |
|---:|---:|---|---|
| 18 | 4 | pattern | `D94CD` |
| 26 | 6 | pattern | `D94D5` |
| 22 | 5 | pattern | `D94D1` |
| 30 | 7 | pattern | `D94D9` |
| 2 | 0 | pattern | `D94BD` |
| 10 | 2 | pattern | `D94C5` |
| 6 | 1 | pattern | `D94C1` |
| 14 | 3 | pattern | `D94C9` |
| 1 | 0 | X | `D94BC` |
| 17 | 4 | X | `D94CC` |
| 5 | 1 | X | `D94C0` |
| 21 | 5 | X | `D94D0` |
| 0 | 0 | Y | `SPR_ATRIB` |
| 16 | 4 | Y | `D94CB` |
| 4 | 1 | Y | `D94BF` |
| 20 | 5 | Y | `D94CF` |
| 9 | 2 | X | `D94C4` |
| 25 | 6 | X | `D94D4` |
| 13 | 3 | X | `D94C8` |
| 29 | 7 | X | `D94D8` |
| 68 | 17 | Y | `D94FF` |
| 65 | 16 | X | `D94FC` |
| 68 | 17 | Y | `D94FF` |
| 66 | 16 | pattern | `D94FD` |

## Contagem correta da transferência para VRAM

| Grupo | B inicial | OUTI por iteração | DJNZ | Iterações | Bytes enviados | Registros |
|---|---:|---:|---:|---:|---:|---:|
| Primeiro (com scroll) | `58h` | 3 | 1 | 22 | 88 | 22 |
| Segundo (sem scroll) | `28h` | 4 | 1 | 8 | 32 | 8 |

**Total: 30 registros × 4 bytes = 120 bytes.** Os 8 bytes restantes da tabela de 128 bytes não são enviados por esta rotina.

A BN16 interpretou incorretamente `B=28h` como 40 bytes transmitidos. `OUTI` decrementa B, mas `DJNZ` também decrementa B sem transmitir byte. No segundo laço são cinco decrementos por iteração e apenas quatro bytes emitidos. Portanto, `28h / 5 = 8` iterações e 32 bytes, não 40.

## Contrato corrigido para a futura implementação Amiga

- Tabela shadow: 128 bytes, 32 slots de 4 bytes.
- `SPRITE_DEF(index)`: endereço `base + 4*index`; escreve Y, X, padrão; não escreve o quarto byte.
- Commit: transfere slots 0–21 com transformação de Y e slots 22–29 sem transformação.
- Total transferido: slots 0–29, 120 bytes.
- Slots 30–31: não são enviados por `SPRITES_PARA_VRAM`.
- A transformação do primeiro grupo é soma de 8 bits `Y + SCROLL_Y`; se o resultado for `D8h`, substitui por `D7h`.

## Validação e limites

- Âncoras/contagens estruturais: **aprovadas**.
- Índices de chamada extraídos apenas quando o valor A imediatamente anterior ao segundo RT_PUSH_L_A é literal.
- Testes Python verificam a leitura estática; não executam Z80 nem VDP.
- Não houve montagem VASM nem execução no WinUAE.
