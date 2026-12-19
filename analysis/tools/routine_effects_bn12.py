#!/usr/bin/env python3
"""BN-12: conservative Z80 routine register/flag/memory effect inventory.

This is a static local-effect inventory, not a complete interprocedural ABI
proof. Unknown opcodes and unresolved callees keep a routine incomplete.
"""
from __future__ import annotations
import argparse, json, re
from collections import Counter, defaultdict, deque
from pathlib import Path

REGS={'A','B','C','D','E','H','L','IX','IY','I','R'}
PAIR_REGS={'AF','BC','DE','HL'}
FLAGS={'S','Z','H','P/V','N','C'}

def hx(v): return int(v,16) if isinstance(v,str) else int(v)
def norm(x): return re.sub(r'\s+','',str(x).upper())
def split_pair(x): return [p for p in norm(x).split(',') if p]
def is_mem(x): return '(' in norm(x) and ')' in norm(x)
def base_reg(x):
    x=norm(x)
    if x.startswith('(') and x.endswith(')'): return x[1:-1]
    return x

def classify(ins):
    op=(ins.get('op') or ins.get('mnemonic') or '').upper()
    args=[norm(x) for x in ins.get('operands',[])]
    e=ins.get('effects',{})
    reads=set(e.get('reads',[])); writes=set(e.get('writes',[]))
    fr=set(e.get('flags_read',[])); fw=set(e.get('flags_written',[]))
    mr=bool(e.get('memory_read')); mw=bool(e.get('memory_write'))
    known=bool(e.get('semantics_known',True)); notes=[]
    # The BN-06 IR intentionally omitted exchange effects; repair explicitly.
    if op=='EX' and args:
        pair=split_pair(args[0])
        if len(pair)==2 and all(p in REGS or p in PAIR_REGS for p in pair):
            reads.update(pair); writes.update(pair); known=True
        else: known=False; notes.append('exchange_form_unmodeled')
    elif op in {'EXX'}:
        reads.update({'BC','DE','HL'}); writes.update({'BC','DE','HL'}); known=True
    elif op in {'LDI','LDD','LDIR','LDDR'}:
        reads.update({'BC','DE','HL'}); writes.update({'BC','DE','HL'}); mr=True; mw=True; known=True
        if op in {'LDIR','LDDR'}: notes.append('repeat_instruction')
    elif op=='ED' or not known:
        known=False; notes.append(e.get('note') or 'unsupported_instruction_semantics')
    # Expand pair writes/reads to byte registers for a useful native ABI view.
    pairs={'AF':['A'],'BC':['B','C'],'DE':['D','E'],'HL':['H','L']}
    def expand(s):
        out=set(s)
        for p,bs in pairs.items():
            if p in out: out.update(bs); out.discard(p)
        out.discard('SP'); out.discard('F')
        return out
    reads=expand(reads); writes=expand(writes)
    # Indirect addressing is a memory effect, not a write to the address register.
    for a in args:
        if is_mem(a):
            inner=base_reg(a)
            if inner in REGS: reads.add(inner)
    return {'reads':sorted(reads),'writes':sorted(writes),'flags_read':sorted(fr),'flags_written':sorted(fw),
            'memory_read':mr,'memory_write':mw,'semantics_known':known,'notes':notes}

def parse_symbols(path):
    out=[]
    for line in path.read_text(encoding='utf-8',errors='replace').splitlines():
        m=re.match(r'^\s*([0-9A-Fa-f]{4})\s+([A-Za-z_][\w]*)\b',line)
        if m: out.append({'address':int(m.group(1),16),'name':m.group(2)})
    return out

def analyze(ir, raw, contracts, symbols):
    blocks=ir['basic_blocks']; by_start={hx(b['start']):b for b in blocks}; by_id={b['id']:b for b in blocks}
    ins_by_pc={hx(i['pc']):i for i in ir['instructions']}
    calls=[i for i in raw['instructions'] if i.get('flow')=='call']
    counts=Counter(hx(i['target']) for i in calls if i.get('target') is not None)
    roots=set(counts)|{hx(x) for x in raw.get('entries',[])}; roots={r for r in roots if r in by_start}
    sym={s['address']:s['name'] for s in symbols}
    contract_by_addr={int(r['address']):r.get('contract',{}) for r in contracts.get('routines',[])}
    out=[]
    for root in sorted(roots):
        first=by_start[root]; q=deque([first['id']]); seen=set(); effects=Counter(); rds=set(); wrs=set(); fr=set(); fw=set()
        memr=memw=False; hwstack=False; unknown=[]; callsites=[]; exits=0; boundary=[]
        while q:
            bid=q.popleft()
            if bid in seen: continue
            seen.add(bid); b=by_id[bid]
            for pc in range(hx(b['start']),hx(b['end_exclusive'])):
                ins=ins_by_pc.get(pc)
                if not ins: continue
                c=classify(ins); rds.update(c['reads']); wrs.update(c['writes']); fr.update(c['flags_read']); fw.update(c['flags_written'])
                if ins.get('op') in {'CALL','RET','PUSH','POP'}: hwstack=True
                memr |= c['memory_read']; memw |= c['memory_write']
                if not c['semantics_known']:
                    unknown.append({'pc':f'{pc:04X}','op':ins.get('op'),'note':c['notes']})
                if ins.get('flow')=='call':
                    t=ins.get('target'); callsites.append({'pc':f'{pc:04X}','target':f'{hx(t):04X}' if t is not None else None,
                        'callee_stack_contract':contract_by_addr.get(hx(t),{}).get('status','unknown') if t is not None else 'unresolved',
                        'register_effect_contract':'absent'})
            if b.get('last_flow')=='return': exits+=1; continue
            succ=b.get('successors',[])
            if b.get('last_flow')=='call': succ=[s for s in succ if s.get('kind')=='return_continuation']
            for s in succ:
                dest=hx(s['to'])
                if dest in roots and dest!=root:
                    boundary.append({'from':b['start'],'to':f'{dest:04X}','kind':s.get('kind')}); continue
                nb=by_start.get(dest)
                if nb and nb['id'] not in seen: q.append(nb['id'])
        unknown_call=list(callsites)  # BN-11 contracts describe VM stack only, not register/flag clobbers
        complete=not unknown and not unknown_call and not boundary and exits>0
        out.append({'entry':f'{root:04X}','name':sym.get(root),'direct_call_count':counts[root],
            'reachable_blocks':len(seen),'return_exits':exits,'local_register_reads':sorted(rds),
            'local_register_writes':sorted(wrs),'candidate_preserved_registers':sorted(REGS-wrs),'hardware_stack_activity':hwstack,
            'flags_read':sorted(fr),'flags_written':sorted(fw),'memory_read':memr,'memory_write':memw,
            'calls':callsites,'unknown_callee_calls':unknown_call,'unknown_instructions':unknown,
            'boundary_crossings':boundary,'local_effects_complete':complete,
            'completeness_reasons':([*(['unknown_instruction_semantics'] if unknown else []),
                *(['unreviewed_callee_effects'] if unknown_call else []),*(['candidate_boundary_crossing'] if boundary else []),
                *(['no_return_exit'] if not exits else [])])})
    ranked=sorted(out,key=lambda x:(-x['direct_call_count'],x['entry']))
    complete=sum(x['local_effects_complete'] for x in out)
    return {'schema':'breaker-native-bn12-routine-effects-v1',
      'method':{'scope':'local effects in reachable candidate routine CFG','register_semantics':'direct Z80 register reads/writes; pairs expanded to bytes',
        'calls':'call target body is not traversed; BN-11 reviewed contracts describe VM stack only, so every call remains unknown for register/flag effects',
        'preservation':'candidate preserved set is only absence of a local write; valid as ABI preservation only when local_effects_complete is true'},
      'metrics':{'candidate_routines':len(out),'locally_complete':complete,'incomplete':len(out)-complete,
        'routines_with_unknown_instruction':sum(bool(x['unknown_instructions']) for x in out),
        'routines_with_unreviewed_calls':sum(bool(x['unknown_callee_calls']) for x in out),
        'total_direct_call_sites':len(calls)},'priority_targets':ranked[:100], 'routine_effects':out,
      'limitations':['Routine boundaries are candidate boundaries derived from direct CALL targets and program entries, not proven function boundaries.',
        'The report inventories direct local effects; it is not a complete interprocedural calling convention. Existing reviewed contracts cover VM stack depth only, not register/flag clobbers.',
        'The existing decoder has unsupported ED forms; they remain explicitly unknown.',
        'A candidate-preserved register is not a preservation guarantee unless local_effects_complete is true.',
        'Indirect calls, computed jumps, self-modifying code, and hardware-specific side effects are not fully modeled.',
        'No 68020 code is generated or validated by this analysis.']}

def main():
    p=argparse.ArgumentParser(); p.add_argument('--ir',type=Path,required=True); p.add_argument('--raw',type=Path,required=True)
    p.add_argument('--contracts',type=Path,required=True); p.add_argument('--symbols',type=Path,required=True)
    p.add_argument('--json',type=Path,required=True); p.add_argument('--summary',type=Path,required=True); a=p.parse_args()
    result=analyze(json.loads(a.ir.read_text()),json.loads(a.raw.read_text()),json.loads(a.contracts.read_text()),parse_symbols(a.symbols))
    a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n')
    m=result['metrics']; lines=['# BN-12 — inventário de efeitos locais de registradores','',
      f'- Rotinas candidatas: {m["candidate_routines"]}',f'- Efeitos locais completos: {m["locally_complete"]}',
      f'- Incompletas: {m["incomplete"]}',f'- Rotinas com instruções desconhecidas: {m["routines_with_unknown_instruction"]}',
      f'- Rotinas com chamadas sem contrato revisado: {m["routines_with_unreviewed_calls"]}',
      f'- Chamadas diretas no programa: {m["total_direct_call_sites"]}','','## Alvos prioritários','',
      '| Endereço | Símbolo | Chamadas | Escritas locais | Flags | Memória | Completo |','|---|---|---:|---|---|---|---|']
    for x in result['priority_targets'][:40]:
        lines.append(f'| `{x["entry"]}` | {x["name"] or "—"} | {x["direct_call_count"]} | {", ".join(x["local_register_writes"]) or "—"} | {", ".join(x["flags_written"]) or "—"} | {('R' if x['memory_read'] else '') + ('W' if x['memory_write'] else '') or '—'} | {"sim" if x["local_effects_complete"] else "não"} |')
    lines += ['','## Limitações','']+[f'- {x}' for x in result['limitations']]
    a.summary.write_text('\n'.join(lines)+'\n'); print(json.dumps(m,indent=2))
if __name__=='__main__': main()
