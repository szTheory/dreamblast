# v0.8 upstream game plan: Bounded ELF32 Loader (Phases 25+)

**Date:** 2026-12-09. Synthesis of four specialist reports plus an adversarial pass. Read before discussing or
planning any v0.8 phase. Nothing here replaces discuss-phase; "Confirm" items are decisions it must still take.
Labels: [OBS] read from a source, [INF] inferred/recommended, [UNK] unknown.
Reports: [semantics](V08-ELF-SEMANTICS.md), [security](V08-ELF-SECURITY.md), [API placement](V08-ELF-API-PLACEMENT.md),
[verification/rights/delivery](V08-ELF-VERIFICATION.md). The adversarial pass checked every claim against the repo;
where the reports disagreed, this plan states the surviving position and why.

## Selection

Owner-selected 2026-12-06 from the rolling roadmap: the loader is the next dependency toward KOS and outside
programs, needs no open owner decision, and turns the project's first untrusted container into a bounded,
negative-tested trust boundary. Phases continue at 25.

## Convergence (all reports agree)

- Parse program headers only; never read section headers (dcload's section loader is the counter-example).
- Accept only ELF32, little-endian, `ET_EXEC`, `EM_SH`, `PT_LOAD`, P1 addresses; refuse everything else with a
  stable, attributable reason.
- Flatten to one contiguous image from `min(p_vaddr)` to `max(p_vaddr + p_memsz)`, zero-filling gaps and
  `memsz > filesz` tails; `db_load` remains the single mutation site and re-validates.
- Every check in `uint64_t`, written as differences against a proven-nonnegative remainder, never as sums.
- Plan before writing: a refusal leaves the caller's output buffer and the machine untouched.
- The loader is new emulator code and must carry its own visible bound; it must not read as Core savings.
- No downloaded or third-party binary is committed; fixtures are project-original or generated at test time.
- This is a bounded-parser claim, never a KOS, BIOS, disc, retail or hardware-accuracy claim.

## Resolved contradictions (adversarial pass)

| Conflict | Surviving position |
|---|---|
| Core `db_load_elf` (security) vs separate `loader/dreamblast-elf` module (placement, verification) | **Module.** Pure, allocation-free, fuzzable without a machine; own reason enum; Core header frozen unless a profile id is added. Security's plan-then-commit rule moves inside the module. |
| Plan holds the flattened span on the stack (security) vs caller-owned output (placement) | **Caller-owned `out` buffer with `out_capacity`**, checked before any write. The plan struct stays small (<1 KiB). A refusal leaves `out` untouched. |
| Keep 64 KiB `image_max` (placement, verification) vs raise to 128 KiB for `.bss` (semantics) | **128 KiB ELF profile** (`0x8C010000–0x8C030000`), retained image sized from the profile. `compiled.ld` already puts `.bss` at `0x8C020000`; 64 KiB refuses every guest with non-empty static data. |
| Exact `e_flags` pin vs machine class | **Machine class.** The pinned toolchain emits `0xc` (`-m4-single-only`) and `0x11` (`-m4-nofpu`), never `EF_SH4` (9). Accept `(e_flags & 0x1f) ∈ {9, 0xc, 0x10, 0x11, 0x12}`, refuse PIC/FDPIC, record the value. |
| Rewire `outside_program.py` to ELF (placement) vs keep objcopy (verification) | **Keep objcopy for the outside serial example in v0.8.** Rewiring changes admitted evidence and re-qualifies its consumers for no milestone requirement. Record the divergence in the disposition table. |
| Reuse the program profile (placement) vs new profile id (semantics) | **New profile id**, justified by FPSCR (not by an alleged FPU refusal — the program profile does decode the float rows). Adding a public profile id makes `DB_API_REVISION` 8. |
| `0xA0...` called an uncached RAM alias (security) | **Correction:** `0xA0...` is the BIOS alias; RAM's uncached alias is `0xAC...`. Accept only P1 `0x8C...` as a load address; `0xAC...` stays a run address through `alias_view`; refuse physical, P4 and BIOS. |
| "Every truncation prefix must refuse" (security) | **Split the sweep.** Refusal prefixes cut the ELF header, the program-header table or a `PT_LOAD`'s file bytes; prefixes that only cut trailing section headers/padding must still load. |
| "Sum of `memsz` ≤ cap" (security) | **Span check:** compute `max_end - min_start` in `uint64_t` and compare to the cap before any zero-fill. Two 1-byte segments 16 MiB apart have sum 2 and span 16 MiB. |

## Recommendations (one per decision)

| Decision | Recommendation | Basis |
|---|---|---|
| Code home and bound | `loader/dreamblast_elf.{h,c}`, installed as `dreamblast::elf`; `tests/test_loader_bound.py` stop 350, warn 315; no-overlap, no-smuggling, no-dodge and no-stale-record controls | Placement, verification |
| API shape | `dbelf_flatten(elf, len, limits, out, out_capacity, info)` + `dbelf_reason_name`; two-pass, write only after full acceptance; `info.reason` and `info.reason_file_offset` set on every call | Placement, security (buffer conflict resolved) |
| Reason enum | One stable name per refusal, extended for header fields (`BAD_VERSION`, `BAD_EHSIZE`, `BAD_PHENTSIZE`), flags (`UNSUPPORTED_FLAGS`), oversize input (`TOO_LARGE`) and span (`SPAN_TOO_LARGE`); row counts derived from the enum, never hand-pinned | Security, adversarial finding 4/5 |
| Address model | `p_vaddr == p_paddr`, even, inside P1; refuse P2, physical, P4 and BIOS; reserve `[0x8C000000, 0x8C004000)` and refuse overlapping segments | Semantics |
| Segment rules | Check overlap on `[vaddr, vaddr+memsz)` including BSS tails; adjacency passes; ignore zero-`memsz` segments unless sole `PT_LOAD`; `p_align` power-of-two check only, no padding; even starts and entry; odd `filesz` accepted with one pad byte | Semantics, security |
| Entry rule | Even, inside a `PT_LOAD` with `PF_X` and `p_filesz > 0`, inside file bytes not BSS | Security, semantics |
| Boot state | New profile `dreamcast-direct-load-elf`: SR `0x400000F0`, VBR 0, FPSCR `0x00040000` (RN, DN=1), SP `0x8CFFFFFC`, GPRs 0, PR `DB_PROGRAM_EXIT`; API revision 8 | Semantics, adversarial finding 9/11 |
| Stub ledger | A real file (`tests/fixtures/sh4/elf_stub_literals.json`) with a provenance check; document current behaviour only — syscall slots are already zero because RAM is zeroed on load/reset; CCR read-back and reserved-region policy are separate decisions | PROJECT.md, adversarial finding 13/23 |
| Fixtures | Synthesize the valid ELF in-suite from project-original bytes; mutate at test time; the one toolchain ELF stays in ignored scratch for the consumer lane; commit no `.elf`/`.bin` | Verification |
| Suites | Five: `elf_loader_state`, `elf_loader_provenance`, `elf_loader_bound`, `elf_mutation_lane` (all portable), `elf_consumer_contract` (local); inventory 78 = 56 + 22 | Verification, adversarial finding 12/20/21 |
| Mutants | About 14, each named for the reason it must stop producing; the mutation lane compiles `loader/*.c` plus a small harness, not the Core | Security, verification |
| Budget | Measure the addition at `p25-gate`; keep 180 s if it fits the ~3 s headroom, otherwise present the cost to the owner. Never widen after a timeout | Verification, adversarial finding 24 |
| Linux lane | Keep `CORE_LIMIT = 3150` (the warning threshold); v0.8's Core additions stay below it; classify a translated timeout as a deferred platform difference | Adversarial finding 12 |
| Debt | Fix P18-WR-04's stale copy only if the bound moves (it does not); fix the public-text corrections before FINAL REF; defer WR-08, WR-09, P19-IN-04, alias/`read_bus`, the Linux translated bound | Verification |
| Phase shape | 25 parser + flatten + bound + state/mutation lanes; 26 ELF profile + boot state + stub ledger + consumer lane; 27 breadth, debt triage, public text, exact-artifact closeout | All four, merged |

## Adversarial pass (main risks and stop rules)

- **Metric game:** `loader/` is outside `tracked_core_lines()`. Record Core and loader totals side by side; never
  raise the loader stop in the same commit that moves code out of Core.
- **Weak entry rule:** `db_load` only checks the entry inside the span. The loader must enforce the stricter rule or
  a guest executes zeros.
- **Span arithmetic:** cap by span, not by sum of `memsz`; test two far-apart small segments.
- **Truncation sweep:** a prefix that cuts only trailing section headers is valid; encode refusal and positive sets
  separately.
- **Count drift:** derive refusal rows, sweeps and mutants from the enum/table mechanically; a hand-pinned total that
  disagrees with the enumeration is a defect, not a count.
- **FPSCR:** compiled `-m4-single-only` code never writes FPSCR; RZ silently changes every float computation. The
  ELF profile declares RN and documents the deviation from the SH-4 reset value.
- **Sanitizer budget:** the portable tests stage sat at 176.8 s of 180 s. Measure; do not pre-authorize 240 s.
- **Rights:** a committed ELF reopens `redistribution: not-authorized-pending-owner-decision`. Synthesize instead.
- **Scope creep:** CCR read-back, syscall-slot writes and reserved-region behaviour are Core/device changes; the
  ledger documents current behaviour unless the owner separately approves a change.
- Stop rule: if a positive fixture cannot load the project's own standard linker output with non-empty `.bss`, the
  span-cap decision is wrong; stop and re-decide rather than weakening the fixture.
- Not qualified: general ELF (ET_DYN, PT_INTERP/PT_DYNAMIC, sections/symbols), images over the profile cap, non-SH or
  big-endian ELF, KOS/Newlib runtimes, BIOS/disc/GD-ROM boot, retail software, native arm64 Linux, hosted CI,
  signing and LaunchServices delivery.

## Owner decisions (settled 2026-12-09)

1. **Placement and budget:** separate `dreamblast-elf` module with its own 350-line bound; Core and loader totals
   recorded side by side, never as a saving.
2. **Span cap and `.bss` scope:** raise the ELF profile to 128 KiB (`0x8C010000–0x8C030000`) with a profile-sized
   retained image, so non-empty `.bss` in the standard layout loads.
3. **Boot state and API revision:** new profile id with FPSCR `0x00040000` (round-to-nearest) and API revision 8.
4. **Stub-ledger scope:** ledger file plus provenance check documenting current behaviour only; CCR read-back and
   syscall-slot changes are deferred to a separate device-behaviour milestone.

## Decisions discuss-phase must still confirm

1. Refusal reason set and names; counts derived mechanically from the final enum.
2. `e_flags` acceptance set and whether the observed value is recorded in the provenance suite.
3. Exact `image_max` value and retained-image sizing for the ELF profile.
4. Whether the consumer lane runs installed and relocated consumers plus two malformed rows, macOS-only.
5. Sweep shapes: truncation refusal/positive split, header-byte and phdr-byte sweeps.
6. Mutation count and which reason each mutant must stop producing.
7. Whether the loader suites join the Linux portable run (recommend yes for the four portable suites).
8. The public-text corrections: `docs/compiled-guest.md`'s "never passed to a general guest ELF loader" sentence,
   the suite-inventory sentence, stale counts, and the README intro.
9. Exact-artifact record contents: FINAL REF, identity pair, Core and loader freeze commits, inventory/rows/sweeps/
   mutants, per-configuration `check.json` and JUnit hashes, stage seconds, timeout bound, Linux record.
10. Whether the stub ledger is enforced by `elf_loader_provenance` or a separate check (recommend the former, one
    ledger pin).
