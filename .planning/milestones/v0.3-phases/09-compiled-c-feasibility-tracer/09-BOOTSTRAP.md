# Phase 9 toolchain bootstrap

## Scope and fixed limits

This internal milestone covers only pinned Binutils and C-only `sh-elf` GCC
source setup. It does not prove a compiled guest or SDK consumer. The first
attempt is capped at two make jobs, 12 GiB of actual workspace-local scratch,
and 5,400 cumulative seconds including metadata, downloads, extraction,
configuration, builds, installs and any investigated fixes. No system toolchain,
target libraries, KOS, Newlib or runtime dependency is installed.

Generated data lives under the ignored `build-phase9/` root. The driver records
the first start/deadline before the first archive download and refuses a changed
budget. It keeps logs and terminal status under that root.

## Official source pins

| Source | Archive | Published checksum | Metadata |
| --- | --- | --- | --- |
| GNU Binutils 2.47 | `binutils-2.47.tar.bz2` | SHA-256 `3068128c75cda9f898ccb4211d360246e8e195ffcc9dfb655b23ae23a54800e8` | [GNU Binutils release announcement](https://sourceware.org/pipermail/binutils/2026-July/150520.html) |
| GCC 16.2.0 | `gcc-16.2.0.tar.xz` | SHA-512 `c51c30ca7422d0cbecf504b2e0f33c3aca31e0f90a76b65217f465163fa6fa17b3f5de39e145c47e5bab90ac0ce7fff3b03c8d553ae36e01faaea5a50f8648d1` | [Official GCC SHA-512 list](https://gcc.gnu.org/pub/gcc/releases/gcc-16.2.0/sha512.sum) |

The checksum metadata was fetched directly over HTTPS and matched the existing
lock before archive download. Archive bytes were checked against these pins
before extraction.

## Host prerequisites observed

Host is macOS 26.0 arm64 with Apple Clang/Clang++ 21.0.0, GNU Make 3.81 and
Python 3.14.4. Existing read-only Homebrew prerequisites are GMP 6.3.0, MPFR
4.2.2 and MPC 1.4.1. Header and dylib SHA-256 identities are retained in
`build-phase9/bootstrap.json`; no prerequisite was installed or modified.

## Build result

**Status: bounded toolchain bootstrap complete.** This internal milestone
establishes only the workspace-local Binutils and C-only `sh-elf` GCC build; it
does not establish a compiled guest or SDK consumer. Bootstrap invocation:

```sh
python3 -I tools/compiled_guest.py bootstrap --scratch build-phase9
```

The original budget was first persisted at `2026-11-10T22:38:26Z`; its deadline
is `2026-11-11T00:08:26Z`. The budget file is
`build-phase9/bootstrap-budget.json`; retries used the same original deadline.

Verified source records in `build-phase9/bootstrap.json`:

| Source | Archive bytes | Expanded source bytes | Extracted tree digest |
| --- | ---: | ---: | --- |
| Binutils 2.47 | 40,570,778 | 310,124,150 | `e2abb5e74c5c743b1762d80b31e51cb2296ee71572bd595d3ca90c98424d4182` |
| GCC 16.2.0 | 107,200,820 | 907,315,540 | `6775c8d6757f74325cbe662515155c7ca12d926239bbcb4f22cabdcc0aaa1d15` |

Completed stages using the locked `sh-elf` configure options; each `make`
stage runs with exactly two jobs:

| Stage | Result | Elapsed |
| --- | --- | ---: |
| Binutils configure | passed | 5.63 s initially; 6.53 s in the retained final stage record |
| Binutils `make all` | passed | 79.04 s |
| Binutils `make install` | passed | 3.55 s |
| GCC configure | passed | 13.95 s |
| GCC `make all-gcc` | passed | 501.79 s |
| GCC `make install-gcc` | passed | 17.05 s |

All six stage commands exited 0. The retained GCC build log is
`build-phase9/logs/gcc-make-all-gcc.attempt-2.log`; the GCC install log is
`build-phase9/logs/gcc-make-install-gcc.log`. The installed local tool identities
are:

| Tool | Version | Workspace-local path |
| --- | --- | --- |
| Assembler | GNU Binutils 2.47.20260726 | `build-phase9/prefix/bin/sh-elf-as` |
| Linker | GNU Binutils 2.47.20260726 | `build-phase9/prefix/bin/sh-elf-ld` |
| C compiler | GCC 16.2.0 | `build-phase9/prefix/bin/sh-elf-gcc` |

Total cumulative elapsed time was 1,940.11 seconds. Peak observed scratch
storage was 2,689,176,410 bytes (about 2.50 GiB), below the 12 GiB cap. RSS was
unavailable in this sandbox: process listing is denied, and
`/usr/bin/time -l /usr/bin/true` exited 1 with `sysctl kern.clockrate:
Operation not permitted`. The stage records mark RSS unavailable, not zero.
The exact host prerequisite versions and header/dylib SHA-256 identities are
retained in `build-phase9/bootstrap.json`.

The driver retains partial source from its first interrupted Binutils
extraction at `build-phase9/sources/binutils`; the fully hash-verified source
used for the build is `build-phase9/sources/binutils-verified`. The actual
verified GCC source is `build-phase9/sources/gcc`. These are ignored local
build artifacts and are not to be committed.

Two scanner defects were fixed within the original budget: the first rejected
a configure-generated symlink whose target stayed inside scratch; the next
accounting pass raced with GCC deleting `conftest.er1`. Only owned bootstrap
processes were stopped/reaped. Scratch accounting now accepts only symlinks
whose resolved targets remain in the owned root and tolerates files disappearing
between periodic scans. A focused real-child probe passed 144 concurrent scans
while a child created/deleted 500 files and internal symlinks; an external
symlink was rejected. The probe directory was removed.

Attempt history in `build-phase9/bootstrap.json` retains two driver-attributed
stops and the successful third attempt. The first scan incorrectly rejected an
in-root configure symlink; the second raced with GCC deleting a temporary
`conftest.er1`. Both owned process groups were reaped. The scanner fixes and a
real-child churn probe are recorded above. No target runtime libraries, Newlib,
KOS or system toolchain installation was used. The bootstrap alone does not
establish a compiled guest or installed/relocated SDK proof.
