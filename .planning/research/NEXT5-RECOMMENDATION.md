# Next milestone recommendation (v0.5): Outside Programs and Integer Breadth

**Date:** 2026-12-01. **State:** proposal; owner scope selection pending.
Specialist findings: [Holly/vblank sources](NEXT5-HOLLY-SOURCES.md),
[differential CPU](NEXT5-DIFFERENTIAL-CPU.md), [adversary and adopter](NEXT5-ADVERSARIAL.md).

## Convergence

- Integer instructions block every route. The Core decodes about 48 forms. No outside
  program, compiled test or KOS binary runs without more of them.
- Both CPU lenses want the same first step: split the single Core file once, then widen.
- Every earlier guest was written by this project, and its expected values were derived
  by the same project. v0.5 can end both limits for integer work.

## Recommended shape (4 phases, proposal; the roadmapper may merge)

| Phase | Scope | Exit |
|---|---|---|
| 15 Third-party judge | Behavior-preserving CPU split, table dispatch, private test bus seam; fetch-only vector lane over the already-decoded integer files | Admitted vectors pass; exclusion ledger with pinned counts; missing corpus fails |
| 16 First outside program | Unmodified public-domain `serial.s` under a named boot-state profile (return-address exit, uncached RAM alias, cache-control stub, serial transmit capture) | `Hello, world!` through an installed consumer; wrong-output and wrong-boot-state controls |
| 17 Integer breadth | Remaining integer forms in family batches, each judged by vectors when added | Counted admitted and excluded vectors; own manual literals where the corpus is wrong |
| 18 Real C and closeout | GCC execution torture programs from the already-pinned archive; speed before and after; v0.4 debt; one Linux portable run; audit and archive | Named pass list, a reason for every skip, no skip counted as a pass |

**Stop rules:** more than 1,200 inserted Core lines (moved lines excluded) means ship the
admitted set and rescope. No FPU, Holly, ELF loader or toolchain rebuild without a new
decision. If the vector lane stalls, torture programs plus manual-cited literals remain.

**Claim limit:** a vector pass is agreement with an admitted subset of an emulator-generated
corpus. It is never hardware accuracy.

**CoreMark:** stretch only. It needs a division routine the pinned toolchain does not build.

## Where the lenses disagreed

| Question | Decision | Reason |
|---|---|---|
| Judge first or outside program first | Judge first (changes the adversary's order) | New forms are checked as written; the riskiest seam is tested earliest |
| FPU in v0.5 | No | Adds a library and licence decision. Research shows single-precision results can be compared bit for bit, so a later slice carries less risk |
| Holly/vblank next | No; leading v0.6 candidate with FPU | Go-with-limits only. The strict roadmap swap trigger (bit-level primary sources) is not met |
| Separate split, debt or speed phase | No; fold in | None adds adopter value alone |

## Adversarial pass on the combined plan

| Challenge | Result |
|---|---|
| No new visible Dreamcast behavior beyond one serial string | True. This is the main cost. Choose Holly instead if a visible journey matters more |
| Four phases is larger than v0.3 and v0.4 | Stop rules apply; phases 15 and 16 are each useful alone |
| Vector corpus has defects and its generator is gone | Exclude by rule with manual citation; never change the Core to match a defect |
| Torture programs are tiny and share the project's compiler | Integration evidence only; they do not replace per-instruction checks |
| Serial capture looks small | A new host call likely means API revision 6 and edits to the files that pin revision 5 |
| Serial and cache registers are new device claims | Cite the SH7750 manual before code; not yet re-read |

## Delivery efficiency to apply in discuss and plan

- One decode-table row and manual citation per encoding with a generic runner, instead of
  per-opcode literal files. Keep literals-first for exceptions and devices.
- Remove prose from the frozen source identity so wording fixes do not stale evidence.
- One plan-check round, one list of required suites, and recorded wait time per phase.
- Keep independent review, sanitizers, negative controls and installed consumers.

v0.4 added 323 Core lines against 19,797 test, 2,347 tool and 12,267 planning lines.

## Alternatives

| Scope | Value | Cost or limit |
|---|---|---|
| **Outside programs and integer breadth (recommended)** | First software the project did not write; third-party instruction checks | No video or timing progress |
| Differential CPU with single-precision float | Third-party breadth plus a float guest | Needs a float copy or own code; guest is project-written |
| Holly interrupts and progressive vblank | Real frame pacing | Community-grade sources; author-derived expectations; synthetic line time |

## Evidence check by the synthesizer

Confirmed here: the public-domain statement on the author's page and the `serial.s` SHA-256
`268dc470ce9b9c0d6eb87001c354159d84fb74d1af86def7afc0d2415ac872f6`; the v0.4 line counts;
README and verification docs in the source identity; the scene entry address; the torture
tree in the local extracted archive; the corpus generator repository page returning 404.
Not rechecked: vector counts and defects, register bit tables, torture compile census and
the speed probe.

## Open owner items

1. Select the scope. Selecting the recommended one includes fetching the test vectors and
   `serial.s`, pinned by hash, with nothing derived from them committed.
2. Sega developer documents hosted on a fan archive are linked from earlier research notes
   and one line of `docs/verification.md`. Decide whether to audit, keep or remove.
3. Later: community-grade evidence for Holly; float source while the licence is open.

## Decisions discuss-phase must still confirm

Dispatch design and file boundaries; the seam shape; admission and exclusion rules; which
forms phase 16 needs; boot-state profile name and exit rule; serial capture API and revision;
cache-control stub claim; torture runner rules, flags and target; MAC and prefetch handling
without corpus files; whether CoreMark enters; which prose leaves the source identity.
