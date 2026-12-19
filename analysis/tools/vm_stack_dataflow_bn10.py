#!/usr/bin/env python3
"""Rerun BN-09 dataflow with BN-10 inferred routine summaries added."""
import argparse, json, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from vm_stack_dataflow_bn09 import analyze

def main():
 p=argparse.ArgumentParser(); p.add_argument('--ir',type=Path,required=True); p.add_argument('--contracts',type=Path,required=True)
 p.add_argument('--summaries',type=Path,required=True); p.add_argument('--json',type=Path,required=True); p.add_argument('--summary',type=Path,required=True); a=p.parse_args()
 ir=json.loads(a.ir.read_text()); base=json.loads(a.contracts.read_text()); bn10=json.loads(a.summaries.read_text())
 by={int(r['address']):r for r in base['routines']}; added=[]
 for s in bn10['routine_summaries']:
  if s['status']!='inferred': continue
  addr=int(s['entry'],16)
  by[addr]={'address':addr,'name':s.get('name') or f'INFERRED_{addr:04X}',
    'contract':{'status':'reviewed','delta_cells':s['delta_cells'],'category':'bn10_inferred'}}
  added.append({'address':f'{addr:04X}','name':s.get('name'),'delta_cells':s['delta_cells']})
 out=analyze(ir,{'routines':list(by.values())},['BAB6','9ED2','9EF3','97D3','8A3E','8A62'])
 out['schema']='breaker-native-bn10-vm-stack-dataflow-v1'; out['bn10_inferred_contracts_added']=added
 out['limitations'].append('This pass consumes BN-10 inferred summaries; their heuristic routine boundaries remain a source of uncertainty.')
 a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+'\n')
 m=out['metrics']; lines=['# BN-10 — efeito dos resumos inferidos na análise DE','',
  f'- Contratos inferidos adicionados: {len(added)}',f'- Blocos alcançados: {m["reachable_blocks"]}',
  f'- Blocos consistentes: {m["consistent_blocks"]}',f'- Blocos inconsistentes: {m["inconsistent_blocks"]}',
  f'- Blocos inconclusivos: {m["inconclusive_blocks"]}','','## Comparação com BN-09','',
  '| Métrica | BN-09 | BN-10 |','|---|---:|---:|',
  f'| Consistentes | 3 | {m["consistent_blocks"]} |',f'| Inconsistentes | 0 | {m["inconsistent_blocks"]} |',
  f'| Inconclusivos | 80 | {m["inconclusive_blocks"]} |','','## Por entrada','',
  '| Entrada | Alcançados | Consistentes | Inconsistentes | Inconclusivos |','|---|---:|---:|---:|---:|']
 for r in out['entry_summaries']: lines.append(f'| `{r["entry"]}` | {r["reachable_blocks"]} | {r["consistent_blocks"]} | {r["inconsistent_blocks"]} | {r["inconclusive_blocks"]} |')
 lines += ['','A redução de inconclusivos é um avanço da análise estática, não uma prova completa de equilíbrio da pilha. Os resumos inferidos dependem de fronteiras heurísticas e devem ser revisados antes de servirem como contrato definitivo.']
 a.summary.write_text('\n'.join(lines)+'\n'); print(json.dumps(m,indent=2))
if __name__=='__main__': main()
