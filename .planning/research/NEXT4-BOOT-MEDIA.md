# NEXT4: boot / media / rights / security lens

Scope: smallest verifiable step beyond direct-load that needs no protected content.
Labels: [S] sourced (fetched 2026-11-23), [I] inferred, [U] unknown/unverified.
Fetches were summarised by a small model; byte-level claims need a second read of
the primary page before they become test oracles.

## Observations

**Boot facts [S]** ([dreamcast.wiki boot](https://dreamcast.wiki/Boot_process),
[mc.pp.se IP.BIN](https://mc.pp.se/dc/ip.bin.html)):
- IP.BIN is 32 KiB loaded at 0x8C008000: 256 B meta block (device info, area symbols,
  boot filename), 512 B TOC, 13,312 B license-screen code at +0x300 (entry point; the
  ROM compares every byte to its own copy), area-symbol slots at +0x3700, Bootstrap 1
  at +0x3800 (10 KiB) and Bootstrap 2 at +0x6000 (8 KiB, sets stack/VBR, disables
  cache, jumps to the boot file).
- The boot file (1ST_READ.BIN, named by the meta block) loads at 0x8C010000. KOS's
  default link address matches ([ldscript](https://raw.githubusercontent.com/KallistiOS/KallistiOS/master/utils/ldscripts/shlelf.xc), no license header, no ENTRY()).
- Consequence: a genuine IP.BIN contains Sega license-screen code. We cannot author
  or commit one. KOS makeip substitutes a "copyright-free bootstrap replacement" (IP.TMPL,
  Jacob Alberty) plus needs the unmodifiable ROM-checked code left to the user's
  environment [S, [makeip README](https://raw.githubusercontent.com/KallistiOS/KallistiOS/master/utils/makeip/README.md); template embedding/licence terms U]. The
  real BIOS check of that region on a synthetic disc is [U].

**(a) Homebrew formats.** KOS flow [S, [dreamcast.wiki](https://dreamcast.wiki/Creating_a_bootable_Dreamcast_disc)]:
ELF -> `sh-elf-objcopy -R .stack -O binary` -> `scramble` -> 1ST_READ.BIN -> mkisofs
(IP.BIN via -G) -> cdi4dc, or `mkdcdisc` ([GitLab](https://gitlab.com/simulant/mkdcdisc), MIT, does all steps, emits CDI).
Scramble [S, [scramble.c](https://raw.githubusercontent.com/KallistiOS/KallistiOS/master/utils/scramble/scramble.c)]: a size-keyed reversible permutation of 32-byte
slices, chunks 2 MiB halving down to 32 B, LCG seed = size & 0xFFFF
(`seed*2109+9273 & 0x7fff`, rand = `(seed+0xc000)&0xffff`), Fisher-Yates per chunk,
tail <32 B untouched. Not encryption. The file has no license header [S], so
reimplement from the described algorithm/our own test, do not copy. Whether retail GD-ROM
discs use the scrambled form: wiki says scrambling is needed for CD (scatter-load) media
and "generally" scrambled; GD-ROM exact behaviour [U].
ELF vs flat: the project already builds original freestanding C to a flat image; an
ELF32 LE SH-4 PT_LOAD loader is a small new bounded parser. KOS `hello` needs KOS
startup, printf/dbgio, flashrom/syscall reads, timers, IRQs, maple init [I]; ELF loading
alone does not run it (consistent with NEXT-HOMEBREW-ADOPTER.md).

**(b) Disc model.** [S, [multimedia.cx layout](https://multimedia.cx/eggs/?p=4745), search results for GDI]:
GDI is a text track list (`track lba type(4=data,0=audio) sectorbytes file offset`),
track 3 starts at LBA 45000, ISO9660 on the high-density area uses absolute LBAs
(root found by treating the area as starting at 45000), data tracks 2048 or 2352 B/sector,
sample layouts differ per disc (so no fixed layout). CDI is the DiscJuggler container
(layout [U], not fetched); selfboot CD-R = multisession, session 2 at LBA 11702 [U: seen
only as a mkisofs `-C 0,11702` argument]. What a guest sees: G1/GD-ROM ATA registers
and BIOS GD syscalls [I, not sourced here]; the emulated drive protocol is a large separate
effort. A host-side parser can deliver "boot file bytes + sector reads" without the core
implementing GD-ROM registers.

**(c) HLE vs real BIOS.** Flycast ships HLE BIOS enabled by default; claimed ~90%
compat, real BIOS preferred for accuracy [S secondary, libretro/EmuDeck posts; figure unverified].
HLE boot = copy 1ST_READ to 0x8C010000, set documented register/RAM state, provide syscall
stubs; real boot needs a user-supplied dumped boot ROM (and optionally flash). Rights: never
committed, never fetched, identified by size/hash only in a local manifest, loaded only
through a host-owned path; HLE removes the firmware dependency but its register/RAM
initial state is an undocumented-by-us claim and must be stated per profile.

**(d) VMU.** [S, [mc.pp.se flash layout](https://mc.pp.se/dc/vms/flashmem.html)] 128 KiB = 256 x 512 B blocks;
block 255 root (0x55 x16 signature, FAT at 254 size 1, dir at 253 size 13, 200 user
blocks), FAT 16-bit LE (0xFFFC free, 0xFFFA end), 32-byte dir entries (type 0x33 data/0xCC
game, first block, 12-byte name, BCD time, size, header offset). Save header/icon/CRC
[U]. Maple memory-card function commands [U here]; existing exact Maple transaction code
is the base. VMU image import != VMU CPU/LCD (AGENTS.md distinction holds).

## Parsing attack surface and bounds (per option)

| Option | Untrusted input | Controls |
|---|---|---|
| ELF32 loader | e_phnum/phoff/filesz/memsz/vaddr, overlapping segments, wrap | cap file size and phnum; require EM_SH, LE, ET_EXEC; vaddr+memsz in checked 64-bit within RAM window; filesz<=memsz; no relocation/dynamic; reject overlaps; entry in loaded segment; zero-fill bss |
| Scramble/1ST_READ | size drives permutation | cap size (<= RAM window), checked arithmetic, tail handling; descramble out-of-place |
| ISO9660/GDI/CDI | track offsets, sector counts, path tables, dir record lengths, extent loops, sibling filenames | host-side only; no sibling-file opening by default (explicit file list from caller); cap tracks/sectors/dir depth/entries; checked LBA math; reject extent beyond track; no symlink follow; bounded reads |
| IP.BIN | meta fields, boot filename | exactly 32 KiB or reject; boot name is a lookup key only; ASCII-bounded; never executed on the HLE path |
| VMU image | FAT chains, dir indices | exact 131072 B; detect chain loops/out-of-range/shared blocks; length-bounded files; durable write by host with receipt |
Fuzz/sanitizer only for the ELF and ISO/GDI parsers (real untrusted parsing).

## Recommendation

Smallest legitimate step: **"homebrew-image" load path = bounded ELF32 SH-4 loader + a
named boot-state profile (IP.BIN region/boot-file address 0x8C010000 documented, no
firmware, no disc)**, then **scramble as a pure host-side transform** only if disc-shaped
fixtures are wanted. Reasons: reuses the v0.3 original-C toolchain and fixtures
(same guests relinked at 0x8C010000), zero protected content, parser surface is small,
and it separates "container/loader" from "machine" as AGENTS.md asks. It does not claim
KOS or boot-ROM support.
Independent test: build script emits (1) an original ELF from the existing C source
(2) a hand-authored byte-level ELF generator (Python, no objcopy) so the loader is not
checked only against our own toolchain; assert registers/RAM/PC/mailbox identical to
the flat-image run of the same code; reject controls: bad machine/endian, segment past RAM,
filesz>memsz, overlap, truncated headers, oversized file, entry outside segment, each
with a distinct stable error. Scramble test: independent reference implementation of the
sourced algorithm (Python) vs C descrambler on generated sizes (0, 31, 32, 33, power of
two boundaries, >2 MiB), plus round-trip. Size: small (about one phase). Unlocks: running
KOS-linked or unmodified-toolchain ELFs at the correct address; prerequisite for any KOS
attempt, but KOS still needs BIOS syscall/flashrom HLE, SCIF/dbgio or video, timers/IRQs
(the CPU/device foundation).

Next slice after (not now): host-side synthetic ISO9660 (2048-B sectors, absolute-LBA
base parameter) generated by our script with original files; parser returns a named file's
bytes; the same ELF boots from it. Then GDI text/track table; CDI last (format
unfetched). Disc as a guest-visible device (GD-ROM registers, syscalls, TOC reads) is a
separate, larger milestone slice and should not be hidden inside "disc loading".
VMU persistence (128 KiB image, import validate, Maple block read/write, fresh-process
read-back) is a medium independent slice; its value is playable-software saves, but it needs
the Maple memory-function protocol researched first.
Real BIOS: defer; HLE boot-state profile first; user-supplied firmware only via host path.

## Unknowns

- Licence of KOS examples/ldscript/scramble.c files (no headers seen; LICENSE.md silent on examples) -> treat as non-admitted; author our own.
- IP.TMPL embedding/licence; whether a non-Sega IP.BIN passes real BIOS checks.
- Real boot-ROM initial register/RAM state, and which syscalls/flashrom data KOS startup needs.
- Whether retail GD-ROM 1ST_READ is scrambled; CDI format; multisession start 11702.
- Maple memory-card commands, VMU save header/CRC.
- Flycast ~90% HLE figure is secondary and may be dated.

## Risks

- Overclaiming: "disc boots" from synthetic ISO + HLE says nothing about real discs or BIOS.
- Format creep (GDI/CDI/CHD/ISO/ELF all at once); pick one container per slice.
- Sibling-file opening and absolute-path traversal in GDI parsing; integer wrap in LBA*sector math.
- Copying KOS tool code (no/unknown headers) or committing makeip default templates, KOS binaries or any third-party IP.BIN/1ST_READ.
- ELF accepted with segments in MMIO/system areas and corrupting HLE-owned state; define reserved low RAM (0x8C000000-0x8C008000 syscall/BIOS font area per wiki) policy explicitly.
- Self-validating tests: generator and parser written by the same hand share bugs; keep the Python reference independent.
