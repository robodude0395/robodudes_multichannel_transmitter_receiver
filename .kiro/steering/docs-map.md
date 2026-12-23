---
inclusion: always
---
# Docs map

All under `docs/` unless noted. Start with `HANDOVER.md`, then `design-roadmap.md`.
- `HANDOVER.md`: session handover, decisions by round, still-open items. Partly stale on phases and power (see conflicts).
- `design-brief.md`: user's original notes. Never modify.
- `design.md`: v5 index, goals, practices, architecture, decisions at a glance.
- `design-roadmap.md`: authoritative for phases, exit criteria, emulator, testing, risks, verification status.
- `design-hardware.md`: authoritative for pin map, ports, power, battery, receiver hardware, firmware runtime.
- `design-radio-link.md`: link settings, profiles, binding, failsafe, hopping, startup, receiver calibration.
- `design-ui-profiles.md`: pipeline, inputs, screens, palette, button map, profiles and storage.
- `appendix-byte-level.md`: packet layouts, EEPROM, structs, flash sectors, reset flags.
- `design-future-features.md`: dropped and deferred features.
- `open-questions.md`: OQ-01..OQ-46 with `Decision:` lines. `open-questions-answers.md`: user's answers verbatim.
- `.review/`: gitignored review output, not authoritative.
- `../hardware/BUILD-REPORT.md`, `BOM-shopping.md`: schematic build notes and shopping list.

## Conflict rules
- Newest decision wins: later OQ rounds (round 5, OQ-46) supersede earlier text.
- Topic file beats HANDOVER.md; `design-roadmap.md` wins on phases; `design-hardware.md` wins on pins.
- Working tree docs are newer than the last commit (2026-11-23); they are uncommitted. Flag conflicts to the user, do not silently pick.

## Rules
- Record new decisions in the docs, not only in chat: pins and power in `design-hardware.md`, phases in `design-roadmap.md`, a decision with alternatives in `open-questions.md` (user's words in `open-questions-answers.md`), dropped features in `design-future-features.md`.
- Mark unchecked facts `[verify]` and checked ones `[checked]` as the docs do.
- Update `.kiro/steering/roadmap.md` Current status when the phase changes.
