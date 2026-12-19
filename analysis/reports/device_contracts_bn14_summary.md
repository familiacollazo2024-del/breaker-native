# BN14 — contratos de rotinas gráficas, sprite e áudio

- Rotinas verificadas: **6/6**
- Método: conferência ordenada de âncoras no assembly anotado; contratos semânticos manuais.
- Não é emulador Z80, prova formal nem validação de VDP/BIOS/SubROM.

| Rotina | Endereço | Pilha virtual | Estado |
|---|---:|---|---|
| SPRITE_COR | A028 | (cor, n --) | verified_anchors |
| COPY_VRAM | A1DE | (sx, sy, dx, dy, nx, ny --) | verified_anchors |
| SPRITE_DEF | A79D | (padrao, y, x, n --) | verified_anchors |
| IMPRIME_STR | A3F6 | (endereco, tamanho --) | verified_anchors |
| SOM_TOCA | 9628 | register ABI; no VM data-stack arguments | verified_anchors |
| SPRITES_PARA_VRAM | 9E2F | register routine; no documented VM stack parameters | verified_anchors |

## Limites importantes

- `COPY_VRAM` depende da SubROM MSX (EXTROM 0x0191); clipping, sobreposição e formato não são determinados por esta rotina isolada.
- `SPRITE_DEF` altera a tabela sombra em RAM; `SPRITES_PARA_VRAM` é a fronteira de commit para a VRAM.
- `IMPRIME_STR` é uma string contada; o desenho de cada glifo está em `IMPRIME_CHAR` e seus auxiliares.
- `SOM_TOCA` apenas agenda/substitui um som. A evolução por quadro e o encerramento ocorrem em `SOM_TICK`.
- `SPRITE_COR` executa `DI` seguido de `EI`; não preserva o estado anterior de interrupções.

## Próximo passo sugerido

Auditar por completo `IMPRIME_CHAR`, `SPRITES_PARA_VRAM`, `SOM_TICK` e `COPY_PARAMS`/`EXTROM`, depois desenhar os equivalentes Amiga independentes do MSX.
