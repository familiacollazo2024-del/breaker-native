# BN16 — especificação inicial dos subsistemas nativos

## Objetivo

Converter as descobertas BN14/BN15 em contratos executáveis de referência para texto, sprites e áudio. A etapa ainda não implementa o renderer Amiga nem acessa registradores de hardware; define fronteiras e modelos pequenos que podem ser comparados com o comportamento Z80 observado.

## Texto — `IMPRIME_CHAR` (A309)

- O código codificado sofre primeiro `-0x60` se o bit 7 estiver ativo e, depois, XOR `0x20` se o bit 6 do valor resultante estiver ativo.
- O endereço do glifo é `CGTABL + caractere*8`.
- A célula mede 10×10 ou 10×18; o buffer de staging tem 180 bytes e stride de 10.
- A transformação foi implementada em `transform_character()`.
- Ainda falta obter os bytes exatos de `CGTABL`; sem eles não há paridade visual garantida.
- A operação SubROM 0x0195 não será transportada como dependência. O renderer Amiga deverá gerar a célula nativamente.

## Sprites — `SPRITE_DEF` (A79D) e `SPRITES_PARA_VRAM` (9E2F)

O commit de quadro foi modelado literalmente: 22 grupos de quatro bytes (88 bytes), seguidos de oito grupos de cinco bytes (40 bytes), totalizando 128 bytes. No primeiro grupo, Y recebe `SCROLL_Y` em aritmética de 8 bits; se o resultado for `0xD8`, é substituído por `0xD7`. O segundo grupo é copiado sem transformação conhecida.

### Inconsistência que impede fixar a estrutura nativa

O comentário da tabela `SPR_ATRIB` descreve registros de quatro bytes (`4n`). Porém, `SPRITE_DEF` calcula o destino como `SPR_ATRIB + 2*n` e grava três bytes consecutivos. Já `SPRITES_PARA_VRAM` consome 128 bytes em strides diferentes (4 e 5). A BN16 não presume que o comentário ou uma rotina esteja correto: a divergência precisa ser resolvida rastreando todos os escritores, leitores e valores de índice. Até lá, não definir `struct Sprite` nem reescrever a tabela.

## Áudio — `SOM_TOCA` (9628) e `SOM_TICK` (95F1)

Modelo de referência em `sound_start()` e `sound_tick()`:

- Entrada de `SOM_TOCA`: A=prioridade, DE=período inicial, HL=delta, BC=duração.
- A comparação é preservada em 8 bits: `B=(A+1)&0xff`; rejeita se `SOM_PRIORIDADE >= B`.
- Na aceitação, atualiza prioridade, período, delta e duração, e escreve volume 15 no registro 10 (o código faz essa escrita duas vezes).
- `SOM_TICK` retorna sem efeito se a duração já for zero. Caso contrário decrementa. Se chega a zero, escreve volume zero e limpa prioridade. Se não, soma o delta ao período em 16 bits e escreve o byte baixo no registro 4 e o alto no 5.

### Casos-limite preservados

1. Duração zero é aceita por `SOM_TOCA`, mas `SOM_TICK` não a encerra porque retorna imediatamente. O canal pode permanecer ativo indefinidamente.
2. Prioridade `0xff` sofre overflow no `INC A` e é rejeitada por qualquer prioridade atual.
3. A rampa de período tem wrap de 16 bits.

A máquina de estados deve ser independente do backend Paula. A cadência de atualização e a conversão de período PSG para frequência/amostra Paula ainda exigem decisões e validação específicas.

## Arquivos

- `tools/native_subsystems_bn16.py` — auditoria de âncoras e modelos de referência.
- `reports/native_subsystems_bn16.json` — relatório estruturado.
- `reports/native_subsystems_bn16_summary.md` — resumo.
- `tests/test_native_subsystems_bn16.py` — testes dos modelos e das âncoras.

## Validação e limites

Os testes verificam os modelos Python e as sequências de instruções na listagem anotada. Não executam o Z80, não simulam VDP/PSG, não validam a temporização do MSX e não montam código 68020. Não houve montagem VASM nem execução no WinUAE.

## Errata BN17 — layout de sprites corrigido

A BN16 continha duas interpretações incorretas, corrigidas pela análise BN17 do `RT_SHL` e dos laços `OUTI`/`DJNZ`:

1. `SPRITE_DEF` empilha o literal `2` como **quantidade de bits** para `RT_SHL`, não como multiplicador. Como `RT_SHL` executa `SLA E / RL D` repetidamente, o endereço é `SPR_ATRIB + (n << 2)`, isto é, `SPR_ATRIB + 4*n`. O formato de quatro bytes descrito pelo comentário original é coerente: Y, X, padrão e um quarto byte não escrito por `SPRITE_DEF`.
2. No segundo laço de `SPRITES_PARA_VRAM`, cada iteração executa quatro `OUTI` e um `DJNZ`. Tanto `OUTI` quanto `DJNZ` decrementam B, mas apenas `OUTI` transmite um byte. Com B=`28h`, o laço executa oito iterações e transmite 32 bytes (oito registros), não 40 bytes. O primeiro laço transmite 88 bytes (22 registros). O total é 120 bytes, correspondentes a 30 registros de quatro bytes; os oito bytes restantes da tabela de 128 bytes não são enviados por essa rotina.

O modelo `sprite_commit()` em `tools/native_subsystems_bn16.py` e seu teste foram corrigidos no pacote BN17. Para a auditoria completa, consulte `docs/BN-17-sprite-layout.md` e `reports/sprite_layout_bn17_summary.md`.
