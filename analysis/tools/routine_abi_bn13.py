#!/usr/bin/env python3
"""BN-13: publish manually reviewed Z80 register/flag/memory ABI contracts."""
from __future__ import annotations
import argparse, json, re
from pathlib import Path

def parse_symbols(path: Path):
    out={}
    for line in path.read_text(encoding='utf-8', errors='replace').splitlines():
        m=re.match(r'^\s*([0-9A-Fa-f]{4})\s+([A-Za-z_][\w]*)\b',line)
        if m: out[m.group(1).upper()]=m.group(2)
    return out

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--contracts',type=Path,required=True)
    p.add_argument('--effects',type=Path,required=True)
    p.add_argument('--stack-contracts',type=Path,required=True)
    p.add_argument('--symbols',type=Path,required=True)
    p.add_argument('--json',type=Path,required=True)
    p.add_argument('--summary',type=Path,required=True)
    a=p.parse_args()
    manual=json.loads(a.contracts.read_text())
    effects=json.loads(a.effects.read_text())
    stack=json.loads(a.stack_contracts.read_text())
    symbols=parse_symbols(a.symbols)
    effect_by={x['entry']:x for x in effects['routine_effects']}
    stack_by={f'{x["address"]:04X}':x for x in stack['routines']}
    results=[]; errors=[]
    for c in manual['contracts']:
        addr=c['address'].upper()
        if symbols.get(addr)!=c['name']:
            errors.append(f'{addr}: símbolo esperado {c["name"]}, encontrado {symbols.get(addr)}')
        e=effect_by.get(addr)
        if not e:
            errors.append(f'{addr}: entrada ausente do inventário BN12')
        s=stack_by.get(addr)
        if s:
            sc=s.get('contract',{})
            if sc.get('status')=='reviewed' and sc.get('delta_cells')!=c['delta_cells']:
                errors.append(f'{addr}: delta BN13 {c["delta_cells"]} diverge do contrato BN11 {sc.get("delta_cells")}')
        results.append({**c,'symbol_verified':symbols.get(addr)==c['name'],
            'bn12_local_effects_present':e is not None,
            'bn12_candidate_local_writes':e.get('local_register_writes',[]) if e else [],
            'bn12_candidate_flags_written':e.get('flags_written',[]) if e else [],
            'bn11_stack_contract_delta':s.get('contract',{}).get('delta_cells') if s else None})
    out={'schema':'breaker-native-bn13-routine-abi-report-v1',
         'metrics':{'manual_contracts':len(results),'symbol_matches':sum(x['symbol_verified'] for x in results),
                    'bn12_effect_records_found':sum(x['bn12_local_effects_present'] for x in results),
                    'cross_stage_errors':len(errors)},
         'convention':{'vm_stack':'DE, descending address; one cell is 16-bit little-endian',
                       'hardware_return_stack':'Z80 SP; CALL/RET activity is separate from VM DE',
                       'delta_sign':'positive pushes (DE decreases); negative pops (DE increases)'},
         'contracts':results,'cross_stage_errors':errors,
         'limitations':['Contracts cover only the listed entries and are manually reviewed against the disassembly ranges.',
                        'They do not define the complete ABI for all game routines.',
                        'Memory addresses are described semantically, not as a complete alias/region analysis.',
                        'No 68020 translation, assembly, or emulator validation is performed.']}
    a.json.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+'\n')
    lines=['# BN-13 — contratos manuais de ABI Z80','',
      f'- Contratos manuais: {out["metrics"]["manual_contracts"]}',
      f'- Símbolos confirmados: {out["metrics"]["symbol_matches"]}',
      f'- Registros correspondentes na BN12: {out["metrics"]["bn12_effect_records_found"]}',
      f'- Divergências entre etapas: {out["metrics"]["cross_stage_errors"]}','','## Contratos','',
      '| Endereço | Rotina | Delta (células) | Preservados | Clobbered | Flags | Memória |','|---|---|---:|---|---|---|---|']
    for c in results:
        lines.append(f'| `{c["address"]}` | `{c["name"]}` | {c["delta_cells"]:+d} | {", ".join(c["registers_preserved"])} | {", ".join(c["registers_clobbered"])} | {c["flags"]} | {c["memory"]} |')
    lines += ['', '## Convenções e limitações','',
      '- `DE` aponta para a pilha virtual descendente; `SP` é a pilha de retorno Z80 e é independente.',
      '- Delta positivo significa push (DE diminui); delta negativo significa pop (DE aumenta).',
      '- `RT_PUSH_L_A` é uma entrada de alias: define H=0 e cai diretamente em `RT_PUSH_HL_A`.',
      '- Contratos limitados às rotinas listadas; não constituem ainda a ABI completa do jogo.',
      '- Nenhum código 68020 foi gerado, montado ou executado.']
    a.summary.write_text('\n'.join(lines)+'\n')
    print(json.dumps(out['metrics'],indent=2))
    if errors: raise SystemExit(1)
if __name__=='__main__': main()
