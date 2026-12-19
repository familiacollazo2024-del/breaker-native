#!/usr/bin/env python3
"""Build a conservative instruction-level semantic IR from BN-05 Z80 CFG JSON.

This is analysis metadata, not a Z80 emulator or 68020 code generator. Unknown
or operand-sensitive effects are explicitly marked conservative/unknown.
"""
from __future__ import annotations
import argparse, json, re
from collections import Counter, defaultdict
from pathlib import Path

REGS={'A','F','B','C','D','E','H','L','AF','BC','DE','HL','SP','IX','IY','I','R','AF\'','BC\'','DE\'','HL\''}
FLAG_COND={'NZ':{'Z'},'Z':{'Z'},'NC':{'C'},'C':{'C'},'PO':{'P/V'},'PE':{'P/V'},'P':{'S'},'M':{'S'}}

def split_operands(x):
    # Decoder emits each logical operand separately, but some forms are combined.
    return [str(v).strip() for v in x]

def regs_in(text):
    s=text.upper().replace("AF'",'AF_ALT').replace("BC'",'BC_ALT').replace("DE'",'DE_ALT').replace("HL'",'HL_ALT')
    found=set()
    for r in sorted(REGS,key=len,reverse=True):
        rr=r.upper().replace("'",'_ALT')
        if re.search(r'(?<![A-Z0-9_])'+re.escape(rr)+r'(?![A-Z0-9_])',s): found.add(r)
    return found

def classify(ins):
    m=ins['mnemonic'].upper(); ops=split_operands(ins.get('operands',[])); flow=ins.get('flow','next')
    reads=set(); writes=set(); fr=set(); fw=set(); memr=False; memw=False; stack=None; known=True; note=''
    text=' '.join(ops).upper()
    # Control conditions consume flags.
    for op in ops:
        if op.upper() in FLAG_COND: fr |= FLAG_COND[op.upper()]
    if m=='NOP': pass
    elif m=='HALT': note='CPU halt; interrupt-dependent behavior'
    elif m=='DI' or m=='EI': note='interrupt mask changed; not represented as general register effect'
    elif m=='IM': note='interrupt mode changed'
    elif m=='LD':
        if len(ops)==1 and ',' in ops[0]:
            a,b=[z.strip() for z in ops[0].split(',',1)]
        elif len(ops)>=2: a,b=ops[0],ops[1]
        else: a=b=''; known=False
        reads |= regs_in(b); writes |= regs_in(a)
        memr='(' in b; memw='(' in a
        if a in ('(BC)','(DE)') or b in ('(BC)','(DE)'): reads |= regs_in(a+b)
        if '(' in a or '(' in b: reads |= regs_in(a+b)-{'A','F'}
        if a=='SP' and b in ('HL','IX','IY'): reads.add(b); writes.add('SP')
        if a in ('I','R') or b in ('I','R'): fw.add('P/V') if a in ('A','F') else None
    elif m in ('PUSH','POP'):
        pair=ops[0] if ops else '?'
        if m=='PUSH': reads |= regs_in(pair); stack=-2
        else: writes |= regs_in(pair); stack=2
        memw=(m=='PUSH'); memr=(m=='POP')
    elif m=='CALL' or m=='RST':
        reads.add('SP'); writes.add('SP'); stack=-2; memw=True; note='callee effects unknown; caller-saved/register effects unresolved'
    elif m=='RET' or m in ('RETI','RETN'):
        reads.add('SP'); writes.add('SP'); stack=2; memr=True
    elif m=='EX':
        if len(ops)==1 and ',' in ops[0]: a,b=[z.strip() for z in ops[0].split(',',1)]
        elif len(ops)>=2: a,b=ops[0],ops[1]
        else: a=b=''; known=False
        reads |= regs_in(a+b); writes |= regs_in(a+b); memr='(' in a or '(' in b; memw=memr
    elif m=='EXX':
        reads |= {'BC','DE','HL','BC\'','DE\'','HL\''}; writes |= reads.copy()
    elif m in ('INC','DEC'):
        op=ops[0] if ops else '?'; reads |= regs_in(op); writes |= regs_in(op)
        memr='(' in op; memw=memr
        if op not in ('BC','DE','HL','SP','IX','IY'): fw |= {'S','Z','H','P/V','N'}
    elif m in ('ADD','ADD A','ADC A','SUB','SBC A','AND','XOR','OR','CP','NEG'):
        reads |= regs_in(text)
        pair_add = m == 'ADD' and bool(ops) and ops[0].upper() in ('HL','IX','IY')
        if pair_add:
            reads.add(ops[0].upper()); writes.add(ops[0].upper())
            fw |= {'H','N','C'}  # S/Z/PV preserved by 16-bit ADD HL,rr
        else:
            reads.add('A')
            if m != 'CP': writes.add('A')
            fw |= {'S','Z','H','P/V','N','C'}
            if m in ('ADC A','SBC A'): fr.add('C')
        if '(' in text: memr=True
    elif m in ('RLC','RRC','RL','RR','SLA','SRA','SLL','SRL','BIT','RES','SET'):
        reads |= regs_in(text); writes |= regs_in(text) if m!='BIT' else set()
        memr='(' in text; memw=('(' in text and m!='BIT')
        if m=='BIT': fw |= {'Z','H','N','P/V'}
        else: fw |= {'S','Z','H','P/V','N','C'}
    elif m in ('DAA','CPL','SCF','CCF'):
        reads.add('A') if m in ('DAA','CPL') else None
        writes.add('A') if m in ('DAA','CPL') else None
        fr |= {'N','H','C'} if m=='DAA' else set()
        fw |= {'S','Z','H','P/V','N','C'}
    elif m in ('RLCA','RRCA','RLA','RRA'):
        reads.add('A'); writes.add('A'); fw |= {'H','N','C'}
    elif m in ('DJNZ',): reads.add('B'); writes.add('B')
    elif m in ('JR','JP'):
        if '(' in text: reads |= regs_in(text); note='indirect target; static destination unresolved'
    elif m in ('IN','OUT'):
        memr=(m=='IN'); memw=(m=='OUT'); reads |= regs_in(text); writes |= {'A'} if m=='IN' else set(); note='I/O port side effect'
    elif m in ('LDI','LDD','LDIR','LDDR'):
        reads |= {'HL','DE','BC'}; writes |= {'HL','DE','BC'}; memr=True; memw=True; fw |= {'H','N','P/V'}
    elif m in ('CPI','CPD','CPIR','CPDR'):
        reads |= {'A','HL','BC'}; writes |= {'HL','BC'}; memr=True; fw |= {'S','Z','H','P/V','N'}
    elif m in ('INI','IND','INIR','INDR','OUTI','OUTD','OTIR','OTDR'):
        reads |= {'BC','HL'}; writes |= {'BC','HL'}; memr=True; memw=True; fw |= {'S','Z','H','P/V','N','C'}; note='I/O block instruction'
    elif m in ('RST',): pass
    elif m=='ED': known=False; note='undecoded/unsupported ED opcode'
    elif m=='PREFIX': known=False; note='prefix-only/unsupported instruction'
    else:
        known=False; note='semantic transfer not yet modeled'
    # Conditional return reads condition flags; unconditional JP/CALL target has no register effects.
    if flow=='conditional' and m=='RET': fr |= FLAG_COND.get(ops[0].upper() if ops else '',set())
    return {'reads':sorted(reads),'writes':sorted(writes),'flags_read':sorted(fr),'flags_written':sorted(fw),
            'memory_read':bool(memr),'memory_write':bool(memw),'stack_delta':stack,
            'semantics_known':known,'note':note}

def build(report):
    insns=report['instructions']; bypc={x['pc']:x for x in insns}; edges=report['edges']
    ir=[]; starts=set(int(x,16) for x in report.get('entries',[])); incoming=defaultdict(int); outgoing=defaultdict(list)
    for e in edges:
        a=int(e['from'],16); b=int(e['to'],16); incoming[b]+=1; outgoing[a].append((b,e['kind']))
        if e['kind'] not in ('fallthrough', 'return_continuation'):
            starts.add(b)
    for x in insns:
        if x['flow'] in ('conditional','jump','call','call_cond','return','halt','indirect'):
            if x['next'] in bypc: starts.add(x['next'])
    # A join with multiple predecessors is also a block boundary.
    starts |= {pc for pc, n in incoming.items() if n > 1}
    # Filter starts to actual instruction boundaries.
    starts &= set(bypc)
    for x in insns:
        eff=classify(x)
        ir.append({'pc':f"{x['pc']:04X}",'size':x['size'],'bytes':x['bytes'],'op':x['mnemonic'],
                   'operands':x['operands'],'flow':x['flow'],'target':f"{x['target']:04X}" if x['target'] is not None else None,
                   'next':f"{x['next']:04X}",'effects':eff})
    # Partition linear instruction runs into basic blocks.
    blocks=[]; cur=[]
    for x in insns:
        pc=x['pc']
        if cur and pc in starts:
            blocks.append(cur); cur=[]
        cur.append(x)
        if x['flow'] in ('conditional','jump','call','call_cond','return','halt','indirect'):
            blocks.append(cur); cur=[]
    if cur: blocks.append(cur)
    block_out=[]
    for i,b in enumerate(blocks):
        lo=b[0]['pc']; hi=b[-1]['next']; last=b[-1]
        succ=outgoing.get(last['pc'],[])
        block_out.append({'id':i,'start':f'{lo:04X}','end_exclusive':f'{hi:04X}',
                          'instruction_count':len(b),'last_flow':last['flow'],
                          'successors':[{'to':f'{t:04X}','kind':k} for t,k in succ]})
    counts=Counter(x['effects']['semantics_known'] for x in ir)
    return {'schema':'breaker-native-ir-bn06-v1','source':'BN-05 raw decoder report',
            'instruction_count':len(ir),'basic_block_count':len(block_out),
            'semantic_coverage':{'modeled':counts[True],'conservative_or_unknown':counts[False]},
            'instructions':ir,'basic_blocks':block_out,
            'limitations':['Operand parsing is conservative and is not a complete Z80 semantic specification.',
              'CALL/RST effects include stack push but callee register and memory effects are unknown.',
              'Memory addresses are classified as read/write but aliasing and exact address expressions are not resolved.',
              'Flags are modeled at instruction-family level; undocumented flag nuances are not certified.',
              'This IR is not yet suitable as a direct input to a 68020 code generator.']}

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--input',type=Path,required=True); ap.add_argument('--json',type=Path,required=True); ap.add_argument('--summary',type=Path,required=True)
    a=ap.parse_args(); src=json.loads(a.input.read_text()); out=build(src)
    a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(out,indent=2)+'\n')
    unknown=[x for x in out['instructions'] if not x['effects']['semantics_known']]
    lines=['# BN-06 — IR Z80 conservadora','',f"- Instruções: {out['instruction_count']}",f"- Blocos básicos: {out['basic_block_count']}",f"- Semântica modelada: {out['semantic_coverage']['modeled']}",f"- Conservadora/desconhecida: {out['semantic_coverage']['conservative_or_unknown']}",'', '## Efeitos por classe', '']
    c=Counter(x['op'] for x in out['instructions'])
    lines += [f'- `{k}`: {v}' for k,v in sorted(c.items())]
    lines += ['', '## Limitações', ''] + [f'- {x}' for x in out['limitations']]
    lines += ['', '## Exemplos de semântica ainda não modelada', '']
    for x in unknown[:30]: lines.append(f"- `{x['pc']}` `{x['op']} {' '.join(x['operands'])}` — {x['effects']['note']}")
    a.summary.write_text('\n'.join(lines)+'\n')
    print(json.dumps({'instructions':out['instruction_count'],'blocks':out['basic_block_count'],'coverage':out['semantic_coverage']},indent=2))
if __name__=='__main__': main()
