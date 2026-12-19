#!/usr/bin/env python3
"""BN-10: conservative routine-boundary and VM-DE summary recovery.

The analyzer treats CALL as a summarized interprocedural edge. It never uses
Z80 hardware-SP deltas as VM-DE effects. Candidate routine boundaries are
heuristic; crossing another candidate entry invalidates an inferred summary.
"""
from __future__ import annotations
import argparse, json, re
from collections import Counter, defaultdict, deque
from pathlib import Path


def hx(v): return int(v, 16) if isinstance(v, str) else int(v)


def parse_symbols(path):
    out=[]
    for line in path.read_text(encoding='utf-8', errors='replace').splitlines():
        m=re.match(r'^\s*([0-9A-Fa-f]{4})\s+([A-Za-z_][\w]*)\b(.*)$', line)
        if m: out.append({'address':int(m.group(1),16),'name':m.group(2),'annotation':m.group(3).strip()})
    return sorted(out,key=lambda x:x['address'])


def analyze_one(root, blocks, block_by_start, ins_by_pc, contracts, candidate_roots, max_offsets=8):
    start=block_by_start.get(root)
    if start is None: return {'status':'no_basic_block_at_entry','entry':f'{root:04X}','reachable_blocks':0}
    states=defaultdict(set); unknown=set(); queue=deque([start['id']]); queued={start['id']}
    states[start['id']].add(0); exits=[]; boundary_crossings=[]; unknown_calls=[]; overflow=set(); reached=set()
    by_id={b['id']:b for b in blocks}
    while queue:
        bid=queue.popleft(); queued.discard(bid); reached.add(bid); b=by_id[bid]
        delta=0; local_unknown=False
        for pc in range(hx(b['start']),hx(b['end_exclusive'])):
            ins=ins_by_pc.get(pc)
            if not ins or ins.get('flow')!='call': continue
            target=ins.get('target')
            if target is None:
                local_unknown=True; unknown_calls.append({'pc':f'{pc:04X}','target':None,'reason':'unresolved_call'}); continue
            target=hx(target); effect=contracts.get(target)
            if effect is None:
                local_unknown=True; unknown_calls.append({'pc':f'{pc:04X}','target':f'{target:04X}','reason':'callee_summary_unknown'})
            else: delta += effect
        incoming_unknown=bid in unknown
        out_unknown=incoming_unknown or local_unknown
        out= set() if out_unknown else {x+delta for x in states[bid]}
        if b.get('last_flow')=='return':
            if out_unknown: exits.append({'block':bid,'delta':None,'reason':'unknown_effect'})
            else:
                for v in out: exits.append({'block':bid,'delta':v,'reason':None})
            continue
        succs=b.get('successors',[])
        if b.get('last_flow')=='call': succs=[s for s in succs if s.get('kind')=='return_continuation']
        if not succs:
            exits.append({'block':bid,'delta':None,'reason':'path_does_not_reach_return'})
            continue
        for s in succs:
            dest=hx(s['to'])
            if dest in candidate_roots and dest != root:
                boundary_crossings.append({'from':b['start'],'to':f'{dest:04X}','kind':s.get('kind')})
                continue
            sid=block_by_start.get(dest)
            if sid is None: continue
            changed=False; old=len(states[sid['id']])
            if out_unknown:
                if sid['id'] not in unknown: unknown.add(sid['id']); changed=True
            else:
                states[sid['id']].update(out)
                if len(states[sid['id']])>max_offsets:
                    states[sid['id']].clear(); unknown.add(sid['id']); overflow.add(sid['id']); changed=True
                elif len(states[sid['id']])!=old: changed=True
            if changed and sid['id'] not in queued: queue.append(sid['id']); queued.add(sid['id'])
    vals=sorted({e['delta'] for e in exits if e['delta'] is not None})
    reasons=[]
    if boundary_crossings: reasons.append('candidate_boundary_crossing')
    if unknown_calls: reasons.append('unknown_callee_effect')
    if any(e['delta'] is None for e in exits): reasons.append('incomplete_or_unknown_return_path')
    if not exits: reasons.append('no_return_exit_reached')
    if len(vals)>1: reasons.append('path_dependent_stack_delta')
    if any(b in overflow for b in reached): reasons.append('loop_or_path_widened')
    if reasons: status='inconclusive'
    elif len(vals)==1: status='inferred'
    else: status='inconclusive'; reasons.append('no_unambiguous_exit_delta')
    return {'entry':f'{root:04X}','status':status,'delta_cells':vals[0] if status=='inferred' else None,
            'reachable_blocks':len(reached),'return_exits':len(exits),'exit_deltas':vals,
            'unknown_calls':unknown_calls,'boundary_crossings':boundary_crossings,
            'reachable_block_starts':sorted(by_id[b]['start'] for b in reached),
            'reasons':sorted(set(reasons))}


def de_mutation(ins):
    """Return True when an instruction may change the VM stack pointer DE."""
    m=(ins.get('mnemonic') or ins.get('op') or '').upper()
    ops=[str(x).replace(' ','').upper() for x in ins.get('operands',[])]
    if m in {'EXX','LDI','LDD','LDIR','LDDR'}: return True
    if m=='EX' and any('DE' in x for x in ops): return True
    if m=='LD' and ops and ops[0] in {'DE','D','E'}: return True
    if m in {'INC','DEC','POP'} and ops and ops[0] in {'DE','D','E'}: return True
    if m=='IN' and ops and ops[0] in {'D','E'}: return True
    return False


def screen_unmodeled_de_writes(res, ir):
    if res.get('status')!='inferred': return res
    ins_by_pc={hx(i['pc']):i for i in ir['instructions']}
    blocks={b['start']:b for b in ir['basic_blocks']}
    writes=[]
    for block_start in res.get('reachable_block_starts',[]):
        b=blocks.get(block_start)
        if not b: continue
        for pc in range(hx(b['start']),hx(b['end_exclusive'])):
            ins=ins_by_pc.get(pc)
            if ins and de_mutation(ins):
                writes.append({'pc':f'{pc:04X}','mnemonic':ins.get('mnemonic') or ins.get('op'),'operands':ins.get('operands',[])})
    if writes:
        res['status']='inconclusive'; res['delta_cells']=None
        res['de_mutation_sites']=writes
        res['reasons']=sorted(set(res.get('reasons',[])+['unmodeled_DE_register_mutation']))
    else: res['de_mutation_sites']=[]
    return res


def build(ir, raw, contract_doc, symbols):
    blocks=ir['basic_blocks']; block_by_start={hx(b['start']):b for b in blocks}
    ins_by_pc={hx(i['pc']):i for i in ir['instructions']}
    sym_by_addr={s['address']:s for s in symbols}
    direct_calls=[i for i in raw['instructions'] if i.get('flow')=='call' and i.get('target') is not None]
    target_counts=Counter(hx(i['target']) for i in direct_calls)
    roots=set(target_counts)
    roots.update(hx(x) for x in raw.get('entries',[]))
    roots={r for r in roots if r in block_by_start}
    seed={}
    for r in contract_doc['routines']:
        c=r.get('contract',{})
        if c.get('status')=='reviewed' and isinstance(c.get('delta_cells'),int): seed[int(r['address'])]=c['delta_cells']
    summaries={}
    current=dict(seed)
    iterations=[]
    # A candidate may become inferable after its callees have summaries.
    for iteration in range(1, min(32,len(roots)+2)):
        newly=[]; results={}
        for root in sorted(roots):
            if root in seed: continue
            res=analyze_one(root,blocks,block_by_start,ins_by_pc,current,roots)
            res=screen_unmodeled_de_writes(res,ir)
            results[root]=res
            if res['status']=='inferred' and root not in current:
                newly.append((root,res['delta_cells']))
        for root,delta in newly: current[root]=delta
        iterations.append({'iteration':iteration,'newly_inferred':len(newly),'entries':[f'{r:04X}' for r,_ in newly]})
        summaries.update(results)
        if not newly: break
    # Final pass against fixed-point summaries.
    for root in sorted(roots):
        if root in seed:
            s=sym_by_addr.get(root)
            summaries[root]={'entry':f'{root:04X}','name':s['name'] if s else None,'status':'reviewed_seed',
                'delta_cells':seed[root],'reachable_blocks':None,'return_exits':None,'exit_deltas':[seed[root]],
                'unknown_calls':[],'boundary_crossings':[],'reasons':[]}
        else:
            res=analyze_one(root,blocks,block_by_start,ins_by_pc,current,roots)
            res=screen_unmodeled_de_writes(res,ir)
            s=sym_by_addr.get(root); res['name']=s['name'] if s else None
            res['direct_call_count']=target_counts[root]
            res['boundary_confidence']='exact_direct_call_target' if target_counts[root] else 'source_entry_only'
            summaries[root]=res
    ranked=[]
    for target,n in target_counts.most_common():
        s=sym_by_addr.get(target); r=summaries.get(target,{})
        ranked.append({'target':f'{target:04X}','name':s['name'] if s else None,'direct_call_count':n,
                       'summary_status':r.get('status','not_analyzed'),'delta_cells':r.get('delta_cells')})
    counts=Counter(x['status'] for x in summaries.values())
    return {'schema':'breaker-native-bn11-routine-summaries-v1',
      'method':{'vm_stack_register':'DE','unit':'16-bit cells','hardware_sp_effects_excluded':True,
        'candidate_entries':'direct CALL targets plus decoded program entries','boundary_rule':'control flow entering another candidate entry is treated as a boundary crossing',
        'summary_rule':'all reached return exits must have a known identical net delta',
        'de_write_screen':'any reachable instruction that may modify DE invalidates automatic inference unless the routine has a manually reviewed contract'},
      'metrics':{'candidate_routines':len(roots),'reviewed_seed_contracts':len(seed),'inferred_routines':counts['inferred'],
        'reviewed_seed_summaries':counts['reviewed_seed'],'inconclusive_routines':counts['inconclusive'],
        'direct_call_sites':len(direct_calls),'fixed_point_iterations':len(iterations)},
      'fixed_point_iterations':iterations,'routine_summaries':[summaries[r] for r in sorted(summaries)],
      'priority_targets':ranked[:100],
      'limitations':['Symbol labels are not assumed to be reliable function boundaries.',
        'Candidate-boundary crossing is deliberately conservative and can reject valid shared-tail or local-label control flow.',
        'Indirect/computed calls and jumps are not summarized.',
        'Only direct VM-DE effects from reviewed contracts or inferred routine summaries are applied.',
        'Automatic inference is invalidated when reachable code may modify DE; manually reviewed contracts remain explicit exceptions.',
        'A summary is not a proof of semantic correctness of the original disassembly or of native 68020 lowering.',
        'The analysis does not decode arbitrary DE register arithmetic as VM stack movement.']}


def main():
    p=argparse.ArgumentParser(); p.add_argument('--ir',type=Path,required=True); p.add_argument('--raw',type=Path,required=True)
    p.add_argument('--contracts',type=Path,required=True); p.add_argument('--symbols',type=Path,required=True)
    p.add_argument('--json',type=Path,required=True); p.add_argument('--summary',type=Path,required=True); a=p.parse_args()
    out=build(json.loads(a.ir.read_text()),json.loads(a.raw.read_text()),json.loads(a.contracts.read_text()),parse_symbols(a.symbols))
    a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+'\n')
    m=out['metrics']; lines=['# BN-10 — recuperação conservadora de rotinas e contratos VM','',
      f'- Rotinas candidatas: {m["candidate_routines"]}',f'- Contratos revisados usados como sementes: {m["reviewed_seed_contracts"]}',
      f'- Rotinas com delta inferido: {m["inferred_routines"]}',f'- Rotinas inconclusivas: {m["inconclusive_routines"]}',
      f'- Chamadas diretas: {m["direct_call_sites"]}',f'- Iterações de ponto fixo: {m["fixed_point_iterations"]}','','## Alvos prioritários','',
      '| Endereço | Símbolo | Chamadas | Estado | Delta DE |','|---|---|---:|---|---:|']
    for r in out['priority_targets'][:40]: lines.append(f'| `{r["target"]}` | {r["name"] or "—"} | {r["direct_call_count"]} | {r["summary_status"]} | {r["delta_cells"] if r["delta_cells"] is not None else "?"} |')
    lines += ['','## Limitações','']+[f'- {x}' for x in out['limitations']]
    a.summary.write_text('\n'.join(lines)+'\n'); print(json.dumps(m,indent=2))
if __name__=='__main__': main()
