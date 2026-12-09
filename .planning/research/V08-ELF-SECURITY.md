# V0.8 ELF32 loader: hardening and verification (security lens)

Researched 2026-12-06. Labels: **[V]** verified against a primary or search-confirmed source, **[I]** inferred from
this repo or general practice, **[U]** unknown/needs confirmation. Nothing here edits source or planning state.

## 1. Repo facts that shape the design

- **[V, repo]** `db_load(machine, bytes, length, address, entry)` (src/dreamblast.c:358) already validates before
  mutating: NULL/zero/odd length, odd address/entry, capacity, `span_contains` (64-bit offset math, no wrap),
  entry inside image. It returns `DB_INVALID_ARGUMENT` and preserves state ("all refused loads preserve the active
  state", header line 123). Status enum has `DB_UNSUPPORTED` and `DB_RESOURCE_EXHAUSTED` unused for this purpose.
- **[V, repo]** RAM is 256 bytes at 0x8C010000 (diagnostic profiles) or 16 MiB at 0x8C000000 with a 64 KiB image
  cap (scene profiles). The program profile "dreamcast-direct-load-program" is the likely ELF target; its RAM window
  must be re-read at plan time. `docs/compiled-guest.md` says ELF is "never passed to a general guest ELF loader".
- **[V, repo]** The build is C17, extensions off, `-Wall -Wextra -Wpedantic -Werror`; Core bound 3,003 of 3,500 lines
  (v0.7 audit; Linux CORE_LIMIT warning 3,150). A parser inside Core will not fit comfortably: budget about 250 to 350
  lines, so the bound or placement is a discuss-phase decision.
- **[V, repo]** The project already runs a clang Debug ASan+UBSan lane (`DREAMBLAST_SANITIZERS=ON`, docs/verification.md)
  and Python mutation lanes with required-controls.json. A sanitizer-lane stage already sits at 176.8 of 180 s, so
  new tests must be cheap.

## 2. Precedents (what actually goes wrong)

- **[V]** libelfin CVE-2023-24180: bounds check `offset + size` wraps for large 64-bit values in the mmap loader;
  denial of service. Same pattern as `p_offset + p_filesz` with a hostile header.
- **[V]** glibc libc-alpha 2015 thread: a reviewer notes `p_offset + p_filesz` against `st_size` can overflow even in
  the fix under discussion (sourceware.org legacy-ml libc-alpha 2015-07 msg00481). Lesson: checks written as sums are
  the recurring defect; write them as subtractions after proving the minuend is larger.
- **[V]** Linux binfmt_elf, Starzetz 2004 bugtraq advisory: several ELF loader flaws on execve. Lesson: loaders that
  map as they validate leave half-built state on failure.
- **[V]** QEMU: 2026 patch proposal "include/hw: defend against weird elf headers" covers `p_filesz > p_memsz` from a
  hand-crafted ELF blowing up in rom_reset(); 2023 `load_at()` size check added an empirical 1 GB ELF allocation
  bound; 2017 fix for overlapping zero-initialised segments (regions sized from memsz collide). QEMU CVE-2017-14167 and
  CVE-2018-7550 are the **multiboot** loader, not ELF: integer overflow, then a residual non-overflow case
  (`mb_kernel_size - mb_load_size`) the first fix missed. Lesson: patching only the overflow leaves the logic hole.
- **[V]** LIEF CVE-2025-15504: ELF `Parser::parse_binary` null dereference, fixed in 0.17.2. Lesson: a general-purpose
  parser invoked on a hostile file will have crashes; do not adopt one for the trust boundary.
- **[U]** I found no Rust goblin advisory in search results; do not cite goblin as a precedent. binutils has a long
  ELF-reader CVE tail but I did not verify a specific entry; do not cite one without checking NVD.
- **[V, partial]** CERT C: INT30-C (unsigned wrap, CWE-190), MEM35-C (allocation size, CWE-131), ARR30-C (out-of-bounds
  indexing, CWE-125/123). Rule text itself not re-read this session **[U]**; mapping tables only. OWASP guidance on
  binary parsing was not found; do not cite OWASP.

## 3. Alternatives compared

| Axis | Option A | Option B | Verdict |
|---|---|---|---|
| Shape | Parse, validate everything, then commit | Stream: read header, copy each segment as validated | A. Streaming is exactly the Linux/QEMU half-built-state failure and breaks the existing "refusal preserves state" contract. |
| Parser | Own about 300-line fixed-layout ELF32 reader | Copy small attributed parser (elfio, ELF-parser style, elf.h structs) | Own. The accepted format is a tiny subset (see section 4); a general parser adds paths we would then have to refuse. If layout structs from a public header are copied, record attribution in the ledger [I]. Reading by explicit byte offsets (not struct casts) avoids alignment, padding and host-endian issues under strict C17. |
| Fuzzing | Deterministic mutation corpus in CI | libFuzzer or AFL++ harness | Corpus in the gate; libFuzzer as optional non-gating tool. Reasons: matches mutation_lane.py, fully deterministic and cheap, fits the 180 s sanitizer budget. libFuzzer needs a clang with the runtime (Apple clang does not ship it, **[I]**, check on the CI toolchain **[U]**). |

## 4. Recommended design (ONE)

**Pure plan, then infallible commit.** A single new entry `db_load_elf(machine, bytes, length)` (name for discuss-phase)
that runs `elf_plan(bytes, length, profile_window, &plan)` over read-only input and writes only to a stack `plan`
struct (at most N segments, entry, flattened span). Only if the plan returns OK does it call the existing commit path
(zero image buffer, copy segments, set `image_*`, pc, loaded). After planning, commit cannot fail, so partial load is
unreachable by construction, not by cleanup. Existing `db_load` stays the single mutation site.

Accept exactly: ELFCLASS32, ELFDATA2LSB, EI_VERSION 1, e_type ET_EXEC, e_machine EM_SH (42), e_version 1, e_ehsize 52,
e_phentsize 32, any other e_flags value refused or pinned (**[U]** SH-4 flag bits vary by toolchain; pin to the fixture
via ledger). Ignore section headers entirely (e_shoff, e_shnum, e_shstrndx are not read; stripped files must load).
Non-PT_LOAD types: ignore PT_NOTE, PT_GNU_STACK etc.; refuse PT_DYNAMIC, PT_INTERP, PT_TLS **[I: confirm]**.

**Arithmetic rule (CERT INT30-C):** every check in `uint64_t` after widening from `uint32_t`, written as comparisons
against a proven-nonnegative remainder, never as sums compared to a limit:

- phdr table: `e_phnum` in 1..PH_MAX (suggest 16); `e_phoff >= 52`; `e_phoff <= length`;
  `(uint64_t)e_phnum*32 <= length - e_phoff`.
- per PT_LOAD: `p_filesz <= p_memsz`; `p_offset <= length`; `p_filesz <= length - p_offset`;
  `p_memsz <= window_size` (caps huge memsz before any zero-fill, no allocation sized from the file);
  `p_vaddr` in window and `p_memsz <= window_end - p_vaddr`. Decide vaddr vs paddr explicitly (SH toolchains often
  link vaddr 0x8C... with identical paddr; **[U]** pick paddr or require equal, refuse when different).
- alignment: p_align is advisory; refuse non-power-of-two nonzero p_align, require `p_vaddr % 2 == 0` to match the
  existing halfword rule; pin whether odd filesz is allowed (existing `db_load` demands even length).
- overlap: sort-free pairwise check over at most PH_MAX segments in half-open `[vaddr, vaddr+memsz)` using the
  subtraction form; refuse any overlap including memsz-only (BSS) tails (the QEMU 2017 case). Refuse zero-memsz
  PT_LOAD or define them ignored; pick one.
- total: sum of memsz in `uint64_t`, ceiling equal to image cap (64 KiB or profile RAM) so the flattened image fits.
- entry: `e_entry` must lie inside some PT_LOAD with `p_filesz > 0` and `PF_X` set, even, and inside filesz, not just
  memsz (an entry in BSS is zeros). No dependence on a symbol.
- device/P4/other space: window is the profile RAM span only. Refuse everything else, including 0xA0.. uncached
  aliases of RAM, P4 0xE0000000+, MMIO, and 0x00000000-physical forms, unless the profile defines an alias. Do not
  silently mask addresses (alias confusion is how an in-range check passes while a different region is written).
- resources: no heap use in the plan; stack plan below 1 KiB; work bounded by PH_MAX squared; input length cap (e.g.
  1 MiB, or image cap plus header slack) checked first.

**Error taxonomy (stable, small, documented in the unsupported table):** extend rather than overload
`DB_INVALID_ARGUMENT`. Proposal **[I]**: `DB_INVALID_ARGUMENT` for NULL/zero length; `DB_UNSUPPORTED` for well-formed
ELF outside the accepted subset (class64, big-endian, ET_DYN, wrong machine, PT_DYNAMIC); `DB_RESOURCE_EXHAUSTED` for
cap breaches (length, phnum, memsz); and a new `DB_MALFORMED` (or a reason enum on a `db_elf_error` out-parameter) for
truncated/overlap/inconsistent. An additive API revision follows the revision-7 precedent; a distinct reason code per
check is what makes each negative control attributable. Discuss-phase decides status vs reason enum.

**Determinism:** output depends only on bytes and profile; no clock, no host endianness (read via explicit byte
shifts), no uninitialised padding in plan, zero-fill by memset not by host heap state. Double-load of the same bytes
yields equal state hash; reset replays from the stored flat image.

## 5. Test strategy and concrete negative controls

Layers, cheapest first, all deterministic and background-runnable:

1. **Table-driven unit suite (C)** with one row per refusal, each asserting (a) status or reason, (b) `db_inspect`
   snapshot and a hash of RAM, image, serial buffer and registers are byte-identical to before the call. Run it
   against a pre-loaded machine (prior successful load), so "state untouched" is observable, not vacuous.
2. **Generated-header corpus (Python, like encode_fixture.py)** builds a valid minimal ELF (the compiled guest linked as
   ELF) and emits each mutant by changing one field. Required rows, each named in required-controls.json:
   - wrong magic; class64; big-endian; ET_DYN; machine not 42; version 0; ehsize/phentsize wrong
   - phnum 0, 1, PH_MAX, PH_MAX+1, 0xFFFF; phoff 0, 51, length, length+1, 0xFFFFFFFF, `0xFFFFFFE0` (phoff + 32 wraps
     in 32-bit)
   - p_offset 0xFFFFFFFF with filesz 2; p_offset 4 with filesz 0xFFFFFFFE (sum wraps to 2); filesz = length-offset+1
   - filesz > memsz; memsz 0xFFFFFFFF; memsz = window+1; vaddr = window_end-1 with memsz 2
   - vaddr + memsz = 2^32 exactly and 2^32+2 (wrap); vaddr in P4, MMIO, uncached alias, 0
   - two segments overlapping by file bytes, by BSS tail only, identical, adjacent (adjacent must pass: positive control)
   - entry before, after, at end of segment, in BSS only, in non-exec segment, odd
   - truncation sweep: valid file cut at every byte length from 0 to full minus 1; every prefix must refuse and none
     may crash (cheap: a few hundred calls)
   - section-header garbage with valid program headers must still load (proves section headers are not trusted or read)
3. **Positive controls:** valid single-segment, valid two-segment with BSS, exact-capacity file, stripped file, same
   bytes loaded twice equal state hash, loaded program runs to the existing mailbox result. A guard that all controls
   "refuse" cannot pass by refusing everything.
4. **Mutation of the loader itself** (existing `*_mutation_lane.py` pattern): mutate the implementation (swap `<=` to
   `<`, drop one overflow subtraction, check sums instead of differences, skip overlap check, validate memsz not filesz)
   and require the suite to fail for each. This is what proves the corpus has teeth. Keep to about 10 mutants for
   the time budget.
5. **Sanitizer lane:** run suites 1 to 3 under the existing ASan+UBSan build (adds `-fsanitize=undefined` overflow and
   shift checks; add `-fsanitize=unsigned-integer-overflow` for this one translation unit **[I]**, it is clang-only
   and not part of UBSan's default set, so wrap-intent code must be explicit). Test inputs are copied into exactly-sized
   heap buffers so ASan catches one-byte over-reads, which a stack array hides.
6. **Optional, non-gating:** a libFuzzer/AFL++ harness over `elf_plan` seeded with the corpus, run manually, any crash
   becomes a named corpus row. Not in required gate (time, toolchain, nondeterministic discovery).
7. **Consumer lane:** installed and relocated SDK consumers load the ELF and hash-match the flat-binary result, and
   a malformed file in each consumer yields the documented status with machine untouched.

## 6. Decisions discuss-phase must confirm

1. Core-bound treatment: parser in Core (needs bound raise from 3,500, or trim) vs separate sibling source file
   counted separately. Owner decision.
2. Address model: vaddr vs paddr, and whether 0xA0 uncached aliases of RAM are accepted at all.
3. Exact segment cap (PH_MAX), total length cap, and whether the 256-byte diagnostic profile accepts ELF.
4. Error API: new status codes vs reason out-parameter, and API revision bump.
5. Accepted e_flags and PT_ type policy (refuse vs ignore for unknown PT types).
6. Odd-size segment handling (existing even-length rule) and zero-length segments.
7. Whether copied layout structs from a public header are used, and the attribution record.
8. Gate budget: how many mutants/rows fit the 180 s sanitizer stage without raising the deferral.
9. Fixture rights: the ELF is built from the project's own source (existing compiled-guest recipe); confirm no
   third-party binary is committed (AGENTS.md rights rule).
10. Whether libFuzzer is wanted at all given the Apple-clang runtime question.

## Sources

- libelfin CVE-2023-24180: https://launchpad.net/bugs/cve/CVE-2023-24180 and https://www.wiz.io/vulnerability-database/cve/cve-2023-24180
- glibc overflow note: https://sourceware.org/legacy-ml/libc-alpha/2015-07/msg00481.html
- Linux binfmt_elf 2004 advisory: https://seclists.org/bugtraq/2004/Nov/167
- QEMU weird-ELF patch: https://patchew.org/QEMU/20260723125310.33707-1-alex.bennee@linaro.org/
- QEMU CVE-2017-14167: https://access.redhat.com/security/cve/CVE-2017-14167 ; CVE-2018-7550: https://access.redhat.com/security/cve/CVE-2018-7550
- LIEF CVE-2025-15504: https://nvd.nist.gov/vuln/detail/CVE-2025-15504
- CERT C INT30-C / MEM35-C / ARR30-C: https://wiki.sei.cmu.edu/confluence/display/c/ (rule pages not re-read)
