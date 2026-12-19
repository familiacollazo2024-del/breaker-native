# BN-23 — dispatcher físico do Blitter AGA

## Escopo

A BN-23 acrescenta o primeiro dispatcher de hardware para consumir, em ordem, os jobs gerados pela BN-22. O alvo continua sendo 68020 a 14 MHz, AGA, 2 MB de Chip RAM; OCS/ECS não são suportados.

## Correção de memória DMA

A BN-22 mantinha máscara e imagem apenas em arrays internos, que podem residir em Fast RAM. Isso não é válido como fonte DMA do Blitter. A BN-23 separa staging de CPU (`mask`/`image`, Fast RAM permitido) dos espelhos DMA (`mask_dma`/`image_dma`, obrigatoriamente Chip RAM). `bn22_plan_frame()` compõe no staging e copia os 320 bytes para os espelhos DMA antes de criar jobs. O chamador fornece esses buffers e suas capacidades a `bn22_init()`.

Tela, save-under, máscara DMA e quatro imagens DMA devem ser Chip RAM, endereçadas por ponteiros alinhados em palavra. O código C valida ponteiros não nulos, capacidades e alinhamento; não consegue provar a localização física. A alocação Chip RAM é responsabilidade da integração Amiga.

## Correção do cookie-cut

O minterm `0xCA` calcula `D=(A&B)|(~A&C)`. Para preservar o fundo nos pixels transparentes, A é máscara, B é imagem e C é tela. A BN-23 corrige a ordem dos ponteiros dos jobs BN-22 para essa semântica.

## Dispatcher Assembly

`src/aga/bn_blitter_bn23.s` implementa `bn23_blitter_run_job` com ABI explícita: A0 aponta para um `BN22_BlitJob` com layout de ponteiros de 32 bits; A1 aponta para `$DFF000`. Espera `BBUSY` em `DMACONR`, programa CON0/CON1, máscaras, quatro ponteiros, quatro modulos e escreve `BLTSIZE` por último. Depois espera a conclusão do job. `bn_blitter_jobs_bn23.c` executa a fila sequencialmente e chama `bn22_commit_frame()` somente depois do último job.

Esta primeira versão é deliberadamente síncrona. Não há pipeline de jobs: cada job espera o anterior e a conclusão final. É uma implementação conservadora para a primeira prova no hardware/emulador; otimização assíncrona só deve vir depois de validar a correção visual.

## Limitações e procedimento de teste

- `bn23_blitter_run_plan()` só executa em compilação m68k; no host retorna `-127`.
- O dispatcher não habilita DMA do Blitter nem configura prioridades, bitplanes, Copper ou sincronização vertical. A inicialização do sistema deve habilitar o bit BLTEN em DMACON e chamar a rotina em uma janela segura de desenho.
- A API C requer que `BN22_BlitJob` use ponteiros de 32 bits no alvo Amiga. O layout host de 64 bits não pode ser passado ao assembly.
- O alinhamento e a capacidade são verificados, mas o endereço Chip RAM não pode ser validado portavelmente pelo módulo.
- Não houve montagem VASM nem execução WinUAE nesta entrega. O harness GCC host verifica a geração e a sequência de descritores; não executa registradores AGA.

## Teste no WinUAE

1. Alocar bitplanes, save-under e todos os buffers `*_dma` com `AllocMem(size, MEMF_CHIP|MEMF_CLEAR)` e alinhamento mínimo de palavra.
2. Alocar runtime, jobs e arrays staging com `MEMF_FAST|MEMF_CLEAR` quando disponíveis.
3. Configurar um bitmap 4-planos e preencher uma área com padrão de teste assimétrico.
4. Habilitar Blitter DMA (`DMACON` set/clear semantics: escrever `DMAF_SETCLR|DMAF_BLITTER`).
5. Gerar um único pedido de rastro, executar `bn23_blitter_run_plan()`, confirmar pixels e deslocamento.
6. Mover o rastro, removê-lo e verificar que save-under restaura exatamente o fundo.
7. Repetir em X alinhado e desalinhado, incluindo perto da borda direita.

Não usar `bn22_commit_frame()` separadamente depois de `bn23_blitter_run_plan()`: o dispatcher já confirma o plano ao terminar.
