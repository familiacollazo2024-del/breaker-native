# Breaker Native — BN-03: memória Z80 e runtime

## Implementação nesta etapa

`src/core/bn_memory.s` implementa as primitivas de memória sobre uma imagem
plana de 64 KiB do espaço Z80, apontada por A5. A pilha de dados nativa usa A6.
As células da pilha são words big-endian nativas; os dados no espaço Z80 continuam
little-endian e byte-addressed.

Primitivas:
- `bn_rt_cstore`: `( value address -- )`
- `bn_rt_store`: `( value address -- )`, palavra little-endian
- `bn_rt_cfetch`: `( address -- byte )`
- `bn_rt_fetch`: `( address -- word )`, palavra little-endian
- `bn_rt_fill`: `( byte quantity address -- )`
- `bn_rt_move`: `( destination quantity source -- )`, comportamento memmove
- `bn_rt_array_get`: `( index base -- base[index] )`, vetor de words
- `bn_rt_array_set`: `( value index base -- )`, vetor de words

As palavras e elementos de vetor também respeitam o wrap de endereço de 16 bits
em `$FFFF` (o byte alto fica em `$0000`).

## Segurança de alinhamento e endian

Nenhuma operação word/long é executada diretamente sobre a imagem Z80. Todos os
acessos à imagem são byte a byte, inclusive em endereços ímpares. Isso evita
address error e preserva a ordem little-endian do MSX.

## Limitações explícitas

- `bn_rt_move` assume que os intervalos fonte/destino não atravessam o limite
  `$FFFF`; o restante da aritmética de endereço é de 16 bits.
- A imagem de 64 KiB precisa ser alocada pelo inicializador da plataforma e
  passada em A5.
- Ainda não foi montado pelo VASM nem executado no WinUAE.
- Os testes Python verificam o modelo de referência, não substituem a validação
  do Assembly emulado.

## Correção do relatório BN-02

A observação anterior que classificou divisão por zero e deslocamento com
contador zero como divergências do BN-01 estava incorreta:
- O algoritmo original `RT_DIVMOD` com divisor zero produz quociente `$FFFF` e
  resto igual ao dividendo; o caso especial BN-01 foi escrito para esse resultado.
- `RT_SHL`/`RT_SHR` com contador zero executam 256 iterações por causa de `DJNZ`,
  mas o resultado de 16 bits é zero; BN-01 também retorna zero nesse caso.
Esses pontos não devem ser tratados como divergências funcionais. A montagem e
a comparação diferencial continuam pendentes.

## Próxima etapa

Construir o tradutor estático com decoder de instruções, CFG e templates para
o subconjunto realmente alcançável no BREAK.PRG. O tradutor deve recusar
silenciosamente qualquer opcode não suportado e produzir relatório de cobertura.
