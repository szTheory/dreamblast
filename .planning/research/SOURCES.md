# Initial claim verification

Checked 2026-11-09. These are bounded source reads, not emulator qualification.
No guest, firmware, disc, hardware, or sibling build was run. Source observations
are distinct from the proposals in the other research documents.

## Public primary evidence

| Claim checked | Current evidence | Result and limit |
|---------------|------------------|------------------|
| SH7750-family behavior needs explicit FPU and exception modeling | [Renesas hardware manual Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware?r=1055161), sections 5 and 6; printed pages 181–182 and 186–193 | Confirmed family reference: delayed-branch exception handling and FPSCR rounding, denormal, and NaN behavior are specified. Exact Dreamcast silicon applicability and errata still need selection. |
| KOS is guest SDK/runtime evidence | [KallistiOS README](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/README.md) | Confirmed independent Dreamcast SDK. Its driver interfaces are useful leads, not an emulator accuracy oracle. |
| Controls need analog values | [KOS controller header](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple/controller.h) and [generated structure documentation](https://kos-docs.dreamcast.wiki/structcont__state__t.html) | Buttons, trigger values, and joystick axes are separate. SDK normalization is not a complete Maple wire specification. |
| Drive behavior exceeds contiguous executable loading | [KOS drive header](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/cdrom.h) and [GD-ROM API](https://kos-docs.dreamcast.wiki/group__gdrom.html) | TOC density selection, sectors, streaming, subcode, status and audio operations are explicit. Container layout and exact drive timing remain separate research. |
| Sound requires distinct execution/transfer boundaries | [KOS shared AICA header](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/sound/aica_comm.h), [sound header](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/sound/sound.h), [audio driver API](https://kos-docs.dreamcast.wiki/group__audio__driver.html) | Queue and ARM-program operations support the distinction. This is not a complete AICA or DSP specification. |
| Graphics have a hardware-facing submission boundary | [KOS PowerVR API](https://kos-docs.dreamcast.wiki/group__pvr.html) | Confirmed low-level driver interface. No rendering equivalence or performance conclusion follows. |
| Public SH-4 vectors are emulator-generated and incomplete | [SingleStepTests README at inspected revision](https://github.com/SingleStepTests/sh4/blob/48975cb1a9569abb5a0cba587013ea54edf79100/README.md) | Confirms Reicast generation, omitted PREF/MACL/MACH coverage, inherited interpreter bugs and host-FPU differences. Its boot/game assertion was not independently tested and is not adopted. |
| Dreamcast emulators already exist; arcade support is separate | [Flycast README at inspected revision](https://github.com/flyinghead/flycast/blob/72b8e67141d85ca5c9259f04563b49f7f92f928b/README.md) and [project](https://github.com/flyinghead/flycast) | Project describes Dreamcast and adjacent arcade systems, and identifies GPL-2.0 licensing. No code or fixtures were reused or admitted. |

GitHub repository APIs independently supplied the revision pins above. The KOS
header paths are under `kernel/arch/dreamcast/include`, rather than a guessed
root `include` directory. A guessed root KOS `LICENSE` URL returned 404; no
artifact-level licensing conclusion is based on that URL. Exact terms remain a
fixture-admission task. The bootstrap's inaccessible Sega-outline PDF remains an
unread lead; it is not needed for this recommendation.

## Current local primary evidence: LibFuturo

Inspected the current public-facing header `include/libfuturo/libfuturo.h`,
`docs/contract.md`, README, and profile dispatch in `src/synthetic.c`. This is a
source observation, not a public upstream verification: no upstream remote URL
was configured in the inspected checkout. No private filesystem locator or
planning history is needed to interpret the findings below. No source was copied.

| Source | SHA-256 of inspected bytes |
|--------|---------------------------|
| `include/libfuturo/libfuturo.h` | `d4961b37963d2a8b9a22d4397b5ec1b93e19e08299c6bdcb38f29959ddc4c25b` |
| `docs/contract.md` | `015fc7db00c67d7ae05decd47208deb9bf9ad27db88e05cc77d50444280674e9` |

The contract explicitly describes an experimental source API, not a stable ABI
or security boundary. The header contains opaque instances, host-owned outputs,
profile bounds, media copy/import and snapshot operations. `lf_input` contains a
button mask without axes/triggers. `lf_load_request` contains a contiguous span;
the inspected declarations have no general sector request/completion, eject, or
swap interface. Time units are synthetic steps, profile frames, and an expressly
NES-specific finer clock. The inspected dispatcher recognizes synthetic, NES and
Atari profiles; no Dreamcast profile exists there.

Thus the seed's material API-gap observations remain supported by this local
snapshot. Existing snapshot or host qualification belongs to its named profiles;
it cannot establish Dreamcast qualification. This review made no build or runtime
claims. A public contract URL and a selected compatible source pin are still
needed for an externally reproducible integration decision.

## Conflicts, unknowns, and stopping rule

No material contradiction of the seed's checked cautions was found. This does not
validate every hardware assertion in the seed. Clock ratios, reset state, console
silicon, memory map, exact peripheral protocols, renderer correctness, fixture
rights and compatibility remain open until their slice needs them. Additional
research now would not distinguish the three first-milestone choices enough to
justify delaying the owner decision.

## Closeout clarification

The bounded closeout recheck found the same header/contract hashes. The seed's
informal load/reset phrase must not imply a standalone LibFuturo reset API: no
reset declaration was observed; the shared contract describes session replacement
on successful load. Dreamblast's explicit retained-image reset is separately
qualified and is not assumed mapped. See docs/libfuturo-fit.md for delivered fit.


## Measurement units rechecked at closeout

Linux man-pages getrusage(2), https://man7.org/linux/man-pages/man2/getrusage.2.html,
specifies maximum RSS in KiB and the largest waited child for RUSAGE_CHILDREN.
Apple's archived manual says kilobytes, but current official XNU kern_resource.c
assigns tinfo.resident_size_max to ru_maxrss directly, and mach/task_info.h defines
resident_size_max in bytes:
https://github.com/apple-oss-distributions/xnu/blob/main/bsd/kern/kern_resource.c
and https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/mach/task_info.h.
The implementation normalizes current Darwin bytes and Linux KiB; unsupported
platforms retain an explicit unavailable reason. Observed 2026-11-09 local date.
No external implementation was copied.
