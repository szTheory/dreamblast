# LibFuturo fit against delivered Dreamblast semantics

Reviewed at initialization and again at diagnostic closeout, 2026-11-09. The
current locally inspected public-facing header and contract have unchanged hashes:

| Source identity | SHA-256 |
|-----------------|---------|
| include/libfuturo/libfuturo.h | d4961b37963d2a8b9a22d4397b5ec1b93e19e08299c6bdcb38f29959ddc4c25b |
| docs/contract.md | 015fc7db00c67d7ae05decd47208deb9bf9ad27db88e05cc77d50444280674e9 |

This is bounded local primary-source inspection. No upstream remote/public contract
URL was configured in that checkout; this is not public-upstream verification.
No code was copied, dependency selected, adapter built or sibling changed.

## Observed mapping

| Boundary | Delivered Dreamblast | Observed LibFuturo contract and fit |
|----------|----------------------|-------------------------------------|
| Instance/ownership | Opaque serialized handles, copied content/output, static identity strings; host clears destroyed aliases | Similar opaque/host-owned concepts. Shared design concepts are useful but not adoption evidence. |
| Profile | Named 256-byte initialized SH-4 diagnostic window | No Dreamcast profile observed in current header/dispatcher. This diagnostic is not a retail console profile. |
| Work/time | Retired instructions, fixed cap and zero overshoot; pending branch survives boundaries | Synthetic steps could be a narrow proposed diagnostic unit. Frames and NES-specific finer ticks do not supply a Dreamcast clock contract. No mapping selected. |
| Load/reset/refusal | Bounded copied image with explicit load/entry, exact refused-session preservation; reset restores retained accepted content | Contiguous load/config request and successful-load session replacement exist. No standalone reset declaration was observed in the header; retained-image reset is not assumed mapped. |
| Inspection/snapshots | CPU/RAM diagnostic copies; no capture/restore or portable state format | Optional opaque snapshots are profile-specific. db_inspect is not equivalent to a full machine snapshot or save import. |
| Controls | Physical/logical input unsupported in this milestone | Current lf_input has a button mask without analog fields. Future Dreamcast axes/triggers/topology require truthful representation. |
| Disc/media | No disc or persistent-media API implemented | One contiguous content span and profile media copy/import do not provide general sector request/completion, eject or swap. |
| A/V | No raw video/audio or presentation qualification | Software formats and caller-owned audio/video buffers exist, but Dreamcast cadence, scanout, audio/device timing and consumer behavior remain untested. |
| VMU/persistence | Unsupported; RAM copies are not save media | Existing profile-defined media/snapshot qualifications do not qualify per-VMU identity, LCD or standalone execution. |
| ABI/security | Experimental source API; valid native pointers required | Also experimental source contract, not stable ABI or sandbox. Matching styles do not establish compatibility. |

The seed's informal load/reset wording needs this clarification: current shared
load semantics reset a profile session, but no separate reset operation was found.
The delivered native reset contract has its own tested behavior.

## Decision and promotion evidence

**No LibFuturo dependency or adapter is selected.** Continue with the truthful native
API. A future narrow diagnostic adapter would need an agreed profile/work unit and
an independent installed consumer proving exact semantics and exclusions. A
successful build alone would establish neither Dreamcast fit nor a playable route.

General adoption needs actual analog/topology, sector/completion/replacement, A/V
cadence, VMU identity and snapshot requirements from selected Dreamcast software.
Do not relabel Dreamcast time as NES time, lose analog input or flatten drive
semantics to make an adapter compile. Shared changes remain proposals until selected.

Public Dreamcast consumer requirements are independently grounded by
[KOS controller fields](https://kos-docs.dreamcast.wiki/structcont__state__t.html),
[GD-ROM operations](https://kos-docs.dreamcast.wiki/group__gdrom.html) and
[audio driver boundaries](https://kos-docs.dreamcast.wiki/group__audio__driver.html).
These SDK interfaces are useful evidence, not complete hardware specifications.
