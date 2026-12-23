---
inclusion: fileMatch
fileMatchPattern: '**/*.kicad_{sch,sym,pcb,pro}'
---
# KiCad editing workflow (hardware/)

## Before editing
- Back up every file you will touch (copy to `.agents/tasks/<task>/backup/<timestamp>/`, as earlier tasks did).
- Export a baseline netlist and ERC from `hardware/transmitter`:
  - `kicad-cli sch export netlist -o /tmp/base.net transmitter.kicad_sch`
  - `kicad-cli sch erc -o /tmp/erc_base.rpt transmitter.kicad_sch`
- Edit programmatically or with great care; no blind hand edits of s-expressions.

## After editing
- Export the netlist again and prove connectivity is unchanged unless the change is intentional: `python3 .agents/tasks/blackpill-layout/compare_nets_strict.py base.net new.net` (same nets, same ref.pin members).
- Run `kicad-cli sch erc` and compare with the baseline. This machine lacks the KiCad stdlib symbol tables, so `lib_symbol_issues` warnings are expected (baseline 149; 150 reported on 2026-12-11 with the working tree).
- Render to SVG (`kicad-cli sch export svg`) and inspect the result.
- Cosmetic edits must not change symbol pin numbers, names or types.
- Generated outputs (`images/`, `*-schematic.pdf`, `erc.rpt`, BOM.md) are stale unless regenerated. `erc*.rpt` is gitignored.

## Layout conventions
- U1 (Black Pill) lives in `hardware/transmitter/mcu.kicad_sch`; symbol `BlackPill_STM32F411` in `hardware/transmitter/transmitter_custom.kicad_sym`.
- The symbol shows pins in the physical silkscreen order of the Black Pill: left pins 1-20 (header P2), right pins 21-40 (5V at top, VBAT at bottom), SWD 41-44.
- The lib symbol cache inside `mcu.kicad_sch` must match the library symbol.
- Sheets: transmitter (root), mcu, radio, power, inputs, peripherals. Receiver is a single sheet in `hardware/receiver/`.
- Pin map source of truth is `docs/design-hardware.md` section 2; update docs in the same change if a pin moves.

## Reusable helpers (`.agents/tasks/`)
- `blackpill-layout/compare_nets_strict.py`: strict netlist compare.
- `blackpill-layout/relayout_lib.py`, `relayout_sch.py`: symbol and sheet re-layout (specific to the Black Pill relayout; adapt, do not rerun blindly).
- `run/compare_nets.py`, `run3/compare_nets.py`, `run/export_all.sh`: earlier compare and export tools.
- Backups: `power-simplification/backup/`, `xl63000-ip2312/backup/`, `blackpill-layout/backup/`.
- `hardware/tools/make_bom.py` generates BOM files.

## Known inconsistencies
- `hardware/BUILD-REPORT.md` and BOM text predate some doc updates; the working-tree docs are newer than the last commit (2026-11-23). Prefer `docs/design-hardware.md`.
