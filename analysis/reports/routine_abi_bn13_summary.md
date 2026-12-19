# BN-13 — contratos manuais de ABI Z80

- Contratos manuais: 10
- Símbolos confirmados: 10
- Registros correspondentes na BN12: 10
- Divergências entre etapas: 0

## Contratos

| Endereço | Rotina | Delta (células) | Preservados | Clobbered | Flags | Memória |
|---|---|---:|---|---|---|---|
| `8204` | `RT_PUSH_HL` | +1 | A, B, C, H, L | D, E | preserved | writes one little-endian 16-bit cell at new DE |
| `820B` | `RT_PUSH_A` | +1 | A, B, C, H, L | D, E | preserved | writes zero-extended A at new DE |
| `8213` | `RT_POP_HL` | -1 | A, B, C | D, E, H, L | preserved | reads one little-endian cell |
| `823B` | `RT_CFETCH` | +0 | B, C, D, E | A, H, L | written by SUB A (zero result); subsequent LD/EX do not alter flags | reads addressed byte and rewrites top VM cell |
| `8253` | `RT_ADD` | -1 | A | B, C, D, E, H, L | ADD HL,BC writes H,N,C; S,Z,P/V preserved | reads two cells and writes result into surviving cell |
| `8263` | `RT_SUB` | -1 | A | B, C, D, E, H, L | OR A then SBC HL,BC writes S,Z,H,P/V,N,C | reads two cells and writes result into surviving cell |
| `8473` | `RT_PUSH_L_A` | +2 | A, B, C, L | D, E, H | preserved | writes zero-extended L followed by zero-extended A; top cell is A |
| `8475` | `RT_PUSH_HL_A` | +2 | A, B, C, H, L | D, E | preserved | writes HL then zero-extended A; top cell is A |
| `8481` | `RT_PUSH_HL_BC` | +2 | A, B, C, H, L | D, E | preserved | writes HL then BC; top cell is BC |
| `848C` | `RT_PUSH_A_HL` | +2 | A, B, C, H, L | D, E | preserved | writes zero-extended A then HL; top cell is HL |

## Convenções e limitações

- `DE` aponta para a pilha virtual descendente; `SP` é a pilha de retorno Z80 e é independente.
- Delta positivo significa push (DE diminui); delta negativo significa pop (DE aumenta).
- `RT_PUSH_L_A` é uma entrada de alias: define H=0 e cai diretamente em `RT_PUSH_HL_A`.
- Contratos limitados às rotinas listadas; não constituem ainda a ABI completa do jogo.
- Nenhum código 68020 foi gerado, montado ou executado.
