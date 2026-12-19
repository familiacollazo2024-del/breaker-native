# Breaker Native — BN-04 CFG

- Registros anotados: **5721**
- Registros alcançados: **3831**
- Arestas de fluxo: **4679**

## Classes de registros
- data: 355
- known: 5366

## Limites da análise
- Decoder orientado pelo listing anotado; não decodifica bytes crus de uma imagem binária.
- Registros `DB`/dados e mnemônicos desconhecidos interrompem o fluxo.
- CALL/RST exploram alvo e continuação sem modelar pilha de retorno nem efeitos colaterais.
- JP indireto e destinos não resolvidos não geram aresta.
- Alcance é uma aproximação baseada no listing e nas entradas configuradas.

## Destinos diretos ausentes
- 90A0 → C3C3
- 9F32 → 0177
- A05D → 0174
- A0DE → 016B

## Barreiras alcançadas
- 959B: data — `db 001h,"0"	; 959B string inline`
- AC15: data — `db 012h,"10 20 30 40 POINTS"	; AC15 string inline`
- AF01: data — `db 009h,0C7h,"AME ",0CFh,"VER"	; AF01 string inline`
- AFAB: data — `db 018h,0C3h,"OPYRIGHT 1987 ",0D2h,"ADARSOFT"	; AFAB string inline`
- B1E0: data — `db 000h	; B1E0 string inline`
- B266: data — `db 001h,"0"	; B266 string inline`
