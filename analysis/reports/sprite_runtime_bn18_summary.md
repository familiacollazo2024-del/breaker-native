# BN18 — inventário dos slots e atualização dinâmica de sprites

- Escritas simbólicas diretas na tabela: **43**
- Referências de leitura simbólicas: **7**
- Chamadas estáticas de SPRITE_DEF: **18**
- Chamadas estáticas de SPRITE_COR: **32**
- Verificações estruturais aprovadas: **5/5**

## Grupos de slots

| Slots | Grupo | Função |
|---:|---|---|
| 0–7 | paddles | duas raquetes, quatro sprites em camadas cada |
| 8–15 | scoreboard | sprites do placar de pontos, nível e vidas |
| 16–17 | ball | dois sprites sobrepostos da bola |
| 18–21 | trail | quatro sprites rotativos de rastro |
| 22–27 | unused | nenhum escritor explícito encontrado na varredura do fonte |
| 28–29 | explosion | dois sprites sobrepostos da explosão |
| 30–31 | not_committed | dentro da shadow table de 128 bytes, fora do intervalo de commit para VRAM |

## Atualização dinâmica

### Raquetes — slots 0–7

Cada raquete usa quatro sprites: dois X distintos (base −6 e base +10), repetidos em duas camadas. Todos recebem Y = RAQ_Y −6. Os padrões são atualizados por RAQ_POSICIONA:
- slots 4 e 6: A; slots 5 e 7: A+4; slots 0 e 2: A+0x20; slots 1 e 3: A+0x24.
- A assume 0 (larga), 8 (normal) ou 0x10 (estreita), conforme o comentário original.

### Placar — slots 8–15

SPRITES_PLACAR define oito registros estáticos. MOSTRA_PLACAR atualiza os bitmaps dos padrões na VRAM por VRAM_TEXTO; esta etapa não tenta reconstruir os bytes desses bitmaps.

### Bola — slots 16–17

Ambos compartilham posição. O padrão do slot 16 anima entre 0x60 e 0x76, em passos de dois; o slot 17 permanece em 0x40. No modo elevador, os dois Y passam a 0xC8.

### Rastro — slots 18–21

RASTRO_INDICE percorre quatro registros com passo 4 e máscara 0x0C. A cada disparo do divisor, o registro selecionado recebe Y/X da bola menos seis e padrão 0x48; depois os quatro padrões avançam quatro. Assim, o recém-selecionado termina em 0x4C.

### Explosão — slots 28–29

Ao destruir um tijolo, os dois registros recebem posições adjacentes (slot 29 deslocado +1,+1) e padrão 0x40. Os dois padrões avançam em passos de dois até 0x5C.

## Placar: posição inicial dos slots 8–15

`SPRITES_PLACAR` cria os oito registros com Y calculado como `0xBE + 5 = 0xC3`. Os X e padrões literais recuperados são:

| Slot | Y final | X | Padrão |
|---:|---:|---:|---:|
| 8 | `C3` | `3C` | `C0` |
| 9 | `C3` | `4C` | `C4` |
| 10 | `C3` | `5C` | `C8` |
| 11 | `C3` | `74` | `E0` |
| 12 | `C3` | `84` | `E4` |
| 13 | `C3` | `94` | `E8` |
| 14 | `C3` | `A4` | `EC` |
| 15 | `C3` | `B4` | `F0` |

## SPRITE_COR: índice de padrão, não índice de slot

A rotina `SPRITE_COR` recebe `(cor, índice_de_padrão)`, calcula `0xF800 + 16*n` e preenche 16 bytes. O índice não deve ser confundido com o slot da tabela de atributos. As 32 chamadas imediatas decodificadas (incluindo as duas configurações alternativas em B676–B70F) são:

| Chamada | Padrão | Cor |
|---:|---:|---:|
| `A879` | 0 | 13 |
| `A883` | 4 | 9 |
| `A88D` | 1 | 13 |
| `A897` | 5 | 9 |
| `A8A1` | 2 | 13 |
| `A8AB` | 6 | 9 |
| `A8B5` | 3 | 13 |
| `A8BF` | 7 | 9 |
| `A8C9` | 16 | 10 |
| `A8D3` | 17 | 14 |
| `A8DD` | 28 | 14 |
| `A8E7` | 29 | 10 |
| `A8F1` | 18 | 9 |
| `A8FB` | 19 | 13 |
| `A905` | 20 | 9 |
| `A90F` | 21 | 13 |
| `B676` | 0 | 13 |
| `B680` | 4 | 9 |
| `B68A` | 1 | 13 |
| `B694` | 5 | 9 |
| `B69E` | 2 | 14 |
| `B6A8` | 6 | 6 |
| `B6B2` | 3 | 14 |
| `B6BC` | 7 | 6 |
| `B6C9` | 2 | 13 |
| `B6D3` | 6 | 9 |
| `B6DD` | 3 | 13 |
| `B6E7` | 7 | 9 |
| `B6F1` | 0 | 14 |
| `B6FB` | 4 | 6 |
| `B705` | 1 | 14 |
| `B70F` | 5 | 6 |

As primeiras 16 chamadas estão em `SPRITES_INIT`; as 16 seguintes reconfiguram os padrões 0–7 em dois arranjos alternativos.

## Contrato de commit

- Shadow RAM: 128 bytes, 32 registros de quatro bytes.
- Commit: slots 0–29 (120 bytes). Slots 0–21 recebem ajuste de Y; slots 22–29 são copiados sem ajuste.
- Slots 30–31 não são transmitidos.

## Validação e limites

- As verificações confirmam os índices estáticos, as chamadas de cor e as âncoras do anel de rastro.
- Escritas com ponteiros calculados são incluídas somente quando o padrão de acesso está explicitamente documentado (caso do rastro).
- Não houve execução Z80/VDP, montagem VASM nem execução no WinUAE.
