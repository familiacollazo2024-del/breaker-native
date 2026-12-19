#!/usr/bin/env python3
"""BN18: source-anchored inventory of live Breaker sprite slots and patterns.

This is a static listing analyzer plus small reference models. It does not
execute Z80 instructions or emulate the MSX VDP.
"""
from __future__ import annotations
import argparse, json, re
from pathlib import Path

TABLE_BASE = 0x94BB
TABLE_SIZE = 0x80
PATTERN_COLOR_BASE = 0xF800

SLOT_GROUPS = [
    {"name": "paddles", "first": 0, "last": 7, "role": "duas raquetes, quatro sprites em camadas cada"},
    {"name": "scoreboard", "first": 8, "last": 15, "role": "sprites do placar de pontos, nível e vidas"},
    {"name": "ball", "first": 16, "last": 17, "role": "dois sprites sobrepostos da bola"},
    {"name": "trail", "first": 18, "last": 21, "role": "quatro sprites rotativos de rastro"},
    {"name": "unused", "first": 22, "last": 27, "role": "nenhum escritor explícito encontrado na varredura do fonte"},
    {"name": "explosion", "first": 28, "last": 29, "role": "dois sprites sobrepostos da explosão"},
    {"name": "not_committed", "first": 30, "last": 31, "role": "dentro da shadow table de 128 bytes, fora do intervalo de commit para VRAM"},
]


def _parse(source: str):
    out=[]
    for line_no, line in enumerate(source.splitlines(), 1):
        m=re.search(r'^\s*([a-z][a-z0-9.]*)\s*(.*?)\s*;\s*([0-9A-F]{4})\s+', line, re.I)
        if m:
            out.append({"op":m.group(1).lower(), "args":m.group(2).strip(),
                        "addr":int(m.group(3),16), "line_no":line_no, "line":line})
    return out


def _imm(token: str):
    m=re.fullmatch(r'([0-9a-f]+)h', token.strip(), re.I)
    return int(m.group(1),16) if m else None


def _symbol_addr(sym: str):
    s=sym.strip().upper()
    if s == 'SPR_ATRIB': return TABLE_BASE
    if s == 'SPR_BOLA': return 0x94FB
    if s == 'SPR_RASTRO': return 0x9503
    if s == 'SPR_EXPLOSAO': return 0x952B
    m=re.fullmatch(r'D([0-9A-F]{4})',s)
    return int(m.group(1),16) if m else None


def _extract_sprite_def_calls(ins):
    calls=[]
    for i,x in enumerate(ins):
        if x['op'] not in ('call','jp') or not re.search(r'\bSPRITE_DEF\b',x['args'],re.I):
            continue
        # Two most recent RT_PUSH_L_A calls: first carries pattern/Y,
        # second carries X/index. Recover the immediate setup around them.
        push=[j for j in range(max(0,i-24),i) if ins[j]['op']=='call' and re.search(r'\bRT_PUSH_L_A\b',ins[j]['args'],re.I)]
        if len(push)<2:
            calls.append({"address":f"{x['addr']:04X}","slot":None,"status":"unresolved"}); continue
        p1,p2=push[-2:]
        def nearest(op, start, stop):
            for k in range(start-1,stop-1,-1):
                if ins[k]['op']==op:
                    return ins[k]
            return None
        a2=nearest('ld',p2, p1+1)
        l2=next((ins[k] for k in range(p2-1,p1,-1) if ins[k]['op']=='ld' and re.match(r'l\s*,',ins[k]['args'],re.I)),None)
        a1=next((ins[k] for k in range(p1-1,max(-1,p1-8),-1) if ins[k]['op']=='ld' and re.match(r'a\s*,',ins[k]['args'],re.I)),None)
        l1=next((ins[k] for k in range(p1-1,max(-1,p1-8),-1) if ins[k]['op']=='ld' and re.match(r'l\s*,',ins[k]['args'],re.I)),None)
        ma=re.match(r'a\s*,\s*([0-9A-F]+h)',a2['args'],re.I) if a2 else None
        mx=re.match(r'l\s*,\s*([0-9A-F]+h)',l2['args'],re.I) if l2 else None
        my=re.match(r'a\s*,\s*([0-9A-F]+h)',a1['args'],re.I) if a1 else None
        mp=re.match(r'l\s*,\s*([0-9A-F]+h)',l1['args'],re.I) if l1 else None
        slot=_imm(ma.group(1)) if ma else None
        calls.append({"address":f"{x['addr']:04X}","slot":slot,
                      "x_literal":_imm(mx.group(1)) if mx else None,
                      "y_literal_before_stack_arithmetic":_imm(my.group(1)) if my else None,
                      "pattern_literal":_imm(mp.group(1)) if mp else None,
                      "status":"static_slot" if slot is not None else "unresolved"})
    return calls


def _extract_sprite_cor_calls(ins):
    calls=[]
    for i,x in enumerate(ins):
        if x['op']!='call' or not re.search(r'\bSPRITE_COR\b',x['args'],re.I):
            continue
        a=next((ins[k] for k in range(i-1,max(-1,i-8),-1) if ins[k]['op']=='ld' and re.match(r'a\s*,',ins[k]['args'],re.I)),None)
        l=next((ins[k] for k in range(i-1,max(-1,i-8),-1) if ins[k]['op']=='ld' and re.match(r'l\s*,',ins[k]['args'],re.I)),None)
        ma=re.match(r'a\s*,\s*([0-9A-F]+h)',a['args'],re.I) if a else None
        ml=re.match(r'l\s*,\s*([0-9A-F]+h)',l['args'],re.I) if l else None
        calls.append({"call_address":f"{x['addr']:04X}","pattern_index":_imm(ma.group(1)) if ma else None,
                      "color":_imm(ml.group(1)) if ml else None,
                      "status":"static_pair" if ma and ml else "unresolved"})
    return calls


def audit(source: str) -> dict:
    ins=_parse(source)
    writes=[]
    reads=[]
    for x in ins:
        m=re.fullmatch(r'\(\s*([A-Z0-9_]+)\s*\)\s*,\s*a',x['args'],re.I) if x['op']=='ld' else None
        if m:
            addr=_symbol_addr(m.group(1))
            if addr is not None and TABLE_BASE <= addr < TABLE_BASE+TABLE_SIZE:
                off=addr-TABLE_BASE
                writes.append({"address":f"{x['addr']:04X}","line":x['line_no'],"symbol":m.group(1).upper(),
                               "memory_address":f"{addr:04X}","offset":off,"slot":off//4,
                               "field_offset":off%4,"field":["Y","X","pattern","reserved"][off%4]})
        mr=re.fullmatch(r'a\s*,\s*\(\s*([A-Z0-9_]+)\s*\)',x['args'],re.I) if x['op']=='ld' else None
        if mr:
            addr=_symbol_addr(mr.group(1))
            if addr is not None and TABLE_BASE <= addr < TABLE_BASE+TABLE_SIZE:
                off=addr-TABLE_BASE
                reads.append({"address":f"{x['addr']:04X}","symbol":mr.group(1).upper(),"offset":off,"slot":off//4,"field_offset":off%4})

    # Verify the dynamic trail ring: base + ((index + 4) & 0x0c), then Y/X/pattern.
    trail_section=source[source.find('RASTRO_BOLA:'):source.find('SPRITES_PARA_VRAM:')]
    trail_anchors=['ld hl,SPR_RASTRO','add a,004h','and 00Ch','ld (RASTRO_INDICE),a',
                   'add hl,bc','ld (hl),a','inc hl','ld (hl),a','inc hl','ld a,048h','ld (hl),a']
    pos=-1; trail_missing=[]
    for a in trail_anchors:
        q=trail_section.lower().find(a.lower(),pos+1)
        if q<0: trail_missing.append(a)
        else: pos=q

    # Extract static sprite definitions and pattern-color writes.
    sprite_defs=_extract_sprite_def_calls(ins)
    color_calls=_extract_sprite_cor_calls(ins)

    # Dynamic writer groups, anchored to the original source addresses.
    paddles={
      "routine":"MOVE_RAQUETES", "address":"9AA7",
      "player1":{"slots":[0,1,4,5],"x_formula":[{"slots":[0,4],"formula":"RAQ1_X - 6"},{"slots":[1,5],"formula":"RAQ1_X + 0x10"}],"y_formula":"RAQ1_Y - 6"},
      "player2":{"slots":[2,3,6,7],"x_formula":[{"slots":[2,6],"formula":"RAQ2_X - 6"},{"slots":[3,7],"formula":"RAQ2_X + 0x10"}],"y_formula":"RAQ2_Y - 6"},
      "pattern_routine":"RAQ_POSICIONA", "pattern_formula":[{"slots":[4,6],"formula":"A"},{"slots":[5,7],"formula":"A+4"},{"slots":[0,2],"formula":"A+0x20"},{"slots":[1,3],"formula":"A+0x24"}],
      "arithmetic":"8-bit Z80 arithmetic; values wrap modulo 256 before storage"
    }
    ball={"slots":[16,17],"position":{"x":"BOLA_X_INT - 6, written to both X fields","y":"BOLA_Y_INT - 6, written to both Y fields"},
          "pattern":{"slot16":"D94FD, animated between 0x60 and 0x76 in steps of 2; direction from CONTA_QUIQUES bit 0","slot17":"0x40 fixed by SPRITES_INIT"},
          "hidden_y":"0xC8 for both slots when MODO_ELEVADOR is activated"}
    trail={"slots":[18,19,20,21],"base":"SPR_RASTRO=0x9503","stride":4,
           "selection":"RASTRO_INDICE = (RASTRO_INDICE + 4) & 0x0C; slot = 18 + RASTRO_INDICE/4",
           "selected_slot_update":{"Y":"BOLA_Y_INT - 6","X":"BOLA_X_INT - 6","pattern":"0x48, then all four trail patterns are incremented by 4 in the same routine"},
           "pattern_offsets":[2,6,10,14],"pattern_step":4,
           "hidden_y":"0xC8 for all four slots when elevator mode is activated",
           "source_anchors_verified":not trail_missing,"missing_anchors":trail_missing}
    explosion={"slots":[28,29],"base":"SPR_EXPLOSAO=0x952B","spawn":{"slot28":{"Y":"TIJOLO_Y","X":"TIJOLO_X","pattern":"0x40"},
              "slot29":{"Y":"TIJOLO_Y + 1","X":"TIJOLO_X + 1","pattern":"0x40"}},
              "animation":"both pattern bytes advance by 2 from 0x40 through 0x5C; update stops when slot28 pattern equals 0x5C"}

    # Pattern-color table: SPRITE_COR takes (color, pattern-index), not slot index.
    color_semantics={"routine":"SPRITE_COR","address":"A028","input":"(color, pattern_index)",
                     "table_base":"0xF800","bytes_per_pattern":16,
                     "write":"two consecutive 8-byte fills, total 16 bytes per pattern index",
                     "vram_address_formula":"0xF800 + 16 * pattern_index",
                     "important_distinction":"pattern_index is not the OAM/attribute slot number"}
    static_color_pairs=[c for c in color_calls if c['status']=='static_pair']

    # Known slot roles and writer coverage.
    per_slot=[]
    for slot in range(32):
        slot_writes=[w for w in writes if w['slot']==slot]
        per_slot.append({"slot":slot,"offset":slot*4,"fields_written_directly":sorted({w['field'] for w in slot_writes},key=['Y','X','pattern','reserved'].index),
                         "direct_write_addresses":[w['address'] for w in slot_writes]})

    source_checks={
      "trail_dynamic_writer":not trail_missing,
      "sprite_def_slots_0_17":sorted({c['slot'] for c in sprite_defs if c['slot'] is not None})==list(range(18)),
      "color_calls_all_static":all(c['status']=='static_pair' for c in color_calls),
      "slot_table_bounds":all(0<=w['slot']<32 for w in writes),
      "expected_direct_writer_fields":{"Y","X","pattern"}=={w['field'] for w in writes}
    }
    return {
      "stage":"BN18","source":"reference/break_prg.asm",
      "method":"static instruction scan of the original annotated Z80 listing plus explicit source-anchored models for indexed trail writes and subsystem update routines",
      "slot_groups":SLOT_GROUPS,
      "sprite_definitions":{"call_sites":sprite_defs,"count":len(sprite_defs),"static_slots":sorted({c['slot'] for c in sprite_defs if c['slot'] is not None})},
      "direct_attribute_writes":{"count":len(writes),"writes":writes,"reads":reads,"per_slot":per_slot},
      "dynamic_updates":{"paddles":paddles,"ball":ball,"trail":trail,"explosion":explosion},
      "scoreboard_static_layout":[{"slot":c["slot"],"y_formula":"0xBE + 5 = 0xC3","x":c["x_literal"],"pattern":c["pattern_literal"]} for c in sprite_defs if c["slot"] is not None and 8 <= c["slot"] <= 15],
      "pattern_color_table":{"semantics":color_semantics,"static_call_sites":color_calls,"static_pairs":static_color_pairs},
      "commit_contract":{"shadow_table_bytes":128,"slot_stride":4,"committed_slots":[0,29],"scroll_adjusted_slots":[0,21],"unadjusted_slots":[22,29],"uncommitted_slots":[30,31],"bytes_emitted":120},
      "metrics":{"direct_writes":len(writes),"direct_read_refs":len(reads),"sprite_def_calls":len(sprite_defs),
                 "sprite_def_unique_slots":len({c['slot'] for c in sprite_defs if c['slot'] is not None}),
                 "sprite_cor_calls":len(color_calls),"static_color_pairs":len(static_color_pairs),
                 "slots_with_direct_symbolic_writes":sorted({w['slot'] for w in writes}),
                 "source_checks_passed":all(source_checks.values())},
      "source_checks":source_checks,
      "limitations":[
        "The direct symbolic scan does not prove the absence of computed writes; the trail ring is separately modeled from its explicit HL pointer arithmetic.",
        "The paddles, ball, trail and explosion formulas are source-level interpretations, not results from executing the Z80 program.",
        "The score display's glyph/pattern bitmap data are written through VRAM routines and are not reconstructed here.",
        "Pattern color calls are statically decoded only when color and pattern index are immediate loads near the call site.",
        "No Z80 execution, MSX VDP timing, VASM assembly or WinUAE execution was performed."
      ]
    }


def paddle_positions(x1:int,y1:int,x2:int,y2:int)->dict:
    """Return the 8-bit X/Y fields written by MOVE_RAQUETES for slots 0..7."""
    x1,y1,x2,y2=(v&0xff for v in (x1,y1,x2,y2))
    return {
      0:((x1-6)&255,(y1-6)&255), 1:((x1+0x10)&255,(y1-6)&255),
      2:((x2-6)&255,(y2-6)&255), 3:((x2+0x10)&255,(y2-6)&255),
      4:((x1-6)&255,(y1-6)&255), 5:((x1+0x10)&255,(y1-6)&255),
      6:((x2-6)&255,(y2-6)&255), 7:((x2+0x10)&255,(y2-6)&255),
    }


def trail_tick(table:bytes, current_index:int, ball_x:int, ball_y:int)->tuple[bytes,int,int]:
    """Model one RASTRO_BOLA update after its four-frame divider fires.

    The chosen record is written Y/X/pattern=0x48; then all four trail pattern
    bytes are incremented by four, so the newly selected pattern ends at 0x4C.
    """
    if len(table)<128: raise ValueError('sprite table must contain 128 bytes')
    out=bytearray(table); idx=((current_index&0xff)+4)&0x0c; slot=18+idx//4; off=slot*4
    out[off]=(ball_y-6)&0xff; out[off+1]=(ball_x-6)&0xff; out[off+2]=0x48
    for s in range(18,22): out[s*4+2]=(out[s*4+2]+4)&0xff
    return bytes(out),idx,slot


def ball_pattern_tick(pattern:int, bounce_counter:int)->int:
    p=pattern&0xff
    if (bounce_counter&1)==0:
        p=(p+2)&0xff
        if p==0x78: p=0x60
    else:
        p=(p-2)&0xff
        if p==0x5e: p=0x76
    return p


def explosion_pattern_tick(pattern:int)->int:
    p=pattern&0xff
    return p if p==0x5c else (p+2)&0xff


def render_summary(r:dict)->str:
    m=r['metrics']; c=r['pattern_color_table']; d=r['dynamic_updates']
    lines=["# BN18 — inventário dos slots e atualização dinâmica de sprites","",
      f"- Escritas simbólicas diretas na tabela: **{m['direct_writes']}**",
      f"- Referências de leitura simbólicas: **{m['direct_read_refs']}**",
      f"- Chamadas estáticas de SPRITE_DEF: **{m['sprite_def_calls']}**",
      f"- Chamadas estáticas de SPRITE_COR: **{m['sprite_cor_calls']}**",
      f"- Verificações estruturais aprovadas: **{sum(r['source_checks'].values())}/{len(r['source_checks'])}**","",
      "## Grupos de slots","",
      "| Slots | Grupo | Função |","|---:|---|---|"]
    for g in r['slot_groups']: lines.append(f"| {g['first']}–{g['last']} | {g['name']} | {g['role']} |")
    lines += ["","## Atualização dinâmica","",
      "### Raquetes — slots 0–7","",
      "Cada raquete usa quatro sprites: dois X distintos (base −6 e base +10), repetidos em duas camadas. Todos recebem Y = RAQ_Y −6. Os padrões são atualizados por RAQ_POSICIONA:",
      "- slots 4 e 6: A; slots 5 e 7: A+4; slots 0 e 2: A+0x20; slots 1 e 3: A+0x24.",
      "- A assume 0 (larga), 8 (normal) ou 0x10 (estreita), conforme o comentário original.","",
      "### Placar — slots 8–15","",
      "SPRITES_PLACAR define oito registros estáticos. MOSTRA_PLACAR atualiza os bitmaps dos padrões na VRAM por VRAM_TEXTO; esta etapa não tenta reconstruir os bytes desses bitmaps.","",
      "### Bola — slots 16–17","",
      "Ambos compartilham posição. O padrão do slot 16 anima entre 0x60 e 0x76, em passos de dois; o slot 17 permanece em 0x40. No modo elevador, os dois Y passam a 0xC8.","",
      "### Rastro — slots 18–21","",
      "RASTRO_INDICE percorre quatro registros com passo 4 e máscara 0x0C. A cada disparo do divisor, o registro selecionado recebe Y/X da bola menos seis e padrão 0x48; depois os quatro padrões avançam quatro. Assim, o recém-selecionado termina em 0x4C.","",
      "### Explosão — slots 28–29","",
      "Ao destruir um tijolo, os dois registros recebem posições adjacentes (slot 29 deslocado +1,+1) e padrão 0x40. Os dois padrões avançam em passos de dois até 0x5C.","",
      "## Placar: posição inicial dos slots 8–15","",
      "`SPRITES_PLACAR` cria os oito registros com Y calculado como `0xBE + 5 = 0xC3`. Os X e padrões literais recuperados são:","",
      "| Slot | Y final | X | Padrão |","|---:|---:|---:|---:|"]
    for rec in r['scoreboard_static_layout']:
        lines.append(f"| {rec['slot']} | `C3` | `{rec['x']:02X}` | `{rec['pattern']:02X}` |")
    lines += ["","## SPRITE_COR: índice de padrão, não índice de slot","",
      "A rotina `SPRITE_COR` recebe `(cor, índice_de_padrão)`, calcula `0xF800 + 16*n` e preenche 16 bytes. O índice não deve ser confundido com o slot da tabela de atributos. As 32 chamadas imediatas decodificadas (incluindo as duas configurações alternativas em B676–B70F) são:","",
      "| Chamada | Padrão | Cor |","|---:|---:|---:|"]
    for p in c['static_pairs']:
        lines.append(f"| `{p['call_address']}` | {p['pattern_index']} | {p['color']} |")
    lines += ["","As primeiras 16 chamadas estão em `SPRITES_INIT`; as 16 seguintes reconfiguram os padrões 0–7 em dois arranjos alternativos.","",
      "## Contrato de commit","",
      "- Shadow RAM: 128 bytes, 32 registros de quatro bytes.",
      "- Commit: slots 0–29 (120 bytes). Slots 0–21 recebem ajuste de Y; slots 22–29 são copiados sem ajuste.",
      "- Slots 30–31 não são transmitidos.","",
      "## Validação e limites","",
      "- As verificações confirmam os índices estáticos, as chamadas de cor e as âncoras do anel de rastro.",
      "- Escritas com ponteiros calculados são incluídas somente quando o padrão de acesso está explicitamente documentado (caso do rastro).",
      "- Não houve execução Z80/VDP, montagem VASM nem execução no WinUAE."]
    return '\n'.join(lines)+'\n'


def main():
    p=argparse.ArgumentParser(); p.add_argument('--source',type=Path,default=Path('reference/break_prg.asm'))
    p.add_argument('--json',type=Path,default=Path('reports/sprite_runtime_bn18.json'))
    p.add_argument('--summary',type=Path,default=Path('reports/sprite_runtime_bn18_summary.md'))
    a=p.parse_args(); r=audit(a.source.read_text(encoding='latin1'))
    a.json.parent.mkdir(parents=True,exist_ok=True); a.summary.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(r,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    a.summary.write_text(render_summary(r),encoding='utf-8')
    print(f"BN18: {r['metrics']['direct_writes']} writes; {r['metrics']['sprite_def_calls']} sprite defs; {r['metrics']['sprite_cor_calls']} color calls; checks={'PASS' if r['metrics']['source_checks_passed'] else 'FAIL'}")
    if not r['metrics']['source_checks_passed']: raise SystemExit(1)
if __name__=='__main__': main()
