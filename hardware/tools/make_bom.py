#!/usr/bin/env python3
"""Generate hardware/<transmitter|receiver>/BOM.md from the KiCad root schematic via kicad-cli.

Usage: make_bom.py [transmitter|receiver|shopping ...]   (no argument builds all three)
"shopping" writes hardware/BOM-shopping.md: both boards merged, total quantity per part.
"""
import csv, os, re, subprocess, sys, tempfile
from datetime import date

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TARGETS = ("transmitter", "receiver")

# ---- Classification rules (edit here). First matching rule wins. ----
# (section, reference-prefix regex or None, keyword regex on Value+Description or None)
# If both are given, both must match; otherwise the one given must match.
RULES = [
    ("Modules", r"U\d", r"module|black ?pill|charger board|battery board|TP4056|IP2312|tft"),
    ("MCU", r"U\d", r"\bSTM32|ATmega|ESP32|RP2040"),
    ("ICs", r"U\d", None),
    ("Resistors", r"R\d", None),
    ("Capacitors", r"C\d", None),
    ("Inductors and ferrites", r"(L|FB)\d", None),
    ("Diodes and transistors", r"[DQ]\d", None),
    ("Connectors", r"[JP]\d", None),
    ("Switches", r"(SW|S)\d", None),
    ("Buzzer/audio", r"(LS|BZ)\d", None),
]
MISC = "Miscellaneous"
ORDER = [r[0] for r in RULES] + [MISC]
SKIP_REF = re.compile(r"^#|PWR_FLAG")

def classify(ref, text):
    for sec, pre, kw in RULES:
        if pre and not re.match(pre, ref):
            continue
        if kw and not re.search(kw, text, re.I):
            continue
        return sec
    return MISC

SI = {"p": 1e-12, "n": 1e-9, "u": 1e-6, "µ": 1e-6, "m": 1e-3, "R": 1, "r": 1,
      "k": 1e3, "K": 1e3, "M": 1e6, "G": 1e9}

def magnitude(v):
    m = re.match(r"^\s*(\d+(?:\.\d+)?)\s*([pnuµmRrkKMG]?)(\d*)", v)
    if not m:
        return None
    num, suf, frac = m.groups()
    val = float(num + ("." + frac if suf and frac else ""))
    return val * SI.get(suf, 1)

def natkey(s):
    return [int(t) if t.isdigit() else t.lower() for t in re.split(r"(\d+)", s)]

def ref_key(r):
    m = re.match(r"([A-Za-z]+)(\d+)", r)
    return (m.group(1), int(m.group(2))) if m else (r, 0)

def compress(refs):
    refs = sorted(refs, key=ref_key)
    out, i = [], 0
    while i < len(refs):
        j = i
        while (j + 1 < len(refs) and ref_key(refs[j + 1])[0] == ref_key(refs[i])[0]
               and ref_key(refs[j + 1])[1] == ref_key(refs[j])[1] + 1):
            j += 1
        out.append(refs[i] if j == i else
                   f"{refs[i]}, {refs[j]}" if j == i + 1 else f"{refs[i]}-{refs[j]}")
        i = j + 1
    return ", ".join(out)

def esc(s):
    return (s.strip() or "-").replace("|", "\\|").replace("\n", " ")

def sortkey(item):
    val, _, _, refs = item
    mag = magnitude(val) if refs[0][0] in "RC" else None
    return (0, mag, natkey(val)) if mag is not None else (1, 0, natkey(val))
def build(name, write=True):
    HW = os.path.join(ROOT, name)
    SCH = os.path.join(HW, name + ".kicad_sch")
    OUT = os.path.join(HW, "BOM.md")
    with tempfile.TemporaryDirectory() as td:
        tmp = os.path.join(td, "bom.csv")
        cmd = ["kicad-cli", "sch", "export", "bom", SCH, "-o", tmp,
               "--fields", "Reference,Value,Footprint,Description,${DNP}",
               "--labels", "Reference,Value,Footprint,Description,DNP",
               "--group-by", ""]
        try:
            r = subprocess.run(cmd, capture_output=True, text=True)
        except FileNotFoundError:
            sys.exit("make_bom: kicad-cli not found")
        if r.returncode != 0 or not os.path.exists(tmp):
            sys.exit(f"make_bom: kicad-cli failed ({r.returncode}): {r.stderr or r.stdout}")
        with open(tmp, newline="", encoding="utf-8") as f:
            rows = list(csv.DictReader(f))

    groups = {}
    for row in rows:
        ref = row["Reference"].strip()
        if not ref or SKIP_REF.search(ref):
            continue
        sec = classify(ref, row["Value"] + " " + row["Description"])
        key = (sec, row["Value"], row["Footprint"], row["Description"], row["DNP"])
        groups.setdefault(key, []).append(ref)

    sections = {}
    for (sec, val, fp, desc, dnp), refs in groups.items():
        sections.setdefault(sec, []).append((val, desc + (" (DNP)" if dnp else ""), fp, refs))

    if not write:
        return sections

    lines = [f"# Bill of Materials ({name})", "",
             f"- Generated: {date.today().isoformat()}",
             f"- Source: `hardware/{name}/{name}.kicad_sch` (all sheets)",
             f"- Regenerate: `python3 hardware/tools/make_bom.py {name}`", "",
             "## Summary", "", "| Section | Lines | Parts |", "|---|---|---|"]
    tl = tp = 0
    for sec in ORDER:
        if sec in sections:
            n = sum(len(i[3]) for i in sections[sec])
            lines.append(f"| {sec} | {len(sections[sec])} | {n} |")
            tl += len(sections[sec]); tp += n
    lines.append(f"| **Total** | **{tl}** | **{tp}** |")
    summary = ", ".join(f"{s} {sum(len(i[3]) for i in sections[s])}" for s in ORDER if s in sections)
    for sec in ORDER:
        if sec not in sections:
            continue
        lines += ["", f"## {sec}", "", "| Qty | Value | Description | References | Footprint |",
                  "|---|---|---|---|---|"]
        for val, desc, fp, refs in sorted(sections[sec], key=sortkey):
            lines.append(f"| {len(refs)} | {esc(val)} | {esc(desc)} | {compress(refs)} | {esc(fp)} |")
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"{name}/BOM.md written: {tl} lines, {tp} parts ({summary})")

BOARD = {"transmitter": "TX", "receiver": "RX"}
PASSIVES = {"Resistors", "Capacitors", "Inductors and ferrites"}
GENERIC = {"Resistor", "Capacitor", "Unpolarized capacitor", "Polarized capacitor",
           "Inductor", "Ferrite bead"}
def shopping():
    """Merge both boards into one list of total quantities (DNP parts are not bought).

    Passives merge on value alone (notes in brackets and descriptions are folded into a
    Notes column). Connectors merge on description, so Servo 1-8 become one line.
    """
    merged = {}
    for n in TARGETS:
        for sec, items in build(n, write=False).items():
            for val, desc, fp, refs in items:
                if desc.endswith(" (DNP)"):
                    continue
                nval = re.sub(r"\s*\(.*?\)", "", val).strip() or val
                if sec in PASSIVES:
                    key = (nval, None)
                elif sec == "Connectors":
                    key = (None, desc)
                else:
                    key = (nval, desc)
                e = merged.setdefault(sec, {}).setdefault(key, {"refs": [], "vals": [], "descs": [], "by": {}})
                e["refs"].extend(refs)
                e["by"][n] = e["by"].get(n, 0) + len(refs)
                for lst, x in ((e["vals"], val), (e["descs"], desc)):
                    if x not in lst:
                        lst.append(x)
    lines = ["# Shopping list (transmitter + receiver)", "",
             f"- Generated: {date.today().isoformat()}",
             "- Source: both board schematics, one transmitter and one receiver",
             "- Regenerate: `python3 hardware/tools/make_bom.py shopping`",
             "- Board column: TX = transmitter only, RX = receiver only, both = used on both (per-board counts shown).",
             "- Parts marked DNP are left out. Buy spares on top of these quantities.",
             "TOTAL_PLACEHOLDER", ""]
    total = 0
    for sec in ORDER:
        if sec not in merged:
            continue
        rows = []
        for (nval, ndesc), e in merged[sec].items():
            if sec in PASSIVES:
                label = nval
                notes = "; ".join(d for d in e["descs"] if d not in GENERIC)
            elif sec == "Connectors":
                v = sorted(e["vals"], key=natkey)
                label = ", ".join(v) if len(v) <= 2 else f"{v[0]} ... {v[-1]} ({len(v)} labels)"
                notes = ndesc
            else:
                label, notes = nval, ndesc
            by = e["by"]
            used = "both: " + ", ".join(f"{BOARD[b]} {by[b]}" for b in TARGETS) if len(by) > 1 \
                else BOARD[next(iter(by))] + " only"
            rows.append((label, notes, len(e["refs"]), e["refs"], used))
        rows.sort(key=lambda r: sortkey((r[0], "", "", r[3])))
        lines += [f"## {sec}", "", "| Qty | Board | Value | Notes |", "|---|---|---|---|"]
        for label, notes, q, _, used in rows:
            lines.append(f"| {q} | {used} | {esc(label)} | {esc(notes)} |")
            total += q
        lines.append("")
    lines[lines.index("TOTAL_PLACEHOLDER")] = f"- Total parts: {total}"
    with open(os.path.join(ROOT, "BOM-shopping.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines).rstrip("\n") + "\n")
    print(f"BOM-shopping.md written: {total} parts")
def main():
    names = sys.argv[1:] or list(TARGETS) + ["shopping"]
    for n in names:
        if n not in TARGETS + ("shopping",):
            sys.exit(f"make_bom: unknown target {n!r}, use one of {', '.join(TARGETS)}, shopping")
    for n in names:
        shopping() if n == "shopping" else build(n)
if __name__ == "__main__":
    main()
