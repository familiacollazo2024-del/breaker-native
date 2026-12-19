# BN17 — recuperação do layout real da tabela de sprites

## Correção principal da BN16

`SPRITE_DEF` não usa `index * 2`. A rotina empilha o valor 2 como quantidade de deslocamentos e chama `RT_SHL`. O próprio `RT_SHL` documenta `(valor n -- valor<<n)` e executa `SLA E / RL D` repetidamente usando B como contador. Portanto, o endereço é `SPR_ATRIB + (index << 2)`, isto é, `index * 4`.

A rotina grava exatamente três bytes por registro: Y, X e padrão. O quarto byte permanece reservado/não escrito por `SPRITE_DEF`. Isso concorda com o comentário original `Y, X, padrão, - (4n)`.

## Chamadas estáticas encontradas

A auditoria encontrou 18 chamadas diretas (17 CALL e um JP de cauda), com índices estáticos cobrindo 0 a 17:

| Endereço | Índice |
|---:|---:|
| A923 | 0 |
| A934 | 1 |
| A945 | 4 |
| A956 | 5 |
| A967 | 2 |
| A978 | 3 |
| A989 | 6 |
| A99A | 7 |
| A9AB | 16 |
| A9BC | 17 |
| A9D2 | 8 |
| A9E8 | 9 |
| A9FE | 10 |
| AA14 | 11 |
| AA2A | 12 |
| AA40 | 13 |
| AA56 | 14 |
| AA6C | 15 |

O índice é recuperado do A literal imediatamente anterior ao segundo `RT_PUSH_L_A` do par que prepara os quatro argumentos. Os dois `RT_PUSH_L_A` empilham, cada um, duas células (HL e A); a rotina consome os quatro argumentos `padrão, y, x, n`.

## Tabela shadow e escritores diretos

- Base: `SPR_ATRIB = 0x94BB`.
- `TELA_INIT` preenche 128 bytes com `0xDB`.
- Capacidade: 32 registros de quatro bytes.
- Campos: Y (+0), X (+1), padrão (+2), quarto byte reservado (+3).
- `SPRITE_DEF` escreve os três primeiros campos em `base + 4*n`.
- O inventário de 24 escritas simbólicas diretas aponta para campos Y, X e padrão dos registros; os campos classificados como `reserved` não aparecem entre esses escritores.

## Contagem correta da transferência para VRAM

`OUTI` decrementa B e transmite um byte. `DJNZ` também decrementa B, mas não transmite byte.

| Grupo | B inicial | Decrementos por iteração | Bytes emitidos por iteração | Iterações | Bytes |
|---|---:|---:|---:|---:|---:|
| Primeiro, com scroll | 0x58 | 3 OUTI + DJNZ = 4 | 4 | 22 | 88 |
| Segundo, sem scroll | 0x28 | 4 OUTI + DJNZ = 5 | 4 | 8 | 32 |

Total: 120 bytes, ou 30 registros de quatro bytes. A rotina transforma Y nos registros 0–21 e copia sem transformação os registros 22–29. Os oito bytes restantes da tabela de 128 bytes (slots 30 e 31) não são enviados por `SPRITES_PARA_VRAM`.

## Contrato corrigido para o futuro renderer Amiga

1. Manter uma tabela shadow de 128 bytes com 32 slots de quatro bytes.
2. Para `SPRITE_DEF(n)`, usar offset `4*n` e gravar Y, X e padrão, preservando o quarto byte.
3. No commit equivalente, enviar 30 registros: 0–21 com ajuste de Y; 22–29 sem ajuste.
4. Aplicar soma de Y e `SCROLL_Y` em aritmética de 8 bits; substituir `0xD8` por `0xD7` no primeiro grupo.
5. Não presumir que os slots 30–31 sejam transmitidos: a rotina original não os envia.

## Limitações

A análise é estática e ancorada na listagem Z80 original. Os índices foram recuperados dos 18 pontos de chamada diretos encontrados. O inventário inclui escritores simbólicos e o escritor calculado de `SPRITE_DEF`, mas não é uma prova formal de todos os efeitos de memória possíveis no programa. Não houve execução Z80/VDP, montagem VASM nem teste no WinUAE.
