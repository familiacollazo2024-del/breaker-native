#!/usr/bin/env python3
"""BN-11: audit BN-10 inferred summaries against direct DE mutations.

Manual contracts are seeded from a line-by-line review of the supplied
original BREAK.PRG assembly. Automatic inference is rejected whenever a
reachable instruction may modify DE, unless a manual contract covers it.
"""
from __future__ import annotations
import argparse, json, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from routine_summaries_bn11_core import build, parse_symbols


def main():
    p=argparse.ArgumentParser()
    p.add_argument('--ir',type=Path,required=True)
    p.add_argument('--raw',type=Path,required=True)
    p.add_argument('--contracts',type=Path,required=True)
    p.add_argument('--manual',type=Path,required=True)
    p.add_argument('--symbols',type=Path,required=True)
    p.add_argument('--contracts-out',type=Path,required=True)
    p.add_argument('--json',type=Path,required=True)
    p.add_argument('--summary',type=Path,required=True)
    a=p.parse_args()
    base=json.loads(a.contracts.read_text())
    manual=json.loads(a.manual.read_text())
    merged=dict(base)
    merged['routines']=list(base['routines'])
    existing={int(x['address']) for x in merged['routines']}
    for c in manual['contracts']:
        addr=int(c['address'],16)
        if addr in existing:
            rec=next(x for x in merged['routines'] if int(x['address'])==addr)
            rec['contract']={'status':'reviewed','delta_cells':c['delta_cells'],
                'category':'bn11_manual_review','signature':c['signature'],
                'evidence':c['evidence'],'review':c['review'],
                'data_stack_register':'DE','data_stack_growth':'downward',
                'cell_bits':16,'cell_byte_order':'little-endian',
                'hardware_return_stack_register':'SP','hardware_stack_separate':True}
        else:
            merged['routines'].append({'address':addr,'name':c['name'],'contract':{
                'status':'reviewed','delta_cells':c['delta_cells'],
                'category':'bn11_manual_review','signature':c['signature'],
                'evidence':c['evidence'],'review':c['review']}})
    a.contracts_out.parent.mkdir(parents=True,exist_ok=True)
    a.contracts_out.write_text(json.dumps(merged,indent=2,ensure_ascii=False)+'\n')
    out=build(json.loads(a.ir.read_text()),json.loads(a.raw.read_text()),merged,parse_symbols(a.symbols))
    out['schema']='breaker-native-bn11-routine-audit-v1'
    out['manual_contracts']=[{**c,'address':c['address']} for c in manual['contracts']]
    out['metrics']['manual_contracts_added']=len(manual['contracts'])
    out['metrics']['automatic_inferences_rejected_for_DE_writes']=sum(
        1 for r in out['routine_summaries'] if 'unmodeled_DE_register_mutation' in r.get('reasons',[]))
    a.json.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+'\n')
    m=out['metrics']
    lines=['# BN-11 — auditoria dos efeitos sobre DE','',
      f'- Rotinas candidatas: {m["candidate_routines"]}',
      f'- Contratos revisados BN-07: {m["reviewed_seed_contracts"]}',
      f'- Contratos manuais BN-11: {m["manual_contracts_added"]}',
      f'- Inferências automáticas rejeitadas por escrita/troca de DE: {m["automatic_inferences_rejected_for_DE_writes"]}',
      f'- Rotinas ainda inferidas automaticamente: {m["inferred_routines"]}',
      f'- Rotinas inconclusivas: {m["inconclusive_routines"]}',
      f'- Chamadas diretas: {m["direct_call_sites"]}', '',
      '## Contratos revisados nesta etapa','',
      '| Endereço | Rotina | Delta (células) | Base da revisão |','|---|---|---:|---|']
    for c in manual['contracts']:
        lines.append(f'| `{c["address"]}` | `{c["name"]}` | {c["delta_cells"]:+d} | {c["signature"]} |')
    lines += ['', '## Alvos prioritários','',
      '| Endereço | Símbolo | Chamadas | Estado | Delta DE |','|---|---|---:|---|---:|']
    for r in out['priority_targets'][:45]:
        lines.append(f'| `{r["target"]}` | {r["name"] or "—"} | {r["direct_call_count"]} | {r["summary_status"]} | {r["delta_cells"] if r["delta_cells"] is not None else "?"} |')
    lines += ['', '## Interpretação','',
      'A BN-10 aceitava delta zero em rotinas que manipulavam DE diretamente, porque o analisador não modelava instruções Z80 arbitrárias sobre esse registrador. A BN-11 fecha essa lacuna de segurança: qualquer escrita, incremento/decremento, troca ou transferência que possa alterar DE em um caminho alcançado invalida a inferência automática. Contratos manuais explícitos são exceções documentadas e revisáveis.', '',
      'O delta de uma rotina é apenas o efeito líquido sobre a profundidade da pilha de dados. Não substitui a revisão de valores, flags, memória, registradores nem a tradução 68020.', '',
      '## Limitações',''] + [f'- {x}' for x in out['limitations']]
    a.summary.write_text('\n'.join(lines)+'\n')
    print(json.dumps(m,indent=2))
if __name__=='__main__': main()
