# Roadmap: Dreamblast

Dreamblast grows toward accurate, useful, performant Dreamcast software play
through one deterministic portable-C machine and a clear native API.

## Milestones

- ✅ **v0.1 Diagnostic Foundation** — Phases 1–4, shipped 2026-11-09. [Archive](milestones/v0.1-ROADMAP.md).
- ✅ **v0.2 Interactive Scene** — Phases 5–8, shipped 2026-11-10. [Archive](milestones/v0.2-ROADMAP.md).
- ✅ **v0.3 Compiled Homebrew** — Phases 9–11, shipped 2026-11-10. [Archive](milestones/v0.3-ROADMAP.md).
- ✅ **v0.4 Timed Interrupts** — Phases 12–14, shipped 2026-11-25. [Archive](milestones/v0.4-ROADMAP.md).
- ✅ **v0.5 Outside Programs and Integer Breadth** — Phases 15–18, shipped 2026-12-04. [Archive](milestones/v0.5-ROADMAP.md).
- ✅ **v0.6 Single-Precision Float** — Phases 19–21, shipped 2026-12-05. [Archive](milestones/v0.6-ROADMAP.md).
- ✅ **v0.7 Holly Interrupts and Progressive Vblank** — Phases 22–24, shipped 2026-12-05. [Archive](milestones/v0.7-ROADMAP.md).
- ✅ **v0.8 Bounded ELF32 Loader** — Phases 25–27, shipped 2026-12-10; FINAL REF `459cc5a`. [Archive](milestones/v0.8-ROADMAP.md).
- ✅ **v0.9 Visible Result — PVR Test Card** — Phases 28–29, shipped 2026-12-10; FINAL REF `25e9f4a`, local tag `v0.9`. [Archive](milestones/v0.9-ROADMAP.md).
- 🚧 **Next milestone** — not selected. Owner direction 2026-12-10: a Deck-runnable Linux player and the retail boot path (disc containers, BIOS/boot, GD-ROM syscalls, PVR/TA rendering, KOS runtime). A PVR/rendering milestone remains the named candidate; the boot path is the prerequisite for retail games.

## Phases

<details open>
<summary>✅ v0.9 Visible Result — PVR Test Card (Phases 28–29) — SHIPPED 2026-12-10</summary>

- [x] **Phase 28: Visible Result: Native Scene Host and PVR Test Card** — 5/5 plans; the existing scene host journey, the original 142-word eight-bar test card, the frozen-spec oracle, the portable contract with named negatives, and the strict-descriptor `dreamblast-testcard-host`; no Core change. Completed 2026-12-10.
- [x] **Phase 29: Claim Table, Debt and Exact-Artifact Closeout** — 3/3 plans; the claim table, the 80 = 58 + 22 inventory, debt triage, the owner-authorized 240 s sanitizer bound, the four qualification lanes at FINAL REF and the local tag. Completed 2026-12-10.

Archive: [roadmap](milestones/v0.9-ROADMAP.md), [requirements](milestones/v0.9-REQUIREMENTS.md), [audit](milestones/v0.9-MILESTONE-AUDIT.md). Core 3,047/3,500; loader 333/350; API revision 8; inventory 80 = 58 + 22; sanitizer tests-stage bound 240 s (measured 198.172 s).

</details>

<details>
<summary>✅ v0.8 Bounded ELF32 Loader (Phases 25–27) — SHIPPED 2026-12-10</summary>

- [x] Phase 25: Bounded ELF32 Parser and Flatten — 5/5 plans.
- [x] Phase 26: ELF Boot Profile, Stub Ledger and Consumer Lane — 5/5 plans.
- [x] Phase 27: Breadth, Debt and Exact-Artifact Closeout — 4/4 plans.

Archive: [roadmap](milestones/v0.8-ROADMAP.md), [requirements](milestones/v0.8-REQUIREMENTS.md), [audit](milestones/v0.8-MILESTONE-AUDIT.md). Core 3,047 lines (stop 3,500); loader 333 (stop 350); API revision 8; FINAL REF `459cc5a`.

</details>

<details>
<summary>✅ v0.3–v0.7 — SHIPPED</summary>

- [x] v0.3 Compiled Homebrew (Phases 9–11) — [archive](milestones/v0.3-ROADMAP.md).
- [x] v0.4 Timed Interrupts (Phases 12–14) — [archive](milestones/v0.4-ROADMAP.md).
- [x] v0.5 Outside Programs and Integer Breadth (Phases 15–18) — [archive](milestones/v0.5-ROADMAP.md).
- [x] v0.6 Single-Precision Float (Phases 19–21) — [archive](milestones/v0.6-ROADMAP.md).
- [x] v0.7 Holly Interrupts and Progressive Vblank (Phases 22–24) — [archive](milestones/v0.7-ROADMAP.md).

</details>

## Next Milestone Direction

The owner selected on 2026-12-10: ship a Deck-runnable Linux x86_64 player build as soon as it can be
packaged, with a checksum, the current boot scope, and either a libretro `.so` + `.info` or a
standalone ES-DE command; then build the retail boot path (disc containers, BIOS/boot, GD-ROM syscalls,
PVR/TA rendering, KOS runtime) so retail games can boot. Release at every milestone end.

The current boot scope is direct-load only: no BIOS, disc, GD-ROM, KOS, PVR/TA rendering or scan-out.
A direct-load test player can ship now; it will not boot retail games.

## Progress

| Milestone | Phases | Plans | Status | Completed |
|-----------|--------|-------|--------|-----------|
| v0.9 Visible Result — PVR Test Card | 2/2 | 8/8 | Complete | 2026-12-10 |
| v0.8 Bounded ELF32 Loader | 3/3 | 14/14 | Complete | 2026-12-10 |
