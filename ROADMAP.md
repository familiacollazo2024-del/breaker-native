# O que falta para o Breaker estar completo

Lista por funcionalidade. Sem numeração sequencial: nada aqui depende de ser
"o próximo passo", e cada item é verificável jogando.

Estado do executável hoje: a cena original aparece, as duas raquetes e a bola
se movem, a física e as colisões são as originais, e o scroll vertical de
16 pixels dispara sob demanda do núcleo. É jogável de forma incompleta.

## Bloqueia "é um jogo"

- [x] **Rastro da bola** (`RASTRO_BOLA` 9DDB) e **onda do logo**
      (`TELA_TITULO` B03D). As duas vistas na gravação do original.
- [x] **Os quatro textos da tela de título.** A `CGTABL` é a fonte da BIOS
      e não está no `BREAK.PRG`; este port desenha a sua, em
      `tools/gen_font_text.py`. É a única parte visível que não vem dos
      dados originais — o mapeamento de caixa, a sombra, as cores, o avanço
      e as posições são todos lidos do assembly.
- [x] **`TELA_RECORDES`** (B121): a tabela, a inserção, a digitação do nome
      e o SCORES.BRK lido e gravado byte a byte como o original o escreve,
      o atropelo de `REC_PONTOS[8]` sobre `REC_NOMES[0]` incluído. O defeito
      do 'Z' em `LE_NOME` (A544) foi reproduzido de propósito.
- [x] **`DEMO_FASES`** (B9B2): a demonstração começa em um de quatro
      pontos — #1C38, #1A70, #1980, #1CF0, níveis 12, 19, 23 e 9 — e
      `DEMO_INDICE` (B9BA) gira entre eles, um por vez. A grade de colisão
      de cada um é lida da página, como `DESENHA_LINHA` a monta enquanto
      pinta; só a da primeira fase está compilada.
- [x] **A tela de carregamento.** `AUTOEXEC.BAS` faz `BLOAD "break.tit",R`.
      BREAK.TIT é um segundo programa Z80 (#8200-#8C00, exec #8B7E), e o
      runtime dele está nos mesmos endereços do BREAK.PRG: é o mesmo
      compilador. Ele põe SCREEN 5, carrega o `BREAK.RFF` do disco para a
      página 3, descompacta um RLE de 25600 bytes para a página 2, programa
      16 cores com `SETPLT` e copia 256×190 para a linha 14. O port faz o
      mesmo, do fluxo RLE original. Ver `BN24.4.5-break-tit-disassembly.md`.
      A única coisa que não é do original é quanto tempo fica no ar: o
      original espera o drive, aqui são três segundos puláveis.
- [x] **Tela de opções** (`TELA_OPCOES` B3F2): teclado, gamepad e mouse, um
      ou dois jogadores. Não precisava de fonte — a arte está no mapa em
      #1FC0, como a da `TELA_PONTOS` em #1F60.

- [x] **`TELA_PONTOS`** (ABD7): a tela do attract que diz o que vale cada
      bloco. Mapa #1F58 (NIVEL_VRAM menos oito linhas), o giro dos quatro
      blocos de cada faixa a cada 8 vblanks, e cinco linhas de texto de
      altura dobrada em x #69. Travada por teste, com PPM para conferir.

- [x] **A animação de Game Over** (AD44/AE08): cinco passos que dobram a
      imagem, três na altura e dois na largura, direto no bitmap da tela.
      Os comentários do disassembly sobre os dois trocam os eixos.

- [x] **Velocidade do controle.** `LE_JOYSTICK` (B860) dá ±3 nos dois eixos,
      não ±2/±1. A bola anda 2, então a ±2 a raquete nunca ganha dela e o
      jogo é injogável. Travado por teste.
- [x] **A espera de saque era invenção.** O original pausa a física pelos 100
      ticks do som `#3C` (9C4E) e segue; não há "fire para sacar".
- [x] **Ordem de `INT_JOGO`.** A física corre antes de `MOVE_RAQUETES`, e o
      modo elevador pula as colisões de raquete (9C47).

- [x] **O mapa de colisão rola com a imagem.** Era o defeito maior. No
      original `DESENHA_LINHA` (A673) pinta uma fileira da fase e, por
      `DESENHA_8_TILES` (A5F4), grava cada tile que pinta em `MAPA_TIJOLOS`;
      `VERIFICA_CELULA` (9C00) lê esse buffer como um **anel de 32 linhas**
      indexado pela linha de tela da bola mais `MAPA_DESLOC_Y`.

      Aqui `g->map` era um retrato fixo da abertura da fase. Agora é o mesmo
      anel, e `bn48_progression_frame` alimenta as duas fileiras novas no
      momento em que `LOGICA_QUADRO` (B737-B790) as prepararia.

      Medido: uma partida automática passou de 14 tijolos e nenhum scroll em
      20000 quadros para **69 tijolos, 37 janelas de scroll, nível 2 e o modo
      elevador funcionando** em 3084.

- [x] **Apagamento visual do tijolo + pontuação.** Feito em
      `src/aga/bn_brick_erase.c`: apaga as duas metades 16x8 com os tiles
      `#EE #EF` e `#FE #FF`, os mesmos que os dois `COPY_VRAM` de
      `LOGICA_QUADRO` (B7C4 e B7F7) copiam, e o loop só chama
      `bn_game_commit_brick_erase()` quando o apagamento devolve 1.
      A pontuação já segue a ordem do original.

- [x] **O mapa da física e o fundo desenhado são o mesmo nível.** Era o
      bloqueador anterior, e a causa não era o mapa: `bn40_pipeline_init()`
      recebia `0x1F10` como endereço de *pixel* e dividia por 8, desenhando a
      linha de mapa `0x3E2` enquanto a física jogava na `0x1F10`.

      O comentário de `DESENHA_LINHA` (A673) define a unidade: `v` é linha de
      mapa, o registro fica em `#8000 + ((v & #7FF8) >> 1)` e `(v & 7)` escolhe
      a linha dentro do bloco. O pipeline agora carrega `(linha de mapa, linha
      de pixel)` em vez de um endereço de 15 bits que nem conseguia
      representar `0x1F10`.

      `tests/host/test_map_matches_screen.c` trava isso: 1024/1024 células,
      `0x1F10` é a única base entre as 8192 possíveis, o pipeline começa nela,
      e toda célula de tijolo do mapa lógico é desenhada com tile de tijolo.

- [x] **Game over, vidas na tela e reinício.** O placar do original
      (`MOSTRA_PLACAR`, 9586) está na tela: pontos com o "0" final que faz o
      placar ler x10, nível e vidas, os dois últimos alinhados à direita em
      duas colunas como o `RT_STR_RIGHT` do original. Os glifos são os do
      próprio jogo, `FONTE_DIGITOS` (#91D6 do `BREAK.PRG`), extraídos por
      `tools/gen_font_digits.py`. No game over o campo congela, os pontos
      piscam e fire reinicia sem sair do programa.

- [x] **O placar é o do original, na posição do original.** `SPRITES_PLACAR`
      (A9BF) põe oito sprites 16x16 em `Y = #BE+5 = #C3 = 195`, X de 60 a 196.
      A faixa tem 16 pixels e carrega **duas linhas de texto**, porque um
      padrão 16x16 guarda caractere no topo-esquerda (+0), base-esquerda (+8),
      topo-direita (+16) e base-direita (+24) — é assim que um único sprite
      mostra o nível em cima e as vidas embaixo (`#C640` e `#C648`).

      Lê `LEVEL:02  SCORE:001160` / `BALLS:03  EB: ● ● ● ●`. Rótulos e
      círculos vêm dos padrões de sprite da própria página (`#C000 + p*8`,
      BN-20); só os dígitos são gerados, com `FONTE_DIGITOS`. Cores da tabela
      do VDP para os slots 8-15: linhas 0-3 cor 14 `#FF0`, 4-7 cor 15 `#FFF`,
      8-15 cor 0 `#000`.

- [x] **O placar fica numa faixa da cor da borda, não sobre a fase.** O campo
      ocupa as 192 primeiras linhas (24 fileiras de tiles); abaixo vem uma
      faixa lisa na cor que `TELA_INIT` (A806) passa a `COR_BORDA`, `#49`,
      que já está na paleta do mapa como um `#445` cinza-azulado. A geometria
      das raquetes confirma o 192: `RAQ2` é fixa em `Y = #B6` = 182 e seus
      sprites vão de `Y-6` a `Y+9`, terminando em 191, a última linha do
      campo.

      Com isso a linha de baixo do placar voltou à cor armazenada — **preto**,
      cor 0, como a tabela do VDP e o comentário de `MOSTRA_PLACAR` dizem.
      Ela é legível porque o fundo agora é a faixa, não a fase. A contradição
      que eu tinha registrado era minha: eu desenhava a faixa errada.

      Nenhum pen novo foi gasto: `#49` e `#00` já estão na paleta do mapa.

- [x] **Os quatro círculos `EB:` são o sistema de bônus, e funcionam.**
      `TIJOLO_EFEITO` (99D0) estava inteiro por implementar: o port dava um
      ponto por tijolo e ignorava todos os blocos especiais. Agora:

      - tijolo comum vale `TIJOLO_TIPO >> 5` **mais** o ponto que
        `LOGICA_QUADRO` dá depois do apagamento — por isso o placar anda de
        10, 20, 30 e 40, como o comentário em `PONTOS` sempre disse;
      - `#08` bloco-seta (`BLOCO_ACAO_A`), `#0A` seta diagonal
        (`BLOCO_ACAO_B`), `#0C` especial (`BLOCO_ESPECIAL`), `#0E` bônus
        (`BLOCO_BONUS`);
      - os quatro ovais acendem por XOR, cada um na sua cor (10 vermelho,
        12 verde, 9 azul, 14 amarelo); com os quatro acesos a soma dá `#2D`,
        vem **uma vida extra** e um pisca de 100 quadros, e no fim os quatro
        apagam;
      - `BLOCO_ESPECIAL` dá 25 pontos pagos de um em um a cada oito quadros,
        esconde a raquete por 1024 quadros, ou muda a largura de 8 em 8 entre
        16 e 32, voltando a 24 depois de 500 quadros.

      Pens: cinco das seis cores de sprite já estavam na paleta do mapa, então
      só o vermelho `#F00` e o verde `#0F0` gastaram pen. `resolve_pens()`
      procura cada cor na paleta antes de alocar.

- [ ] **Uma peculiaridade do original reproduzida de propósito.** Ao pagar um
      ponto de bônus, `EFEITOS_TEMPO` (98EE) incrementa **só o byte baixo** de
      `PONTOS` (`ld a,(PONTOS) / inc a / ld (PONTOS),a`), então um ponto pago
      com o byte baixo em `#FF` custa 256. Está reproduzido e tem teste. Se
      um dia se decidir que é bug do original e não comportamento, é uma
      linha.

- [ ] **Telas com texto ainda dependem da fonte do BIOS.** O que vale para o
      placar não vale para `TELA_PONTOS` (AC00) nem para os menus: esses
      escrevem com `IMPRIME_STR` -> `IMPRIME_CHAR` -> `CGTABL`, que está na
      ROM da máquina. O programa só carrega os dez glifos de dígito, e as
      letras do conjunto de tiles existem apenas dentro de ilustrações (o
      teclado com "ABC", o mouse com "1 2" da tela de opções), não como
      alfabeto. Por isso o fim de jogo pisca os pontos em vez de escrever.

## Fidelidade ao original

- [x] **A bola e as raquetes são os sprites do original.** `src/aga/bn_sprites.c`
      lê os padrões da tabela de sprites da página (`#C000 + p*8`) e desenha
      como `MOVE_RAQUETES` (9AA7) e `FISICA_BOLA` posicionam: duas camadas por
      raquete, meias em `X-6` e `X+10`, ambas em `Y-6`; padrões por largura
      vindos de `RAQ_POSICIONA` (988F); bola com a camada fixa `#40` mais os
      seis quadros `#60`..`#74`. Cores do `SPRITES_INIT` (A82E): raquetes 13
      sobre 9 (`#0FF` sobre `#00F`), bola 10 sobre 14 (`#F00` sobre `#FF0`).
      A ordem de pintura segue a prioridade de slot do MSX: bola (16-17),
      placar (8-15), raquetes (0-7).

- [ ] **Sprites por DMA de verdade.** O desenho acima é CPU, pixel a pixel,
      e os módulos `bn_sprite_runtime_bn21.*`, `bn_sprite_aga32_bn20.*` e
      `bn_sprite_assets_bn20.*` continuam fora do build. Passar para os
      sprites de hardware AGA, ou ao menos para o blitter.
      **Medido em 2026-12-13 no alvo (WinUAE A1200, 020 a 14 MHz, 2 MB
      chip + 2 MB fast): 191 linhas de 313 em média, 61% do campo; pior
      304; 2 quadros atrasados em 148.** A leitura anterior de 18 linhas
      era de um WinUAE com o 020 muito mais rápido e não vale para o
      alvo. O item é de desempenho, sim.

- [ ] **Não sobrou pen para a cor armazenada da linha de baixo do placar.** A
      região do mapa usa 59 cores, então restavam exatamente cinco pens, e os
      cinco estão ocupados pelas cores de sprite do original (`#00F`, `#0FF`,
      `#F00`, `#FF0`, `#FFF`). O preto (`#000`) que a tabela do VDP dá às
      linhas 8-15 do placar não cabe. Isso reforça o item abaixo: descobrir
      onde o jogo troca essa cor em tempo de execução.

      **Ficou mais apertado na v0.74.** O fundo nos sprites duplica três
      cores da paleta nos pens dos pares de sprite (`bn39_reserve_pens`),
      então a contagem sobe de 59 para 62 e sobram **dois** pens, não cinco.
      As 59 cores não têm uma única repetida - foi medido -, logo não há de
      onde tirar folga sem mexer na arte. Quem for resolver este item conta
      com dois pens, e `Breaker nobg` devolve os três.

- [x] **Efeitos sonoros.** Os dezessete sons do original, com os parâmetros
      que o assembly passa. `SOM_TOCA` (9628) e `SOM_TICK` (95F1) estão em
      `src/game/bn_sound.c` — uma voz, prioridade, período, variação de
      período por quadro e duração — e `src/amiga/bn_audio.c` toca isso numa
      onda quadrada de 8 bytes em dois canais da Paula.

- [x] **Música.** `MUS_INICIA` (8D0A), `MUS_TICK` (8CA7), `MUS_PROX_NOTA`
      (8A83) e `MUS_EFEITOS` (8B74) transcritos em `src/game/bn_music.c`, com
      os dados do original inteiros em `src/data/bn_music_data.c` — as duas
      músicas tocam, e a do jogo com **três vozes**, não as duas que o MSX
      consegue dispensar.

      O ruído vem de `src/game/bn_noise.c`: o LFSR de 17 bits do próprio AY,
      conferido como maximal (período 131071) e balanceado.

- [ ] **A música ainda não foi ouvida certa.** Na v0.16 saiu barulhenta e
      desafinada por causa da troca de forma de onda sem reiniciar o DMA,
      corrigido na v0.17. O WAV sintetizado do modelo soa bem, então o que
      falta verificar é só o lado da Paula.

- [x] **A taxa de quadros é medida e relatada.** `bn_frontend_frame_begin()`
      começa o relógio no topo do laço da partida, então a conta cobre o passo,
      a lógica, o apagamento e o scroll além do desenho; o fim de cada partida
      imprime a pior linha das 313 de um campo PAL e quantos quadros passaram
      de 290. Antes o relógio começava no `present` e ninguém lia o resultado.
- [ ] **Tom e ruído ao mesmo tempo.** O AY combina os dois numa voz; a Paula
      não. Quando o instrumento liga os dois (byte `[1]` = `#00`, usado pelo
      instrumento 7 do título), toca só o ruído.

- [ ] **Listas de Copper para o áudio.** O artigo do Arnaud Carré mostra como
      pré-gerar as escritas de registro por quadro em Copper e chegar a 0% de
      CPU. Aqui são meia dúzia de escritas por quadro no laço, o que não
      pesa, mas é o caminho se um dia pesar.

- [ ] **O áudio é tomado na marra.** `bn_audio` escreve direto em `DMACON` e
      nos registros `AUD0`/`AUD1` em vez de pedir os canais à `audio.device`.
      Para um jogo que já abre uma tela própria é o normal, mas é indelicado
      com o sistema.

- [ ] **Os efeitos saem de um lado só.** Um canal da Paula toca num lado;
      o 3 é da esquerda. Enquanto a música não ocupar os outros, os efeitos
      vêm só da esquerda. Trocar `BN_AUDIO_SFX_CHANNEL` move de lado.

- [ ] **Períodos muito curtos encostam no limite da Paula.** Abaixo de um
      período PSG de 31 a Paula não acompanha e a nota sai fixa em 3,5 kHz.
      Período 0 ou 1 é ultrassônico no original e sai como silêncio, que é o
      que faz o "silêncio com prioridade" da troca de jogadores funcionar.

- [ ] **O resto dos menus é mapa também.** O comentário em `NIVEL_VRAM` diz
      que os menus ocupam `#1F40`-`#1FC0`: `#1F40` o fundo de "Game Over",
      `#1F60` a tabela de recordes, `#1F80` o título, `#1FA0` a entrada de
      nome, `#1FC0` as opções. Todos renderizáveis com o pipeline, todos com
      texto que depende da `CGTABL`.

- [ ] **A demonstração.** `TELA_TITULO` espera uma tecla ou cai numa demo com
      quatro pontos de partida (`NIVEL_VRAM` em B9D3). Não portada.

- [ ] **Dois jogadores.** `bn_game_set_two_players()` existe e é testado, mas
      o frontend não oferece a opção nem lê o segundo controle. Duas
      divergências do original já conhecidas, achadas comparando `JOGO`
      (B91A) com `bn_game_init`, e **não corrigidas** de propósito — nada
      disso é alcançável enquanto o modo não existir, e mexer numa sem a
      outra pode piorar:

      - **`PROX_TROCA` começa em 0 no original** (B929/B92C) e a condição é
        `PONTOS >= PROX_TROCA` (B615, `RT_GE`). Com as duas em zero a troca
        acontece **no primeiro quadro**, e só depois `PROX_TROCA` vira 100.
        Aqui `next_player_switch` começa em 100, então a primeira troca
        espera 100 pontos. Ou seja: o original começa a partida já com os
        controles trocados.
      - **`JOGADOR_VEZ` começa em 1 no original** (B92F/B931) e alterna por
        `1 - JOGADOR_VEZ` (B621-B630). Aqui `player_turn` começa em 0 e
        alterna por XOR. A alternância é a mesma; o rótulo está invertido.

- [x] **A raquete de baixo acompanha a de cima por posição, não por entrada.**
      `JOGO_LACO` B984-B987 copia `RAQ1_X` para `RAQ2_X` todo quadro no modo
      de um jogador, **antes** de `MOVE_RAQUETES`. Espelhar só o `dx`, como
      este port fazia, não é a mesma coisa: as duas limitam-se
      independentemente (`#16..#E6` cada), então depois de qualquer uma
      encostar numa parede sozinha elas ficariam separadas para sempre.
      Hoje elas já estavam sempre iguais, então isso não muda nada visível —
      torna explícita a invariante que o original garante.

- [x] **Pausa.** O original **não tem** pausa: `JOGO_LACO` (B934-B9AF) só
  compara #1B, `INT_JOGO` (9ED2) não lê teclado, e o jogo nunca consulta
  `INTFLG` (#FC9B), onde a BIOS deposita o STOP. Foi acrescentada uma
  pausa do port na F1 (`bn_frontend_pause`), marcada como acréscimo.
  `BN_GameInput.pause` continua sem uso — a pausa não passa pelo núcleo.

## Desempenho

- [x] **Antes de otimizar: medir por partes.** Feito em 2026-12-13: seis
      etapas — `logic`, `scroll`, `copy`, `audio`, `hud`, `object` —
      fechadas por `bn_frontend_stage_mark()`, medidas em tiques de
      0,56 us e impressas em décimos de linha no resumo. A primeira
      leitura no A1200 deu 4,0 / 19,7 / 54,4 / 5,0 / 149,7 (as duas
      últimas ainda juntas), soma 232,8 linhas de 313.

- [x] **A medida do placar.** Feito em 2026-12-13: `hud` 284,6 e `object`
      175,3 de um quadro de 561 — o placar sozinho era metade. Resolvido
      desenhando a faixa uma vez numa tira de 16 linhas em Fast RAM e
      copiando os 3 840 bytes por quadro; a tira só é refeita quando o
      nível, os pontos, as vidas, os ovais, o apagamento do game over ou a
      cor da borda mudam. **Lido no A1200 em 2026-12-13: `hud` 20,5 de um
      quadro de 308** — 93% a menos, e o quadro agora cabe num campo na
      média (mas 71 de 478 quadros ainda passam, e o pior é 821).

- [x] **Medir o pico, não só a média.** Feito em 2026-12-14. A média cabe
      no campo (190 de 313) mas 182 de 944 quadros passam e o pior é
      677. O resumo agora traz, por etapa, a média, o pior quadro único
      daquela etapa e o que ela custou dentro do pior quadro de todos —
      essa última coluna soma e é o retrato de um 677. Lido no A1200 em
      2026-12-14: o pior quadro (684) é `hud` 308,3 mais `scroll` 245,9.

- [x] **Contar as remontagens da tira do placar.** Feito em 2026-12-14:
      12 de 449 quadros. O cache pega; o problema é o outro.

- [x] **A tira do placar e a página não estão em Fast RAM.** Feito em
      2026-12-14: as duas pedem `MEMF_FAST` com queda para
      `MEMF_PUBLIC`, e o resumo imprime onde cada bloco caiu pela
      `TypeOfMem()` — a página e a tira devem dizer `fast`, a tabela de
      padrões dos sprites deve dizer `chip`. Lido em 2026-12-14:
      `page fast strip fast sprites chip`. **A teoria estava errada** —
      `MEMF_PUBLIC` já devolvia Fast RAM e `hud` não melhorou. A
      mudança fica porque tira a suposição do caminho, mas não comprou
      desempenho nenhum.

- [x] **O medidor satura num campo por etapa.** Consertado em
      2026-12-14: um servidor de VBlank conta os campos e o
      `raster_tick()` devolve `campos * 35 682 + feixe`, com a
      subtração sem sinal e um travamento contra andar para trás se as
      interrupções atrasarem o servidor. Lido no A1200 em 2026-12-14: as
      etapas curtas não mudaram (`logic` 5,0, `audio` 5,3, `object`
      74,7) e o `copy` saltou de 48,4 para **999,7** — estava dobrado
      três vezes. O diagnóstico, para memória:
      `bn_frontend_stage_mark()` corrige a volta do contador de feixe
      somando um campo quando a diferença dá negativa, o que só
      funciona enquanto a etapa couber em 313 linhas. Acima disso a
      etapa é lida como o resto pequeno. Prova: `scroll worst` deu
      **312,4** em duas partidas diferentes, igual até a décima — é
      teto, não medida; `hud worst` 312,6 está no mesmo lugar. Logo não
      se sabe o que uma remontagem do placar ou uma rajada de rolagem
      custam, só que passam de um campo, e o `frame worst` de 769 é
      piso. Conserto: um relógio que não dê a volta dentro de uma
      etapa — um contador de campos num servidor de VBlank
      (`AddIntServer(INTB_VERTB)`) lido junto com o feixe dá ~33 horas
      de alcance. As médias não estão contaminadas: nenhuma etapa
      estável chega perto do teto, mas tudo que foi dito sobre picos
      precisa ser medido de novo.

- [x] **O `blit_ring` copia linha a linha.** Feito em 2026-12-14. Eram
      1 152 `CopyMem` de 40 bytes por quadro, e a etapa mede 999,7 das
      1 265 linhas do quadro — 79%, o maior pedaço por uma distância
      enorme, e sempre foi: as leituras de 37 a 87 das versões
      anteriores eram essa mesma grandeza dobrada três vezes pelo
      medidor velho. Agora são 12 a 24 chamadas, uma ou duas corridas
      por plana, com a banda de baixo num `memset` só e os filetes
      fora do laço. **Lido no A1200 em 2026-12-14: `copy` 999,7 para
      421,8 e o quadro de 1 265 para 598** — de 12,4 para 26,1 quadros
      por segundo. As 1 134 chamadas a menos valiam 32,6 us cada, uns
      457 ciclos.

- [x] **Copiar o campo só quando a fase andou.** Feito em 2026-12-14. A
      cópia move os mesmos 50 880 bytes mesmo com o cenário parado, e
      ele fica parado fora dos dezesseis passos de cada rolagem. Nos
      quadros parados a tela difere do ring só onde estavam os sprites
      do quadro anterior — eles são desenhados na tela e nunca no ring —
      então o frontend anota os blocos e os devolve do ring pelo
      Blitter. A cópia inteira volta quando a origem mudou, um tijolo
      foi apagado, a cena foi reiniciada, uma tela que não é o jogo
      desenhou por cima, ou a lista de blocos não serve. As margens
      passaram a morar no ring, o que tira 9 216 escritas de byte por
      quadro e é o que torna a tela reparável. **Lido no A1200 em
      2026-12-14: `copy` 421,8 para 131,5 e o quadro de 598 para 280**,
      a primeira média que cabe no campo de 313. A fase anda em 495 de
      1 592 quadros, 31,1%, e 31,1% de 421,8 é 131,2 contra os 131,5
      medidos: o reparo não custa nada de mensurável.

- [x] **Scroll por ponteiros de bitplane: a copia do campo acabou.**
      Feito em 2026-12-14. A tela nao guarda mais uma copia da janela:
      ela **e** uma janela de 212 linhas dentro de um buffer de 980 em
      Chip RAM, e o scroll e o `Planes[]` do BitMap andando mais o
      `RyOffset` do `RasInfo`, mostrado por `ScrollVPort()` no fim do
      quadro.

      A janela **sobe** pelo buffer, porque o original rola
      decrementando `SCROLL_Y` e a fase desce. Com 768 linhas de folga
      e cerca de uma linha de scroll em um quadro sim outro nao, a
      copia que recoloca a janela no pe do buffer sai **uma vez a cada
      ~1 400 quadros**, contra uma a cada dois. E ela e invisivel: a
      janela nova fica fora do ar ate estar inteira.

      O que sobrou por quadro: os objetos do quadro anterior devolvidos
      do ring (`moved` linhas mais abaixo do que foram desenhados), as
      linhas 0 a `moved` do ring, e a faixa do placar inteira em
      escritas diretas quando a janela andou. O tijolo apagado, que
      antes obrigava a copia inteira, agora sao 16 linhas do ring,
      guardadas como linha **fisica** porque o apagamento roda antes do
      passo de scroll.

      Nao foi preciso Copper nenhum: a faixa do placar nao precisa de
      ponteiros proprios porque o buffer de exibicao nao e o ring. As
      linhas que ela ocupa sao rascunho, reescritas com o cenario assim
      que sobem para dentro do campo.

      **Nada disto e alcancavel pela suite do host** — e tudo
      `src/amiga`, que ela nao compila por desenho. A prova e a
      leitura no A1200, e so ela. `Breaker safe` passou a fixar a
      janela alem de copiar todo quadro, entao ele e a tela da v0.50
      exatamente: se o jogo estiver certo em `safe` e errado sem ele,
      o culpado e a janela que anda.

      **Lido no A1200 em 2026-12-14, 4 112 quadros:** as copias
      inteiras cairam de 45% para **6,4%** dos quadros, a media de 273
      para **218** e os atrasados de 45% para **25%**. O tijolo
      apagado saiu da conta: 122 tijolos, nenhuma copia inteira por
      causa deles. Mas a media nao caiu para os 130 que eu estimei, e
      o motivo esta no item abaixo.

- [x] **RETRATADO: `ScrollVPort()` nao custa 298 linhas.** Eu escrevi
      isso em 2026-12-14 a partir de uma unica partida. A segunda
      partida da mesma versao da **462** pelo mesmo modelo, e um custo
      por chamada nao pode dar dois numeros. O que delata: a partida 2
      tem um terco menos movimentos de janela por quadro e o `copy`
      dela e igual (94,0 contra 90,0). Medido de verdade: algumas
      dezenas de linhas, entre 32 e 67. Fica aqui como erro de
      estimativa meu, tirado de uma amostra so.

- [x] **RESOLVIDO: a bola, as raquetes e os blocos nao piscam mais.**
      Confirmado pelo jogador em 2026-12-14 na v0.52. O defeito foi
      aberto na v0.49, provado quadro a quadro na v0.50, teve a
      metade do cenario resolvida na v0.51 (a copia do campo) e a
      metade dos objetos resolvida na v0.52 (duplo buffer). O que
      segue e o custo, nao o defeito.

- [x] **Apagar e redesenhar os objetos custa 138 das 267 linhas do
      quadro.** Medido em 2026-12-14 resolvendo as
      leituras da v0.46 e da v0.48 juntas - mesma estrutura, copia
      pela CPU, 31% e 43% de copias - como duas equacoes em duas
      incognitas:

      ```
      reparo dos objetos, por quadro     73,2 linhas
      copia inteira pela CPU            260,6   (eu dizia 357)
      copia inteira pelo Blitter        219,6   (eu dizia 321)
      ganho real do Blitter                16%  (eu dizia 10%)
      ```

      **Outra retratacao:** na v0.46 eu escrevi que "o reparo nao custa
      nada de mensuravel". A v0.46 tirou as margens do caminho da
      copia no mesmo passo, os dois efeitos se cancelaram, e o reparo
      pareceu de graca. Sao 73 linhas por quadro e sempre foram.

      Sao 168 blits de duas palavras por 16 linhas por quadro, a uns
      54 us cada. O blit em si sao 64 ciclos; o resto e o Blitter
      esperando fatia de barramento entre seis bitplanes.

      **E a janela em que um objeto nao esta na tela:**

      ```
      bola e rastro   ~100 a 130 linhas   32% a 42% do campo
      raquetes        ~144 a 188 linhas   46% a 60% do campo
      ```

      As raquetes somem por mais da metade de cada campo porque sao
      desenhadas por ultimo, depois do placar. Medido na gravacao da
      v0.51: em 909 quadros de jogo o placar cai em 1 (era 10 em 1 019
      na v0.50 - o cenario parou de piscar) e as raquetes e a bola
      caem em 15.

      **FEITO em 2026-12-14 (v0.52): duplo buffer.** O quadro e
      montado no buffer que nao esta no ar e mostrado inteiro. Os dois
      buffers tem 724 linhas cada (a folga caiu de 768 para 512: a
      copia de rebase agora e invisivel), 347 520 bytes de Chip nos
      dois e uns 458 KiB no total. Uma lista de blocos por buffer, um
      bit de `scene_dirty` e de `hud_on_screen` por buffer, a janela
      compartilhada e o atraso de cada buffer contado a parte. As
      raquetes passaram a ser desenhadas antes do placar.

      **Lido no A1200 em 2026-12-14, 1 222 quadros: media 267 contra
      as ~245 que eu previ, atrasados 34,6% contra os ~35% previstos,
      e `ScrollVPort()` em 27,8 linhas por chamada.** As partes somam
      268,1 contra a media de 267 - o modelo que a segunda partida da
      v0.51 obrigou a construir previu a leitura antes dela sair.

      **O jogador confirmou em 2026-12-14: pararam de sumir.** O
      `ScrollVPort()` honra a troca de `Planes[]`, e nao so o
      `RyOffset` - a duvida que eu tinha registrado aqui esta
      respondida pelo proprio jogo.

      O raciocinio que isto seguiu: o que o
      tornava caro era a copia inteira, que teria de rodar em quase
      todo quadro porque cada buffer esta dois quadros atras. Nao ha
      mais copia inteira. O que o duplo buffer custa hoje e um segundo
      buffer de exibicao (uns 235 KiB de Chip), as linhas novas do
      scroll escritas nos dois, e uma lista de blocos por buffer.

      De graca junto: desenhar as raquetes logo depois da bola em vez
      de depois do placar. Elas nunca encostam na faixa, entao a ordem
      do original nao se perde, e a janela delas cai de 188 para umas
      150 linhas mesmo sem o duplo buffer.

      **Depois disto, para o custo e nao para o piscar:** o canal C do
      Blitter pode ler o cenario limpo do ring enquanto o sprite e
      desenhado, o que faz fundo e sprite num passo so e dispensa
      metade dos 168 blits.

- [x] **A musica anda no compasso do quadro, e o quadro atrasa.**
      FEITO em 2026-12-14 (v0.53): a musica passou para um servidor de
      VBlank ao lado do que conta campos. Sairam os sete
      `bn_music_tick()` de mao e `bn_audio_update()` perdeu o
      parametro da musica. As trocas de cancao ficaram dentro de
      `Disable()`/`Enable()`. Falta ouvir no A1200. O relato
      original: Relatado pelo jogador
      em 2026-12-14 na v0.52: "o jogo apresenta slowdowns mas o mais
      prejudicado e a musica". E exatamente o que 34,6% de quadros
      atrasados fazem com um tick preso ao laco de desenho: naqueles
      quadros a musica anda a 25 Hz em vez de 50.

      **E o port ja sabia disso e escreveu errado assim mesmo.** O
      comentario em `menu_frame()` diz: "On the MSX the music is
      driven by the interrupt, so it plays through anything the main
      program is doing. Here it is driven by the frame loop". Pôr a
      musica no servidor de VBlank que ja existe - o que conta campos
      para o medidor - nao e so o conserto do sintoma: e **mais fiel
      ao original**, nao menos.

      `bn_music_tick()` anda por tabelas e `update_music()` so escreve
      registradores da Paula: nenhum dos dois chama o sistema, aloca
      ou espera, entao os dois cabem num servidor de interrupcao. O
      efeito sonoro fica onde esta, no laco, porque depende do estado
      do jogo - e usa o canal 3, que a musica nao toca.

      O que precisa de cuidado e `bn_music_start/stop/init`, que o
      laco chama nas trocas de cena enquanto o servidor tiqueta: isso
      pede um `Disable()/Enable()` em volta, ou um sinalizador que o
      servidor respeite.

      De brinde, saem os dez `bn_music_tick()` espalhados pelos menus
      e pelas esperas, que so existem porque cada espera tinha de
      tiquetar a musica na mao.

- [x] **84 blits para apagar os objetos onde 18 bastam.** FEITO em
      2026-12-14 (v0.53): o reparo passou a agrupar os blocos em tres
      montes - o rastro mais a bola, a raquete 1, a raquete 2 - e a
      devolver um retangulo por monte, um blit por plana. Guardas: 16
      palavras, 64 linhas, dentro da linha, e no maximo tres vezes a
      area dos blocos; fora disso cai no bloco a bloco. O resumo
      imprime `repair rects N grouped, M single`. Falta medir no
      A1200; a conta diz 66 linhas para umas 14. O raciocinio: O reparo passa bloco
      por bloco - quatorze sprites vezes seis planas - e cada blit de
      duas palavras por 16 linhas sai por uns 54 us, dos quais o blit
      em si sao 64 ciclos: o resto e esperar fatia de barramento
      entre seis bitplanes. **O que importa e o numero de blits, nao
      o de bytes.**

      Os quatorze sprites sao tres grupos que o frontend ja conhece:
      o rastro mais a bola (seis, amontoados em volta da bola), a
      raquete 1 (quatro lado a lado) e a raquete 2 (quatro lado a
      lado). Cada grupo cabe num retangulo so:

      - rastro e bola: a bola anda 2 ou 3 pixels por quadro e o
        rastro sao as quatro posicoes anteriores, entao o grupo ocupa
        uns 48 por 32 pixels - 3 ou 4 palavras por 32 linhas;
      - cada raquete: quatro celulas de 16 pixels encostadas, 5
        palavras por 16 linhas.

      **18 blits no lugar de 84**, e o reparo cai de 66 linhas para
      umas 14. Com uma guarda: se o retangulo do grupo passar de uma
      area limite - a bola saltando, o rastro esticado - volta-se ao
      bloco a bloco, que sempre esta certo.

      O desenho continua sendo um blit por sprite por plana, porque
      cada um tem o seu padrao. Para ele o caminho e outro, e maior:
      o canal C do Blitter lendo o cenario limpo do ring enquanto o
      sprite e desenhado, o que faz fundo e sprite num passo so.

- [x] **A onda quadrada tem 8 amostras por ciclo e perde os
      harmonicos 5 e 7.** FEITO em 2026-12-14 (v0.54): tres tabelas
      de 8, 16 e 32 bytes, e a nota escolhe a mais longa que a Paula
      toca, com oito contagens de histerese para o glissando nao
      estalar na fronteira. A melodia inteira (110 a 880 Hz) cai na
      de 32, com harmonicos ate o 15. Falta ouvir no A1200. O
      diagnostico: Medido em 2026-12-14 contra o video do
      original, 40 s do mesmo tema: buraco de 0,37x em 1,2-1,6 kHz,
      grave inchado 2,14x em 117 Hz, centroide 24% mais baixo. A
      causa e aritmetica: com 8 amostras o Nyquist da onda e 4f,
      entao so sobram os harmonicos 1 e 3, e o 5 e o 7 dobram para
      3f e f - o buraco e o inchaco de uma vez.

      O conserto e escolher o tamanho da tabela por nota, porque a
      Paula nao desce de 124 no periodo:

      ```
      N=32  Pa = 0,991 x P   harmonicos ate 16f   ate  888 Hz
      N=16  Pa = 1,982 x P   harmonicos ate  8f   ate 1776 Hz
      N= 8  Pa = 3,964 x P   harmonicos ate  4f   ate 3496 Hz
      ```

      Tres tabelas somam 56 bytes de Chip. `bn_audio_period_for()`
      passa a depender do N escolhido, e `chan_source()` troca de
      tabela quando a nota cruza uma fronteira - o que reinicia o DMA
      daquela voz, como ja acontece na troca de tom/ruido.

      As amostras `mixed[]` (tom mais ruido na mesma voz) ficam em 8
      por ciclo, e sao outro assunto: ali o ruido e afinado junto com
      a nota, o que o PSG nao faz, porque tem gerador de ruido
      separado e a Paula so tem um periodo por canal.

- [x] **A musica soa estranha no A1200 e normal num 68030 com JIT -
      a parte do relogio esta FECHADA.** Relatado em 2026-12-14. A
      hipotese do jogador era falta de velocidade para o motor de som,
      e a v0.57 a descartou por medida: `music missed 0 fields, worst
      gap 0` em 3536 passagens, contadas de dentro do proprio servidor,
      com o arranque fora da conta por construcao. A musica tiquetou a
      50 Hz exatos no A1200. Como o relogio e o mesmo nas duas
      maquinas, a diferenca entre o 020 e o 030 nao vem do tique.
      **O que se ouve de errado continua aberto, e o suspeito agora e
      o ruido - ver a entrada abaixo.** O registro original:

      Contra ela: a musica esta num servidor de VBlank desde a v0.53,
      e esse servidor roda porque o hardware manda. Na v0.52 o par
      `bn_music_tick` mais o update custava uns 5 linhas, 0,3 ms,
      contra os 20 ms de um campo.

      A favor dela: o teste do jogador e um fato, e o meu argumento e
      so um argumento.

      Contra o teste: "fastest possible" no WinUAE desliga o
      cycle-exact, o que muda a emulacao da Paula e nao so a
      velocidade da CPU - entao o teste troca duas coisas de uma vez.

      A v0.55 nao mediu: o proprio servidor cortava a cadeia do
      VERTB e matou o contador de campos (166 de 3477 no A1200, 5 de
      6460 no 030), levando junto todos os tempos do quadro.
      Consertado na v0.56 - os servidores devolvem zero. Ja se sabe
      pela v0.55 que o servidor custa 5,5 linhas em media e 15 no
      pior, de 313: nao e falta de tempo dentro do campo.

      A v0.56 mediu e deixou uma ambiguidade: 2788 tiques de 2901
      campos, com os 113 que faltavam podendo ser arranque ou perda.
      **A v0.57 fechou**, contando de dentro do servidor. O criterio
      que estava escrito era:

      - N = M nas duas: o servidor pega todos os campos nas duas, a
        fome esta descartada e a diferenca e da emulacao da Paula;
      - N < M so no A1200: a hipotese do jogador esta certa, e o
        `worst` diz quanto o manipulador custa.

      Ja descartado por medida: a **afinacao** (tocador rodado sem
      audio no host da as notas certas; classes de altura casam com o
      original com deslocamento 0) e o **panorama** (diferenca real,
      +0,496 contra +0,964, mas por a separacao do WinUAE em mono nao
      conserta o que se ouve).

- [x] **O ruido reiniciava o DMA do canal 18 a 36 vezes por segundo.**
      FEITO em 2026-12-14 (v0.58): o ruido ganhou um canal so dele,
      armado uma vez e nunca mais reapontado - so o volume se mexe. As
      vozes ficam com os seus canais para o tom sozinho, reapontadas
      apenas quando a nota atravessa a fronteira de uma tabela de
      quadrada. Falta ouvir no A1200. O diagnostico, medido em
      2026-12-14 com o tocador rodado no host, 3000 tiques de cada
      cancao:

      ```
      musica do jogo, 60 s
        voz A  tom 1772 tiques (vol medio 40,5/64) | ruido 1228 (24,6/64)
               237 trechos de ruido, media 104 ms
        voz B  tom 1824 tiques (vol medio 43,1/64) | ruido 1176 (19,2/64)
               294 trechos de ruido, media 80 ms
        reinicios de DMA: voz A 474, voz B 620  (~18 por segundo)

      musica do titulo
        voz C  1097 trechos de ruido em 60 s, media 1,7 tique (34 ms)
               reinicios de DMA: 1489  (~25 por segundo nessa voz so)
      ```

      **Quarenta por cento da musica do jogo e ruido**, em volume
      comparavel ao do tom.

      No PSG o bit do mixer so liga e desliga a ligacao entre o
      gerador e a saida: os geradores continuam em fase, nada e
      reatacado, e piscar o bit e um timbre. Em `update_music()` cada
      pisca troca a fonte do canal - `DMACON` desliga, `AUDxLC/LEN/PER`
      reapontam, `DMACON` religa - e a amostra recomeca do indice zero
      com o volume alto. **E um transiente por pisca, no ritmo da
      musica.**

      **O conserto, e a medida que o permite: na musica do jogo a voz C
      nao toca em nenhum dos 3000 tiques.** O canal 2 esta ocioso a
      partida inteira. Dar a ele o ruido das vozes A e B, com a tabela
      de ruido montada uma vez e o DMA nunca mais reiniciado, faz o
      pisca do mixer virar o que ele e no PSG: uma mudanca de volume.
      As duas vozes de tom ficam nos seus canais sem nenhum reinicio.

      - partida (CHANNELS = 3): A em 0, B em 1, ruido em 2, efeito em 3;
      - titulo (CHANNELS = 7, tres vozes e sem efeito): A em 0, B em 1,
        C em 2, ruido em 3. Com duas vozes pedindo ruido ao mesmo
        tempo os volumes somam, que e o que o PSG faz de qualquer jeito.

      Fica de fora deste conserto o caso tom-mais-ruido na mesma voz
      (`mixed[]`), que e a entrada seguinte.

      **O que foi feito.** Onde cada canal vai:

      ```
      partida (vozes A B)    A->0  B->1  ruido->2  efeito->3
      titulo  (vozes A B C)  A->0  B->1  C->2      ruido->3  (sem efeito)
      ```

      O canal do ruido segue a contagem de vozes da cancao, entao nunca
      cai num canal que uma voz esteja usando. Uma voz que esta so no
      ruido tem o canal do tom **abaixado a zero, nunca parado**: a
      quadrada continua girando e a volta nao custa nada.

      Tom e ruido na mesma voz passaram a tocar em dois canais, e as
      amostras `mixed[]` sairam. O PSG faz o AND dos dois geradores, o
      que nao aumenta a amplitude, entao cada lado leva metade do
      volume da voz. **Isso aposenta tambem o ultimo lugar onde o ruido
      era afinado junto com a nota** - no canal dedicado ele sempre roda
      em `BN_AUDIO_NOISE_PERIOD`, como o gerador separado do PSG. Saem
      12 KB de Chip das tres `mixed[]`.

      **A previsao** (`tools/music_fix_predict.c`), reinicios por 60 s:

      ```
                v0.57    v0.58
      titulo     2303       46
      jogo       1096       69
      ```

      A primeira previsao, escrita antes do conserto, dizia 456 para o
      titulo porque supunha que as `mixed[]` ficavam. Elas nao ficaram,
      e por isso o titulo cai muito mais do que eu tinha previsto - de
      38 reinicios por segundo para 0,8. Na partida, de ~18 para ~1,2.

      **VERIFICADO no A1200 em 2026-12-14 (v0.58): 19,6 reinicios por
      1000 tiques** - 321 em 16 373 -, entre os 23 previstos para a
      musica do jogo e os 15 do titulo, contra 365 na v0.57. Queda de
      94,6%, e o jogador: "ficou quase 100%".

- [ ] **ABERTO: o MSX e mono e o port e panoramizado.** Medido em
      2026-12-14 nas duas gravacoes, 30 s do tema de titulo:

      ```
                    L rms   R rms   L/R   correlacao L-R
      original        674     686   0,98      +0,964
      port           1269    2282   0,56      +0,496
      ```

      O PSG do MSX sai por um alto-falante so. A Paula manda os
      canais 0 e 3 para a esquerda e 1 e 2 para a direita, e nao tem
      panorama. Como a musica usa 0, 1 e 2:

      - titulo (CHANNELS = 7, tres vozes): uma voz na esquerda, duas
        na direita;
      - **partida (CHANNELS = 3, so as vozes A e B): a voz A inteira
        num ouvido e a voz B inteira no outro.** E o pior caso
        possivel, e e o que se ouve jogando.

      Nao se resolve com panorama porque a Paula nao tem. Resolve-se
      com os canais: ha quatro e a musica usa tres (duas na partida),
      entao uma voz pode tocar em dois canais ao mesmo tempo, um de
      cada lado e com metade do volume em cada, e sair centrada.

      - titulo, sem efeito sonoro: A em 0+1 (centro), B em 2
        (direita), C em 3 (esquerda) - equilibrado;
      - partida, duas vozes mais o efeito: A em 0+1 (centro), B em 2,
        efeito em 3. Ou as duas vozes centradas (A em 0+2, B em 1+3)
        com o efeito tomando um canal emprestado enquanto soa, o que
        custa um estalo e meia voz por efeito.

      **Antes de mexer no codigo, o teste barato:** por a separacao
      estereo do WinUAE em mono. Se a musica ficar certa, e isto; se
      nao ficar, o problema e outro e eu nao gastei uma versao.

- [x] **A animacao de Game Over era um slide show.** Relatada em
      2026-12-14 na v0.58, FEITA na v0.59. `bn_planar_copy_rect()` ia
      **pixel a pixel**: duas multiplicacoes, quatro deslocamentos e um
      read-modify-write por pixel por plano. A metade alta copia 224
      pixels por chamada, quatro chamadas por passo, dois passos por
      quadro: 16 128 toques de Chip por passo num 020 a 14 MHz.

      **Nao era regressao da v0.58.** O ultimo commit a tocar
      `bn_planar_copy.c` foi `510938c` e o unico a tocar
      `bn_game_over_anim.c` foi `17ac112`; a animacao sempre custou
      isto. O que mudou foi o jogador ter chegado ao Game Over.

      Dois caminhos novos: copia por bytes quando origem, destino e
      largura caem em bytes inteiros (a metade alta sempre cai), e
      `bn_planar_copy_column_pair()`, que escreve uma coluna em duas de
      uma passada - as quatro chamadas da metade larga sao dois pares
      que leem a mesma coluna, e as duas escritas caem no mesmo byte
      sete vezes em oito.

      ```
      toques de memoria   antes       depois
      metade alta       1 419 264 -> 118 272   (12,0x)
      metade larga      1 403 136 -> 760 032   (1,8x)
      passo mais caro      16 128 ->   6 786   (2,4x)
      ```

      **VERIFICADO no video de 2026-12-15 (v0.59):** a animacao ocupa de
      104,87 s a 107,37 s, 75 quadros de video para os 100 passos -
      **2,5 s contra os 2,0 s teoricos** -, e 92% dos quadros de video
      diferem do anterior (6 repetidos em 74). Numa captura a 30 Hz de
      uma animacao a 50 Hz o esperado e 100%, e um slide show de 12 Hz
      daria uns 40%. Voltou a ser animacao, a uns 40 passos por
      segundo. O que falta para os 50 e o passo largo, que ainda custa
      6 786 toques e estoura o campo de vez em quando.

- [x] **Travos ao perder uma vida, quando a bola volta ao jogo.**
      Relatado em 2026-12-14 na v0.58, medido na v0.59, causa achada
      na v0.60, FEITO na v0.61.

      **A causa:** `bn_sprite_blit_draw()` marcava a lista de blocos
      como irrecuperavel assim que um objeto passava do pe do campo, e
      isso obriga a copia do campo inteiro no quadro seguinte. A bola
      e perdida em `by >= #BC` (188); menos `BN_SPR_ORIGIN` da a linha
      de tela **182**, e 182 mais as 16 linhas do sprite da **198
      contra as 192 do campo**. Durante os dois segundos de pausa a
      bola fica parada exatamente ali e depois sobe devagar - todo
      quadro da pausa e da subida copiava o campo inteiro, 297 a 385
      linhas. A RAQ2 escapa por um triz: #B6 da a linha 176, e 176
      mais 16 da 192 certinho.

      **O conserto:** a tira do placar ja e blitada por cima daquela
      faixa mais adiante no mesmo quadro, e `restore_rect()` ja para
      no pe do campo sozinho. Entao o bloco passa a ser registrado
      normalmente, o desenho sinaliza que tocou a faixa, e o quadro
      repoe a tira por cima - um blit de tira em vez de uma copia de
      campo.

      **A medida que achou isto, e o buraco que ela expos:** a v0.60
      contou cinco motivos para a copia e todos deram **zero** dentro
      da partida, contra 516 copias. O sexto caminho - o reparo dos
      objetos desistir - eu tinha examinado na v0.59, julgado raro e
      **nao contado**. Os zeros dos outros cinco foram o que o
      apontou. Agora ele e contado como `objects`.

      **VERIFICADO no A1200 em 2026-12-15 (v0.61):**

      ```
                            v0.60         previsto    v0.61
      field copies    516/1872 (27,6%)      ~2%    13/4665 (0,28%)
        destes objects       476             ~0           0
      ball back atrasados  89/128             -       0/128
      ball back copias     85/128            ~0       0/128
      band puts                 -             -         546
      ```

      `objects` deu zero exato e a janela da volta da bola deu **zero
      atrasados em 128 quadros**. O travo acabou. As copias de campo
      ficaram sete vezes abaixo do previsto porque as marcacoes de
      cena se repetem dentro de um menu e sao consumidas uma vez so:
      375 marcacoes, 13 copias.

      **O jogo inteiro foi de 32,0% para 2,4% de quadros atrasados, e
      o quadro medio de 245 para 165 linhas.**

      O registro da medida que confirmou o travo:

      ```
                         quadros   atrasados
      janela da volta       160      110    (68,8%)
      sessao inteira       2960      722    (24,4%)
      ```

      Quase tres vezes a taxa geral. **O relato estava certo e a minha
      duvida estava errada.** O pior quadro da janela nomeia o estagio:

      ```
      worst 505 lines:  logic 3  scroll 17  copy 385  hud 20  object 78
      ```

      `copy 385` e `blit_ring()`, a copia do campo inteiro. Nao e o
      placar nem os objetos. E `field copies` esta em 21,6% dos
      quadros.

      **O que a v0.60 mede:** por que `full` fica verdadeiro. Sao
      cinco motivos e o contador nao distinguia nenhum - rebase da
      janela, salto do ring, buffer atrasado mais de 32 linhas,
      segundo tijolo apagado cedo demais, e uma tela que escreveu por
      cima. Cada marcacao suja os dois buffers e portanto vale duas
      copias. A janela da volta da bola passou a contar as copias
      dentro dela.

      O som de perda segura a prioridade #3C enquanto a bola fica
      parada, e `ball_physics` recusa mover a bola enquanto isso; o
      quadro em que o som larga a prioridade e o quadro em que a bola
      volta. **A v0.59 mede os 32 quadros seguintes a parte:**

      ```
      ball back    N frames, M late, worst W lines
        in worst    logic .. scroll .. copy .. hud .. object ..
      ```

      Se o pior quadro dessa janela nao se destacar do pior quadro
      geral (999 linhas na v0.58), entao nao ha travo proprio da volta
      da bola e o que se sente sao os 14,9% de quadros atrasados que o
      jogo ja tem - e o alvo volta a ser o `ScrollVPort()` e a
      remontagem do placar, as duas entradas abaixo.

      Suspeitos, se a janela se destacar: a remontagem do placar, que
      a perda de uma vida obriga (`hud worst 373,1`, mais que um campo
      inteiro), e o rastro da bola, que durante a pausa converge para
      um ponto e volta a se espalhar quando ela anda.

- [x] **As trocas de tela nao tinham a espiral de tijolos.** Relatado
      em 2026-12-15, FEITO na v0.62. `TRANSICAO` (AAF9) anda uma
      espiral de blocos de 16x16 copiados da VRAM (0,0), um quadro por
      bloco enquanto TEMPORIZADOR esta em #1F ou mais - lenta no
      attract, instantanea quando o jogador encerra a tela. A grade do
      original e 14x10 em 256x192 (154 blocos).

      **Corrigido na v0.63:** a v0.62 copiava de (0,0) como o original,
      mas aqui (0,0) nao e tijolo - a tela tem 320 para um mapa de 256
      e `fill_ring_margins()` pinta `BN_FIELD_X` colunas de borda lisa
      de cada lado, entao a espiral apagava a tela. A origem e a
      primeira celula do mapa, em (BN_FIELD_X, 0), e com ela a grade
      volta a ser 14 colunas como no original (11 linhas, porque esta
      tela tem 212 e nao 192): 168 blocos, 3,4 s.

- [x] **A espera ate o attract foi encurtada para 29,5 s.** Pedido em
      2026-12-15 ("no maximo 30 segundos"), FEITO na v0.64.
      `BN_MENU_TICKS` de #1E para #09: 7,6 s por tela em vez de 23,6, e
      tres telas mais duas espirais dao 29,5 s em vez de 77,4.
      Divergencia deliberada do original, a unica no attract, e
      encurta tambem o game over e os recordes.

- [x] **O attract demorava demais a comecar - NAO demorava.** Medido
      em 2026-12-15 no video do original: titulo 23,3 s contra os 23,6 s
      do port, e do titulo ate a demo 69 s contra 70,8 s. Os tempos sao
      os mesmos. O que faltava eram os 4,3 s de animacao em cada troca,
      que faziam a espera passar - ver a entrada acima.

- [ ] **Tirar o `ScrollVPort()` do caminho: 27,8 linhas por quadro.**
      Medido na v0.52, onde ele roda em todo quadro porque e ele que
      troca o buffer. O caminho ja esta desenhado: montar uma
      `UCopList` com `CMOVE` para `BPL1PTH`..`BPL6PTL`, deixar o
      `RethinkDisplay()` fundi-la na lista de hardware, achar as doze
      palavras em `ViewLord.LOFCprList` e escrever nelas por quadro.
      **A validacao que torna isto seguro:** antes de confiar na
      busca, conferir que as doze palavras encontradas valem
      exatamente os enderecos que o sistema acabou de programar. Se
      nao valerem, nao usar - o `ScrollVPort()` fica como caminho de
      reserva, e o jogo nunca perde a imagem por causa disto.

- [x] **A borda cinza faltava em cima e embaixo.** Visto pelo usuário em
      2026-12-19, comparando com a gravação do original.

      **Medido antes de mexer.** Coluna central do quadro do MSX
      (`jogo.mp4`, 3:00): cinza `#515151` de y=1 a 32, imagem de 36 a
      530, cinza de novo de 531 a 583. No port, a mesma coluna:
      `#000000` acima e abaixo da imagem. As laterais já estavam
      certas - são 32 pixels reais dos 320 e vivem nos bitplanes,
      escritos por `fill_margins`. Acima e abaixo **não há bitplane
      nenhum**: o que aparece ali é COLOR00, e COLOR00 era o pen 0 da
      imagem, preto.

      **O conserto é de duas instruções e não custa quadro nenhum.** A
      lista de Copper dos sprites de fundo já existe desde a v0.74, e
      agora leva um `CMOVE` de COLOR00 na primeira linha da imagem e
      outro na linha seguinte à última.

      Mas a ordem importa, e a primeira tentativa só acertou embaixo:
      **o sistema carrega COLOR00 do ColorMap no topo do quadro**,
      antes de a imagem começar, então deixar preto ali pinta a faixa
      de cima de preto faça o Copper o que fizer. A inversão é que
      resolve: **o pen 0 passa a ser a cor da borda** e o preto é que
      é a exceção, escrita pelo Copper durante as 212 linhas da
      imagem e retirada no pé. Com `Breaker nobg` não há Copper para
      escrever o preto de volta, e por isso o pen 0 fica como a
      paleta do mapa o fez.

      **Conferido no A1200 emulado**, medindo a mesma coluna central:
      `#000000` virou `#444455` - o mesmo cinza das laterais, que é o
      `COR_BORDA` #49 do original. Visto na tela de título, no
      `Game Over` e numa transição da tela de recordes; o preto
      dentro do campo continua preto.

      **E então apareceram duas barras pretas nos lados**, que o
      usuário viu em seguida. Elas sempre estiveram ali - são o
      overscan à esquerda e à direita da janela de 320 pixels, e
      antes se confundiam com o fundo preto em volta. Com as faixas
      de cima e de baixo cinzas, passaram a saltar aos olhos.

      **A tentativa óbvia falhou, e vale guardar por quê.** Deixar
      COLOR00 cinza o tempo todo pinta tudo em volta de uma vez - mas
      o pen 0 **é visível dentro da imagem**: é ele que faz o preto
      entre as peças e a moldura do campo. Não é um acaso: o pen 0 é
      o buraco por onde os sprites do xadrez aparecem, que
      `bn39_set_bg_transparent` abre de propósito. Ele não pode ser
      cinza.

      Então o preto volta **linha a linha**: duas escritas de COLOR00
      por linha da imagem, a cor da imagem na borda esquerda da janela
      e a cor da borda na direita. Quatro instruções por linha, 848 no
      total, numa lista que já tinha milhares - e nenhum custo de CPU,
      porque quem escreve é o Copper.

      Dentro de uma linha tudo tem de subir em posição horizontal, ou
      a espera cai para a linha seguinte. Por isso a escrita esquerda
      vem antes dos sprites e a direita depois: o campo começa 32
      pixels dentro da janela, então nenhum sprite espera tão cedo
      quanto a borda esquerda.

      **A borda direita custou duas medidas.** A janela acaba no
      colour clock 224 e uma espera de Copper só alcança 222: a 224 a
      escrita simplesmente não acontecia, e o overscan direito ficava
      preto enquanto o esquerdo ficava cinza. A 220 ela acontecia mas
      caía tarde, deixando um fio preto de uns seis pixels. A resposta
      é escrever **cedo**, no 210, dentro da própria margem: os
      últimos 32 pixels da imagem já são a cor da borda em todos os
      planos, então ali o Copper pinta o que já estava pintado.

      **Medido depois:** em cinco linhas de teste, zero pixels não
      cinzas antes do cinza, dos dois lados. E o preto dentro da
      imagem não mudou - **26,3% dos pixels antes e depois**. A 49,5 a
      49,9 fps, como antes.

- [ ] **ABERTO: Software Failure #80000004 (instrução ilegal) depois de
      uns 70 segundos de jogo.** Visto na v0.47 em 2026-12-14. A imagem
      estava correta até o fim; a v0.46 saiu limpa, mas só rodou 1 592
      quadros (~50 s) e pode nunca ter chegado lá. Causa **não
      determinada**.

      Já feito na v0.48: as quatro estruturas grandes de `main()`
      viraram `static` (quadro de 2 328 para 68 bytes), `__stack` pede
      64 KiB, e o banner imprime a pilha. `Breaker safe` copia o campo
      inteiro todo quadro e não chama o reparo da v0.46.

      **Leitura de 2026-12-14: `Stack: 65536` e não caiu em 1 016
      quadros.** Isso não é prova: a falha veio depois de uns 70
      segundos de jogo, bem mais do que essa partida durou. Falta uma
      partida longa.

      **Mais três partidas limpas em 2026-12-14** — 1 933 quadros na
      v0.49, 1 147 e 360 na v0.50, todas encerradas por ESC. São cinco
      partidas sem a falha desde que a pilha mudou, e nenhuma delas
      passou dos 40 segundos de jogo contínuo. Continua sem prova nos
      dois sentidos.

      **E uma de 4 112 quadros na v0.51**, também encerrada por ESC:
      1 550 pontos, 122 tijolos, 60 rolagens. Bem mais do que os ~70
      segundos em que a falha aparecia. Não é prova, mas é a melhor
      evidência que a pilha era a causa, e este item desce na lista.

      **Como decidir na próxima leitura:**
      - não voltou a cair → era a pilha, e está resolvido;
      - caiu de novo, e `Breaker safe` **também** cai → não é o reparo
        da v0.46; procurar em outro lugar (o servidor de VBlank da
        v0.44, o Blitter dos objetos da v0.41, ou algo mais antigo);
      - caiu de novo, mas `Breaker safe` **não** cai → é o reparo da
        v0.46, e aí se desmonta ele peça por peça.

      **Leitura de 2026-12-19, v0.76, A1200 emulado:** três corridas
      longas, todas **sem Guru**. Duas chegaram ao `LEVEL 12` da
      demonstração a **50 fps**, e a terceira seguiu de pé por mais de
      quatro minutos sem voltar ao Shell. A demonstração percorre o
      mesmo caminho de jogo, rolagem e desenho de uma partida real.

      **RETRATAÇÃO, no mesmo dia.** Escrevi acima que essas corridas
      eram a primeira leitura a ultrapassar o limiar dos ~70 s. Não
      eram, e a afirmação estava errada. O que eu medi foi o tempo da
      sessão, não o tempo de jogo contínuo, que é a grandeza do item.
      `run_attract` em `src/amiga/bn_main.c` tem
      `demo_frames = 1500ul`: **a demonstração para sozinha aos 30
      segundos** e devolve ao ciclo de títulos. Uma corrida de quatro
      minutos são oito trechos de 30 s, não quatro minutos de jogo.
      Chegar ao `LEVEL 12` também não mede nada: `LEVEL 12` é onde a
      *primeira* demonstração da sessão começa, por `DEMO_INDICE`.

      Eu confundi duração da sessão com duração do jogo, e isso é
      exatamente o engano que o item avisa para não cometer.

      A melhor evidência continua sendo a de 2026-12-14: **4 112
      quadros na v0.51**, uns 82 segundos de jogo sem corte, encerrada
      por ESC. Essa passa do limiar. As três corridas de hoje não
      acrescentam nada nessa direção - o que elas mostram é que o
      programa aguenta minutos de ciclo de atração sem cair, que é
      outra pergunta.

      **A corrida que faltava, feita em 2026-12-19.** Para medir jogo
      contínuo sem depender de alguém segurando a raquete, compilei um
      binário de teste com `demo_frames = 15000ul` - **300 segundos**
      no lugar de 30 - e deixei a demonstração correr inteira. A
      demonstração percorre o mesmo caminho de jogo, rolagem e desenho
      de uma partida; o que o teste altera é só quando o laço para.

      Resultado: **os 300 segundos inteiros, sem Guru.** Aos ~90 s de
      jogo o placar marcava `LEVEL 13` e `SCORE 001760` a 49,9 fps - e
      o nível ter subido de 12 para 13 prova que era jogo seguido, não
      demonstrações recomeçando. No fim o programa devolveu sozinho ao
      ciclo de atração, na tabela de recordes, a 49,3 fps.

      São **quatro vezes** o limiar dos ~70 s, num trecho só. Somado
      aos 4 112 quadros da v0.51, são duas corridas independentes que
      passam do ponto em que a falha aparecia.

      O que ainda não foi testado, e é o motivo de o item não fechar
      sozinho: a demonstração move as duas raquetes pelo controlador
      do original, então a bola segue trajetórias que um jogador não
      necessariamente produz, e nenhuma destas corridas teve teclado.
      Se a falha dependia de um estado que só o jogo humano alcança -
      um tipo de colisão, um bônus, a morte da bola - ela continua
      fora do alcance destas medidas. **Fechar este item pede uma
      partida humana longa**, e essa só o usuário pode dar.

      O binário de teste não entrou no repositório; `demo_frames`
      voltou a 1500 e o binário foi recompilado.

- [x] **A paleta é resolvida por busca linear, um pixel de cada vez.**
      Feito em 2026-12-14: a `bn39_palette_init()` monta a tabela
      inversa de 256 bytes e `render_scanline()` faz uma leitura onde
      fazia até 59 comparações por pixel. **Lido no A1200: `scroll`
      48,0 para 23,6 e o pior 550,0 para 265,0.** Metade, nos dois.

- [x] **CONFIRMADO: a bola, as raquetes e os blocos piscam. Nao ha duplo
      buffer.** Relatado em 2026-12-14 na v0.49, provado na v0.50 no
      mesmo dia, medindo a gravacao quadro a quadro em vez de olhar.

      A faixa do placar e estatica: se ela falta, a tela foi fotografada
      no meio do desenho. Em 1 019 quadros de jogo a 30 Hz, **6 nao tem
      placar nenhum e 4 o tem pela metade — e em todos o quadro seguinte
      esta inteiro**. O quadro 212 mostra o cenario correto **sem bola,
      sem rastro, sem as duas raquetes e sem placar**; o 211 e o 213 tem
      tudo. Pisca, nao some: nao ha corrupcao nenhuma no caminho do
      Blitter.

      Num quadro que copia o campo a tela passa **321 linhas** exibindo
      o cenario limpo, sem nada em cima — mais de um campo inteiro. E
      por isso que some justamente o que e reescrito todo quadro.

      **O conserto nao e duplo buffer sozinho.** Com dois buffers, o
      reparo precisa da lista de blocos daquele buffer, que esta dois
      quadros atras, entao uma origem que mudou em qualquer um dos dois
      ultimos quadros obriga a copia. Hoje 45% dos quadros copiam; com
      dois buffers seriam uns 80%, a media sobe de 273 para uns 360 e o
      jogo trava em 25 Hz limpos. Troca o piscar por metade da taxa.

      **A ordem certa e: tirar a copia primeiro** (item dos ponteiros
      de bitplane acima), que derruba a media para perto de 130 e
      encolhe a janela de desenho dos 321 linhas para os retangulos
      dos objetos; **depois** o duplo buffer, que ai sai quase de
      graca e fecha o resto.

      **A copia saiu em 2026-12-14.** Falta a leitura no A1200 para
      saber o que sobrou do piscar. O que ainda pode aparecer e o
      rastro dos objetos: apagar e redesenhar um retangulo de 16 por
      16 tem uma janela de alguns microssegundos, nao de 321 linhas.
      Se ainda incomodar, o conserto e o duplo buffer, agora barato.

- [x] **A cópia do campo pelo Blitter.** Feito em 2026-12-14. **Lido no
      A1200: 321 linhas contra 357 da CPU — dez por cento, onde eu
      tinha estimado sessenta e quatro.** A estimativa calibrava os
      ciclos livres pela própria medida da CPU e saiu generosa demais;
      o barramento é a parede e o Blitter não a atravessa muito melhor
      que o 020. Erro meu de estimativa, não medida ruim.

      A versão que pulava as margens foi desfeita: um objeto na beirada
      direita escreve nos bytes 34 a 37 e dois deles estão na margem,
      que só a cópia inteira limpava. Medido em 2026-12-14: `late 439` e `field
      copies 439` são o mesmo número. Um quadro que repara custa 126
      linhas e cabe com folga; um que copia custa 483 e leva dois
      campos. Não há nada no meio, então acabar com o custo da cópia
      acaba com o atraso.

      A cópia é limite de barramento, mas a CPU é um jeito caro de usar
      o barramento: 101 760 ciclos contra 50 880 slots do Blitter para
      o mesmo trabalho. E com o Blitter dá para copiar só os 32 bytes
      do campo em vez dos 40 da linha — as margens moram no ring desde
      a v0.46 e nunca mudam — o que com a CPU viraria uma chamada por
      linha, que foi o desastre da v0.44. Com o Blitter é um modulo:
      doze blits, dois por plana, um por corrida do ring.

      Medido: 321 linhas, não 129. O Blitter não resolve isto, e o
      Copper volta a ser o único caminho que tira a cópia de vez.

- [ ] **O `scroll` estoura: média 48,0 e pior 550,0.** Depois da tabela
      de paleta, se ainda estourar: o pipeline desenha as linhas novas
      do mapa em rajada quando a fase rola, e dá para espalhar.

- [ ] **A remontagem da tira do placar custa 320 a 419 linhas, e isso
      não se explica.** São uns 22 blocos de 8x8 desenhados em Fast
      RAM, ~3 000 escritas de byte. 350 linhas são 22 ms, uns 300 000
      ciclos: 100 ciclos por byte escrito, o que não é memória. Repartir
      a remontagem em etapas medidas (preenchimento / desenho / cópia) é
      o que achou as duas mentiras anteriores do medidor.

- [ ] **FMODE: busca de 32 ou 64 bits para os bitplanes.** O alvo é AGA e
      a tela roda com busca de 16 bits, que gasta seis de cada oito
      fatias do barramento Chip em lores com seis planas. Subir o FMODE
      devolve fatias ao Blitter **e** à CPU, ou seja, barateia `object`,
      `copy` e `hud` de uma vez. É mexer na tela aberta pelo sistema,
      com os módulos a acertar: o maior ganho e o maior risco da lista.

- [ ] **A remontagem da tira do placar custa 307 a 324 linhas.** Com 34
      remontagens em 730 quadros isso é 15 das 30 linhas da média do
      `hud`. Vem depois dos itens acima, mas o pico é real: um quadro
      que remonta a tira paga um campo inteiro a mais.

- [x] **Blitter para os objetos.** Feito em 2026-12-13. Medido no alvo, o
      desenho dos objetos custava 167,6 linhas do quadro. (O "54% do
      quadro" que estava escrito aqui saiu: o quadro não era de 308
      linhas e sim de uns 1 250, porque o `copy` estava dobrado. Os
      objetos eram caros e ficaram baratos, mas nunca foram o maior
      pedaço.) Não era pixel a pixel: `bn_sprite_draw()` já
      escreve três bytes por linha por plana, mas são 288
      leitura-modificação-escrita em Chip RAM por sprite e até catorze
      sprites por quadro. Agora cada sprite são seis blits de duas
      palavras por dezesseis linhas, um por plana, com o barrel shifter
      na fronteira de pixel; os padrões ficam numa tabela de Chip RAM
      montada uma vez. `src/aga/bn_sprite_blit_plan.c` é a parte
      portável e testada contra o renderizador da CPU; o
      `src/amiga/bn_sprite_blit.c` só programa os registradores.
      **Lido no A1200 em 2026-12-14: `object` 73,3, o quadro em 190 de
      313.** A previsão de ~18 linhas errou por fator quatro: com seis
      bitplanes em lores e busca de 16 bits a DMA de bitplane toma seis
      de cada oito fatias do barramento durante as linhas visíveis, e o
      Blitter corre com o que sobra.

- [ ] **`bn_trail_blitter_bn22.*` e `bn_blitter_bn23.*` são código morto.**
      O item acima dizia que bastava ligá-los; não bastava e não foram
      usados. Aquele código é para uma tela de **quatro** planas com
      guarda-e-restaura do fundo sob cada BOB, e esta tela tem seis
      planas e redesenha tudo do ring a cada quadro, então não há nada a
      guardar. `bn_blitter_jobs_bn23.c` ainda usa `__asm__ volatile` com
      variáveis de registrador do GCC, que o VBCC não aceita. Decidir:
      apagar, ou manter como referência da etapa que os criou.

## Um port para ECS / A500 (nao comecado)

Medido em 2026-12-19 rodando a v0.66 num A500 emulado - OCS e ECS, 68000
cycle-exact a 7,14 MHz, Kickstart 1.3 e 3.1. Nada aqui e estimativa: cada
item apareceu na maquina.

Que a maquina aguenta um port de MSX esta provado por terceiros: o
**Penguin Adventure** de peppe74, port OCS para 512 KB, roda a **50 fps**
com **10 cores**.

O que ja cabe:

- [ ] **Cores. Nao cabe, e esta era a conta errada.** Em 2026-12-19 eu
      afirmei aqui "21 cores por tela, cabe em 5 bitplanes". **Errado.**
      A medida varreu as linhas de VRAM 0..169, mas `bn39_tile_at`
      mascara a linha com `0x1FFF`: o mapa tem **8192 linhas**, e eu
      tinha olhado dois por cento dele.

      Refeita sobre as 8192, com janela de 25 linhas:

      | cores na janela | posicoes |
      |---|---|
      | ate 24 | 5530 |
      | 25-28 | 1098 |
      | 29-32 | 980 |
      | 33-36 | 412 |
      | 37-40 | 97 |
      | 41-44 | 51 |
      | 45+ | 24 |

      Pior caso **48 cores**, na linha 6634. **584 das 8192 posicoes
      (7%) passam de 32.**

      93% do mapa cabe. Para os outros 7% nao ha emprestimo de pen que
      resolva: ou se reduz a paleta nesses trechos (perdendo
      fidelidade), ou se redesenha a arte.

      **Custo de quantizar** (medido 2026-12-19; manter as 32 cores
      mais frequentes e mandar as outras para a vizinha mais proxima):

      - pior posicao descarta **16 cores** (48 para 32)
      - mudam **134 895 pixels**, ou **0,45%** dos pixels das 584
        posicoes afetadas
      - desvio medio entre os pixels que mudam: **2,74 de 15** num
        canal; pior desvio **6 de 15**
      - o preco escondido e **piscar**: em **204 das 8191** transicoes
        de linha (**2,5%**) uma cor que esta em cena muda de tom ao
        rolar, ate **11 cores de uma vez**. Rolando a 1 px por quadro
        isso e um evento a cada ~6 s. Uma quantizacao estavel por
        regiao, em vez de por posicao, atacaria esse ponto.
- [x] **Chip RAM.** 403 KB com 6 planos - a maquina confirmou, recusando
      com "out of Chip RAM" -, **336 KB com 5**, contra os 512 KB do A500.
      Ainda ha folga nao tocada: `BN_DISP_SLACK` sao 512 linhas por escolha,
      nao por necessidade.
- [x] **AGA no codigo.** A v0.66 praticamente nao usa: nem `SetChipRev`,
      nem `BPLCON3/4`, nem `FMODE`, e `ViewModes = 0`.
- [x] **Build 68000.** Resolvido em `src/core/bn_longdiv.c`.

O que falta:

- [x] **O renderer de 32 cores existe** - `src/aga/bn_pen32.c`, que
      empresta os 32 pens ao que esta em cena e os recolhe quando rola
      para fora, sem aproximar cor nenhuma. Verificado no host: onde as
      cores cabem, a imagem e exata pixel a pixel, e nenhuma cor muda de
      pen enquanto esta na tela. Ligado ao frontend ECS, o jogo passou a
      alocar memoria, abrir a tela de 5 planos e montar o pipeline num
      A500 emulado com 68000.
- [ ] **Mas ele nao basta**, pelo item das cores acima: em 7% do mapa
      faltam pens e o claim recusa. A decisao que falta e de projeto,
      nao de codigo - quanta fidelidade de cor se abre mao, e os
      numeros dela estao acima.
- [ ] **`MakeScreen` reinicia a maquina.** Achado em 2026-12-19, e e
      a barreira concreta de hoje. O que o A500 faz, em ordem:

      1. `pipeline_at(7952)` - claim, apply e init, tudo ok
      2. `OpenScreen` de **cinco planos devolve uma tela valida** em
         OCS
      3. `MakeScreen(screen)` - e a maquina **reinicia**

      Nao e travamento: o programa recomeca do zero, provado por uma
      marca no seu primeiro instante que aparece duas vezes em 100 s.
      Antes eu li o `CPU: 0%` do emulador como bloqueio, e o usuario
      corrigiu observando que **a musica tocava** - sinal de que o
      programa estava vivo, nao parado.

      **O suspeito foi testado e confirmado, em parte.** O frontend
      troca `screen->ViewPort.RasInfo->BitMap` por uma BitMap sua
      (`bn_disp_bm`, 724 linhas, Depth 5, planos do jogo) e tambem os
      `Planes[]` do RastPort da propria tela, via `set_window_planes`,
      e so entao chama `MakeScreen`, que reconstroi a copper list a
      partir disso. No AGA passa; em OCS, nao.

      Pulando a troca, numa corrida: **o reinicio em `MakeScreen`
      desaparece**, o `open` completa inteiro e o jogo entra no ciclo
      de atracao - `title_text` entra e sai repetidamente, e o usuario
      confirmou que a musica avanca normalmente, sem ficar presa num
      trecho. Isso e o jogo vivo num 68000 a 7 MHz.

      **Em parte**, porque reinicios voltaram a aparecer em corridas
      seguintes (2 e 3 arranques em 120-250 s) mesmo com a troca
      pulada. Entao a troca e UMA causa, nao necessariamente a unica.

- [ ] **A segunda fonte continua por achar, e e intermitente.** O que
      se tentou e o que se viu:

      `set_window_planes` tambem roda DENTRO do laco, a cada troca de
      buffer. Com a troca inicial pulada, o ViewPort segue usando a
      BitMap do Intuition - 212 linhas - e essa chamada escreveria
      nela os planos do jogo mais um `RyOffset` de centenas de linhas,
      fazendo o DMA de video ler muito alem do fim dela. Parecia a
      explicacao. **Neutralizada, o reinicio continuou**: 2 arranques
      em 140 s.

      O dado que mais diz e a variacao. O MESMO binario morre em
      pontos diferentes a cada corrida - uma vez bem adiante, no ciclo
      de atracao com a musica andando; outra logo apos `MakeScreen`,
      entre duas marcas adjacentes, sem nada entre elas. Um bug de uso
      de API seria deterministico. Isto tem cara de corrupcao de
      memoria: alguem escrevendo onde nao deve, e a hora do estouro
      dependendo do que calhou de estar ali.

      Onde olhar primeiro, se alguem retomar: nao ha fast RAM nenhuma
      nesta maquina (`AvailMem` devolveu o mesmo valor para CHIP e
      para ANY, 139 KB livres), entao tudo - codigo, pilha e buffers -
      divide os mesmos 1 MB de chip com o DMA de video.

      **Dado novo:** guardas de 512 bytes em volta de cada buffer de
      bitplane, verificadas em varios pontos, **nunca foram tocadas**.
      Entao nao e transbordo dos nossos buffers. E com as guardas no
      lugar as corridas ficaram **estaveis** - 260 s sem reinicio,
      contra 2 e 3 arranques antes. Guardas nao consertam nada: elas
      mudam o layout da memoria. Que isso faca o defeito sumir e a
      assinatura classica de corrupcao, e aponta para fora dos nossos
      buffers - memoria do sistema, ou a pilha.

- [x] **A VELOCIDADE, enfim medida: cerca de 1 a 2 quadros por
      segundo.** Precisaria de 50. O port esta entre **25 e 50 vezes**
      fora do orcamento.

      Como se chegou la: guardas de 512 bytes em volta de cada buffer
      de bitplane, partida forcada pulando menu e opcoes (que pedem
      tecla, e sem janela nao ha teclado), e um contador no
      `wait_frame`. O jogo entrou no laco de partida e sobreviveu
      corridas de 260 s sem reiniciar.

      A leitura: `wait_frame` foi chamado 150 vezes em ~150 s numa
      corrida, e noutra nao chegou a 250 chamadas em 150 s.

      **Quatro ressalvas, e a terceira importa muito:**

      1. O cronometro interno do frontend nao acumulou
         (`meter_frames` ficou 0), entao nao ha custo em linhas de
         raster - so a taxa bruta.
      2. Havia diagnostico gravando em disco, pouco mas nao nulo.
      3. **A tela nao estava sendo exibida** - a troca de BitMap
         segue pulada -, o que POUPA trabalho. A medida e um limite
         superior otimista: o jogo de verdade seria mais lento.
      4. Uma unica maquina, emulada cycle-exact.

      Mesmo com tudo isso a favor, 1-2 contra 50 nao e uma distancia
      que afinacao cubra. **Um port ECS/A500 deste renderer nao chega
      a velocidade jogavel.** O Penguin Adventure roda a 50 fps na
      mesma maquina porque foi escrito para ela; este renderer
      desenha 5 bitplanes por software a partir de uma pagina MSX2 e
      foi medido, no A1200 020, ja perto do seu orcamento.

      Metodo, para quem repetir: `printf` para um arquivo em `DH2:` so
      chega ao disco do host quando o programa termina, e um programa
      que reinicia nunca termina. As leituras vinham truncadas e me
      levaram a conclusoes erradas duas vezes. Abrir e FECHAR o
      arquivo a cada marca resolve.
- [ ] **O disquete e FFS.** Um A500 com Kickstart 1.3 so boota OFS de
      disquete; o Penguin e OFS, por isso arranca. `MAKEADF.BAT` teria de
      gerar OFS.
- [ ] **Seis planos em ECS nao existem.** So como Extra Half Brite, e a
      paleta nao tem essa forma: das 59 cores apenas **7** sao a metade
      exata de outra, e seriam precisas 27. Por isso o alvo e 5 planos.
- [ ] **A velocidade nunca foi medida.** O jogo ainda nao chegou a rodar
      num 68000, entao nao se sabe se da quadro a 7,14 MHz. Esta e a
      pergunta que decide o port, e so o renderer de 32 cores a destrava.


## Dívida conhecida

- [ ] A suíte do host não compila `src/amiga/`, por desenho. Não existe teste
      automatizado para o frontend; a verificação dele é rodar no WinUAE.
- [ ] Os nomes de arquivos e símbolos em `src/aga` e `src/game` ainda carregam
      o sufixo da etapa que os criou (`_bn38`, `_bn40`, `bn48_`). É renomeação
      mecânica, segura de fazer de uma vez, mas toca todos os arquivos.
- [ ] O `stdint.h` do próprio VBCC emite 56 avisos `warning 47`. `BUILD.BAT`
      filtra. Some se o projeto trocar `<stdint.h>` por tipos próprios.
