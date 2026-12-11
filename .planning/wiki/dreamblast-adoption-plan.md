# Dreamblast adoption plan for cross-project lessons

Which lessons from [cross-project-lessons.md](cross-project-lessons.md) and the verified
[owner-cross-project-advice-2026-12-09.md](owner-cross-project-advice-2026-12-09.md) to
adopt now, next, or watch, mapped to Dreamblast milestones. Planning input, not a
requirement: promote an item through milestone scoping before it becomes one.

Tags: `[S]` source fact · `[O]` project observation · `[I]` inference/recommendation ·
`[U]` unknown · `[D]` owner decision.

---

## Adopt now — before or at the next milestone's scoping

1. **Show the owner what already exists, then add the cheapest new visible result.** `[I]`
   The native scene host already opens a window, draws a 320×240 RGB565 frame and plays
   PCM, and `tools/check_host.py` asserts `window_visible` and captures real window pixels.
   First run it for the owner. Then add an admitted ~484-byte PVR/VRAM test-card guest on
   the scene profile that writes VRAM and sets the four FB registers — no Core change.
   Adversarial check: a fixture demo proves the host path, not hardware or game
   compatibility; label it evidence, not a support claim.
2. **Process brakes.** `[I]` One docs/SUMMARY commit per plan instead of three; fix a
   bookkeeping failure inside the step rather than spawning a prerequisite plan; archive
   STATE history and keep the current-state page short; record delivery-wait cost; one
   squash PR + release per phase when the owner authorises pushing. Adversarial check:
   reduce bookkeeping, never the safety gates or the evidence.
3. **Claim table.** `[I]` Add a small claim/over-claim table to `docs/verification.md`
   (what is proved, what is not, by which test). Keep it to one page.
4. **One integer master-timeline contract.** `[I]` Write a short design note fixing:
   `uint64_t` master tick from reset, per-domain rational ratios, `advance(target_tick)`
   returning `now_tick` / `overshoot_ticks` / stop reason, frames as events not tick
   modulo, host Hz conversion only in adapters. Decide whether to migrate the current
   retired-instruction model before AICA/ARM7/PVR breadth — an owner decision.
5. **Four-axis versioning and save-state identity.** `[I]` Separate API revision,
   ABI/size tags, behaviour revision (same inputs → different frame/audio/state hash), and
   state format. Fix the save-state identity tuple before the first state is written:
   instance, profile/configuration, core build, state format, BIOS identity, disc-set
   identity, successful-load session; exclude host input and VMU bytes.
6. **Disc-image host-side parser spec.** `[I]` Bound by 1 GiB, explicit per-format subsets
   (GDI/CDI/CHD), typed open errors, failed open leaves the active disc unchanged, preserve
   TOC/pregap/index/subchannel, sidecars confined to the descriptor directory. Never infer
   a disc type from size.
7. **BIOS boot policy note.** `[I]` State what a user-supplied BIOS may do, what a synthetic
   BIOS-shaped image can and cannot prove, and that save states bind to BIOS identity.
8. **libfuturo refresh + narrow shim.** `[I]` Re-hash the current header/contract and
   re-map Dreamblast (now rev 8, input/audio/serial present); build a host-side `db_*`
   shim labelled non-conforming (scene profile, RGB565→RGB24 in host, buttons-only input,
   retired-instruction budget as `LF_TIME_SYNTHETIC_STEP`), proved by one generated fixture
   and one installed consumer. Report the extension requests explicitly rather than
   bending the Core.

---

## Adopt next — the milestone that builds the subsystem

9. **SH-4 vector lane before content boot.** `[I]` Class-labelled exhaustive public vectors
   with per-opcode assertions on registers, flags, branch, address and bus effects; illegal
   encodings as separate cases. Dreamblast already runs a hash-pinned emulator-generated
   corpus; keep it labelled as agreement, not hardware.
10. **CD controller response queue and sector buffer.** `[I]` Model INT1–INT5 as a queue,
    never ORed; one pending INT1 behind a queued interrupt; buffer and cursor replaced
    together. Add a queue-head IRQ test.
11. **Raw A/V streams and native-output hashes.** `[I]` Emit raw native video and PCM with
    separate digests; keep presentation outside the core; anchor one real captured oracle
    at its first caller.
12. **Audio sample-count and mixer-scale probes.** `[I]` Integer quotient/remainder sample
    counts; a real-content probe for mixer scale, not only a post-mix kernel test.
13. **DMA seam.** `[I]` DMA has zero test files today and the docs call the model a
    profile approximation without DMA latency. When DMA is modeled, add a timed,
    resumable-transaction seam test.
14. **One integrated boot-to-play check per milestone.** `[I]` Boot real content, take
    input that changes state, and check visible, audio and lifecycle outcomes. Keep
    pre-fix stop records.
15. **Exact-inventory and negative-control gates.** `[I]` Configure fails if registered
    tests differ from an inventory in either direction; JUnit requires each name exactly
    once and forbids skips; every gate has a self-test.
16. **Performance target and gate.** `[I]` At the performance milestone, set a measured
    real-time/throughput bar and an instruction-count gate with an expiring allowlist.
    Keep the existing throughput record and stage costs separate.

---

## Watch — later or conditional

17. **Hardware model/region gates** `[I]` — tag every model-sensitive branch and check the
    code/table bijection in CI, when NTSC/PAL and BIOS revisions multiply.
18. **Per-PR performance measurement** `[I]` — avoid discovering a 20%+ slowdown at
    milestone end.
19. **Recompilation hooks** `[I]` — if an SH-4 dynarec or partial recomp arrives, bind
    hooks to named symbols, not raw addresses, and keep recompiled code in its own tree.
20. **Licensing review before linking any third-party core** `[U]` — verify raw license text
    and build, not SPDX metadata; a BIOS hash proves identity, not rights.

---

## Already adopted — do not re-litigate

`[O]` Keep and cite as precedent:

- Bounded untrusted input with one stable refusal and an untouched destination (phase 25).
- Raw SHA-256 plus row-count provenance pins with negative controls (phase 26).
- Separate counted trees with hard line bounds (loader 314/350, Core 3047/3500).
- Installed and relocated consumer equality (phase 26 `elf_consumer_contract`).
- Four mutation lanes with clean kills.
- Serial, background-only canonical runs with per-stage cost recording.
- A documented per-stub ledger with citations, grades and test ids (phase 26).

## Process lessons to apply immediately

- **Keep reusable checkers out of phase directories** `[S]` — milestone archiving breaks
  path-sensitive inputs. Prefer `tests/scripts/`.
- **Boundary checks read the boundary commit, not live HEAD** `[S]` — phase 25's
  verification went stale when phase 26 touched shared files; refresh at milestone end
  rather than treating staleness as a failure.
- **Never let a tooling/bookkeeping failure become a new prerequisite plan** `[S]`.
- **Every validator must be wired into the canonical command** `[S]`.
- **A deleted stage that still prints PASS is the trap** `[S]`.

## Owner decisions pending

1. Next milestone scope: visible-result milestone (recommended) vs more breadth.
2. Time model: keep the documented retired-instruction synthetic model, or schedule a
   master-tick migration before AICA/ARM7/PVR breadth.
3. Hygiene: whether to publish/merge the 611 unpushed commits (the public remote is a
   scrubbed snapshot) and rename the branch; whether to prune ~4.4 GB of ignored builds
   (preserve the retained toolchain/guest evidence directory).

---

## Provenance

Inputs: the surveys summarized in [cross-project-lessons.md](cross-project-lessons.md) and
the verified claims in [owner-cross-project-advice-2026-12-09.md](owner-cross-project-advice-2026-12-09.md),
plus Dreamblast's phase 25/26 artifacts, 2026-12-10. Confidence: medium. Records
recommendations, not owner decisions. Sibling repository names and paths omitted.
