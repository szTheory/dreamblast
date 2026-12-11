# Cross-project emulator lessons

Mechanisms mined on 2026-12-10 from read-only surveys of sibling emulator projects
(NES, Atari 2600/7800/Jaguar/Lynx, Game Boy, Genesis, Master System, PlayStation, Saturn,
PC Engine, GameCube-model, Intellivision, SNES, plus a shared core-interface library and
a recompilation project). Each lesson is a hypothesis for Dreamblast until its mechanism
is shown to apply here — transfer mechanisms, not constants, and never assume another
console shares a Dreamcast timing behaviour. Sibling repository names and paths are
deliberately omitted per the owner's provenance rule.

Tags: `[S]` source fact · `[O]` project observation · `[I]` inference/recommendation ·
`[U]` unknown · `[D]` owner decision.

---

## 1. Time and scheduling

**One integer master timeline from reset; host clocks never enter the core.**
`[S]` Sibling cores use a `uint64_t` master tick with per-profile CPU-cycle ratios,
`run(target_tick)` returning `now_tick`, `overshoot_ticks` and a stop reason, frame index
and event cursor as machine state (never tick modulo), and Hz conversion only in the host
adapter. `[I]` Dreamblast has SH-4, ARM7/AICA, PowerVR2, Holly and GD-ROM domains; publish
one named time policy. `[U]` Whether per-color-clock granularity is affordable at ~200 MHz
— the transfer is the seam discipline, not the dot loop.

**Model ticks are not hardware cycles; name the mapping.** `[S]` Sibling projects publish
a synthetic tick policy and mark unsourced rules as project-defined. `[I]` Do not let a
passing suite promote a policy to a hardware fact.

**One scheduler owns the bus; coprocessors are posted requests; fixed same-tick order.**
`[S]` A sibling SNES harness defines an instruction-atomic quantum, sync rows, a monotone
hold fixpoint and split-advance equivalence; a sibling Saturn core fixes per-tick order and
demands stable per-source order; a sibling Lynx core has one scheduler arbitrating
video/refresh/CPU with a posted CPU request. `[I]` Define the Dreamcast same-tick order once
(input/Maple → SH-4 → Holly/PVR DMA → ARM7/AICA → GD-ROM → tick) and test ties before
adding devices.

**Bus/DMA transactions are timed and atomic, with resumable pending work.** `[S]` A
sibling Genesis core advances clocks before sampling/committing and keeps a second-word
fault's first word; it states that integrating a waiting device requires resumable pending
bus operations. `[I]` Dreamcast DMA, store queues, PVR and GD-ROM all mutate ownership
mid-instruction.

---

## 2. CPU and FPU accuracy

**Finish the CPU against exhaustive public vectors before booting content.** `[S]` A
sibling PlayStation core completed its CPU against public single-step vectors before any
executable, committed a per-opcode sample per PR and the full set nightly at a pin, and
found 223 of 256 failing opcodes were one addressing-mode cluster. A sibling Game Boy core
records that a matrix visiting every encoding but asserting only PC/cost/flags was scored
incomplete; the fix asserts register, flag, branch, address and bus effects per legal
opcode, with illegal encodings as separate cases. `[I]` SH-4 delay slots, exceptions, FPU
and store queues are where "right PC, wrong side effect" hides; class-label the vectors.

**An oracle derived from another emulator is correlated evidence, not truth.** `[S]` A
sibling Genesis core labels public vectors "oracle agreement, not hardware evidence" and
mutates one expected register to require the specific mismatch; an evidence-bound sibling
states "agreement between two parts of this project is not independent evidence."

---

## 3. Memory, bus and aliases

**Exact half-open windows and aliases; a faulting access commits nothing.** `[S]` A
sibling Saturn core defines canonical and cache-through aliases, per-width alignment, and
refusals that leave the destination unchanged, distinguishing "unreadable address" from
"successful read, refused write." `[S]` A sibling GameCube-model core shipped without a
physical RAM alias because no real guest had run. `[I]` Preflight budgets with subtraction
before mutation.

---

## 4. Video and audio output

**Emit raw guest-time streams; presentation is host policy; hash native output.** `[S]`
Sibling NES/2600/SNES cores emit palette-index video and mono PCM with separate streams and
hashes; a sibling PlayStation core hashes raw native VRAM and keeps host conversion
outside the hash. `[I]` PowerVR2 is tile/deferred: a completed-frame raw copy with
independent pixels is a defensible first boundary; tear-accurate scanout and per-pixel
priority need separate evidence.

**Anchor accuracy to real captured oracles at their first caller.** `[S]` A sibling
PlayStation core found synthetic GPU tests encoded stale CLUT and half-pixel assumptions;
pinned real captures contradicted them. `[S]` A sibling Saturn core uses atomic
composition, last-good retention and independent literal vectors. Footgun `[S]`: a "boots"
ledger row is not render evidence; a partial video path passed tests while the screen was
blank.

**Derive audio sample counts from the master clock with integer quotient/remainder.**
`[S]` A sibling Genesis core computes `N(T)=floor(T*rate/MASTER_HZ)` by quotient/remainder
and keeps PCM out of the execution digest with its own digest. `[S]` A sibling Game Boy
core's synthetic saturation test passed while a real-ROM probe found 3.04% clipping from a
mixer-scale error; digests had already frozen it. `[I]` AICA/ARM7 needs a real-content
probe and an independent mixer-scale check.

---

## 5. Disc, BIOS and media

**Parse disc images host-side, bounded; preserve TOC/pregap/subchannel meaning.** `[S]` A
sibling PlayStation core records that compressed metadata is not a trusted size, that
flattening to 2048-byte sectors loses audio tracks, pregap/index, raw headers and Q, and
that LibCrypt is controller behaviour; its parser uses explicit per-format subsets, 1 GiB
caps, checked arithmetic, typed open errors and failed opens that leave the active disc
unchanged. `[I]` GDI/CDI/CHD have the same hostile-size and sidecar problems.

**Model the CD controller's response queue and single-sector buffer exactly.** `[S]` In
the same sibling, INT1–INT5 are queued as distinct values, never ORed; at most one INT1
waits behind a queued interrupt; a spurious INT4 at the queue head blocked every later
response; a driver read a 12-byte header plus 2048-byte payload but never the ECC tail, and
the next sector replaced the buffer while the read cursor stayed put, causing an endless
re-seek. `[I]` GD-ROM has the same head-of-queue hazard and buffer/cursor pairing.

**Drive CD timing from integer CPU cycles and the image, never host time or randomness.**
`[S]` Fixed ACK/Init/INT1 costs, an integer Q16 seek model, no random component or wall
clock; host file latency never changes emulated time.

**BIOS boot is a versioned policy; a synthetic BIOS proves the loader, not retail boot.**
`[S]` A sibling Master System core documents that a self-authored BIOS-shaped image proves
the window and vector walk but "cannot show what Sega's BIOS leaves behind," and refuses
state saved under a different boot mode/BIOS. A sibling Lynx project records calling a shim
or direct-load run "boot evidence" as a critical anti-pattern. `[I]` Bind Dreamcast save
states to BIOS identity and list what fast-boot does not reproduce.

**Identity: hash first, then header, then heuristic; never infer from size.** `[S]` A
sibling Master System core ("a doubtful image never plays") and a sibling 2600 core ("the
core never infers a board from an image size"); a firmware scan once read a 262,656-byte
static library as firmware because it matched an exact size.

---

## 6. Save states and persistence

**Fixed-size versioned record, validate-before-apply, identity-bound, host/media excluded.**
`[S]` Sibling 2600/NES/SNES/PlayStation/PC Engine/Game Boy cores use a fixed-size
versioned record, whole-candidate validation before apply, identity binding
(profile/board/image/SHA), a strict error order, no raw struct dumps, and a refused load
that leaves the instance byte-for-byte. The decisive test: restore into another owner,
destroy the source, and include an omitted-pending-IRQ control. `[I]` A Dreamcast state
spans SH-4, PVR FIFO/tile state, ARM7, GD-ROM, BIOS and pending DMA; omitting in-flight
work is the default failure mode.

**Persistent media is its own state machine.** `[S]` A sibling PlayStation core defines a
stable port/socket filename table, atomic replacement via temp+rename, failed flush
preserving the previous file, and states that loading a save state does not roll back card
bytes. A shared-interface sibling keeps a core generation token distinct from a host
revision and gives the host checkpoint I/O, commit, reopen/verify and acknowledgment. `[I]`
VMU writes, save states and host save-file commits are three distinct events.

---

## 7. API and ABI

**Opaque, caller-owned, size-versioned C API with explicit postconditions and no ABI
promise.** `[S]` A shared-interface sibling uses an opaque instance, `struct_size` in every
struct, caller-owned spans, profile/capability queries, distinct statuses and allocator
hooks, with serialized calls and disjoint-span preconditions. A sibling Genesis core
returns a version error on exact-size mismatch, documents borrowed-pointer lifetimes, and
reads no host clock, environment, filesystem, network or device service. A sibling Master
System core versions the contract on four independent axes — API, ABI, behaviour, state
format. `[I]` Dreamblast's BIOS/GD-ROM work tempts file I/O into the core; keep it host-side.

**Additive and one-way: append enum values, preserve older profiles byte-for-byte.**
`[S]` A sibling Saturn core appends statuses without renumbering and preserves earlier
profiles; a sibling GameCube-model core keeps capability sums unchanged and proves each
route through installed and relocated consumers.

---

## 8. Verification and evidence

**Define proof as a tiered claim tied to an artifact; strength is the weakest dependency.**
`[S]` An evidence-bound sibling applies a weakest-field rule (any community-doc,
emulator-hint, inference or unknown-default dependency forces `provisional`) and a prose
tripwire requiring claim words to cite a claim ID. `[I]` "Dreamblast runs X" is a claim
about profile + media + build, not a property of the core.

**Freeze the oracle before the run; append deviations; never edit frozen records.** `[S]`
An evidence-bound sibling commits one sha256-pinned prediction per measurable field before
any variant runs, proves ancestry, and appends differences; a recompilation sibling authors
its anti-goalpost reference before the engine first runs. `[S]` A sibling GameCube-model
core pins its model commit as an ancestor of the first source commit. `[I]` Pre-register
frame/register hashes and first-divergence baselines for Dreamcast fidelity work.

**A test that cannot fail is worse than none; controls name the specific field.** `[S]` A
sibling Saturn retrospective demands a falsifying control; a sibling GameCube-model core
records that a test is evidence only once mutants have failed it and that a build error is
never a detection; a sibling Game Boy core requires negative controls to assert the
specific reason and a declared exclusion count so a shrinking denominator cannot print
pass; a sibling 2600 core's controls print the failing field. Footguns: a crash or timeout
counted as a control success; skipped/unsupported counted as passed; `python -O` stripping
assert-based verifiers.

**Fail-closed inventories and every validator wired into the canonical command.** `[S]` A
sibling Master System core fails configure when registered tests differ from an inventory
in either direction, requires each JUnit name exactly once and forbids skips, and
self-tests every gate; a sibling PlayStation core records that a CTest regex with
`--no-tests=error` does not prove each named test ran; a sibling PC Engine audit found a
deleted stage still printed PASS; a shared-interface sibling records a validator that
existed but was not in the canonical check and a 90 s outer timeout shorter than a 120 s
inner one.

**Test the observer and the evidence parser with deliberately false evidence.** `[S]` A
sibling Genesis core records a rehashed receipt accepting a sanitizer lane with sanitizers
off and a no-op command; a sibling SNES harness records that `retro_load_game` proves
attachment, not `retro_run`, and that a frontend process exit proves only that it exited.

**Verification freshness and churn cost more than emulation.** `[S]` A sibling Saturn
milestone audit records four phase digests stale after shared-file changes; a sibling Game
Boy project requires boundary checks to read point-in-time facts from the boundary commit
and keeps reusable checkers out of phase directories; a sibling NES retrospective records a
phase looping through 62 docs commits and 56 physical plans for 13 live ones. `[I]` Keep
evidence in-repo and proportional; refresh stale reports rather than treating them as
failures.

---

## 9. Build, CI and performance

**Measure the CI critical path; never re-run a near-timeout job to "fix" it.** `[S]` A
sibling Genesis CI review separates queue/setup/workload time and warns parallel durations
are not additive; a sibling Game Boy project records a docs PR needing seven attempts
(fixed with parallel shards, not retries), CRLF/text-mode byte drift, and a cancelled
duplicate run blocking branch protection. A sibling PlayStation project found performance
regressions only at milestone end (23.96% slowdown); measure per-PR. `[I]` A CMakeLists
edit, even a comment, forces the next lane run to rebuild.

---

## 10. Hardware model, region and profiles

**Make model/profile an explicit, CI-enforced property of every model-sensitive branch.**
`[S]` A sibling Game Boy project requires a model tag on every function, a code/table
bijection checked by CI, and `research:N` for unknowns that fails under release; duplicate
literals once would have mislabeled color runs as monochrome evidence. `[I]` Dreamcast has
NTSC/PAL, several BIOS revisions and SH-4 mask differences; silent defaulting is the footgun.

---

## 11. Licensing and rights

**Verify licenses from raw text and a build, not metadata; keep content rights separate.**
`[S]` A recompilation sibling records an SPDX badge reporting `NOASSERTION` for an upstream
whose raw license was non-commercial, and a "fully playable" claim refuted at build; it
separates persistable facts from never-persisted ROM-derived content. `[I]` A BIOS hash
proves identity, not rights; linking a core changes your license.

---

## 12. Recompilation route

**Start with a licensed interpreter behind an API and add symbol-bound hooks; keep
recompiled code separate.** `[S]` The same sibling vendors an MIT interpreter as a patchable
seed, hides it behind an engine API, adds `register_hook(symbol)` bound to named facts
rather than raw addresses, and keeps reimplemented code in its own tree. `[I]` Dreamblast
can ship an SH-4 interpreter/dynarec now and later replace hot subsystems via hooks.

---

## 13. What Dreamblast already does well

`[O]` Protect these because the siblings paid for them:

- Bounded untrusted-input loaders with one attributable refusal and an untouched
  destination (`loader/dreamblast_elf.c`, phase 25).
- Provenance pins (raw SHA-256 plus row counts) with negative controls
  (`tests/test_elf_loader_metadata.py`).
- Separate counted trees with hard line bounds (loader 314/350, Core 3047/3500).
- Installed and relocated consumer equality through a real build (`elf_consumer_contract`).
- Four mutation lanes with clean kills (elf 14/14, holly 45/45, serial 10/10, float 29/29).
- Serial, background-only canonical runs with per-stage cost recording.
- Explicit refusal vocabulary and a documented per-stub ledger.

## 14. The highest-leverage imports

`[I]` Adopt three mechanisms early: (1) a named integer master-timeline contract with
explicit overshoot; (2) four-axis versioning plus exact-inventory/negative-control gates;
(3) a small tiered-claim table with frozen, pre-registered oracles. Each is cheap now and
expensive to retrofit once PVR, AICA and GD-ROM state exist.

---

## Provenance

Inputs: six read-only surveys, 2026-12-10, of sibling emulator projects' `README`, `docs`,
planning decisions/retrospectives/audits and test layouts; no sibling suite was executed.
Confidence: medium. Constants from other consoles were deliberately not imported; only
mechanisms are recorded. Sibling repository names and paths are omitted per the owner's
provenance rule.
