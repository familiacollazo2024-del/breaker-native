#!/usr/bin/env python3
"""Extract conservative contracts for Breaker's Z80 stack-machine runtime.

The data stack is a 16-bit little-endian cell stack addressed by DE and grows
DOWNWARD. Z80 CALL/RET use the independent hardware stack addressed by SP.
Only manually reviewed contracts are marked verified; all other RT routines
remain unknown rather than being guessed from their names.
"""
from __future__ import annotations
import argparse, json, re
from collections import Counter
from pathlib import Path

# Signatures use bottom-to-top order: (bottom ... top -- bottom ... top).
# A cell is 16 bits. The stack pointer DE addresses the low byte of top cell.
CONTRACTS = {
 'RT_PUSH_HL': dict(inputs=[], outputs=['HL'], delta_cells=1, delta_bytes=-2, verified=True, category='stack'),
 'RT_PUSH_A': dict(inputs=[], outputs=['zero_extend(A)'], delta_cells=1, delta_bytes=-2, verified=True, category='stack'),
 'RT_POP_HL': dict(inputs=['top'], outputs=['HL'], delta_cells=-1, delta_bytes=2, verified=True, category='stack'),
 'RT_POP_A': dict(inputs=['top'], outputs=['A=low_byte(top)'], delta_cells=-1, delta_bytes=2, verified=True, category='stack'),
 'RT_CSTORE': dict(inputs=['value','address'], outputs=[], delta_cells=-2, delta_bytes=4, verified=True, category='memory'),
 'RT_STORE': dict(inputs=['value','address'], outputs=[], delta_cells=-2, delta_bytes=4, verified=True, category='memory'),
 'RT_CFETCH': dict(inputs=['address'], outputs=['zero_extend(memory[address])'], delta_cells=0, delta_bytes=0, verified=True, category='memory'),
 'RT_FETCH': dict(inputs=['address'], outputs=['little_endian_word(memory[address])'], delta_cells=0, delta_bytes=0, verified=True, category='memory'),
 'RT_ADD': dict(inputs=['a','b'], outputs=['(a+b) & 0xFFFF'], delta_cells=-1, delta_bytes=2, verified=True, category='arithmetic'),
 'RT_SUB': dict(inputs=['a','b'], outputs=['(a-b) & 0xFFFF'], delta_cells=-1, delta_bytes=2, verified=True, category='arithmetic'),
 'RT_OR': dict(inputs=['a','b'], outputs=['a | b'], delta_cells=-1, delta_bytes=2, verified=True, category='logic'),
 'RT_XOR': dict(inputs=['a','b'], outputs=['a ^ b'], delta_cells=-1, delta_bytes=2, verified=True, category='logic'),
 'RT_AND': dict(inputs=['a','b'], outputs=['a & b'], delta_cells=-1, delta_bytes=2, verified=True, category='logic'),
 'RT_NOT': dict(inputs=['value'], outputs=['value ^ 0xFFFF'], delta_cells=0, delta_bytes=0, verified=True, category='logic'),
 'RT_MUL': dict(inputs=['a','b'], outputs=['(a*b) & 0xFFFF'], delta_cells=-1, delta_bytes=2, verified=True, category='arithmetic'),
 'RT_DIV': dict(inputs=['dividend','divisor'], outputs=['unsigned_quotient'], delta_cells=-1, delta_bytes=2, verified=True, category='arithmetic'),
 'RT_MOD': dict(inputs=['dividend','divisor'], outputs=['unsigned_remainder'], delta_cells=-1, delta_bytes=2, verified=True, category='arithmetic'),
 'RT_POP_TEST': dict(inputs=['value'], outputs=[], delta_cells=-1, delta_bytes=2, verified=True, category='control'),
 'RT_CMP': dict(inputs=['a','b'], outputs=['a'], delta_cells=-1, delta_bytes=2, verified=True, category='comparison'),
 'RT_TRUE': dict(inputs=['top'], outputs=['0xFFFF'], delta_cells=0, delta_bytes=0, verified=True, category='logic'),
 'RT_FALSE': dict(inputs=['top'], outputs=['0x0000'], delta_cells=0, delta_bytes=0, verified=True, category='logic'),
 'RT_SHL': dict(inputs=['value','count'], outputs=['0 if count==0 or count>=16 else (value << count) & 0xFFFF'], delta_cells=-1, delta_bytes=2, verified=True, category='arithmetic'),
 'RT_SHR': dict(inputs=['value','count'], outputs=['0 if count==0 or count>=16 else value >> count'], delta_cells=-1, delta_bytes=2, verified=True, category='arithmetic'),
 'RT_HIBYTE': dict(inputs=['value'], outputs=['value >> 8'], delta_cells=0, delta_bytes=0, verified=True, category='arithmetic'),
 'RT_LOBYTE': dict(inputs=['value'], outputs=['value & 0xFF'], delta_cells=0, delta_bytes=0, verified=True, category='arithmetic'),
 'RT_FILL': dict(inputs=['byte','quantity','address'], outputs=[], delta_cells=-3, delta_bytes=6, verified=True, category='memory'),
 'RT_MOVE': dict(inputs=['destination','quantity','source'], outputs=[], delta_cells=-3, delta_bytes=6, verified=True, category='memory'),
 'RT_ARRAY_GET': dict(inputs=['index','base'], outputs=['word_at(base+2*index)'], delta_cells=-1, delta_bytes=2, verified=True, category='memory'),
 'RT_ARRAY_SET': dict(inputs=['value','index','base'], outputs=[], delta_cells=-3, delta_bytes=6, verified=True, category='memory'),
}

# Known runtime address/name pairs from the original symbol annotations.
def parse_symbols(path: Path):
    out=[]
    for line in path.read_text(encoding='utf-8', errors='replace').splitlines():
        m=re.match(r'^\s*([0-9A-Fa-f]{4})\s+([A-Za-z_][\w]*)\b(.*)$', line)
        if m and 0x8200 <= int(m.group(1),16) <= 0x8906:
            out.append({'address':int(m.group(1),16),'name':m.group(2),'annotation':m.group(3).strip()})
    return out

def build(sym_path: Path, decode_path: Path):
    symbols=parse_symbols(sym_path)
    by_addr={s['address']:s for s in symbols}
    calls=Counter()
    call_sites={}
    dec=json.loads(decode_path.read_text())
    for ins in dec['instructions']:
        if ins.get('mnemonic') in ('CALL','RST') and ins.get('target') is not None:
            t=int(ins['target']); calls[t]+=1
            call_sites.setdefault(t,[]).append(ins['pc'])
    routines=[]
    for s in symbols:
        name=s['name']; c=CONTRACTS.get(name)
        routines.append({
          **s,
          'call_count':calls[s['address']],
          'call_sites':[f'{x:04X}' for x in call_sites.get(s['address'],[])],
          'contract': ({'status':'reviewed',**c,
             'data_stack_register':'DE','data_stack_growth':'downward',
             'cell_bits':16,'cell_byte_order':'little-endian',
             'hardware_return_stack_register':'SP','hardware_stack_separate':True}
             if c else {'status':'unknown','reason':'No manually reviewed stack contract in BN-07; do not translate automatically.'})
        })
    known=sum(1 for r in routines if r['contract']['status']=='reviewed')
    called=sum(1 for r in routines if r['call_count'])
    return {'schema':'breaker-native-rt-contracts-bn07-v1',
      'source':'BREAK.PRG original symbol annotations + BN-05 raw Z80 decode',
      'stack_model':{'data_stack_pointer':'DE','data_stack_direction':'downward',
        'data_cell_size_bytes':2,'data_cell_byte_order':'little-endian',
        'data_stack_initial_value':'0xDF00 (from original runtime initialization)',
        'hardware_return_stack_pointer':'SP','hardware_return_stack_separate':True,
        'note':'CALL/RET push and pop return addresses on SP; RT_* values are stored on the separate DE stack.'},
      'runtime_symbol_count':len(routines),'reviewed_contract_count':known,
      'runtime_symbols_with_direct_calls':called,'routines':routines,
      'limitations':['Contracts marked reviewed cover the declared stack behavior; they are not full register/flag/memory-effect summaries.',
        'RT_DIVMOD, string routines, DATA readers, and many helper routines intentionally remain unknown.',
        'Indirect calls and computed control transfers may not appear in call_count.',
        'No 68020 code is emitted by this analyzer.']}

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--symbols',type=Path,required=True)
    ap.add_argument('--decode',type=Path,required=True)
    ap.add_argument('--json',type=Path,required=True)
    ap.add_argument('--summary',type=Path,required=True)
    a=ap.parse_args(); out=build(a.symbols,a.decode)
    a.json.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+'\n')
    lines=['# BN-07 — contratos da máquina de pilha','',
      f"- Símbolos runtime: {out['runtime_symbol_count']}",
      f"- Contratos revisados: {out['reviewed_contract_count']}",
      f"- Rotinas com chamadas diretas: {out['runtime_symbols_with_direct_calls']}",'',
      '## Modelo de pilha','',
      '- `DE` aponta para o byte baixo da célula de dados no topo.',
      '- Cada célula contém 16 bits little-endian.',
      '- A pilha de dados cresce para baixo: empilhar uma célula faz `DE -= 2`.',
      '- `SP` é independente e contém endereços de retorno de `CALL`/`RET`.',
      '- Ordem das assinaturas: elemento mais antigo à esquerda; topo à direita.','',
      '## Contratos revisados','']
    for r in out['routines']:
      c=r['contract']
      if c['status']=='reviewed':
        ins=' '.join(c['inputs']) or '—'; outs=' '.join(c['outputs']) or '—'
        lines.append(f"- `{r['name']}` (`{r['address']:04X}`): ({ins} -- {outs}); Δ células {c['delta_cells']:+d}; chamadas diretas {r['call_count']}.")
    lines += ['', '## Rotinas ainda sem contrato', '']
    for r in out['routines']:
      if r['contract']['status']!='reviewed':
        lines.append(f"- `{r['name']}` (`{r['address']:04X}`), chamadas diretas: {r['call_count']}.")
    lines += ['', '## Limitações','']+[f'- {x}' for x in out['limitations']]
    a.summary.write_text('\n'.join(lines)+'\n')
    print(json.dumps({k:out[k] for k in ('runtime_symbol_count','reviewed_contract_count','runtime_symbols_with_direct_calls')},indent=2))
if __name__=='__main__': main()
