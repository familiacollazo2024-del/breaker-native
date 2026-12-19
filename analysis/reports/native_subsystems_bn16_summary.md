# BN16 — especificação inicial dos subsistemas nativos

- Âncoras verificadas: **5/5**
- Modelos executáveis: transformação de caractere, commit de sprites e estado de efeitos sonoros.
- Não é emulador Z80/MSX nem prova de equivalência de hardware.

## Contratos

| Subsistema | Fonte Z80 | Modelo BN16 | Situação |
|---|---|---|---|
| Texto | IMPRIME_CHAR A309 | transformação codificada e dimensões do glifo | parcial; fonte BIOS ainda precisa ser obtida |
| Sprites | SPRITE_DEF A79D / SPRITES_PARA_VRAM 9E2F | 30 registros de 4 bytes; 120 bytes transmitidos | layout de 4 bytes confirmado pela BN17 |
| Áudio | SOM_TOCA 9628 / SOM_TICK 95F1 | prioridade, duração, rampa e writes PSG | modelo de estado; backend Paula separado |

## Descoberta crítica: tabela de sprites

A auditoria BN17 corrigiu a interpretação inicial: `RT_SHL` recebe o número de bits, portanto o literal 2 em `SPRITE_DEF` calcula `4*n`. O registro tem quatro bytes (Y, X, padrão, reservado). O commit envia 22 registros com scroll e oito sem scroll: 120 bytes no total. Os oito bytes restantes da tabela de 128 bytes não são enviados.

## Descoberta crítica: áudio

`SOM_TOCA` aceita a duração zero e escreve volume 15; `SOM_TICK` retorna imediatamente se a duração já for zero. Portanto, duração zero pode deixar o canal ativo indefinidamente. O modelo preserva também o overflow do `INC A` usado na comparação de prioridade.

## Próximas ações

1. Recuperar os dados exatos da fonte BIOS `CGTABL` para paridade visual do texto.
2. Validar em execução a atualização de 30 registros e o tratamento dos oito bytes não transferidos.
3. Recuperar os bytes exatos de `CGTABL` para paridade visual do texto.
4. Implementar o backend Paula somente depois de validar o modelo de eventos de áudio contra os 17 efeitos documentados.

## Validação

- `IMPRIME_CHAR`: verified_ordered_anchors
- `SPRITES_PARA_VRAM`: verified_ordered_anchors
- `SPRITE_DEF`: verified_ordered_anchors
- `SOM_TICK`: verified_ordered_anchors
- `SOM_TOCA`: verified_ordered_anchors
- Os testes Python verificam os modelos de referência e as âncoras de origem.
- Não houve montagem VASM nem execução no WinUAE.
