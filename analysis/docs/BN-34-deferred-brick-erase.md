# BN-34 — remoção visual diferida e pontuação original

## Base no disassembly

A rotina `ATINGE_TIJOLO` (9B3B–9BC8) não soma pontos no momento do impacto. Ela verifica `APAGAR_TIJOLO`; se já existe uma remoção pendente, retorna. Caso contrário, guarda `TIJOLO_TIPO`, localiza o canto superior esquerdo do tijolo 2×2, marca as quatro células do mapa como `#FF`, grava `TIJOLO_X`/`TIJOLO_Y` e ativa `APAGAR_TIJOLO`.

Mais tarde, `LOGICA_QUADRO` (B798–B803) copia os dois meios visuais do tijolo apagado, limpa `APAGAR_TIJOLO` e só então incrementa `PONTOS`. A ordem é importante: o mapa lógico fica vazio no impacto, mas a pontuação depende da conclusão da remoção visual.

## Tradução BN34

- `BN_GameState.brick_erase_pending` representa `APAGAR_TIJOLO`.
- `pending_brick_x/y` guardam o canto superior esquerdo em coordenadas de pixel, equivalentes a `TIJOLO_X/Y`.
- `pending_brick_type` conserva o byte original `TIJOLO_TIPO`.
- `hit_brick()` recusa novo impacto enquanto há remoção pendente e deixa de somar pontos imediatamente.
- `bn_game_commit_brick_erase()` é o reconhecimento da camada de renderização após apagar os dois meios; limpa o estado pendente e soma exatamente um ponto/tijolo.

A camada AGA ainda precisa chamar `bn_game_commit_brick_erase()` somente depois de concluir a operação visual correspondente. Não há nesta revisão uma confirmação DMA real nem integração com `COPY_VRAM`.

## Testes

`tests/host/test_bn34_brick_erase.sh` e os testes anteriores do núcleo são compilados com GCC C99, `-Wall -Wextra -Werror`. Eles verificam o commit único e idempotente da pontuação. Esta validação host não substitui VBCC/VASM nem WinUAE.
