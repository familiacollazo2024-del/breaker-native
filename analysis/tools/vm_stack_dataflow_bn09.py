#!/usr/bin/env python3
"""BN-09: conservative CFG dataflow for the Breaker VM data stack (DE).

Only reviewed runtime call contracts contribute a known VM-stack delta.
Z80 hardware-SP effects from PUSH/POP/CALL/RET are intentionally excluded.
Calls into callees are summarized at the call site; the callee edge is not
traversed as ordinary caller control flow.
"""
from __future__ import annotations
import argparse, json
from collections import defaultdict, deque
from pathlib import Path

def hx(v):
    return int(v, 16) if isinstance(v, str) else int(v)

def call_effect(block, instructions_by_pc, contracts):
    """Return (delta, unknown_targets, call_sites); delta=None if any unknown."""
    delta=0
    unknown=[]
    sites=[]
    for pc in range(hx(block["start"]), hx(block["end_exclusive"])):
        ins=instructions_by_pc.get(pc)
        if not ins or ins.get("flow") != "call":
            continue
        target=ins.get("target")
        if target is None:
            unknown.append({"pc":f"{pc:04X}","target":None,"reason":"indirect_or_unresolved_call"})
            sites.append(f"{pc:04X}")
            continue
        target_addr=hx(target)
        sites.append(f"{pc:04X}")
        c=contracts.get(target_addr)
        contract=c.get("contract",{}) if c else {}
        if contract.get("status")=="reviewed" and isinstance(contract.get("delta_cells"), int):
            delta += contract["delta_cells"]
        else:
            unknown.append({"pc":f"{pc:04X}","target":f"{target_addr:04X}",
                            "name":c.get("name") if c else None,
                            "reason":"missing_or_unreviewed_vm_contract"})
    return (None if unknown else delta), unknown, sites

def analyze(ir_doc, contract_doc, entries, max_offsets=8):
    blocks=ir_doc["basic_blocks"]
    ins_by_pc={hx(x["pc"]):x for x in ir_doc["instructions"]}
    contract_by_addr={int(r["address"]):r for r in contract_doc["routines"]}
    block_by_start={hx(b["start"]):b for b in blocks}
    block_by_id={b["id"]:b for b in blocks}
    block_id_by_start={hx(b["start"]):b["id"] for b in blocks}
    summaries=[]
    all_records=[]
    aggregate=defaultdict(int)
    for entry in entries:
        entry_addr=hx(entry)
        start=block_by_start.get(entry_addr)
        if start is None:
            summaries.append({"entry":f"{entry_addr:04X}","status":"no_basic_block_at_entry",
                              "reachable_blocks":0,"consistent_blocks":0,
                              "inconsistent_blocks":0,"inconclusive_blocks":0})
            continue
        # State is a bounded set of offsets from this entry's symbolic incoming depth.
        offsets=defaultdict(set)
        unknown_in=set()
        overflow=set()
        offsets[start["id"]].add(0)
        queue=deque([start["id"]])
        queued={start["id"]}
        processed=set()
        while queue:
            bid=queue.popleft(); queued.discard(bid)
            b=block_by_id[bid]
            processed.add(bid)
            delta, unknown_calls, call_sites=call_effect(b,ins_by_pc,contract_by_addr)
            out_offsets=set()
            out_unknown=(bid in unknown_in) or (delta is None)
            if delta is not None:
                out_offsets={v+delta for v in offsets[bid]}
            # A call's target edge enters a callee, not the caller's next block.
            # Only return_continuation represents continuation after CALL.
            succs=b.get("successors",[])
            if b.get("last_flow")=="call":
                succs=[s for s in succs if s.get("kind")=="return_continuation"]
            for succ in succs:
                sid=block_id_by_start.get(hx(succ["to"]))
                if sid is None: continue
                changed=False
                before=len(offsets[sid])
                if not out_unknown:
                    offsets[sid].update(out_offsets)
                    if len(offsets[sid])>max_offsets:
                        offsets[sid].clear()
                        overflow.add(sid)
                        unknown_in.add(sid)
                        changed=True
                else:
                    if sid not in unknown_in:
                        unknown_in.add(sid); changed=True
                if sid in overflow and sid not in unknown_in:
                    unknown_in.add(sid); changed=True
                if len(offsets[sid]) != before: changed=True
                if changed and sid not in queued:
                    queue.append(sid); queued.add(sid)
            # Save per-block evidence after transfer.
            rec={
                "entry":f"{entry_addr:04X}","block_id":bid,
                "start":b["start"],"end_exclusive":b["end_exclusive"],
                "incoming_offsets":sorted(offsets[bid]),
                "incoming_unknown":bid in unknown_in,
                "local_vm_delta":delta,
                "unknown_calls":unknown_calls,
                "call_sites":call_sites,
                "outgoing_offsets":sorted(out_offsets),
                "outgoing_unknown":out_unknown,
                "successors":[s for s in succs],
            }
            # Records overwritten on revisits below by final pass.
            all_records.append(rec)
        # Final per-entry records from converged states.
        entry_records=[]
        for bid in sorted(processed):
            b=block_by_id[bid]
            delta, unknown_calls, call_sites=call_effect(b,ins_by_pc,contract_by_addr)
            inc=sorted(offsets[bid])
            is_unknown=bid in unknown_in
            if len(inc)>1:
                status="inconsistent"
            elif is_unknown or bid in overflow or not inc or delta is None:
                status="inconclusive"
            else:
                status="consistent"
            out=sorted(v+delta for v in inc) if delta is not None and not is_unknown else []
            rec={
                "entry":f"{entry_addr:04X}","block_id":bid,
                "start":b["start"],"end_exclusive":b["end_exclusive"],
                "incoming_offsets":inc,"incoming_unknown":is_unknown,
                "local_vm_delta":delta,"unknown_calls":unknown_calls,
                "call_sites":call_sites,"outgoing_offsets":out,
                "outgoing_unknown":(delta is None or is_unknown),
                "status":status,
                "successors":[s for s in b.get("successors",[]) if
                    b.get("last_flow")!="call" or s.get("kind")=="return_continuation"]
            }
            entry_records.append(rec)
        counts=defaultdict(int)
        for r in entry_records: counts[r["status"]]+=1
        summaries.append({
            "entry":f"{entry_addr:04X}","status":"analyzed",
            "reachable_blocks":len(entry_records),
            "consistent_blocks":counts["consistent"],
            "inconsistent_blocks":counts["inconsistent"],
            "inconclusive_blocks":counts["inconclusive"],
            "unknown_call_blocks":sum(bool(r["unknown_calls"]) for r in entry_records),
            "join_conflicts":[{"block":r["start"],"offsets":r["incoming_offsets"]}
                              for r in entry_records if r["status"]=="inconsistent"],
        })
        all_records.extend(entry_records)
    # Deduplicate by entry+block; keep final converged record.
    dedup={}
    for r in all_records:
        dedup[(r["entry"],r["block_id"])]=r
    records=sorted(dedup.values(),key=lambda r:(r["entry"],r["block_id"]))
    for s in summaries:
        if s["status"]=="analyzed":
            aggregate["reachable_blocks"]+=s["reachable_blocks"]
            aggregate["consistent_blocks"]+=s["consistent_blocks"]
            aggregate["inconsistent_blocks"]+=s["inconsistent_blocks"]
            aggregate["inconclusive_blocks"]+=s["inconclusive_blocks"]
    return {
        "schema":"breaker-native-bn09-vm-stack-dataflow-v1",
        "entries":[f"{hx(e):04X}" for e in entries],
        "stack_model":{"register":"DE","cell_bits":16,"cell_byte_order":"little-endian",
                       "growth":"downward","analysis_unit":"16-bit cells",
                       "incoming_depth":"symbolic per entry; no assumption of empty stack"},
        "hardware_stack_excluded":True,
        "metrics":dict(aggregate),
        "entry_summaries":summaries,
        "block_states":records,
        "limitations":[
            "Only reviewed direct CALL/RST contracts contribute a known VM-stack delta.",
            "Calls to game routines without summaries poison the continuation state as inconclusive.",
            "Call-target edges are not traversed as caller fallthrough; callee bodies require separate summaries.",
            "The IR stack_delta field models Z80 hardware SP effects and is deliberately not used as VM DE delta.",
            "Raw DE register writes are not automatically interpreted as VM stack movement; DE can be a temporary/general register in generated code.",
            "A path-dependent set of more than max_offsets distinct depths is widened to inconclusive.",
            "This is not yet a complete interprocedural proof of stack balance or safety."
        ]
    }

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--ir",type=Path,required=True)
    ap.add_argument("--contracts",type=Path,required=True)
    ap.add_argument("--entries",nargs="*",default=None)
    ap.add_argument("--max-offsets",type=int,default=8)
    ap.add_argument("--json",type=Path,required=True)
    ap.add_argument("--summary",type=Path,required=True)
    a=ap.parse_args()
    ir=json.loads(a.ir.read_text())
    co=json.loads(a.contracts.read_text())
    entries=a.entries or ir.get("source_entries") or ["BAB6","9ED2","9EF3","97D3","8A3E","8A62"]
    out=analyze(ir,co,entries,a.max_offsets)
    a.json.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(out,indent=2,ensure_ascii=False)+"\n")
    m=out["metrics"]
    lines=["# BN-09 — análise de fluxo da pilha virtual DE","",
      f'- Blocos alcançados (soma por ponto de entrada): {m.get("reachable_blocks",0)}',
      f'- Blocos consistentes: {m.get("consistent_blocks",0)}',
      f'- Blocos inconsistentes: {m.get("inconsistent_blocks",0)}',
      f'- Blocos inconclusivos: {m.get("inconclusive_blocks",0)}',"",
      "## Resultados por entrada","",
      "| Entrada | Blocos | Consistentes | Inconsistentes | Inconclusivos | Chamadas sem contrato |",
      "|---|---:|---:|---:|---:|---:|"]
    for s in out["entry_summaries"]:
        lines.append(f'| `{s["entry"]}` | {s.get("reachable_blocks",0)} | {s.get("consistent_blocks",0)} | {s.get("inconsistent_blocks",0)} | {s.get("inconclusive_blocks",0)} | {s.get("unknown_call_blocks",0)} |')
    lines += ["","## Interpretação","",
      "- Consistente: todas as trajetórias conhecidas chegam com o mesmo delta relativo à profundidade simbólica de entrada.",
      "- Inconsistente: existem trajetórias conhecidas que chegam ao mesmo bloco com deltas diferentes.",
      "- Inconclusivo: ao menos uma trajetória contém chamada sem contrato, profundidade não limitada ou informação insuficiente.",
      "- A análise não presume que a pilha esteja vazia na entrada.","","## Limitações",""]+[f"- {x}" for x in out["limitations"]]
    a.summary.write_text("\n".join(lines)+"\n")
    print(json.dumps({"metrics":m,"entries":out["entry_summaries"]},indent=2))
if __name__=="__main__": main()
