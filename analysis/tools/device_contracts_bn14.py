#!/usr/bin/env python3
"""BN14: source-anchored device/routine contract audit for Breaker.

This is deliberately a documentation/consistency checker, not a Z80 emulator.
It verifies that the annotated original source still contains the instruction
anchors on which each manual contract is based and emits a machine-readable
report with exact source line references.
"""
from __future__ import annotations
import argparse, json, re
from pathlib import Path

CONTRACTS = [
  {
    "name":"SPRITE_COR", "address":"A028", "kind":"msx_vdp_sprite_color_table",
    "vm_stack":"(cor, n --)", "vm_cells_consumed":2,
    "inputs":{"cor":"byte color value","n":"sprite index; used as 16-byte record index"},
    "outputs":"none",
    "effects":{"memory":["VP_ENDERECO","VP_VALOR"],"device":["MSX VDP VRAM color table at 0x1F800 + 16*n; writes 16 bytes in two groups of 8"],"control_flow":["DI before VRAM writes; EI before RET (does not restore prior interrupt-enable state)"]},
    "calls":["RT_POP_HL","VRAM_PREENCHE8"],
    "anchors":["call RT_POP_HL","ld (VP_ENDERECO),hl","ld (VP_VALOR),a","di","ld bc,0F800h","call VRAM_PREENCHE8","ld bc,00008h","ei"],
    "confidence":"high_source_sequence",
    "native_implication":"Update the Amiga-side sprite color representation; do not emulate the MSX VDP address protocol. Preserve 16-byte per-sprite layout only if the native renderer chooses it. Explicitly model interrupt/critical-section behavior."
  },
  {
    "name":"COPY_VRAM", "address":"A1DE", "kind":"msx_subrom_vram_block_copy",
    "vm_stack":"(sx, sy, dx, dy, nx, ny --)", "vm_cells_consumed":6,
    "inputs":{"sx":"source X","sy":"source Y","dx":"destination X","dy":"destination Y","nx":"width","ny":"height"},
    "outputs":"none",
    "effects":{"memory":["SUB_PARAMS fields at 0xF562..0xF56D","SubROM parameter bytes 0xF56F and 0xF570 set to zero"],"device":["calls MSX SubROM EXTROM function 0x0191 (BLTVV)"],"control_flow":["preserves DE around EXTROM call"]},
    "calls":["COPY_PARAMS","EXTROM"],
    "anchors":["call COPY_PARAMS","ld (0F56Fh),a","ld (0F570h),a","ld ix,00191h","call EXTROM","pop de","ret"],
    "confidence":"high_parameters_external_semantics",
    "native_implication":"Replace with a native rectangle-copy operation over the Amiga framebuffer/planar surface. The source confirms parameter order and SubROM function ID, but not clipping, overlap, or pixel-format semantics; those must be established from callers or observed behavior before exact emulation."
  },
  {
    "name":"SPRITE_DEF", "address":"A79D", "kind":"sprite_attribute_shadow_update",
    "vm_stack":"(padrao, y, x, n --)", "vm_cells_consumed":4,
    "inputs":{"padrao":"sprite pattern number","y":"vertical coordinate","x":"horizontal coordinate","n":"sprite index"},
    "outputs":"none",
    "effects":{"memory":["SPR_ATRIB shadow table in RAM; writes pattern, Y and X into the selected 4-byte sprite attribute record"],"device":[],"control_flow":["does not write the VDP directly; a later transfer routine commits the table"]},
    "calls":["RT_PUSH_HL_BC","RT_CFETCH","RT_PUSH_A","RT_SHL","RT_ADD","RT_POP_HL"],
    "anchors":["ld a,(de)","ld (DA759),a","ld (DA757),a","ld (DA758),a","ld (DA75A),a","ld hl,SPR_ATRIB","ld (hl),a","ret"],
    "confidence":"high_source_sequence",
    "native_implication":"Keep a CPU-side sprite attribute list and update it here; do not force immediate hardware sprite DMA/update for every attribute change. A later frame-level commit should mirror SPRITES_PARA_VRAM semantics."
  },
  {
    "name":"IMPRIME_STR", "address":"A3F6", "kind":"text_string_draw_loop",
    "vm_stack":"(endereco, tamanho --)", "vm_cells_consumed":2,
    "inputs":{"endereco":"source byte-string address","tamanho":"number of characters"},
    "outputs":"none",
    "effects":{"memory":["DA3F5 remaining character count","DA3F3 current source pointer"],"device":["draws each character through IMPRIME_CHAR; that routine uses BIOS CGTABL and SubROM graphics operations"],"control_flow":["loops until remaining count reaches zero; does not require NUL terminator"]},
    "calls":["RT_POP_HL","RT_PUSH_A","RT_POP_TEST","IMPRIME_CHAR"],
    "anchors":["ld a,(de)","ld (DA3F5),a","call RT_POP_HL","ld (DA3F3),hl","call IMPRIME_CHAR","inc hl","dec (hl)","ret"],
    "confidence":"high_source_sequence",
    "native_implication":"Implement as a counted-string renderer, not a NUL-terminated C string. The glyph rasterization, 10-pixel cell, color/background and shadow rules belong to IMPRIME_CHAR/TXT_* and need their own rendering contract."
  },
  {
    "name":"SOM_TOCA", "address":"9628", "kind":"psg_channel_c_priority_sound_trigger",
    "vm_stack":"register ABI; no VM data-stack arguments", "vm_cells_consumed":0,
    "inputs":{"A":"priority (0..255 as caller convention)","DE":"initial PSG period","HL":"period delta per tick","BC":"duration in ticks"},
    "outputs":"none",
    "effects":{"memory":["SOM_PRIORIDADE","SOM_DFREQ","SOM_FREQ","SOM_DURACAO"],"device":["writes PSG register 10 volume=15 through ports 0xA0/0xA1; register 10 is channel C volume"],"control_flow":["rejects request when current priority >= requested priority; accepted request replaces current sound state","SOM_TICK later advances frequency and ends the sound"]},
    "calls":[],
    "anchors":["push bc","ld a,(SOM_PRIORIDADE)","jp nc,L9656","ld (SOM_PRIORIDADE),a","out (0A0h),a","out (0A1h),a","ld (SOM_DFREQ),hl","ld (SOM_FREQ),de","ld (SOM_DURACAO),bc","ret"],
    "confidence":"high_source_sequence",
    "native_implication":"Port the priority arbitration and per-frame frequency ramp/duration state machine, not just the initial trigger. Replace PSG channel-C tone with a Paula voice/effect policy while preserving priority and tick semantics."
  },
  {
    "name":"SPRITES_PARA_VRAM", "address":"9E2F", "kind":"frame_sprite_table_commit",
    "vm_stack":"register routine; no documented VM stack parameters", "vm_cells_consumed":0,
    "inputs":{"SPR_ATRIB":"CPU-side sprite attribute shadow table","SCROLL_Y":"vertical scroll register shadow"},
    "outputs":"commits sprite attributes to VDP VRAM and writes vertical scroll register 23",
    "effects":{"memory":["reads SPR_ATRIB","reads SCROLL_Y"],"device":["writes sprite attribute table at VRAM 0x1FA00","writes VDP register 23","adds scroll adjustment to Y for sprites 0..21; 22..29 are handled separately"]},
    "calls":[],
    "anchors":["ld hl,SPR_ATRIB","ld de,03A00h","ld b,058h","ld a,(SCROLL_Y)"],
    "confidence":"medium_source_sequence",
    "native_implication":"This is the frame-level commit boundary for sprite attributes and scroll. The Amiga implementation should batch sprite/plane updates at a defined frame phase rather than coupling them to SPRITE_DEF. Exact register-transfer details need separate full routine audit."
  }
]

def find_label(lines, name):
    target = name + ':'
    for i, line in enumerate(lines):
        if line.strip() == target:
            return i
    return None

def audit(source: str):
    lines = source.splitlines()
    out=[]
    for c in CONTRACTS:
        i=find_label(lines,c['name'])
        # A couple of symbols have exact address comments but source label is exact.
        if i is None:
            out.append({"name":c['name'],"address":c['address'],"status":"missing_label","failed_anchors":c['anchors']})
            continue
        # Search forward from the label through a bounded window. This is an anchor
        # check, not a control-flow decoder; every anchor must be present in order.
        window='\n'.join(lines[i:i+100])
        pos=0; failed=[]; evidence=[]
        for anchor in c['anchors']:
            at=window.find(anchor,pos)
            if at < 0:
                failed.append(anchor)
            else:
                pos=at+len(anchor)
                abs_line=i+window[:at].count('\n')+1
                evidence.append({"anchor":anchor,"line":abs_line})
        out.append({"name":c['name'],"address":c['address'],"status":"verified_anchors" if not failed else "anchor_mismatch","failed_anchors":failed,"source_start_line":i+1,"evidence":evidence,"contract":c})
    return {"stage":"BN14","source":"reference/break_prg.asm (annotated original Z80 listing)","method":"ordered source-anchor verification; manual semantic contracts; not a Z80 emulator or formal proof","routine_count":len(out),"verified_count":sum(x['status']=='verified_anchors' for x in out),"failed_count":sum(x['status']!='verified_anchors' for x in out),"routines":out}

def main():
    p=argparse.ArgumentParser(); p.add_argument('--source',type=Path,default=Path('reference/break_prg.asm')); p.add_argument('--json',type=Path,default=Path('reports/device_contracts_bn14.json')); p.add_argument('--summary',type=Path,default=Path('reports/device_contracts_bn14_summary.md'))
    a=p.parse_args(); result=audit(a.source.read_text(encoding='latin1'))
    a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    rows=['# BN14 — contratos de rotinas gráficas, sprite e áudio','',f"- Rotinas verificadas: **{result['verified_count']}/{result['routine_count']}**",'- Método: conferência ordenada de âncoras no assembly anotado; contratos semânticos manuais.','- Não é emulador Z80, prova formal nem validação de VDP/BIOS/SubROM.','', '| Rotina | Endereço | Pilha virtual | Estado |','|---|---:|---|---|']
    for r in result['routines']:
        c=r.get('contract',{})
        rows.append(f"| {r['name']} | {r['address']} | {c.get('vm_stack','—')} | {r['status']} |")
    rows += ['', '## Limites importantes','', '- `COPY_VRAM` depende da SubROM MSX (EXTROM 0x0191); clipping, sobreposição e formato não são determinados por esta rotina isolada.', '- `SPRITE_DEF` altera a tabela sombra em RAM; `SPRITES_PARA_VRAM` é a fronteira de commit para a VRAM.', '- `IMPRIME_STR` é uma string contada; o desenho de cada glifo está em `IMPRIME_CHAR` e seus auxiliares.', '- `SOM_TOCA` apenas agenda/substitui um som. A evolução por quadro e o encerramento ocorrem em `SOM_TICK`.', '- `SPRITE_COR` executa `DI` seguido de `EI`; não preserva o estado anterior de interrupções.', '', '## Próximo passo sugerido','', 'Auditar por completo `IMPRIME_CHAR`, `SPRITES_PARA_VRAM`, `SOM_TICK` e `COPY_PARAMS`/`EXTROM`, depois desenhar os equivalentes Amiga independentes do MSX.']
    a.summary.write_text('\n'.join(rows)+'\n',encoding='utf-8')
    print(f"BN14: {result['verified_count']}/{result['routine_count']} source contracts verified; report={a.json}")
    if result['failed_count']: raise SystemExit(1)
if __name__=='__main__': main()
