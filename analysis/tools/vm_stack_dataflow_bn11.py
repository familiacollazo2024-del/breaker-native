#!/usr/bin/env python3
"""Apply BN-11 manually reviewed contracts and screened routine summaries."""
import argparse, json, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from vm_stack_dataflow_bn09 import analyze

def main():
 p=argparse.ArgumentParser(); p.add_argument('--ir',type=Path,required=True); p.add_argument('--contracts',type=Path,required=True)
 p.add_argument('--summaries',type=Path,required=True); p.add_argument('--json',type=Path,required=True); p.add_argument('--summary',type=Path,required=True); a=p.parse_args()
 ir=json.loads(a.ir.read_text()); base=json.loads(a.contracts.read_text()); bn11=json.loads(a.summaries.read_text())
 by={int(r['address']):r for r in base['routines']}; added=[]
 for s in bn11['routine_summaries']:
  if s['status']!='inferred': continue
  addr=int(s['entry'],16)
  by[addr]={'address':addr,'name':s.get('name') or f'INFERRED_{addr:04X}',
    'contract':{'status':'reviewed','delta_cells':s['delta_cells'],'category':'bn11_screened_inferred'}}
  added.append({'address':f'{addr:04X}','name':s.get('name'),'delta_cells':s['delta_cells']})
 out=analyze(ir,{'routines':list(by.values())},['BAB6','9ED2','9EF3','97D3','8A3E','8A62'])
 out['schema']='breaker-native-bn11-vm-stack-dataflow-v1'; out['bn11_screened_inferences_added']=added
 out['limitations'].append('Automatic routine summaries were screened: reachable instructions that may modify DE are not accepted without a manual contract.')
 a.json.parent.mkdir(parents=True,exist_ok=True); a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+'\n')
 m=out['metrics']; lines=['# BN-11 — análise de fluxo da pilha virtual DE','',
  f'- Contratos manuais BN-11: 10',f'- Resumos automáticos filtrados adicionados: {len(added)}',
  f'- Blocos alcançados: {m["reachable_blocks"]}',f'- Blocos consistentes: {m["consistent_blocks"]}',
  f'- Blocos inconsistentes: {m["inconsistent_blocks"]}',f'- Blocos inconclusivos: {m["inconclusive_blocks"]}','','## Comparação','',
  '| Métrica | BN-09 | BN-10 | BN-11 |','|---|---:|---:|---:|',
  f'| Consistentes | 3 | 15 | {m["consistent_blocks"]} |',f'| Inconsistentes | 0 | 0 | {m["inconsistent_blocks"]} |',
  f'| Inconclusivos | 80 | 68 | {m["inconclusive_blocks"]} |','','## Por entrada','',
  '| Entrada | Alcançados | Consistentes | Inconsistentes | Inconclusivos |','|---|---:|---:|---:|---:|']
 for r in out['entry_summaries']: lines.append(f'| `{r["entry"]}` | {r["reachable_blocks"]} | {r["consistent_blocks"]} | {r["inconsistent_blocks"]} | {r["inconclusive_blocks"]} |')
 lines += ['', 'A BN-11 prioriza correção sobre cobertura: é esperado que a quantidade de blocos inconclusivos aumente em relação à BN-10 quando uma inferência anterior não tinha modelado modificações reais de DE. Nenhum delta é presumido a partir de uma simples ausência de chamadas.', '']
 a.summary.write_text('\n'.join(lines)); print(json.dumps(m,indent=2))
if __name__=='__main__': main()
