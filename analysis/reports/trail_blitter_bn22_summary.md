# BN-22 — resumo de validação

- Compositor de quatro BOBs 16×16 para bitmap AGA de quatro planos.
- Geração de jobs Blitter para save-under, restauração e cookie-cut.
- Suporte a X alinhado e não alinhado a 16 pixels via pré-deslocamento dos dados.
- Sem clipping parcial; retângulos sobrepostos são rejeitados.
- Até 48 jobs por quadro; `bn22_commit_frame()` confirma o estado após a execução externa dos jobs.
- GCC host: `-std=c99 -Wall -Wextra -Werror`.
- Suíte Python: 146 aprovados.
- Não houve montagem VASM, acesso aos registradores AGA ou teste WinUAE.
