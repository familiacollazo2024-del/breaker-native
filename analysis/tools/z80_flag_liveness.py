#!/usr/bin/env python3
"""Conservative Z80 flag-liveness analyzer for the Breaker annotated disassembly.

Input format: generated .asm lines with original Z80 address in comments,
plus the project's .sym file for named branch targets.
The analyzer is intentionally conservative around opaque DB/data and unknown
instructions. It does not claim to be a complete Z80 decoder.
"""
from __future__ import annotations
import argparse
import json
import re
from collections import Counter, deque
from pathlib import Path

FLAGS = ("S", "Z", "H", "PV", "N", "C")
BIT = {name: 1 << i for i, name in enumerate(FLAGS)}
ALL = sum(BIT.values())
COND_FLAG = {
    "z": "Z", "nz": "Z", "c": "C", "nc": "C",
    "m": "S", "p": "S", "pe": "PV", "po": "PV",
}
ADDR_RE = re.compile(r";\s*([0-9A-Fa-f]{4})\b")
SYM_RE = re.compile(r"^\s*([0-9A-Fa-f]{4})\s+([A-Za-z_.$][\w.$']*)")

def mask(*names):
    value = 0
    for name in names:
        value |= BIT[name]
    return value

def parse_symbols(path: Path):
    result = {}
    if not path or not path.exists():
        return result
    for line in path.read_text(encoding="latin-1").splitlines():
        m = SYM_RE.match(line)
        if m:
            result[m.group(2).upper()] = int(m.group(1), 16)
    return result

def parse_target(token, symbols):
    token = token.strip().rstrip(",")
    key = token.upper()
    if key in symbols:
        return symbols[key]
    key = key.replace("$", "")
    if key.startswith("#"):
        key = key[1:]
    if key.lower().endswith("h"):
        key = key[:-1]
    try:
        return int(key, 16)
    except ValueError:
        return None

def split_operands(text):
    # Enough for Z80's comma-separated operand syntax; quoted strings are
    # not interpreted because code/data strings are opaque DB records.
    return [x.strip() for x in text.split(",") if x.strip()]

def effects(mnemonic, operands):
    """Return (use, must_def, is_unknown)."""
    m = mnemonic.lower()
    op = [x.lower().replace(" ", "") for x in operands]

    if m in {"db", "defb", "defm", "defs", "ds"}:
        return ALL, 0, True

    if m in {"call", "rst"}:
        # Until interprocedural routine summaries exist, assume a call may
        # inspect and redefine every flag.
        return ALL, ALL, False
    if m in {"jp", "jr"}:
        if operands and operands[0].lower().rstrip(",") in COND_FLAG:
            return mask(COND_FLAG[operands[0].lower().rstrip(",")]), 0, False
        return 0, 0, False
    if m == "ret":
        if operands and operands[0].lower().rstrip(",") in COND_FLAG:
            return mask(COND_FLAG[operands[0].lower().rstrip(",")]), 0, False
        return 0, 0, False
    if m == "djnz":
        return 0, 0, False
    if m in {"ld", "ldi", "ldd", "push", "pop", "ex", "exx",
             "nop", "halt", "di", "ei", "im", "out", "in"}:
        if m == "push" and op and op[0] == "af":
            return ALL, 0, False
        if m == "pop" and op and op[0] == "af":
            return 0, ALL, False
        if m == "ex" and len(op) >= 2 and op[0] == "af" and op[1] in {"af'", "af2"}:
            return ALL, ALL, False
        return 0, 0, False

    if m in {"inc", "dec"}:
        # 16-bit pair INC/DEC do not affect flags; 8-bit forms preserve C.
        pair = {"bc", "de", "hl", "sp", "ix", "iy"}
        if op and op[0] in pair:
            return 0, 0, False
        return 0, mask("S", "Z", "H", "PV", "N"), False

    if m in {"add", "adc", "sub", "sbc", "and", "or", "xor", "cp", "neg"}:
        # ADD HL,rr only changes H,N,C. ADC/SBC HL,rr change all six.
        if m == "add" and len(op) >= 2 and op[0] == "hl":
            return 0, mask("H", "N", "C"), False
        if m in {"adc", "sbc"}:
            return mask("C"), ALL, False
        return 0, ALL, False

    if m in {"rla", "rra"}:
        return mask("C"), mask("H", "N", "C"), False
    if m in {"rlca", "rrca"}:
        return 0, mask("H", "N", "C"), False
    if m in {"rl", "rr", "rlc", "rrc", "sla", "sra", "srl", "sll"}:
        use = mask("C") if m in {"rl", "rr"} else 0
        return use, ALL, False
    if m in {"outi", "outd", "otir", "otdr"}:
        return ALL, ALL, True

    if m == "bit":
        return 0, mask("S", "Z", "H", "PV", "N"), False
    if m in {"set", "res"}:
        return 0, 0, False
    if m == "daa":
        return mask("H", "N", "C"), mask("S", "Z", "H", "PV", "C"), False
    if m == "scf":
        return 0, mask("H", "N", "C"), False
    if m == "ccf":
        return mask("C"), mask("H", "N", "C"), False
    if m in {"ldir", "lddr"}:
        return 0, mask("H", "PV", "N"), False
    if m in {"cpi", "cpd"}:
        return 0, mask("S", "Z", "H", "PV", "N"), False
    if m in {"rld", "rrd"}:
        return 0, mask("H", "N"), False
    if m in {"cpl"}:
        return 0, mask("H", "N"), False
    if m in {"ccf"}:
        return mask("C"), mask("H", "N", "C"), False
    return ALL, ALL, True

def parse_asm(asm_path: Path, sym_path: Path):
    symbols = parse_symbols(sym_path)
    rows = []
    pending_labels = []
    asm_lines = asm_path.read_text(encoding="latin-1").splitlines()
    # First pass: associate generated labels (Lxxxx etc.) with the address
    # carried by the following instruction's listing comment.
    for raw in asm_lines:
        am = ADDR_RE.search(raw)
        code = raw.split(";", 1)[0].strip()
        if code.endswith(":") and re.fullmatch(r"[A-Za-z_.$][\w.$']*:", code):
            pending_labels.append(code[:-1].upper())
        elif am and pending_labels:
            for label in pending_labels:
                symbols[label] = int(am.group(1), 16)
            pending_labels.clear()
    for lineno, raw in enumerate(asm_lines, 1):
        am = ADDR_RE.search(raw)
        if not am:
            continue
        addr = int(am.group(1), 16)
        code = raw.split(";", 1)[0].strip()
        if not code:
            continue
        # Remove an optional label prefix, retaining an instruction on same line.
        if ":" in code:
            left, right = code.split(":", 1)
            if re.fullmatch(r"[A-Za-z_.$][\w.$']*", left.strip()):
                code = right.strip()
                if not code:
                    continue
        parts = code.split(None, 1)
        mnemonic = parts[0].lower()
        operands = split_operands(parts[1]) if len(parts) > 1 else []
        use, defs, unknown = effects(mnemonic, operands)
        rows.append({
            "addr": addr, "line": lineno, "mnemonic": mnemonic,
            "operands": operands, "use": use, "def": defs,
            "unknown": unknown, "raw": raw.strip()
        })
    # Deduplicate repeated addresses conservatively: keep first occurrence.
    unique = {}
    for row in rows:
        unique.setdefault(row["addr"], row)
    rows = sorted(unique.values(), key=lambda r: r["addr"])
    addr_set = {r["addr"] for r in rows}
    for i, row in enumerate(rows):
        row["next"] = rows[i + 1]["addr"] if i + 1 < len(rows) else None
        row["target"] = None
        m = row["mnemonic"]
        ops = row["operands"]
        if m in {"jp", "jr", "call", "djnz"} and ops:
            target_token = ops[-1] if len(ops) > 1 else ops[0]
            if target_token.startswith("("):
                row["target"] = None
            else:
                row["target"] = parse_target(target_token, symbols)
        elif m == "rst":
            row["target"] = parse_target(ops[0], symbols) if ops else None
        row["target_valid"] = row["target"] in addr_set if row["target"] is not None else False
    return rows

def successors(rows):
    result = {}
    for i, row in enumerate(rows):
        a, m, ops, nxt = row["addr"], row["mnemonic"], row["operands"], row["next"]
        cond = None
        if m in {"jp", "jr", "call", "ret"} and ops:
            first = ops[0].lower().rstrip(",")
            if first in COND_FLAG:
                cond = first
        target = row["target"]
        if m in {"ret", "reti", "retn"}:
            # Conditional return has an unknown return edge as well as
            # fallthrough; None means conservatively keep all flags live.
            result[a] = None
        elif m == "jp" and ops and ops[0].startswith("("):
            result[a] = None
        elif m in {"jp", "jr", "djnz"}:
            if cond or m == "djnz":
                result[a] = None if target is None else [x for x in (target, nxt) if x is not None]
            else:
                result[a] = [target] if target is not None else None
        elif m in {"call", "rst"}:
            # Interprocedural summaries are not available yet. Treat the
            # call boundary as an opaque flag transformer, retaining fallthrough.
            result[a] = [nxt] if nxt is not None else None
        elif m in {"halt"}:
            result[a] = None
        else:
            result[a] = [nxt] if nxt is not None else None
    return result

def liveness(rows, succ):
    by_addr = {r["addr"]: r for r in rows}
    preds = {a: [] for a in by_addr}
    for a, ss in succ.items():
        if ss is None:
            continue
        for s in ss:
            if s in preds:
                preds[s].append(a)
    live_in = {a: 0 for a in by_addr}
    live_out = {a: 0 for a in by_addr}
    queue = deque(by_addr.keys())
    queued = set(by_addr.keys())
    while queue:
        a = queue.popleft()
        queued.discard(a)
        row = by_addr[a]
        ss = succ[a]
        out = ALL if ss is None else 0
        for s in ss or ():
            out |= live_in.get(s, ALL)
        # Calls/unknown opcodes are conservatively treated as reading every
        # incoming flag. Their flag outputs are not inferred by this pass.
        use = row["use"]
        defs = row["def"]
        new_in = use | (out & ~defs)
        if out != live_out[a] or new_in != live_in[a]:
            live_out[a] = out
            live_in[a] = new_in
            for p in preds[a]:
                if p not in queued:
                    queue.append(p)
                    queued.add(p)
    return live_in, live_out

def names(bits):
    return [f for f in FLAGS if bits & BIT[f]]

def analyze(asm_path, sym_path):
    rows = parse_asm(Path(asm_path), Path(sym_path))
    succ = successors(rows)
    live_in, live_out = liveness(rows, succ)
    for row in rows:
        row["live_in"] = names(live_in[row["addr"]])
        row["live_out"] = names(live_out[row["addr"]])
        row["successors"] = succ[row["addr"]]
    return rows

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("asm", type=Path)
    ap.add_argument("sym", type=Path)
    ap.add_argument("-o", "--output", type=Path, default=Path("flag_liveness.json"))
    ap.add_argument("--summary", type=Path, default=Path("flag_liveness_summary.md"))
    args = ap.parse_args()
    rows = analyze(args.asm, args.sym)
    args.output.write_text(json.dumps(rows, indent=2, ensure_ascii=False), encoding="utf-8")
    unknown = [r for r in rows if r["unknown"]]
    out_counts = Counter(f for r in rows for f in r["live_out"])
    mnemonic_counts = Counter(r["mnemonic"] for r in rows)
    branch_rows = [r for r in rows if r["mnemonic"] in {"jp", "jr", "djnz"}]
    unresolved = [r for r in branch_rows if r["target"] is None]
    out_of_range = [r for r in branch_rows if r["target"] is not None and not r["target_valid"]]
    lines = [
        "# Relatório de liveness de flags — Breaker",
        "",
        f"- Instruções/registros analisados: **{len(rows)}**",
        f"- Registros opacos/desconhecidos: **{len(unknown)}**",
        f"- Desvios JP/JR/DJNZ: **{len(branch_rows)}**",
        f"- Destinos externos/não resolvidos: **{len(unresolved)}**",
        f"- Destinos fora dos endereços decodificados: **{len(out_of_range)}**",
        "",
        "## Frequência das instruções",
        "",
        "| Instrução | Quantidade |",
        "|---|---:|",
    ]
    lines += [f"| {mn} | {count} |" for mn, count in mnemonic_counts.most_common()]
    lines += [
        "",
        "## Frequência em live_out",
        "",
        "| Flag | Instruções onde está viva |",
        "|---|---:|",
    ]
    lines += [f"| {f} | {out_counts[f]} |" for f in FLAGS]
    lines += ["", "## Limitações desta execução", "",
              "- O grafo é construído a partir dos endereços e rótulos do disassembly anotado.",
              "- Chamadas ainda não usam resumos interprocedurais de flags.",
              "- RET, saltos indiretos e dados/opcodes não reconhecidos são tratados conservadoramente.",
              "- Este relatório orienta a tradução; não certifica equivalência executável."]
    args.summary.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Analyzed {len(rows)} address records; {len(unknown)} opaque/unknown.")
    print(f"JSON: {args.output}")
    print(f"Summary: {args.summary}")

if __name__ == "__main__":
    main()
