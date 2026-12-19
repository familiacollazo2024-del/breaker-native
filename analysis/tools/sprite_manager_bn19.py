#!/usr/bin/env python3
"""BN19 reference model for the 68020/AGA native sprite manager.

This is a deterministic CPU-side allocator and classic 16x16 AGA sprite
format model. It is not a chipset emulator and does not perform DMA.
"""
from __future__ import annotations
import argparse
import json
from pathlib import Path

LOGICAL_SLOTS = 32
SOURCE_COMMIT_SLOTS = 30
HARDWARE_CHANNELS = 8
RECORD_SIZE = 4
SPRITE_WIDTH = 16
SPRITE_HEIGHT = 16
SPRITE_DATA_BYTES = 72  # POS+CTL (4), 16*(2 words) (64), terminator (4)

FLAG_ACTIVE = 0x01
FLAG_VISIBLE = 0x02
FLAG_FORCE_BLITTER = 0x04
FLAG_CAN_HARDWARE = 0x08

GROUPS = [
    {"name": "paddles", "first": 0, "last": 7, "z_order": "source slot order"},
    {"name": "scoreboard", "first": 8, "last": 15, "z_order": "source slot order"},
    {"name": "ball", "first": 16, "last": 17, "z_order": "source slot order"},
    {"name": "trail", "first": 18, "last": 21, "z_order": "source slot order"},
    {"name": "unclassified", "first": 22, "last": 27, "z_order": "source slot order; visibility must be explicit"},
    {"name": "explosion", "first": 28, "last": 29, "z_order": "source slot order"},
    {"name": "reserved_uncommitted", "first": 30, "last": 31, "z_order": "not imported from MSX commit"},
]


def import_msx_shadow(table: bytes, scroll_y: int = 0) -> list[dict]:
    """Import the 30 committed MSX records; leave visibility to game logic.

    Slots 0..21 receive the original scroll addition. Unlike the MSX VDP
    transfer routine, the native model does not apply the D8->D7 list-marker
    workaround: AGA has no corresponding MSX sprite-list terminator.
    """
    if len(table) < 128:
        raise ValueError("MSX shadow table must contain 128 bytes")
    scroll_y &= 0xFF
    result = []
    for slot in range(LOGICAL_SLOTS):
        if slot >= SOURCE_COMMIT_SLOTS:
            result.append({"slot": slot, "y": 0, "x": 0, "pattern": 0,
                           "reserved": 0, "flags": 0, "chip_addr": 0})
            continue
        off = slot * RECORD_SIZE
        y, x, pattern, reserved = table[off:off+4]
        if slot <= 21:
            y = (y + scroll_y) & 0xFF
        result.append({"slot": slot, "y": y, "x": x, "pattern": pattern,
                       "reserved": reserved, "flags": FLAG_ACTIVE,
                       "chip_addr": 0})
    return result


def allocate_channels(slots: list[dict], blank_chip_addr: int) -> dict:
    """Allocate visible eligible objects to 8 hardware channels in slot order.

    Slot order is retained as the source z-order baseline. Objects beyond the
    available channels, forced software objects, and objects without a chip
    sprite image are returned in the ordered Blitter candidate list.
    """
    if len(slots) != LOGICAL_SLOTS:
        raise ValueError("manager requires exactly 32 logical slots")
    blank_chip_addr &= 0xFFFFFFFF
    pointers = [blank_chip_addr] * HARDWARE_CHANNELS
    owners = [None] * HARDWARE_CHANNELS
    software = []
    hardware = []
    for slot in sorted(slots, key=lambda s: s["slot"]):
        flags = slot["flags"]
        if not (flags & FLAG_ACTIVE and flags & FLAG_VISIBLE):
            continue
        can_hw = (flags & FLAG_CAN_HARDWARE) and not (flags & FLAG_FORCE_BLITTER) and slot.get("chip_addr", 0)
        if can_hw and len(hardware) < HARDWARE_CHANNELS:
            channel = len(hardware)
            hardware.append(slot["slot"])
            owners[channel] = slot["slot"]
            pointers[channel] = slot["chip_addr"] & 0xFFFFFFFF
        else:
            software.append(slot["slot"])
    return {"hardware_slots": hardware, "hardware_owners": owners,
            "hardware_pointers": pointers, "blitter_slots": software,
            "hardware_count": len(hardware), "blitter_count": len(software)}


def encode_2bpp_sprite(pixels: bytes | bytearray | list[int]) -> list[list[int]]:
    """Encode 16x16 palette indices (0..3) into two 16-bit Amiga planes."""
    if len(pixels) != SPRITE_WIDTH * SPRITE_HEIGHT:
        raise ValueError("sprite source must be exactly 16x16 pixels")
    rows = []
    for y in range(SPRITE_HEIGHT):
        p0 = p1 = 0
        for x in range(SPRITE_WIDTH):
            value = int(pixels[y * SPRITE_WIDTH + x])
            if value < 0 or value > 3:
                raise ValueError("2bpp sprite pixels must be in range 0..3")
            bit = 1 << (15 - x)
            if value & 1:
                p0 |= bit
            if value & 2:
                p1 |= bit
        rows.append([p0, p1])
    return rows


def pack_sprite_header(vstart: int, hstart: int, vstop: int) -> tuple[int, int]:
    """Pack classic Amiga sprite POS/CTL fields from beam coordinates.

    hstart is the 9-bit hardware horizontal counter value, not game pixels.
    vstart/vstop are 9-bit vertical beam coordinates. Display-window offsets
    and AGA fetch-mode policy are intentionally left to the video backend.
    """
    if not (0 <= vstart <= 0x1FF and 0 <= vstop <= 0x1FF and 0 <= hstart <= 0x1FF):
        raise ValueError("sprite beam coordinates must fit 9 bits")
    pos = ((vstart & 0xFF) << 8) | ((hstart >> 1) & 0xFF)
    ctl = (((vstop & 0xFF) << 8) | (((vstop >> 8) & 1) << 1) |
           (((vstart >> 8) & 1) << 2) | (hstart & 1))
    return pos, ctl


def audit_source(source: str) -> dict:
    text = source.lower()
    checks = {
        "sprite_def_scales_index_by_four": all(x in text for x in [
            "ld a,002h", "call rt_shl", "call rt_add", "ld (hl),a"]),
        "sprite_def_writes_y_x_pattern": all(x in text for x in [
            "ld (hl),a", "inc hl", "ld (hl),a", "inc hl", "ld (hl),a"]),
        "commit_has_22_record_group": all(x in text for x in [
            "ld b,058h", "ld a,(scroll_y)", "outi", "djnz l9e4d"]),
        "commit_has_8_record_group": all(x in text for x in [
            "ld b,028h", "l9e65:", "outi", "djnz l9e65"]),
        "commit_has_aga_independent_source_shadow": "ld hl,spr_atrib" in text,
    }
    return {"source": "reference/break_prg.asm", "checks": checks,
            "passed": sum(bool(v) for v in checks.values()), "total": len(checks),
            "derived": {"logical_slots": 32, "source_commit_slots": 30,
                        "source_record_bytes": 4, "source_commit_bytes": 120,
                        "scroll_adjusted_slots": 22, "uncommitted_slots": [30, 31]},
            "limitations": ["static source anchors only; no Z80 execution",
                            "no AGA DMA or Copper emulation",
                            "hardware channel assignment is a deterministic baseline, not a final frame scheduler"]}


def render_summary(report: dict) -> str:
    lines = ["# BN19 — gerenciador lógico de sprites para Amiga AGA", "",
             "## Alvo fixo", "",
             "- Motorola 68020 a 14 MHz.", "- Chipset AGA exclusivamente; OCS/ECS fora do escopo.",
             "- 2 MB Chip RAM obrigatórios; 4 MB Fast RAM opcionais.", "- Não há requisito de Fast RAM para o funcionamento.", "",
             "## Estrutura", "",
             "- 32 slots lógicos preservados; slots 0–29 importáveis da tabela original.",
             "- 4 bytes por registro de origem: Y, X, padrão e reservado.",
             "- A importação aplica `SCROLL_Y` somente aos slots 0–21, conforme o fonte Z80.",
             "- Não reproduz a correção MSX `D8 -> D7`: AGA não usa o marcador de fim de lista do VDP.",
             "- Slots 30–31 permanecem reservados e não são importados.",
             "- Visibilidade é explícita; Y fora de uma faixa presumida não esconde automaticamente o objeto.", "",
             "## Alocação AGA inicial", "",
             "- Até oito objetos visíveis com dados de sprite em Chip RAM podem ocupar canais físicos.",
             "- A alocação percorre slots em ordem crescente para preservar a ordem de prioridade original como baseline.",
             "- Objetos forçados para software, sem imagem AGA, ou além dos oito canais entram na lista ordenada de candidatos ao Blitter.",
             "- Canais não utilizados recebem o endereço de um sprite vazio válido em Chip RAM; ponteiro zero não é presumido seguro.",
             "- O fallback Blitter é uma lista de candidatos; o compositor Blitter ainda não foi implementado.", "",
             "## Formato de sprite", "",
             "- Fonte lógica: 16×16 pixels, índices de paleta 0–3.",
             "- Codificação: dois planos de 16 bits por linha, bit 15 à esquerda.",
             "- Buffer clássico: POS + CTL + 16 linhas (dois words) + terminador: 72 bytes.",
             "- A função de cabeçalho recebe coordenadas do beam Amiga, não coordenadas do jogo.",
             "- Conversão de cores AGA, sprites anexados de 4bpp, viewport e sincronização de DMA permanecem para etapas posteriores.", "",
             "## Auditoria do original", "",
             f"Âncoras verificadas: **{report['source_audit']['passed']}/{report['source_audit']['total']}**.",
             "A tabela de origem tem 128 bytes; o commit original transfere 120 bytes (30 registros). Os oito bytes finais não são enviados.", "",
             "## Arquivos BN19", "",
             "- `src/core/bn_sprite_manager.h` — estruturas e ABI do gerenciador.",
             "- `src/core/bn_sprite_manager.c` — importação, visibilidade, alocação de canais e lista Blitter.",
             "- `src/aga/bn_sprite_aga.s` — escrita dos oito ponteiros de sprite AGA em registradores custom.",
             "- `tools/sprite_manager_bn19.py` — modelo Python e auditoria do fonte.",
             "- `reports/sprite_manager_bn19.json` — resultados estruturados.",
             "- `tests/test_sprite_manager_bn19.py` — testes do modelo.", "",
             "## Validação e limites", "",
             "- Testes Python validam importação, scroll, alocação, formato 2bpp e campos POS/CTL.",
             "- `gcc -fsyntax-only` valida apenas a sintaxe C no host, não a ABI do compilador Amiga.",
             "- O Assembly 68020 não foi montado com VASM.",
             "- Não houve execução no WinUAE nem teste em hardware real.",
             "- Não há ainda Copper list, DMA enable/disable, Blitter compositor ou assets gráficos convertidos."]
    return "\n".join(lines) + "\n"


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument('--source', type=Path, default=Path('reference/break_prg.asm'))
    p.add_argument('--json', type=Path, default=Path('reports/sprite_manager_bn19.json'))
    p.add_argument('--summary', type=Path, default=Path('reports/sprite_manager_bn19_summary.md'))
    a = p.parse_args()
    report = {"stage": "BN19", "method": "source-anchored audit plus deterministic Python reference model",
              "hardware_target": {"cpu": "Motorola 68020", "cpu_mhz": 14, "chipset": "AGA",
                                  "chip_ram_mb": 2, "fast_ram_mb_optional": 4,
                                  "ocs_ecs_compatibility": False},
              "source_audit": audit_source(a.source.read_text(encoding='latin1')),
              "allocation_policy": {"channels": 8, "order": "ascending logical slot", "fallback": "ordered Blitter candidates",
                                    "unused_channel_pointer": "valid blank sprite in Chip RAM"},
              "sprite_format": {"width": 16, "height": 16, "source_bpp": 2,
                                "bytes": SPRITE_DATA_BYTES, "row_words": 2,
                                "terminator_words": 2}}
    a.json.parent.mkdir(parents=True, exist_ok=True)
    a.summary.parent.mkdir(parents=True, exist_ok=True)
    a.json.write_text(json.dumps(report, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    a.summary.write_text(render_summary(report), encoding='utf-8')
    print(f"BN19: {report['source_audit']['passed']}/{report['source_audit']['total']} source checks")
    if report['source_audit']['passed'] != report['source_audit']['total']:
        raise SystemExit(1)

if __name__ == '__main__':
    main()
