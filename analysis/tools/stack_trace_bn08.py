#!/usr/bin/env python3
"""Conservative interprocedural stack-effect and call-graph analysis for Breaker Native BN-08."""
from __future__ import annotations
import argparse, json, re
from collections import Counter, defaultdict
from pathlib import Path

CALLS = {"CALL", "RST"}

def parse_symbols(path: Path):
    out=[]
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m=re.match(r"^\s*([0-9A-Fa-f]{4})\s+([A-Za-z_][\w]*)\b(.*)$", line)
        if m:
            out.append({"address":int(m.group(1),16),"name":m.group(2),"annotation":m.group(3).strip()})
    return sorted(out,key=lambda x:x["address"])

def build(symbol_path: Path, decode_path: Path, contracts_path: Path):
    symbols=parse_symbols(symbol_path)
    by_addr={s["address"]:s for s in symbols}
    contract_doc=json.loads(contracts_path.read_text())
    contracts={r["address"]:r for r in contract_doc["routines"]}
    dec=json.loads(decode_path.read_text())
    insns=dec["instructions"]
    call_rows=[]
    call_graph=defaultdict(Counter)
    for ins in insns:
        if ins.get("mnemonic") not in CALLS or ins.get("target") is None:
            continue
        pc=int(ins["pc"]); target=int(ins["target"])
        prior=[s for s in symbols if s["address"] <= pc]
        owner=prior[-1] if prior else None
        target_sym=by_addr.get(target)
        c=contracts.get(target)
        cdata=c.get("contract",{}) if c else {}
        reviewed=cdata.get("status")=="reviewed"
        delta=cdata.get("delta_cells") if reviewed else None
        row={
            "call_pc":f"{pc:04X}", "target":f"{target:04X}",
            "target_name":target_sym["name"] if target_sym else None,
            "caller_nearest_symbol":owner["name"] if owner else None,
            "caller_symbol_address":f'{owner["address"]:04X}' if owner else None,
            "caller_boundary_confidence":"nearest_symbol_only",
            "call_kind":ins["mnemonic"], "hardware_sp_effect_bytes":-2,
            "vm_de_effect_cells":delta,
            "vm_effect_status":"reviewed" if reviewed else "unknown",
            "contract_category":cdata.get("category") if reviewed else None,
        }
        call_rows.append(row)
        call_graph[row["caller_nearest_symbol"] or "<unknown>"][row["target_name"] or f'${target:04X}'] += 1

    target_summary=[]
    for target,n in sorted(Counter(int(r["target"],16) for r in call_rows).items()):
        rows=[r for r in call_rows if int(r["target"],16)==target]
        reviewed=[r for r in rows if r["vm_effect_status"]=="reviewed"]
        deltas=sorted(set(r["vm_de_effect_cells"] for r in reviewed))
        target_summary.append({
            "target":f"{target:04X}", "name":rows[0]["target_name"],
            "direct_call_sites":n,
            "reviewed_contract":bool(reviewed) and len(reviewed)==len(rows),
            "vm_delta_cells":deltas[0] if len(deltas)==1 and len(reviewed)==len(rows) else None,
            "unknown_call_sites":sum(r["vm_effect_status"]=="unknown" for r in rows),
            "call_sites":[r["call_pc"] for r in rows],
        })

    micro_ops=[]
    for r in contract_doc["routines"]:
        c=r.get("contract",{})
        if c.get("status")!="reviewed": continue
        micro_ops.append({
            "routine":r["name"], "entry":f'{r["address"]:04X}',
            "stack_inputs":c.get("inputs",[]), "stack_outputs":c.get("outputs",[]),
            "vm_delta_cells":c.get("delta_cells"), "lowering_class":c.get("category"),
            "native_lowering_status":"specification_only",
            "required_runtime_semantics":["preserve 16-bit wraparound","preserve documented signedness/unsignedness",
                "never substitute native A7 for VM DE"],
        })
    unknown=sum(1 for r in call_rows if r["vm_effect_status"]=="unknown")
    return {
        "schema":"breaker-native-bn08-interprocedural-stack-v1",
        "source":"BN-05 raw decode + BN-07 manually reviewed runtime stack contracts",
        "stack_models":{
            "vm_data_stack":{"register":"DE","cell_bits":16,"byte_order":"little-endian","direction":"downward"},
            "z80_hardware_stack":{"register":"SP","return_address_bytes":2,"separate_from_vm_data_stack":True},
            "rule":"CALL alters SP by -2 bytes; it has no intrinsic VM DE delta. The callee contract supplies VM delta."
        },
        "metrics":{
            "decoded_instructions":len(insns),"direct_call_sites":len(call_rows),
            "call_sites_with_reviewed_vm_contract":len(call_rows)-unknown,
            "call_sites_with_unknown_vm_effect":unknown,
            "distinct_direct_targets":len(target_summary),"reviewed_micro_op_specs":len(micro_ops),
        },
        "call_sites":call_rows,"target_summary":target_summary,
        "call_graph":{k:dict(v) for k,v in sorted(call_graph.items())},
        "micro_op_specs":micro_ops,
        "limitations":[
            "Caller attribution uses the nearest preceding symbol annotation; it is not proven function-boundary analysis.",
            "Only direct CALL/RST targets are included; indirect and computed transfers remain unresolved.",
            "Unknown callee contracts are not assigned a guessed VM stack delta.",
            "This is not a whole-program DE balance proof: incoming stack depth and path-sensitive joins are not solved.",
            "Micro-op specifications are metadata only; no 68020 machine code is emitted.",
            "SP's -2-byte CALL effect is separate from VM DE effect and must not be combined."
        ]
    }

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--symbols",type=Path,required=True)
    ap.add_argument("--decode",type=Path,required=True)
    ap.add_argument("--contracts",type=Path,required=True)
    ap.add_argument("--json",type=Path,required=True)
    ap.add_argument("--summary",type=Path,required=True)
    a=ap.parse_args(); out=build(a.symbols,a.decode,a.contracts)
    a.json.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+"\n")
    m=out["metrics"]
    lines=["# BN-08 — análise interprocedural da pilha","",
      f'- Instruções decodificadas: {m["decoded_instructions"]}',
      f'- Chamadas diretas CALL/RST: {m["direct_call_sites"]}',
      f'- Chamadas com contrato VM revisado: {m["call_sites_with_reviewed_vm_contract"]}',
      f'- Chamadas com efeito VM desconhecido: {m["call_sites_with_unknown_vm_effect"]}',
      f'- Destinos diretos distintos: {m["distinct_direct_targets"]}',
      f'- Especificações de micro-operação: {m["reviewed_micro_op_specs"]}',"",
      "## Separação obrigatória das pilhas","",
      "- `CALL` altera `SP` em -2 bytes para guardar o endereço de retorno.",
      "- `CALL` não altera por si só a pilha virtual apontada por `DE`.",
      "- O delta de `DE` vem do contrato da rotina chamada; sem contrato, permanece desconhecido.","",
      "## Efeitos por destino direto","",
      "| Destino | Chamadas | Delta VM (células) | Desconhecidas |",
      "|---|---:|---:|---:|"]
    for t in out["target_summary"]:
        delta=str(t["vm_delta_cells"]) if t["vm_delta_cells"] is not None else "desconhecido"
        lines.append(f'| `{t["target"]} {t["name"] or ""}` | {t["direct_call_sites"]} | {delta} | {t["unknown_call_sites"]} |')
    lines += ["","## Limitações",""]+[f"- {x}" for x in out["limitations"]]
    a.summary.write_text("\n".join(lines)+"\n")
    print(json.dumps(m,indent=2))
if __name__=="__main__": main()
