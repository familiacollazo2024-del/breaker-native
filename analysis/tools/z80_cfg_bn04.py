#!/usr/bin/env python3
"""Listing-driven Z80 decoder and conservative CFG builder for Breaker.

This is deliberately NOT a raw-byte Z80 decoder. It consumes the project's
annotated disassembly, whose address and machine-code bytes are in comments.
The byte column is used to validate instruction size and establish fallthrough.
DB/data rows and malformed/unknown instructions stop linear flow.
"""
from __future__ import annotations
import argparse, json, re
from collections import Counter, deque
from pathlib import Path

ADDR = re.compile(r';\s*([0-9A-Fa-f]{4})\s+(.+?)\s*$')
SYM = re.compile(r'^\s*([0-9A-Fa-f]{4})\s+([A-Za-z_.$][\w.$\']*)')
LABEL = re.compile(r'^\s*([A-Za-z_.$][\w.$\']*):')
COND = {'nz','z','nc','c','po','pe','p','m'}
UNCOND_TERMINATORS = {'ret','reti','retn','halt'}
KNOWN = set('ld ldi ldd ldir lddr push pop ex exx nop halt di ei im add adc sub sbc and or xor cp inc dec rlca rrca rla rra rl rr rlc rrc sla sra srl sll bit set res jp jr djnz call ret reti retn rst neg cpl daa scf ccf in out outi outd otir otdr otii cpi cpd cpir cpdr rld rrd'.split())


def parse_symbols(path):
    d={}
    for line in path.read_text(encoding='latin-1').splitlines():
        m=SYM.match(line)
        if m: d[m.group(2).upper()]=int(m.group(1),16)
    return d

def parse_target(token, symbols):
    t=token.strip().rstrip(',')
    if t.startswith('(') or t.startswith('['): return None
    if t.upper() in symbols: return symbols[t.upper()]
    t=t.replace('$','').replace('#','')
    if t.lower().endswith('h'): t=t[:-1]
    try: return int(t,16)
    except ValueError: return None

def split_operands(s):
    # Split commas outside quoted strings (needed for DB string literals).
    out=[]; start=0; quoted=False; escaped=False
    for i,ch in enumerate(s):
        if ch == "\\" and quoted and not escaped:
            escaped=True
            continue
        if ch == '"' and not escaped:
            quoted=not quoted
        if ch == ',' and not quoted:
            out.append(s[start:i].strip()); start=i+1
        escaped=False
    tail=s[start:].strip()
    if tail: out.append(tail)
    return out

def db_size(operands):
    total=0
    for item in operands:
        item=item.strip()
        if len(item)>=2 and item[0]=='"' and item[-1]=='"':
            total += len(item[1:-1].encode('latin-1',errors='replace'))
        else:
            total += 1
    return total

def parse_listing(asm, sym):
    symbols=parse_symbols(sym); rows=[]; pending=[]
    lines=asm.read_text(encoding='latin-1').splitlines()
    # Generated labels are associated with the next addressed record.
    for raw in lines:
        code=raw.split(';',1)[0].strip()
        lm=LABEL.match(code)
        if lm: pending.append(lm.group(1).upper())
        cm=ADDR.search(raw)
        if cm and pending:
            for name in pending: symbols[name]=int(cm.group(1),16)
            pending=[]
    for no,raw in enumerate(lines,1):
        cm=ADDR.search(raw)
        if not cm: continue
        addr=int(cm.group(1),16); byte_text=cm.group(2)
        # Consume only the initial sequence of two-digit hex byte tokens.
        # Never scan the ASCII rendering: text such as 'ADRESS' can contain
        # pairs that happen to be valid hexadecimal characters.
        nbytes=0
        rest=byte_text.lstrip()
        while True:
            bm=re.match(r'(?i)^([0-9a-f]{2})(?:\s+|$)',rest)
            if not bm: break
            nbytes += 1
            rest=rest[bm.end():]
        code=raw.split(';',1)[0].strip()
        if not code: continue
        code=re.sub(r'^[A-Za-z_.$][\w.$\']*:\s*','',code)
        parts=code.split(None,1); m=parts[0].lower(); ops=split_operands(parts[1]) if len(parts)>1 else []
        is_data=m in {'db','defb','defm','defs','ds'}
        if m in {'db','defb','defm'}: nbytes=db_size(ops)
        known=m in KNOWN
        target=None
        if m in {'jp','jr','call','djnz'} and ops:
            target=parse_target(ops[-1] if len(ops)>1 else ops[0],symbols)
        elif m=='rst' and ops: target=parse_target(ops[0],symbols)
        rows.append({'addr':addr,'line':no,'mnemonic':m,'operands':ops,'bytes':nbytes,
                     'raw':raw.strip(),'data':is_data,'known':known,'target':target})
    # Preserve first listing record at each address, then derive byte-accurate
    # fallthrough only when the next record starts exactly after this record.
    unique={}
    for r in rows: unique.setdefault(r['addr'],r)
    rows=sorted(unique.values(),key=lambda x:x['addr'])
    byaddr={r['addr']:r for r in rows}
    for i,r in enumerate(rows):
        nxt=rows[i+1]['addr'] if i+1<len(rows) else None
        r['next']=nxt if r['bytes'] and (r['addr']+r['bytes'])==nxt else None
        r['target_valid']=r['target'] in byaddr if r['target'] is not None else False
    return rows,symbols

def successors(r):
    m=r['mnemonic']; nxt=r['next']; target=r['target']
    if r['data'] or not r['known']: return []
    if m in {'ret','reti','retn','halt'}: return []
    if m=='jp':
        if len(r['operands'])>1 and r['operands'][0].lower() in COND:
            return [x for x in (target,nxt) if x is not None]
        return [target] if target is not None else []
    if m=='jr':
        if len(r['operands'])>1 and r['operands'][0].lower() in COND:
            return [x for x in (target,nxt) if x is not None]
        return [target] if target is not None else []
    if m=='djnz': return [x for x in (target,nxt) if x is not None]
    if m=='call':
        # Interprocedural exploration includes callee and continuation.
        return [x for x in (target,nxt) if x is not None]
    if m=='rst': return [x for x in (target,nxt) if x is not None]
    return [nxt] if nxt is not None else []

def analyze(rows, entries):
    by={r['addr']:r for r in rows}; reachable=set(); edge_set=set(); queue=deque(entries); missing=set()
    while queue:
        a=queue.popleft()
        if a in reachable: continue
        r=by.get(a)
        if r is None: missing.add(a); continue
        reachable.add(a)
        for dst in successors(r):
            edge_set.add((a,dst))
            if dst not in reachable: queue.append(dst)
    counts=Counter()
    for r in rows:
        key='data' if r['data'] else ('known' if r['known'] else 'unknown')
        counts[key]+=1
    reach_counts=Counter('data' if by[a]['data'] else ('known' if by[a]['known'] else 'unknown') for a in reachable)
    invalid_targets=[{'addr':f'{r["addr"]:04X}','target':f'{r["target"]:04X}'} for r in rows if r['target'] is not None and not r['target_valid']]
    barriers=[{'addr':f'{r["addr"]:04X}','kind':'data' if r['data'] else 'unknown','source':r['raw']} for r in rows if r['addr'] in reachable and (r['data'] or not r['known'])]
    return {'entries':[f'{x:04X}' for x in entries], 'records':len(rows), 'reachable_records':len(reachable),
      'edges':len(edge_set),'record_classes':dict(counts),'reachable_classes':dict(reach_counts),
      'unresolved_entries':[f'{x:04X}' for x in sorted(missing)],'invalid_direct_targets':invalid_targets,
      'reachable_barriers':barriers,
      'reachable_addresses':[f'{x:04X}' for x in sorted(reachable)],
      'edges_list':[{'from':f'{a:04X}','to':f'{b:04X}'} for a,b in sorted(edge_set)]}

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--asm',type=Path,required=True); ap.add_argument('--sym',type=Path,required=True); ap.add_argument('--entry',action='append',default=[]); ap.add_argument('--json',type=Path,required=True); ap.add_argument('--summary',type=Path,required=True)
    a=ap.parse_args(); rows,_=parse_listing(a.asm,a.sym)
    entries=[int(x.replace('$','').replace('#',''),16) for x in a.entry] or [0x9ED2,0x9EF3,0x97D3,0x8A3E,0x8A62,0xBAB6]
    report=analyze(rows,entries); a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    s=['# Breaker Native — BN-04 CFG','',f'- Registros anotados: **{report["records"]}**',f'- Registros alcançados: **{report["reachable_records"]}**',f'- Arestas de fluxo: **{report["edges"]}**','', '## Classes de registros']
    for k,v in report['record_classes'].items(): s.append(f'- {k}: {v}')
    s += ['', '## Limites da análise', '- Decoder orientado pelo listing anotado; não decodifica bytes crus de uma imagem binária.', '- Registros `DB`/dados e mnemônicos desconhecidos interrompem o fluxo.', '- CALL/RST exploram alvo e continuação sem modelar pilha de retorno nem efeitos colaterais.', '- JP indireto e destinos não resolvidos não geram aresta.', '- Alcance é uma aproximação conservadora a partir das entradas configuradas.']
    if report['invalid_direct_targets']: s += ['', '## Destinos diretos ausentes']+[f'- {x["addr"]} → {x["target"]}' for x in report['invalid_direct_targets']]
    if report['reachable_barriers']: s += ['', '## Barreiras alcançadas', *[f'- {x["addr"]}: {x["kind"]} — `{x["source"]}`' for x in report['reachable_barriers'][:80]]]
    a.summary.parent.mkdir(parents=True,exist_ok=True); a.summary.write_text('\n'.join(s)+'\n',encoding='utf-8')
    print(json.dumps({k:report[k] for k in ('records','reachable_records','edges','record_classes','reachable_classes')},indent=2))
if __name__=='__main__': main()
