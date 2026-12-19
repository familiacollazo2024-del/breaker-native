#!/usr/bin/env python3
"""BN15: source-anchored audit of text, sprite commit, sound tick and SubROM setup.

This tool verifies ordered instruction anchors and records source evidence. It is
not a Z80 emulator and does not prove external BIOS/SubROM behavior.
"""
from __future__ import annotations
import argparse, json, re
from pathlib import Path

CONTRACTS = [
  {
    "name":"IMPRIME_CHAR", "address":"A309", "kind":"bios_font_glyph_to_msx_vram",
    "vm_stack":"(caractere --)", "vm_cells_consumed":1,
    "inputs":{"character":"one VM stack cell; low byte is the encoded character","CGTABL":"BIOS font pointer at address 0x0004","TXT_X":"destination X in pixels","TXT_Y":"destination Y in pixels","TXT_ALTO":"0 selects 10-pixel cell; nonzero selects 18-pixel cell","TXT_COR_FUNDO":"background color","TXT_COR":"glyph foreground color","TXT_COR_SOMBRA":"outline/shadow color","TXT_SOMBRA":"outline mode flag","TXT_ESPACO":"horizontal advance"},
    "transform":{"bit7":"subtract 0x60 from character code","bit6":"XOR character code with 0x20; encoded case-control path is handled through the VM stack"},
    "glyph":{"source":"CGTABL + (transformed_character * 8)","source_rows":8,"source_bits_per_row":8,"cell_width":10,"normal_cell_height":10,"tall_cell_height":18,"tall_mode":"each of the eight source rows is expanded twice; remaining cell rows stay background","buffer":"0xF444..0xF4F7 (180 bytes); dimensions are stored separately at 0xF440..0xF443; 10-byte row stride; glyph begins at 0xF44F"},
    "pipeline":["initialize 10x10 or 10x18 dimensions at 0xF440","fill 180-byte pixel buffer at 0xF444 with background color","expand 8x8 BIOS glyph beginning at 0xF44F into 10-byte rows","apply TXT_CONTORNO outline/shadow pass","call EXTROM with IX=0x0195 (SubROM BLTMV per source comment), HL=SUB_PARAMS, source buffer at 0xF444","advance TXT_X by TXT_ESPACO"],
    "effects":{"memory":["DA236 encoded/transformed character","DA238 glyph address","0xF440..0xF443 dimensions plus 0xF444..0xF4F7 glyph staging buffer","SubROM parameter area 0xF562..","TXT_X"],"device":["MSX SubROM EXTROM entry 0x015F, function 0x0195; source comment identifies BLTMV and transparent-color operation TIMP"],"control_flow":["pushes and restores Z80 DE around EXTROM call","DI before SubROM call and EI afterward; does not restore prior interrupt-enable state"]},
    "anchors":["ld a,(de)","ld (DA236),a","ld hl,0000Ah","ld (0F440h),hl","ld a,(TXT_ALTO)","ld a,(TXT_COR_FUNDO)","ld a,0B4h","call RT_FILL","ld hl,(CGTABL)","ld (DA238),hl","call TXT_EXPANDE","call TXT_CONTORNO","di","ld a,008h","ld (0F570h),a","ld hl,0F440h","ld (SUB_PARAMS),hl","ld ix,00195h","call EXTROM","ei","ld a,(TXT_ESPACO)","ld (TXT_X),a","ret"],
    "confidence":"high_source_sequence_with_bios_subrom_dependency",
    "native_implication":"Implement a counted, encoded-character glyph renderer with the same 8x8 BIOS font semantics only if the original CGTABL font is reproduced. Preserve 10x10/10x18 cells, background fill, outline rules, transparency and TXT_X advance. Note that TXT_CONTORNO reads the high byte at 0xF443 when choosing 100 versus 180 iterations; that byte is zero for the stored heights, so the 180-byte path is selected even for a 10x10 cell. Do not call MSX SubROM in the Amiga implementation."
  },
  {
    "name":"SPRITES_PARA_VRAM", "address":"9E2F", "kind":"vdp_sprite_attribute_frame_commit",
    "vm_stack":"register routine; no VM data-stack arguments", "vm_cells_consumed":0,
    "inputs":{"SPR_ATRIB":"source attribute table in RAM","SCROLL_Y":"vertical scroll offset"},
    "outputs":"writes sprite attribute data to the VDP and writes SCROLL_Y to VDP register 23",
    "transfer":{"first_group":"22 entries; for each entry, Y is adjusted by SCROLL_Y, value 0xD8 is replaced with 0xD7, then X/pattern/color bytes are emitted (4 bytes per entry total)","second_group":"8 entries transferred as 5 OUTI bytes per entry; exact semantic meaning of the fifth byte is not decoded by this routine contract","total":"30 entries are processed by the two loops"},
    "effects":{"memory":["reads SPR_ATRIB sequentially","reads SCROLL_Y"],"device":["selects VDP register 14 and sets VRAM write address 0x1FA00","writes sprite attributes through VDP data port","writes SCROLL_Y to VDP register 23"],"control_flow":["first loop B=0x58, 22 iterations, one computed Y byte plus three OUTI operations","second loop B=0x28, eight iterations, five OUTI operations per iteration"]},
    "anchors":["ld hl,SPR_ATRIB","ld de,03A00h","ld a,(00007h)","ld a,007h","out (c),a","ld a,00Eh","set 6,d","ld b,058h","ld a,(SCROLL_Y)","add a,(hl)","cp 0D8h","ld a,0D7h","out (c),a","outi","djnz L9E4D","ld b,028h","outi","djnz L9E65","ld a,(SCROLL_Y)","ld a,017h","ret"],
    "confidence":"high_source_sequence; fifth-byte semantics deliberately unspecified",
    "native_implication":"Use this as a frame-level commit boundary. Build native Amiga sprite/plane state from the RAM-side shadow table and apply scroll at a controlled frame phase. Do not reproduce VDP port programming. The different record lengths in the two groups must be understood before translating the table layout."
  },
  {
    "name":"SOM_TICK", "address":"95F1", "kind":"per_frame_psg_effect_state_machine",
    "vm_stack":"register/memory routine; no VM data-stack arguments", "vm_cells_consumed":0,
    "inputs":{"SOM_DURACAO":"remaining frame ticks","SOM_FREQ":"current PSG period","SOM_DFREQ":"period delta per frame","SOM_PRIORIDADE":"active effect priority"},
    "outputs":"updates PSG channel C period each tick; when duration reaches zero, sets channel C volume to zero and clears priority",
    "state_transitions":["if duration is zero on entry, return without I/O","otherwise decrement duration and store it","if the decremented duration is zero, select PSG register 10, write volume 0, clear SOM_PRIORIDADE and return","otherwise add SOM_DFREQ to SOM_FREQ modulo 16 bits, write period low byte to PSG register 4 and high byte to register 5, then return"],
    "effects":{"memory":["SOM_DURACAO","SOM_FREQ","SOM_PRIORIDADE"],"device":["PSG index/data ports 0xA0/0xA1","register 10 channel C volume","registers 4 and 5 channel C tone period"],"control_flow":["called from INT_JOGO at 0x9EED","used as tail jump from INT_MENU at 0x9EFC"]},
    "anchors":["ld hl,(SOM_DURACAO)","ret z","dec hl","ld (SOM_DURACAO),hl","jp nz,L960E","ld a,00Ah","out (0A0h),a","ld a,000h","out (0A1h),a","ld (SOM_PRIORIDADE),a","ret","ld hl,(SOM_FREQ)","ld bc,(SOM_DFREQ)","add hl,bc","ld (SOM_FREQ),hl","ld a,004h","out (0A0h),a","out (0A1h),a","ld a,005h","out (0A0h),a","out (0A1h),a","ret"],
    "confidence":"high_source_sequence_and_interrupt_call_sites",
    "native_implication":"Port the frame-tick state machine, including zero-duration early return, decrement-before-test, 16-bit period ramp, channel/effect priority ownership and exact termination. Paula output scheduling is a separate backend; keep the state machine independent of Paula register writes."
  },
  {
    "name":"COPY_PARAMS", "address":"A1B9", "kind":"subrom_parameter_block_builder",
    "vm_stack":"(sx, sy, dx, dy, nx, ny --) per source comment", "vm_cells_consumed":6,
    "inputs":{"stack":"six 16-bit values consumed through six RT_POP_HL calls"},
    "outputs":"fills the six coordinate/dimension words in the SubROM parameter block at 0xF562..0xF56D",
    "pop_to_offset_order":["first popped word -> 0xF562","second popped word -> 0xF564","third popped word -> 0xF56A","fourth popped word -> 0xF56C","fifth popped word -> 0xF566","sixth popped word -> 0xF568"],
    "effects":{"memory":["0xF562, 0xF564, 0xF566, 0xF568, 0xF56A, 0xF56C"],"device":[],"control_flow":["calls RT_POP_HL six times","returns after parameter writes"]},
    "anchors":["call RT_POP_HL","ld (SUB_PARAMS),hl","call RT_POP_HL","ld (0F564h),hl","call RT_POP_HL","ld (0F56Ah),hl","call RT_POP_HL","ld (0F56Ch),hl","call RT_POP_HL","ld (0F566h),hl","call RT_POP_HL","ld (0F568h),hl","ret"],
    "confidence":"high_exact_pop_to_offset_mapping; stack notation inherited from source comment",
    "native_implication":"Do not retain this MSX parameter block in the native renderer. Translate the six logical values into an explicit native rectangle structure after validating call-site argument order. The report preserves raw pop-to-offset mapping to avoid silently assuming stack orientation."
  },
  {
    "name":"EXTROM", "address":"015F", "kind":"msx_bios_subrom_dispatch_entry",
    "vm_stack":"not a VM routine; BIOS entry point", "vm_cells_consumed":None,
    "inputs":{"IX":"SubROM function number in observed call sites","HL":"parameter block for functions that receive one; not universal across every call site"},
    "outputs":"external BIOS/SubROM operation; exact register preservation and error behavior are not established by the game call sites alone",
    "observed_functions":{"0x0191":"COPY_VRAM: BLTVV block copy","0x0195":"IMPRIME_CHAR: BLTMV per source comment","0x00D1":"call site at 0xA19D; operation not interpreted here","0x013D":"tail call at 0xA1B2; operation not interpreted here","0x0085":"call site at 0xA224; operation not interpreted here","0x0095":"call site at 0xA444; operation not interpreted here","0x009D":"tail call at 0xA45A; operation not interpreted here","0x00C9":"SUB_C9 wrapper","0x00CD":"SUB_CD wrapper"},
    "effects":{"memory":["function-specific parameter blocks and MSX BIOS/SubROM state"],"device":["MSX BIOS EXTROM dispatch entry at 0x015F"],"control_flow":["called with IX-selected function; some wrappers preserve DE around call, others save HL/DE according to local needs"]},
    "anchors":["EXTROM       equ 0015Fh","ld ix,00191h","call EXTROM","ld ix,00195h","call EXTROM","ld ix,000D1h","call EXTROM","ld ix,0013Dh","jp EXTROM","ld ix,00085h","call EXTROM","ld ix,00095h","call EXTROM","ld ix,0009Dh","jp EXTROM","ld ix,000C9h","call EXTROM","ld ix,000CDh","call EXTROM"],
    "confidence":"high_for_entry_and_observed_function_ids; low_or_unknown_for_uninterpreted_functions",
    "native_implication":"EXTROM is an MSX platform boundary, not a native service to emulate wholesale. Replace each used function with a named Amiga-side operation; keep unclassified function IDs unresolved until their call sites are analyzed."
  }
]

CALLSITE_NAMES = ["IMPRIME_CHAR", "SPRITES_PARA_VRAM", "SOM_TICK", "COPY_PARAMS", "COPY_VRAM", "EXTROM"]

def label_index(lines: list[str], label: str) -> int | None:
    for i, line in enumerate(lines):
        if line.strip() == label + ':':
            return i
    return None

def find_ordered(window: str, anchors: list[str], base_line: int):
    pos=0; evidence=[]; failed=[]
    for anchor in anchors:
        at=window.find(anchor,pos)
        if at < 0:
            failed.append(anchor)
        else:
            pos=at+len(anchor)
            evidence.append({"anchor":anchor,"line":base_line+window[:at].count('\n')})
    return evidence, failed

def audit(source: str):
    lines=source.splitlines(); whole='\n'.join(lines); out=[]
    for c in CONTRACTS:
        if c['name']=='EXTROM':
            # EXTROM is an EQU, not a code label.
            start=next((i for i,x in enumerate(lines) if re.match(r'^EXTROM\s+equ\s+0015Fh',x,re.I)),None)
        else:
            start=label_index(lines,c['name'])
        if start is None:
            out.append({"name":c['name'],"address":c['address'],"status":"missing_entry","failed_anchors":c['anchors']}); continue
        # Routine-local windows are bounded by 100 lines; EXTROM anchors span the source.
        window=whole if c['name']=='EXTROM' else '\n'.join(lines[start:min(len(lines),start+100)])
        if c['name']=='EXTROM':
            evidence=[]; failed=[]
            for anchor in c['anchors']:
                at=whole.find(anchor)
                if at < 0: failed.append(anchor)
                else: evidence.append({"anchor":anchor,"line":whole[:at].count('\n')+1})
        else:
            evidence,failed=find_ordered(window,c['anchors'],start+1)
        out.append({"name":c['name'],"address":c['address'],"status":"verified_anchors" if not failed else "anchor_mismatch","source_start_line":start+1,"evidence":evidence,"failed_anchors":failed,"contract":c})
    # Direct textual call-site inventory (CALL and JP are kept distinct).
    calls={}
    for name in CALLSITE_NAMES:
        calls[name]={"call":len(re.findall(r'\bcall\s+'+re.escape(name)+r'\b',whole,re.I)),"jp":len(re.findall(r'\bjp\s+'+re.escape(name)+r'\b',whole,re.I))}
    return {"stage":"BN15","source":"reference/break_prg.asm (annotated original Z80 listing)","method":"ordered source-anchor verification, explicit manual contracts, and textual call-site inventory; not a Z80 emulator","routine_count":len(out),"verified_count":sum(x['status']=='verified_anchors' for x in out),"failed_count":sum(x['status']!='verified_anchors' for x in out),"call_sites":calls,"routines":out}

def render_summary(r):
    lines=['# BN15 — contratos funcionais de texto, sprites, áudio e SubROM','',f"- Contratos com âncoras verificadas: **{r['verified_count']}/{r['routine_count']}**",'- Método: conferência de sequências de instruções no assembly anotado e inventário textual de CALL/JP.','- Não é emulador Z80, prova formal nem validação de BIOS/SubROM/VDP.','', '| Rotina | Endereço | Efeito principal | Estado |','|---|---:|---|---|']
    for x in r['routines']:
        c=x.get('contract',{}); lines.append(f"| {x['name']} | {x['address']} | {c.get('kind','—')} | {x['status']} |")
    lines += ['', '## Chamadas encontradas no assembly']
    for n,v in r['call_sites'].items(): lines.append(f"- `{n}`: {v['call']} CALL, {v['jp']} JP")
    lines += ['', '## Decisões e ressalvas', '- `IMPRIME_CHAR` consome um caractere da pilha virtual; a rasterização usa CGTABL, buffer de 10 pixels por linha, contorno e SubROM 0x0195.', '- `SPRITES_PARA_VRAM` tem dois formatos de transferência: 22 entradas com 4 bytes e 8 entradas com 5 bytes. O significado do quinto byte não foi inferido.', '- `SOM_TICK` decrementa a duração antes de testar o término; quando chega a zero, silencia o canal C e limpa a prioridade. Caso contrário, soma o delta de período e escreve os registros 4 e 5.', '- `COPY_PARAMS` registra a ordem exata de cada pop para o bloco SubROM; a ordem lógica dos argumentos deve ser validada nos chamadores antes da tradução.', '- `EXTROM` é mantido como fronteira externa. Funções não interpretadas permanecem explicitamente desconhecidas.', '', '## Validação', '- Os testes verificam a presença e a ordem das âncoras no assembly e alguns invariantes dos contratos. Não executam instruções Z80.', '- Não houve montagem VASM nem execução no WinUAE.']
    return '\n'.join(lines)+'\n'

def main():
    p=argparse.ArgumentParser(); p.add_argument('--source',type=Path,default=Path('reference/break_prg.asm')); p.add_argument('--json',type=Path,default=Path('reports/functional_contracts_bn15.json')); p.add_argument('--summary',type=Path,default=Path('reports/functional_contracts_bn15_summary.md'))
    a=p.parse_args(); r=audit(a.source.read_text(encoding='latin1')); a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(r,indent=2,ensure_ascii=False)+'\n',encoding='utf-8'); a.summary.write_text(render_summary(r),encoding='utf-8'); print(f"BN15: {r['verified_count']}/{r['routine_count']} contracts source-verified")
    if r['failed_count']: raise SystemExit(1)
if __name__=='__main__': main()
