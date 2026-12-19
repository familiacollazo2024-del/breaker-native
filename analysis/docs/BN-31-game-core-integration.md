# BN31 — integração inicial do núcleo lógico original

Esta revisão deixa de tratar o BN27 como programa isolado e acrescenta um módulo de jogo reutilizável ao projeto.

## O que foi integrado

- Mapa de colisão inicial 32×32 extraído dos registros originais de `BREAK.VD1`/`BREAK.VD2`, na mesma região `#1F10–#1F2F` apresentada pelo BN27.
- Estado de jogo com as mesmas unidades 8.8 usadas pelo Z80 (`BOLA_X/Y`, `BOLA_VX/VY`).
- Valores iniciais de `JOGO_INIT`: bola em `(#80,#00)`/`(#00,#90)` conforme os words originais, velocidade `(+2,+2)`, raquete em `(#80,#90)`, largura `#18` e cinco vidas.
- Port nativo C inicial das regras de movimento/clamp de `MOVE_RAQUETES`, janela de colisão de `COLISAO_RAQUETE`, direção de quique de `BOLA_INVERTE_X/Y`, classificação de células e remoção 2×2 de `ATINGE_TIJOLO`, e movimento fixo de `FISICA_BOLA`.

## Limite honesto desta revisão

Este pacote contém o núcleo lógico inicial e o mapa de colisão; ainda não é o executável integrado com o renderer AGA. A renderização de tijolos destruídos, o scroll vertical, os blocos especiais, o placar, os efeitos sonoros e a sincronização do runtime de sprites BN21 ainda precisam ser ligados ao laço principal Amiga. O módulo C foi validado com o compilador host; não foi compilado com VBCC nem executado no WinUAE.

## Âncoras do disassembly

`JOGO_INIT` `AA72`, `MOVE_RAQUETES` `9AA7`, `COLISAO_RAQUETE` `9A29`, `ATINGE_TIJOLO` `9B3B`, `FISICA_BOLA` `9C47`, `BOLA_INVERTE_Y` `9674`, `BOLA_INVERTE_X` `969D`, `DESENHA_LINHA` `A673`.

## Teste host

Execute `tests/host/test_bn31_core.sh` em ambiente com compilador C99.
