# BN15 — contratos funcionais de texto, sprites, áudio e SubROM

- Contratos com âncoras verificadas: **5/5**
- Método: conferência de sequências de instruções no assembly anotado e inventário textual de CALL/JP.
- Não é emulador Z80, prova formal nem validação de BIOS/SubROM/VDP.

| Rotina | Endereço | Efeito principal | Estado |
|---|---:|---|---|
| IMPRIME_CHAR | A309 | bios_font_glyph_to_msx_vram | verified_anchors |
| SPRITES_PARA_VRAM | 9E2F | vdp_sprite_attribute_frame_commit | verified_anchors |
| SOM_TICK | 95F1 | per_frame_psg_effect_state_machine | verified_anchors |
| COPY_PARAMS | A1B9 | subrom_parameter_block_builder | verified_anchors |
| EXTROM | 015F | msx_bios_subrom_dispatch_entry | verified_anchors |

## Chamadas encontradas no assembly
- `IMPRIME_CHAR`: 3 CALL, 1 JP
- `SPRITES_PARA_VRAM`: 2 CALL, 0 JP
- `SOM_TICK`: 1 CALL, 1 JP
- `COPY_PARAMS`: 1 CALL, 0 JP
- `COPY_VRAM`: 17 CALL, 0 JP
- `EXTROM`: 8 CALL, 2 JP

## Decisões e ressalvas
- `IMPRIME_CHAR` consome um caractere da pilha virtual; a rasterização usa CGTABL, buffer de 10 pixels por linha, contorno e SubROM 0x0195.
- `SPRITES_PARA_VRAM` tem dois formatos de transferência: 22 entradas com 4 bytes e 8 entradas com 5 bytes. O significado do quinto byte não foi inferido.
- `SOM_TICK` decrementa a duração antes de testar o término; quando chega a zero, silencia o canal C e limpa a prioridade. Caso contrário, soma o delta de período e escreve os registros 4 e 5.
- `COPY_PARAMS` registra a ordem exata de cada pop para o bloco SubROM; a ordem lógica dos argumentos deve ser validada nos chamadores antes da tradução.
- `EXTROM` é mantido como fronteira externa. Funções não interpretadas permanecem explicitamente desconhecidas.

## Validação
- Os testes verificam a presença e a ordem das âncoras no assembly e alguns invariantes dos contratos. Não executam instruções Z80.
- Não houve montagem VASM nem execução no WinUAE.
