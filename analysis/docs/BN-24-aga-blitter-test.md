# BN-24 — teste físico independente do Blitter AGA

## Objetivo

Fornecer um primeiro programa executável pequeno para validar o acesso aos registradores do Blitter e dois minterms fundamentais antes da integração do pipeline BN22/BN23.

## Testes

- `COPY_A_TO_D`: copia quatro palavras em duas linhas usando `BLTCON0=$09F0` e confere os quatro valores.
- `COOKIECUT`: usa máscara A, imagem B e fundo C, com `BLTCON0=$0FCA`, e confere `D=(A&B)|(~A&C)`.

Todos os operandos são alocados por `AllocMem(..., MEMF_CHIP|MEMF_CLEAR)`. O programa espera `BBUSY` antes e depois de cada operação e escreve `BLTSIZE` após configurar os demais registradores.

## Build

`tests/amiga_bn24/BUILD.BAT` chama `vc +aos68k -O2`. Requer VBCC configurado para AmigaOS 68k e headers NDK. O binário gerado é `BN24_BlitterTest`.

## Execução

Executar no CLI do AmigaOS 3.x em AGA, preferencialmente WinUAE configurado como A1200, 68020/14 MHz, 2 MB Chip RAM e 4 MB Fast RAM opcional. O teste não abre tela e não precisa dos recursos gráficos do jogo.

## Limites

A BN24 não é ainda o teste integrado BN22/BN23. Não verifica posicionamento de BOB, pré-shift, save-under, alinhamento em bordas, sincronismo com display ou sprites DMA. Também não foi compilada neste ambiente, que não contém VBCC/VASM, nem executada no WinUAE. É uma prova de hardware mínima e explícita, não uma validação concluída.
