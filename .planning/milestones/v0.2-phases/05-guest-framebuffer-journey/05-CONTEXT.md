# Phase 5: Guest Framebuffer Journey - Context

Gathered2026-11-09. Ready for planning. Auto-discussion under owner instruction.

<domain>
## Phase Boundary
Deliver the new direct-load scene profile and original guest-to-VRAM-to-public
snapshot path. Current diagnostic remains valid. No input/audio/host presentation
is implemented by this phase; those remain phases6/7.
</domain>

<decisions>
## Implementation Decisions

### Profile and guest origin
- **D-01:** Preserve DB_PROFILE_ID and its 256-byte diagnostic semantics; add a
  separately named direct-load scene profile, 16MiB mainRAM and8MiB rawP2VRAM.
  Allocate large storage only for that profile and cap images to64KiB. Initialize
  documented test state, not retail reset. No arbitrary aliases/devices.
- **D-02:** Use real guest CPU stores to rawVRAM and selected PVR scanout registers.
  Fixed320x240progressiveRGB565; two guest-written pages must be independently
  selected through FB_ADDR. No host-made pixels, copied external code or assets.
- **D-03:** Add only sourced literal loads, T flag and conditional loops required
  by the original word-listed guest; preserve delayed flow, zero overshoot and
  faulting-instruction atomicity. Inspectable T state must have defined semantics.

### Public output and source API
- **D-04:** Add bounded caller-owned raw RGB565 little-endian framebuffer snapshots
  with width/height/stride/format, source revision/retired work and valid length.
  Repeated snapshots are observations, not newly timed frames. Guest VRAM/PVR
  writes change source revision; no fabricated60Hz/VBlank/cycle or freshnessclaim.
- **D-05:** Full access/output preflight before mutation. Refused output leaves
  all caller bytes/metadata unchanged; disabled display has explicit no-output
  status. Unsupported register/access/format/range is explicit, not stalepixels.
  Current API is experimental; increment revision once as needed and update all
  actual consumers/protocol policy consistently while preserving diagnosticbehavior.

### Verification, rights and dependencies
- **D-06:** Original handwritten SH4 words/literals and standard-library encoder,
  exact recipe/digests/expectations and item rights. No SHcrosscompiler, fixture
  download, protected content, library/runtime dependency or siblingchange.
- **D-07:** Start with a red actual public-API guest→two-page snapshot tracer;
  assert independent literal/full-frame pixels, page selection, guest mutation,
  loop/budget behavior, no-output/mode/capacity/range/fault postconditions. Retain
  required old suites. Run canonical Release plus isolated DebugASan+UBSan and
  relevant installed/public-API checks. No manualUAT is needed for this headlessslice.

### Builder discretion
Exact function/struct names, internal storage split, fixture listing organization
and test implementation are reversible builder choices within these constraints.
</decisions>

<canonical_refs>
AGENTS.md; .planning/AUTONOMY.md; .planning/ROADMAP.md; REQUIREMENTS.md;
.planning/research/SCENE-CPU-VIDEO.md, SCENE-SUMMARY.md, SCENE-SOURCE-CHECKS.md;
include/dreamblast/dreamblast.h; src/dreamblast.c; tests/test_api.c;
tests/test_guest.py; tests/test_package.py; tools/check.py; tools/measure.py.
</canonical_refs>

## Fan-out and adversarial synthesis
The phase's discussion uses the three specialist SCENE-* research passes plus
independent synthesis/adversarial review. Relevant lenses were CPU/bus/PVR,
portable API/lifecycle, security/rights, adopter value, testing and deliverycost.
Selected: direct framebuffer over fakehostscene/full3D; separateprofile over
silently broadening oldprofile; original words over addedtoolchain/dependencies;
snapshot/APIcopy over inventedtiming/borrowedlifetimes. Source checkedcurrent
KOS+Renesas; PVR mode observations remain software evidence, not manufacturer
hardware qualification. Further broad research would not change these choices.

## Existing Code Insights
Reuse explicit public ownership and budget contracts, bytewise little-endian
access, copied resetimage, fresh isolated CTest/installed consumer, provenance
policy and strict standard-library report validators. Add new implementation and
recipe inputs to source/config and verification identities where actually used.

<deferred>
Input/audio device subset, original interactive loop, nativehost and end-to-end
qualification remain later selected phases. Full3D/MMU/cache/console reset and
clock-accurate scheduling are outside this milestone.
</deferred>
