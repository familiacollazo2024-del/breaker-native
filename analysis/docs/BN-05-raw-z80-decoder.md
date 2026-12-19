# Breaker Native — BN-05: decoder Z80 por bytes reais

## Objetivo

Sair da dependência exclusiva do listing anotado e começar a decodificar a imagem binária efetivamente carregada pelo MSX. O BN-05 adiciona o `BREAK.PRG` original ao pacote e um decoder que segue o fluxo de controle a partir dos pontos de entrada conhecidos.

## Cabeçalho do BREAK.PRG

O arquivo começa com o cabeçalho binário MSX de 7 bytes:

- marcador: `FE`
- início: `8100h`
- fim inclusivo: `BC00h`
- entrada: `BAB6h`

O conteúdo executável/dados após o cabeçalho possui 15.105 bytes. O arquivo completo possui 15.112 bytes. O decoder reconhece e remove o cabeçalho antes de mapear os bytes em `8100h..BC00h`.

## Decoder e CFG

Ferramenta: `tools/z80_raw_decode_bn05.py`.

- Decodifica opcodes Z80 a partir dos bytes, incluindo famílias base, `CB`, `ED` e prefixos `DD`/`FD`.
- Calcula tamanhos e destinos de saltos relativos/absolutos.
- Constrói um CFG conservador a partir da entrada do cabeçalho e dos demais pontos de entrada conhecidos (`9ED2`, `9EF3`, `97D3`, `8A3E`, `8A62`).
- Segue destinos de `CALL` e também a continuação após a chamada; chamadas a rotinas externas à imagem permanecem como arestas externas.
- Reconhece `RT_STRLIT` (`845F`): essa rotina consome o byte de comprimento e os bytes da string imediatamente após o `CALL`. O CFG pula o bloco inline em vez de decodificá-lo como instruções.
- Gera JSON estruturado e listing textual dos endereços alcançados.

## Resultado reproduzível

Execução:

```bash
python tools/z80_raw_decode_bn05.py --bin src/original/BREAK.PRG --json reports/raw_decode_bn05.json --asm reports/reachable_bn05.asm
python -m pytest -q tests
```

Resultado atual:

- 4.963 instruções alcançadas e decodificadas.
- 1.118 chamadas diretas, 258 desvios condicionais, 146 saltos diretos e 117 retornos.
- 16 strings inline reconhecidas e ignoradas corretamente no fluxo de instruções.
- Zero falhas de decodificação no conjunto alcançado.
- Zero conflitos de decodificação ou destinos indiretos não resolvidos no conjunto alcançado.
- Os bytes e tamanhos das 4.963 instruções alcançadas foram comparados com o listing anotado original: nenhuma divergência.
- 18 testes automatizados aprovados no pacote completo.

Os resultados podem ser reproduzidos com os comandos acima. O relatório JSON preserva o detalhe por instrução e por aresta.

## Limites

1. O CFG é alcançável a partir dos seis pontos de entrada configurados, não uma varredura cega de todos os bytes como se fossem código.
2. A continuação após `CALL` é uma aproximação estática; efeitos de chamadas sobre registradores, memória e pilha ainda não são modelados.
3. O tratamento especial de dados inline implementado nesta etapa é o de `RT_STRLIT`. Outras rotinas que possam consumir dados embutidos precisam ser identificadas e modeladas separadamente.
4. A ferramenta decodifica instruções e fluxo, mas ainda não traduz semântica para uma IR equivalente nem gera Assembly 68020.
5. Não foi feita montagem VASM nem execução em WinUAE nesta etapa. Os testes validam o decoder Python e a consistência byte a byte com o listing de referência.

## Próxima etapa — BN-06

Criar uma representação intermediária (IR) por instrução/bloco, com operandos tipados, efeitos sobre registradores/flags, leitura/escrita de memória, chamadas e convenção da pilha de dados do runtime. A tradução 68020 só deve começar depois que essa IR preservar os efeitos observáveis das instruções Z80.
