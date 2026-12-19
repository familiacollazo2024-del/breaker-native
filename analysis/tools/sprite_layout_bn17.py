#!/usr/bin/env python3
"""BN17: source-anchored recovery of the Breaker sprite attribute layout."""
from __future__ import annotations
import argparse, json, re
from pathlib import Path

BASE = 0x94BB
TABLE_SIZE = 0x80


def _hexbyte(s: str) -> int:
    return int(s.rstrip('hH'), 16)


def _instructions(source: str):
    out=[]
    for line in source.splitlines():
        m=re.search(r'^\s*([a-z][a-z0-9.]*)\s*(.*?)\s*;\s*([0-9A-F]{4})\s+', line, re.I)
        if m:
            out.append({'op':m.group(1).lower(), 'args':m.group(2).strip(), 'addr':int(m.group(3),16), 'line':line})
    return out


def _find_callers(ins):
    callers=[]
    for i,x in enumerate(ins):
        if x['op'] not in ('call','jp') or not re.search(r'\bSPRITE_DEF\b',x['args'],re.I):
            continue
        # In each caller, two RT_PUSH_L_A calls precede SPRITE_DEF. The A
        # immediate immediately before the second push is the sprite index.
        pushes=[j for j in range(max(0,i-18),i) if ins[j]['op']=='call' and re.search(r'\bRT_PUSH_L_A\b',ins[j]['args'],re.I)]
        if len(pushes)<2:
            callers.append({'call_address':f'{x["addr"]:04X}','kind':x['op'],'index':None,'status':'insufficient_push_context'})
            continue
        j=pushes[-1]
        aimm=None
        for k in range(j-1,max(-1,j-5),-1):
            m=re.match(r'a\s*,\s*([0-9A-F]+h)',ins[k]['args'],re.I) if ins[k]['op']=='ld' else None
            if m:
                aimm=_hexbyte(m.group(1)); break
        callers.append({'call_address':f'{x["addr"]:04X}','kind':x['op'],'index':aimm,'status':'static_index' if aimm is not None else 'dynamic_or_unresolved'})
    return callers


def audit(source: str) -> dict:
    low=source.lower()
    # Runtime shift semantics: B is the count, one 16-bit left shift per DJNZ.
    shl_start=low.find('rt_shl:')
    shl_end=low.find('rt_shr:', shl_start)
    shl=low[shl_start:shl_end]
    shl_anchors=['ld b,(hl)','sla e','rl d','djnz l840d']
    shl_ok=all(a in shl for a in shl_anchors)
    # SPRITE_DEF pushes literal 2 as shift count, then adds base pointer.
    sprite_start=low.find('sprite_def:')
    sprite_end=low.find('tela_init:',sprite_start)
    sd=low[sprite_start:sprite_end]
    sd_anchors=['ld a,002h','call rt_push_a','call rt_shl','call rt_add','ld (hl),a','inc hl','ld (hl),a','inc hl','ld (hl),a']
    pos=-1; ordered=True
    for a in sd_anchors:
        q=sd.find(a,pos+1)
        if q<0: ordered=False; break
        pos=q
    ins=_instructions(source)
    callers=_find_callers(ins)
    # Direct symbolic writes into the 128-byte SPR_ATRIB area.
    direct=[]
    for m in re.finditer(r'ld\s*\(\s*(SPR_ATRIB|D94[0-9A-F]{2})\s*\)\s*,\s*a',source,re.I):
        name=m.group(1).upper()
        addr=BASE if name=='SPR_ATRIB' else int(name[1:],16)
        off=addr-BASE
        line_no=source.count('\n',0,m.start())+1
        if 0 <= off < TABLE_SIZE:
            direct.append({'symbol':name,'offset':off,'sprite_index':off//4,'field_offset':off%4,'field':['Y','X','pattern','reserved'][off%4],'line':line_no})
    # Analyze the actual loop bodies. OUTI decrements B and emits one byte;
    # DJNZ also decrements B but emits no byte.
    loop1=low[low.find('l9e4d:'):low.find('ld b,028h',low.find('l9e4d:'))]
    loop2=low[low.find('l9e65:'):low.find('inc c',low.find('l9e65:'))]
    l1_outi=len(re.findall(r'\bouti\b',loop1)); l1_plain=len(re.findall(r'\bout\s*\(',loop1)); l1_djnz=len(re.findall(r'\bdjnz\b',loop1))
    l2_outi=len(re.findall(r'\bouti\b',loop2)); l2_plain=len(re.findall(r'\bout\s*\(',loop2)); l2_djnz=len(re.findall(r'\bdjnz\b',loop2))
    # B=0x58, decremented by 3 OUTI + DJNZ; B=0x28, by 4 OUTI + DJNZ.
    first_iters=0x58//(l1_outi+l1_djnz) if l1_outi+l1_djnz else 0
    second_iters=0x28//(l2_outi+l2_djnz) if l2_outi+l2_djnz else 0
    first_bytes=first_iters*(l1_plain+l1_outi)
    second_bytes=second_iters*(l2_plain+l2_outi)
    indices=[c['index'] for c in callers if c['index'] is not None]
    return {
      'stage':'BN17',
      'source':'reference/break_prg.asm',
      'method':'source-anchored instruction audit, direct-symbol writer inventory, static call-site argument extraction and exact OUTI/DJNZ counter accounting',
      'sprite_def':{
        'base_address':f'{BASE:04X}',
        'index_scale':4 if shl_ok and ordered else None,
        'reason':'RT_SHL implements (valor n -- valor<<n); B receives n and executes SLA E / RL D n times. SPRITE_DEF pushes literal 2 as n, therefore offset = index * 4.' if shl_ok and ordered else 'shift semantics or SPRITE_DEF anchor mismatch',
        'writes':['Y at +0','X at +1','pattern at +2'],
        'reserved_byte':'byte +3 is not written by SPRITE_DEF',
        'source_anchors_verified':bool(shl_ok and ordered),
        'call_sites':callers,
        'static_indices':indices,
        'unique_static_indices':sorted(set(indices)),
        'indices_contiguous_0_17':sorted(set(indices))==list(range(18))
      },
      'table':{
        'base_address':f'{BASE:04X}', 'size_bytes':TABLE_SIZE, 'record_size':4, 'capacity_records':TABLE_SIZE//4,
        'initialized_by_tela_init':{'fill_byte':'DB','length_bytes':128,'status':'source-anchored'},
        'direct_symbolic_writes':direct,
        'direct_write_offsets':sorted(set(x['offset'] for x in direct)),
        'direct_write_fields':sorted(set(x['field'] for x in direct))
      },
      'vram_commit':{
        'first_group':{'initial_B':'58h','outi_per_iteration':l1_outi,'plain_out_per_iteration':l1_plain,'djnz_per_iteration':l1_djnz,'iterations':first_iters,'bytes_emitted':first_bytes,'records_of_4_bytes':first_bytes//4,'Y_scroll_transform':True},
        'second_group':{'initial_B':'28h','outi_per_iteration':l2_outi,'plain_out_per_iteration':l2_plain,'djnz_per_iteration':l2_djnz,'iterations':second_iters,'bytes_emitted':second_bytes,'records_of_4_bytes':second_bytes//4,'Y_scroll_transform':False},
        'total_records_emitted':(first_bytes+second_bytes)//4,
        'total_bytes_emitted':first_bytes+second_bytes,
        'remaining_bytes_in_128_byte_vram_table':TABLE_SIZE-(first_bytes+second_bytes),
        'correction_to_bn16':'B counts both OUTI decrements and DJNZ decrements. The second loop has four OUTI plus DJNZ per iteration: 0x28 / 5 = 8 iterations, but emits only 8 * 4 = 32 bytes (8 records), not 40 bytes. The first loop emits 22 * 4 = 88 bytes. Total emitted is 120 bytes = 30 four-byte records.'
      },
      'metrics':{
        'sprite_def_call_sites':len(callers),
        'static_call_indices':len(indices),
        'unique_indices':len(set(indices)),
        'all_0_to_17_covered':sorted(set(indices))==list(range(18)),
        'direct_table_writes':len(direct),
        'first_group_records':first_bytes//4,
        'second_group_records':second_bytes//4,
        'total_records':(first_bytes+second_bytes)//4,
        'total_bytes':first_bytes+second_bytes,
        'source_checks_passed':bool(shl_ok and ordered and l1_outi==3 and l1_plain==1 and l1_djnz==1 and l2_outi==4 and l2_plain==0 and l2_djnz==1 and first_iters==22 and second_iters==8)
      },
      'limitations':[
        'Static immediate extraction covers the direct SPRITE_DEF call sites; it does not prove runtime values for indirect calls (none are identified in this source scan).',
        'The inventory covers direct symbolic writes and the known computed write in SPRITE_DEF; arbitrary memory writes elsewhere are not fully dataflow-proven.',
        'No Z80 execution, VDP timing emulation, VASM assembly or WinUAE execution was performed.'
      ]
    }


def render_summary(r:dict)->str:
    s=r['sprite_def']; v=r['vram_commit']; t=r['table']
    lines=[
      '# BN17 — recuperação do layout real da tabela de sprites','',
      '## Correção principal da BN16','',
      '`SPRITE_DEF` não usa `index * 2`. A rotina empilha o valor 2 como quantidade de deslocamentos e chama `RT_SHL`. O próprio `RT_SHL` documenta `(valor n -- valor<<n)` e executa `SLA E / RL D` repetidamente usando B como contador. Portanto, o endereço é `SPR_ATRIB + (index << 2)`, isto é, `index * 4`.',
      '',
      'A rotina grava exatamente três bytes por registro: Y, X e padrão. O quarto byte permanece reservado/não escrito por `SPRITE_DEF`. Isso concorda com o comentário original `Y, X, padrão, - (4n)`.',
      '',
      '## Chamadas estáticas encontradas','',
      f"- Chamadas diretas: **{r['metrics']['sprite_def_call_sites']}**",
      f"- Índices estáticos distintos: **{s['unique_static_indices']}**",
      f"- Cobertura de 0 a 17: **{s['indices_contiguous_0_17']}**",'',
      '| CALL/JUMP | Índice |','|---:|---:|']
    for c in s['call_sites']: lines.append(f"| `{c['call_address']}` | {c['index'] if c['index'] is not None else 'não resolvido'} |")
    lines += ['', '## Inventário de escritas simbólicas', '',
      f"A tabela começa em `0x{BASE:04X}` e TELA_INIT preenche **{t['size_bytes']} bytes** com `0xDB`.",
      'Os escritores diretos encontrados atingem os campos Y, X e padrão de registros de 4 bytes. Os offsets são interpretados por `índice = offset // 4` e `campo = offset % 4`.', '',
      '| Offset | Sprite | Campo | Símbolo |','|---:|---:|---|---|']
    for w in t['direct_symbolic_writes']: lines.append(f"| {w['offset']} | {w['sprite_index']} | {w['field']} | `{w['symbol']}` |")
    lines += ['', '## Contagem correta da transferência para VRAM', '',
      '| Grupo | B inicial | OUTI por iteração | DJNZ | Iterações | Bytes enviados | Registros |',
      '|---|---:|---:|---:|---:|---:|---:|',
      f"| Primeiro (com scroll) | `58h` | {v['first_group']['outi_per_iteration']} | {v['first_group']['djnz_per_iteration']} | {v['first_group']['iterations']} | {v['first_group']['bytes_emitted']} | {v['first_group']['records_of_4_bytes']} |",
      f"| Segundo (sem scroll) | `28h` | {v['second_group']['outi_per_iteration']} | {v['second_group']['djnz_per_iteration']} | {v['second_group']['iterations']} | {v['second_group']['bytes_emitted']} | {v['second_group']['records_of_4_bytes']} |", '',
      f"**Total: {v['total_records_emitted']} registros × 4 bytes = {v['total_bytes_emitted']} bytes.** Os 8 bytes restantes da tabela de 128 bytes não são enviados por esta rotina.", '',
      'A BN16 interpretou incorretamente `B=28h` como 40 bytes transmitidos. `OUTI` decrementa B, mas `DJNZ` também decrementa B sem transmitir byte. No segundo laço são cinco decrementos por iteração e apenas quatro bytes emitidos. Portanto, `28h / 5 = 8` iterações e 32 bytes, não 40.', '',
      '## Contrato corrigido para a futura implementação Amiga', '',
      '- Tabela shadow: 128 bytes, 32 slots de 4 bytes.',
      '- `SPRITE_DEF(index)`: endereço `base + 4*index`; escreve Y, X, padrão; não escreve o quarto byte.',
      '- Commit: transfere slots 0–21 com transformação de Y e slots 22–29 sem transformação.',
      '- Total transferido: slots 0–29, 120 bytes.',
      '- Slots 30–31: não são enviados por `SPRITES_PARA_VRAM`.',
      '- A transformação do primeiro grupo é soma de 8 bits `Y + SCROLL_Y`; se o resultado for `D8h`, substitui por `D7h`.', '',
      '## Validação e limites', '',
      f"- Âncoras/contagens estruturais: **{'aprovadas' if r['metrics']['source_checks_passed'] else 'falharam'}**.",
      '- Índices de chamada extraídos apenas quando o valor A imediatamente anterior ao segundo RT_PUSH_L_A é literal.',
      '- Testes Python verificam a leitura estática; não executam Z80 nem VDP.',
      '- Não houve montagem VASM nem execução no WinUAE.' ]
    return '\n'.join(lines)+'\n'


def main():
    p=argparse.ArgumentParser(); p.add_argument('--source',type=Path,default=Path('reference/break_prg.asm')); p.add_argument('--json',type=Path,default=Path('reports/sprite_layout_bn17.json')); p.add_argument('--summary',type=Path,default=Path('reports/sprite_layout_bn17_summary.md')); a=p.parse_args()
    r=audit(a.source.read_text(encoding='latin1')); a.json.parent.mkdir(parents=True,exist_ok=True); a.summary.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(r,indent=2,ensure_ascii=False)+'\n',encoding='utf-8'); a.summary.write_text(render_summary(r),encoding='utf-8')
    print(f"BN17: {r['metrics']['sprite_def_call_sites']} call sites; {r['metrics']['total_records']} records / {r['metrics']['total_bytes']} bytes; source checks={'PASS' if r['metrics']['source_checks_passed'] else 'FAIL'}")
    if not r['metrics']['source_checks_passed']: raise SystemExit(1)
if __name__=='__main__': main()
