# BN15 — contratos funcionais de texto, sprites, áudio e SubROM

## Objetivo

A BN15 aprofunda a auditoria iniciada na BN14. Os contratos foram confrontados com `reference/break_prg.asm`, mantendo explícitas as fronteiras externas do MSX. O verificador confirma âncoras e ordem de instruções; não executa Z80 nem valida a BIOS/SubROM.

## IMPRIME_CHAR — A309

- Consome uma célula da pilha virtual (`caractere --`).
- Lê o byte codificado, aplica a transformação indicada pelos bits de controle: bit 7 subtrai `0x60`; bit 6 aplica XOR `0x20`.
- Obtém oito bytes do glifo em `CGTABL + caractere*8`.
- Estrutura de dimensões em `0xF440..0xF443`; largura 10 e altura 10 ou 18.
- Buffer de pixels em `0xF444..0xF4F7`, 180 bytes, stride de 10 bytes. O glifo começa em `0xF44F`, com margem superior e esquerda.
- `TXT_EXPANDE_LINHA` transforma oito bits em oito pixels e avança mais dois bytes por linha. No modo alto, cada uma das oito linhas da fonte é duplicada.
- `TXT_CONTORNO` compara pixels com as cores de fundo e glifo e escreve a cor de sombra nos vizinhos. A rotina testa `0xF443`, byte alto da altura, ao escolher 100 ou 180 iterações. Como a altura é armazenada em `0xF442` e seu byte alto permanece zero, seleciona 180 iterações inclusive para a caixa 10x10. Isso é comportamento observado, não uma correção presumida.
- A chamada externa usa `IX=0x0195`, `HL=SUB_PARAMS`, e o comentário do original identifica BLTMV/TIMP. `TXT_X` avança por `TXT_ESPACO`.
- A rotina faz `DI` e depois `EI`; não restaura o estado anterior de interrupção.

## SPRITES_PARA_VRAM — 9E2F

- Usa `SPR_ATRIB` como tabela sombra em RAM e `SCROLL_Y` como deslocamento vertical.
- Configura a escrita na VRAM para a região descrita no original como `0x1FA00`.
- Primeiro grupo: 22 iterações (`B=0x58`), cada uma escreve Y ajustado por `SCROLL_Y` e converte `0xD8` em `0xD7`, depois emite três bytes com `OUTI` (quatro bytes por entrada).
- Segundo grupo: oito iterações (`B=0x28`), cada uma executa quatro `OUTI` e um `DJNZ`. Como ambos decrementam B, são oito iterações, mas apenas quatro bytes emitidos por iteração: 32 bytes (oito registros). A BN17 corrige a interpretação anterior de cinco bytes.
- Por fim, escreve `SCROLL_Y` no registro 23 do VDP.
- A BN17 confirmou registros de quatro bytes: `SPRITE_DEF` desloca o índice em dois bits (`RT_SHL` com contagem 2), e a transferência emite 22 + 8 registros, totalizando 120 bytes.

## SOM_TICK — 95F1

- Chamado por `INT_JOGO` (`CALL` em 9EED) e por `INT_MENU` (`JP` em 9EFC).
- Se `SOM_DURACAO` já for zero na entrada, retorna sem acesso ao PSG.
- Caso contrário, decrementa e armazena a duração. Se o novo valor for zero, seleciona o registro 10, escreve volume zero no canal C, limpa `SOM_PRIORIDADE` e retorna.
- Se ainda houver duração, soma `SOM_DFREQ` a `SOM_FREQ` como valor de 16 bits e escreve os bytes baixo/alto nos registros 4 e 5.
- A futura saída Paula deve ser separada da máquina de estados; preservar a ordem decremento/teste e o comportamento de término.

## COPY_PARAMS — A1B9

A rotina consome seis células por seis chamadas a `RT_POP_HL`. A ordem literal de armazenamento é:

1. primeiro pop → `0xF562`;
2. segundo pop → `0xF564`;
3. terceiro pop → `0xF56A`;
4. quarto pop → `0xF56C`;
5. quinto pop → `0xF566`;
6. sexto pop → `0xF568`.

O comentário do original descreve os argumentos como `(sx sy dx dy nx ny --)`, mas o relatório conserva também o mapeamento pop→offset para que a ordem lógica não seja presumida na tradução sem revisar os chamadores.

## EXTROM — 015F

`EXTROM` é uma entrada BIOS (`EQU 0x015F`), chamada com `IX` selecionando a função. Foram identificados no código os IDs `0x0191`, `0x0195`, `0x00D1`, `0x013D`, `0x0085`, `0x0095`, `0x009D`, `0x00C9` e `0x00CD`. Nesta etapa, apenas `0x0191` (BLTVV em `COPY_VRAM`) e `0x0195` (BLTMV segundo comentário de `IMPRIME_CHAR`) recebem interpretação funcional. Os demais permanecem desconhecidos até revisão de seus chamadores.

## Inventário textual de chamadas

- `IMPRIME_CHAR`: 3 CALL e 1 JP.
- `SPRITES_PARA_VRAM`: 2 CALL.
- `SOM_TICK`: 1 CALL e 1 JP.
- `COPY_PARAMS`: 1 CALL.
- `COPY_VRAM`: 17 CALL.
- `EXTROM`: 8 CALL e 2 JP.

Os números são contagens textuais no assembly anotado; não são prova de alcançabilidade dinâmica.

## Arquivos

- `tools/functional_contracts_bn15.py`
- `reports/functional_contracts_bn15.json`
- `reports/functional_contracts_bn15_summary.md`
- `tests/test_functional_contracts_bn15.py`

## Validação e limites

- Âncoras verificadas: 5/5 contratos.
- Testes Python da suíte completa: 85 aprovados.
- Não houve montagem VASM nem execução no WinUAE.
- O relatório não decodifica integralmente as operações Z80, não simula o VDP e não estabelece o ABI completo das rotinas BIOS/SubROM.
