# BN14 — contratos das rotinas de vídeo, sprites, texto e som

## Objetivo

Transformar a próxima seleção de rotinas importantes em contratos verificáveis contra o `reference/break_prg.asm` original. A BN14 não traduz Z80 para 68020: registra parâmetros, consumo da pilha virtual, efeitos de memória/dispositivo, dependências externas e implicações para a substituição do MSX por hardware Amiga.

## Contratos examinados

### `SPRITE_COR` — `0xA028`

Assinatura documentada: `(cor, n --)`. Consome duas células da pilha virtual. Calcula `0xF800 + 16*n` e escreve 16 bytes na tabela de cores dos sprites da VRAM, em duas transferências de oito bytes por `VRAM_PREENCHE8`. Executa `DI` antes da operação e `EI` antes de retornar; portanto não restaura o estado de interrupção anterior. Na versão Amiga, a tabela pode ser mantida em RAM nativa e consumida pelo renderer, sem imitar o protocolo de endereçamento do VDP.

### `COPY_VRAM` — `0xA1DE`

Assinatura: `(sx, sy, dx, dy, nx, ny --)`. `COPY_PARAMS` desempilha seis palavras e as coloca em `SUB_PARAMS`; a rotina chama `EXTROM` com `IX=0x0191`, função BLTVV da SubROM. Preserva `DE` em torno da chamada externa. A listagem não determina, sozinha, clipping, sobreposição nem detalhes completos do formato de pixel. O equivalente Amiga deverá ser uma cópia retangular nativa, mas esses detalhes precisam ser confirmados pelos chamadores e por testes.

### `SPRITE_DEF` — `0xA79D`

Assinatura: `(padrão, y, x, n --)`. Consome quatro células e grava padrão, Y e X na tabela sombra `SPR_ATRIB` em RAM. Não escreve diretamente na VRAM. A atualização efetiva é feita posteriormente por `SPRITES_PARA_VRAM`. Na arquitetura Amiga, manter a separação entre edição da lista de atributos e commit do quadro.

### `IMPRIME_STR` — `0xA3F6`

Assinatura: `(endereço, tamanho --)`. Consome duas células. Itera exatamente o número de caracteres indicado, lendo bytes sequenciais e chamando `IMPRIME_CHAR`; não depende de terminador NUL. A rasterização individual depende da fonte BIOS `CGTABL` e dos auxiliares gráficos, por isso esta rotina não define sozinha o aspecto final das letras.

### `SOM_TOCA` — `0x9628`

ABI em registradores: `A=prioridade`, `DE=período inicial`, `HL=variação`, `BC=duração`. Não consome a pilha virtual. Se a prioridade atual for maior ou igual à solicitada, rejeita o som. Caso aceite, atualiza `SOM_PRIORIDADE`, `SOM_DFREQ`, `SOM_FREQ`, `SOM_DURACAO` e programa volume 15 no canal C do PSG (registro 10). `SOM_TICK` faz a evolução por quadro e encerra o efeito. O port Amiga precisa preservar arbitragem por prioridade e temporização, substituindo a saída PSG por Paula.

### `SPRITES_PARA_VRAM` — `0x9E2F`

Fronteira de commit da tabela `SPR_ATRIB` para a VRAM, na região de atributos dos sprites (`0x1FA00`), incluindo o tratamento de deslocamento vertical e o registro 23 do VDP. Foi incluída como rotina de ligação entre `SPRITE_DEF` e o dispositivo, mas seu fluxo completo ainda merece uma etapa dedicada.

## Verificação automatizada

`tools/device_contracts_bn14.py` procura âncoras de instruções em ordem no assembly anotado e produz `reports/device_contracts_bn14.json` e `reports/device_contracts_bn14_summary.md`. O verificador não decodifica integralmente Z80, não simula o VDP e não prova a semântica de chamadas externas. As descrições semânticas são contratos manuais com limites explícitos.

## Próxima etapa

Auditar integralmente `IMPRIME_CHAR`, `SPRITES_PARA_VRAM`, `SOM_TICK` e `COPY_PARAMS`/`EXTROM`. Em seguida, definir estruturas de dados e rotinas nativas Amiga sem acoplar o renderer ao modelo de memória do MSX.
