#!/usr/bin/env python3
"""BN16: source-anchored native subsystem contracts and executable reference models.

The models cover only behavior directly recoverable from the annotated Z80 source.
They are not a Z80 emulator and do not model MSX VDP/PSG hardware timing.
"""
from __future__ import annotations
import argparse, json
from pathlib import Path


def _section(source: str, start: str, end: str) -> str:
    a = source.find(start)
    if a < 0:
        return ""
    b = source.find(end, a + len(start)) if end else len(source)
    return source[a:b if b >= 0 else len(source)]


def transform_character(encoded: int) -> int:
    """Apply the two ordered character-control transformations in IMPRIME_CHAR."""
    value = encoded & 0xFF
    if value & 0x80:
        value = (value - 0x60) & 0xFF
    if value & 0x40:
        value ^= 0x20
    return value


def sprite_commit(source_bytes: bytes, scroll_y: int) -> tuple[bytes, int]:
    """Model bytes emitted by SPRITES_PARA_VRAM, excluding VDP port protocol.

    The corrected BN17 source audit shows 22 records of four bytes followed
    by eight records of four bytes. OUTI decrements B, but DJNZ also decrements
    B without emitting a byte; therefore the second loop's B=0x28 means eight
    iterations of four output bytes, not forty output bytes. The source span is
    still 128 bytes, but this routine emits only 120 bytes (30 records).
    """
    if len(source_bytes) < 128:
        raise ValueError("SPR_ATRIB source must provide at least 128 bytes")
    out = bytearray()
    p = 0
    for _ in range(22):
        y = (source_bytes[p] + scroll_y) & 0xFF
        if y == 0xD8:
            y = 0xD7
        out.append(y)
        out.extend(source_bytes[p + 1:p + 4])
        p += 4
    for _ in range(8):
        out.extend(source_bytes[p:p + 4])
        p += 4
    return bytes(out), scroll_y & 0xFF


def sound_start(priority: int, period: int, delta: int, duration: int,
                current: dict) -> tuple[dict, list[tuple[int, int]]]:
    """Model SOM_TOCA state changes and PSG register writes.

    Inputs mirror A=priority, DE=period, HL=delta, BC=duration. The comparison
    is kept byte-exact: B=(A+1)&255; reject when old_priority >= B.
    """
    state = dict(current)
    p = priority & 0xFF
    b = (p + 1) & 0xFF
    old = state.get("priority", 0) & 0xFF
    if old >= b:
        return state, []
    state.update(priority=p, period=period & 0xFFFF,
                 delta=delta & 0xFFFF, duration=duration & 0xFFFF,
                 volume=15)
    # Source selects register 10 and writes 15 twice on accepted start.
    return state, [(10, 15), (10, 15)]


def sound_tick(current: dict) -> tuple[dict, list[tuple[int, int]]]:
    """Model SOM_TICK; register writes are (PSG register, value)."""
    state = dict(current)
    duration = state.get("duration", 0) & 0xFFFF
    if duration == 0:
        return state, []
    duration = (duration - 1) & 0xFFFF
    state["duration"] = duration
    if duration == 0:
        state["volume"] = 0
        state["priority"] = 0
        return state, [(10, 0)]
    period = ((state.get("period", 0) & 0xFFFF) +
              (state.get("delta", 0) & 0xFFFF)) & 0xFFFF
    state["period"] = period
    return state, [(4, period & 0xFF), (5, (period >> 8) & 0xFF)]


CONTRACTS = {
  "text": {
    "routine": "IMPRIME_CHAR", "address": "A309",
    "character_transform": ["if bit 7 set: subtract 0x60 modulo 256", "then, if resulting byte has bit 6 set: XOR with 0x20"],
    "glyph_address": "CGTABL + transformed_character * 8",
    "cell": {"width": 10, "height_normal": 10, "height_tall": 18,
             "staging_bytes": 180, "row_stride": 10},
    "native_boundary": "native glyph rasterizer + native blitter/CPU upload; no EXTROM call",
    "caveats": ["BIOS CGTABL font bytes must be sourced or reproduced before pixel-perfect parity can be claimed",
                "TXT_CONTORNO's 100/180 iteration condition reads the high byte at 0xF443; observed source stores height at 0xF442, so 180 is selected in both modes",
                "SubROM 0x0195 transparency semantics remain external to this source-only model"]
  },
  "sprites": {
    "routine": "SPRITES_PARA_VRAM", "address": "9E2F",
    "transfer_bytes": {"group1_records": 22, "group1_stride": 4, "group1_bytes": 88,
                       "group2_records": 8, "group2_stride": 4, "group2_bytes": 32,
                       "total_records": 30, "total_bytes": 120,
                       "source_table_bytes": 128, "untransferred_bytes": 8},
    "group1_y": "(source_y + SCROLL_Y) & 0xff; if result == 0xd8 then 0xd7",
    "group2": "four bytes copied unchanged per record; OUTI x4 plus DJNZ means five B decrements but only four emitted bytes per iteration",
    "sprite_def_writer": {"routine": "SPRITE_DEF", "address": "A79D",
                           "index_scale": 4, "bytes_written": 3,
                           "offsets": [0, 1, 2], "record_size": 4,
                           "fields": ["Y", "X", "pattern"]},
    "layout_audit": "RT_SHL shifts by the count supplied on the VM stack. SPRITE_DEF supplies 2, therefore computes SPR_ATRIB + (n << 2), and writes Y, X, pattern in a four-byte record. The fourth byte is not written by SPRITE_DEF.",
    "native_boundary": "RAM shadow-state update separated from per-frame hardware commit",
    "caveats": ["the commit transfers 30 records (120 bytes), leaving the final eight bytes of the 128-byte shadow table untransferred",
                "the direct call sites statically initialize indices 0 through 17; other slots are updated by other code paths or remain initialized data",
                "VDP port/address setup is intentionally not modeled"]
  },
  "audio": {
    "start": "SOM_TOCA", "start_address": "9628",
    "tick": "SOM_TICK", "tick_address": "95F1",
    "inputs": {"A": "priority", "DE": "initial 16-bit period", "HL": "16-bit period delta", "BC": "16-bit duration in frames"},
    "priority_rule": "B=(A+1)&0xff; reject if current_priority >= B; otherwise accept",
    "accepted_start": ["set priority", "set volume register 10 to 15", "store delta and initial period", "store duration", "set volume register 10 to 15 again"],
    "tick_rule": ["duration==0 on entry: no-op", "otherwise decrement duration", "if new duration==0: volume register 10=0 and priority=0", "otherwise period=(period+delta)&0xffff; write low byte to register 4 and high byte to register 5"],
    "important_edge_cases": ["duration zero at start is accepted but SOM_TICK immediately returns without silencing: the effect can remain active indefinitely unless another sound replaces it", "priority 0xff wraps A+1 to 0 and is rejected for every current priority, including zero", "period ramp wraps modulo 65536"],
    "native_boundary": "frame-driven effect state machine independent of Paula output backend"
  }
}


def audit(source: str) -> dict:
    sections = {
      "IMPRIME_CHAR": _section(source, "IMPRIME_CHAR:", "DA3F3:"),
      "SPRITES_PARA_VRAM": _section(source, "SPRITES_PARA_VRAM:", "SCROLL_PASSO:"),
      "SPRITE_DEF": _section(source, "SPRITE_DEF:", "TELA_INIT:"),
      "SOM_TICK": _section(source, "SOM_TICK:", "SOM_TOCA:"),
      "SOM_TOCA": _section(source, "SOM_TOCA:", "TEMPORIZADOR_TICK:"),
    }
    anchors = {
      "IMPRIME_CHAR": ["sub 060h", "call RT_XOR", "ld hl,(CGTABL)", "call TXT_EXPANDE", "call TXT_CONTORNO", "ld ix,00195h", "call EXTROM"],
      "SPRITES_PARA_VRAM": ["ld b,058h", "add a,(hl)", "cp 0D8h", "ld a,0D7h", "ld b,028h", "outi", "ld a,017h"],
      "SPRITE_DEF": ["ld hl,SPR_ATRIB", "ld a,002h", "call RT_SHL", "call RT_ADD", "ld (hl),a", "inc hl", "ld (hl),a", "inc hl", "ld (hl),a"],
      "SOM_TICK": ["ld hl,(SOM_DURACAO)", "ret z", "dec hl", "ld (SOM_DURACAO),hl", "ld bc,(SOM_DFREQ)", "add hl,bc", "ld (SOM_FREQ),hl"],
      "SOM_TOCA": ["inc a", "ld b,a", "ld a,(SOM_PRIORIDADE)", "cp b", "jp nc,L9656", "ld (SOM_PRIORIDADE),a", "ld (SOM_DFREQ),hl", "ld (SOM_FREQ),de", "ld (SOM_DURACAO),bc"],
    }
    results = {}
    for name, seq in anchors.items():
        text = sections[name].lower()
        pos = -1; missing = []
        for item in seq:
            q = text.find(item.lower(), pos + 1)
            if q < 0: missing.append(item)
            else: pos = q
        results[name] = {"status": "verified_ordered_anchors" if not missing else "anchor_mismatch",
                         "anchors": seq, "missing": missing}
    # The source comments and executable writer are intentionally checked separately.
    sprite_comment = source[source.find("SPR_ATRIB:")-500:source.find("SPR_ATRIB:")]
    return {
      "stage": "BN16", "source": "reference/break_prg.asm",
      "method": "ordered source-anchor audit plus bounded Python reference models; not a Z80/MSX emulator",
      "contracts": CONTRACTS,
      "source_checks": results,
      "metrics": {"contracts_checked": len(results),
                  "contracts_anchor_verified": sum(x["status"] == "verified_ordered_anchors" for x in results.values()),
                  "contracts_with_anchor_mismatch": sum(x["status"] != "verified_ordered_anchors" for x in results.values()),
                  "sprite_layout_conflict_flagged": True,
                  "sprite_comment_mentions_4n": "4n" in sprite_comment},
      "limitations": ["no Z80 instruction execution", "no VDP/PSG hardware timing", "no VASM assembly", "no WinUAE run", "sprite table layout remains unresolved"]
    }


def render_summary(report: dict) -> str:
    lines = ["# BN16 — especificação inicial dos subsistemas nativos", "",
             f"- Âncoras verificadas: **{report['metrics']['contracts_anchor_verified']}/{report['metrics']['contracts_checked']}**",
             "- Modelos executáveis: transformação de caractere, commit de sprites e estado de efeitos sonoros.",
             "- Não é emulador Z80/MSX nem prova de equivalência de hardware.", "",
             "## Contratos", "",
             "| Subsistema | Fonte Z80 | Modelo BN16 | Situação |",
             "|---|---|---|---|",
             "| Texto | IMPRIME_CHAR A309 | transformação codificada e dimensões do glifo | parcial; fonte BIOS ainda precisa ser obtida |",
             "| Sprites | SPRITE_DEF A79D / SPRITES_PARA_VRAM 9E2F | 30 registros de 4 bytes; 120 bytes transmitidos | layout de 4 bytes confirmado pela BN17 |",
             "| Áudio | SOM_TOCA 9628 / SOM_TICK 95F1 | prioridade, duração, rampa e writes PSG | modelo de estado; backend Paula separado |", "",
             "## Descoberta crítica: tabela de sprites", "",
             "A auditoria BN17 corrigiu a interpretação inicial: `RT_SHL` recebe o número de bits, portanto o literal 2 em `SPRITE_DEF` calcula `4*n`. O registro tem quatro bytes (Y, X, padrão, reservado). O commit envia 22 registros com scroll e oito sem scroll: 120 bytes no total. Os oito bytes restantes da tabela de 128 bytes não são enviados.", "",
             "## Descoberta crítica: áudio", "",
             "`SOM_TOCA` aceita a duração zero e escreve volume 15; `SOM_TICK` retorna imediatamente se a duração já for zero. Portanto, duração zero pode deixar o canal ativo indefinidamente. O modelo preserva também o overflow do `INC A` usado na comparação de prioridade.", "",
             "## Próximas ações", "",
             "1. Recuperar os dados exatos da fonte BIOS `CGTABL` para paridade visual do texto.",
             "2. Validar em execução a atualização de 30 registros e o tratamento dos oito bytes não transferidos.",
             "3. Recuperar os bytes exatos de `CGTABL` para paridade visual do texto.",
             "4. Implementar o backend Paula somente depois de validar o modelo de eventos de áudio contra os 17 efeitos documentados.", "",
             "## Validação", "",
             "".join(f"- `{name}`: {item['status']}\n" for name, item in report['source_checks'].items()).rstrip(),
             "- Os testes Python verificam os modelos de referência e as âncoras de origem.",
             "- Não houve montagem VASM nem execução no WinUAE."]
    return "\n".join(lines) + "\n"


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument('--source', type=Path, default=Path('reference/break_prg.asm'))
    p.add_argument('--json', type=Path, default=Path('reports/native_subsystems_bn16.json'))
    p.add_argument('--summary', type=Path, default=Path('reports/native_subsystems_bn16_summary.md'))
    a = p.parse_args()
    report = audit(a.source.read_text(encoding='latin1'))
    a.json.parent.mkdir(parents=True, exist_ok=True)
    a.summary.parent.mkdir(parents=True, exist_ok=True)
    a.json.write_text(json.dumps(report, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    a.summary.write_text(render_summary(report), encoding='utf-8')
    print(f"BN16: {report['metrics']['contracts_anchor_verified']}/{report['metrics']['contracts_checked']} source contracts verified")
    if report['metrics']['contracts_with_anchor_mismatch']:
        raise SystemExit(1)

if __name__ == '__main__':
    main()
