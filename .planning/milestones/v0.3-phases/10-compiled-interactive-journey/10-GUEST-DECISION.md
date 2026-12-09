# Phase 10 Guest Decision

**Scope:** HOME-01..04 guest, CPU and public-API path.

## Recommendation

Keep the admitted 172-byte Phase 9 tracer, source, linker script, manifest and
consumer byte-for-byte immutable. Add a separately identified asset-free
interactive C fixture, linker/manifest and consumer. This supplies a new HOME
oracle without invalidating Phase 9 source hashes or moving its verified target.

Use a freestanding loop: issue the existing Maple GETCOND transaction, poll one
directional button, update guest-owned bounded `(x,y)` state, redraw a small RGB565
marker, and publish a completed-poll counter in guest RAM. Host changes input only
after observing that counter advance; repeated fixed small `db_run` budgets
continue execution to the checkpoint. Check neutral, press, release and second
press against literal state/pixel expectations. No yield ABI or frame timing.

## Minimal implementation seams

- Add `interactive.c`, a dedicated linker layout and manifest. Let
  `compiled_artifact.py` select an explicit fixture identity while retaining the
  Phase 9 default and admission path. Record independent source/tool/image/oracle
  hashes for the new fixture.
- Add `compiled_interactive.c` as a distinct installed/relocated SDK consumer.
  Reuse `db_create`, `db_load`, `db_submit_input`, bounded `db_run`,
  `db_read_memory` and `db_copy_framebuffer`; compare guest mailbox, selected
  pixels and background. Keep the existing audio regression; add no audio feature.
- Native-host qualification is pinned to a separate 484-byte hand-encoded image
  in `tools/check_host.py`. Preserve that case; add a compiled-journey case using
  this exact admitted image through `Dreamblast_GUEST_FILE` / explicit fixture
  path, with automated input, framebuffer and reset observations. Report both
  fixture identities; do not relabel the existing host result.
- In the consumer, load the same image into two machines, advance one, and prove
  the other retains its initial state/pixels. Reset the advanced machine and
  reproduce the initial result. Then submit an invalid load, verify refusal and
  unchanged snapshot/framebuffer, and continue to the next expected checkpoint.
  Seed sentinels for separately refused output-bearing calls whose API contract
  promises unchanged outputs.
- Inspect actual compiler output first. HOME-03 requires primary-manual semantics
  and independent positive/negative tests only for newly emitted integer forms.
  Reuse existing narrow support; explicitly record if no behavior is added. Keep
  unsupported stops. No FPU, broad ABI/runtime, exceptions, device protocol,
  timing, opcode novelty or audio expansion.

## Tradeoffs and footguns

Separate fixtures and consumers add driver/CMake wiring but avoid rewriting
`compiled.json`'s Phase 9 source identity, which includes `tests/consumer/compiled.c`.
Do not add modes to that consumer or replace the tracer. Keep guest state/pixel
oracles independent. The poll counter is the synchronization point: changing
input mid-iteration can expose mixed state. Bound continuation calls and retired
work so idle polling cannot become unbounded host work. A build alone is not
interaction evidence.

## Acceptance

Fresh exact-image evidence shows repeated guest-polled input changes across
bounded calls, guest-owned state/pixels, reset replay, two-instance isolation,
and refused-load preservation. The same admitted image passes installed and
relocated consumers plus installed native-host input/drawing/reset automation.
New CPU semantics have sourced positive/negative tests; otherwise record that no
new behavior was required and retain explicit unsupported results. Phase 9's
artifact and controls still pass unchanged.

`tests/test_compiled_cpu.c` cites SH-4 manual Rev. 6 §§9.6, 9.10, 9.57, 9.59.
The official [Renesas SH-4 Software Manual](https://www.renesas.com/en/document/mas/sh-4-software-manual)
contents identify BT as §9.11 and BSRF as §9.10; correct the BT citation if
retained. Phase 9 verification remains primary evidence for its fixture and
existing instruction behavior.
