# Como o jogo foi lido

Este port não saiu de engenharia às cegas. O programa original de Z80
foi desmontado, decodificado e documentado antes de uma linha de C ser
escrita, e o que está nesta pasta é esse trabalho.

São 108 documentos e as ferramentas que os produziram. Nenhum byte do
programa de 1987 está aqui — só o que se aprendeu sobre ele.

## O que tem

| pasta | o que é |
|---|---|
| `docs/` | os 38 documentos numerados BN-01 a BN-48: o percurso, da decodificação crua até cada subsistema |
| `changelogs/` | 25 cadernos de trabalho, incluindo as auditorias que corrigiram conclusões erradas |
| `reports/` | os 21 resumos que as ferramentas geraram |
| `tools/` | os scripts de análise: decodificador de Z80, grafo de fluxo, IR, liveness de flags, contratos de pilha, extratores de sprite |

Dois bons pontos de partida:

- [`changelogs/README-BN01-BN48.md`](changelogs/README-BN01-BN48.md) —
  o índice do percurso inteiro, etapa por etapa.
- [`docs/BN24.4.5-break-tit-disassembly.md`](docs/BN24.4.5-break-tit-disassembly.md)
  — um exemplo do método: o carregador `BREAK.TIT` desmontado por fluxo
  de controle, 363 instruções, zero saltos indiretos, e a descoberta de
  que o runtime do compilador de pilha está nos mesmos endereços do
  programa principal.

## O que não tem, e por quê

Falta aqui o que não é nosso para distribuir:

- **A listagem desmontada** (`break_prg.asm`, `break_prg.sym`, os
  decodes do `BREAK.TIT`). É uma obra derivada do programa de 1987.
- **Os arquivos do disco** — `BREAK.PRG`, `BREAK.RFF`, `BREAK.TIT`,
  `BREAK.VD1`, `BREAK.VD2` — e os despejos de sprite tirados deles.
- **Os JSON dos relatórios** (9,4 MB). Os resumos em Markdown ficam;
  os JSON não, porque campos como `"mnemonic"` carregam as instruções
  do original e reconstituem a listagem.

Os documentos citam endereços e nomes de rotina à vontade — `A673`,
`DESENHA_LINHA`, `MAPA_TIJOLOS`. Isso são fatos sobre o programa, e é
assim que se documenta engenharia reversa. O que não se reproduz é o
programa.

As ferramentas em `tools/` precisam dos arquivos do disco para rodar, e
esses você fornece, como em `tools/extract.py` na raiz do repositório.
