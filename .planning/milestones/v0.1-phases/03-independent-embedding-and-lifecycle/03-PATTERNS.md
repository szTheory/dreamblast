# Phase 3 implementation patterns

Discovery: existing project evidence and supplied CMake research are sufficient;
no additional library choice, dependency or source research is required. Graph
context is disabled. Agent-skill configuration is empty; no project skill directory
was present. Reuse the existing strict C17/static-library/Python/CTest toolchain.

| File | Closest existing pattern | Required application |
|---|---|---|
| include/dreamblast/dreamblast.h | Existing status, ownership and refusal comments | Add revision 3/reset/identity; preserve explicit native-pointer and serialized-call obligations. |
| src/dreamblast.c | contains preflight, owned fixed RAM, copied snapshots | Split runtime initialization from reset-image storage; fully validate before mutation, use bounded per-instance image storage. |
| tests/test_api.c | CHECK macro remains active independent of NDEBUG | Extend exact status/output/ownership checks; compare snapshot fields, not padding. |
| tests/consumer/main.c | Existing original authored mailbox bytes and literal expected 42 | Standalone C17 executable using public header only; distinct instance programs and literal expectations, identity gate before work. |
| tests/consumer/CMakeLists.txt | Existing db_strict C17 policy | Independent find_package(Dreamblast CONFIG REQUIRED), link Dreamblast::Core, require externally pinned identity and prefix containment. |
| CMakeLists.txt | Existing static core and CTest wiring | Built-in GNUInstallDirs/package helpers, minimum 3.26, EXPORT_NAME Core, install interfaces and new required test. |
| cmake/DreamblastConfig.cmake.in | New package seam described by supplied CMake research | PACKAGE_INIT/relative exports/version helper; package/native/generated metadata share actual per-configuration identity. |
| tests/test_package.py | Existing isolated Python guest/provenance tests | Standard-library subprocess/tempfile/pathlib/shutil; bounded children, isolated consumer copies, exact status/message negatives. |
| scripts/check.sh | Required-suite inventory plus ctest --no-tests=error | Add installed_consumer to required inventory; preserve existing suites and disabled-test rejection. |
| README.md | Existing explicit diagnostic qualification limits | Add concrete local install/consume/reset contract and limits; omit private locators and publication claims. |

Native interface: db_status db_reset(db_machine *machine) and
const char *db_build_identity(void). The latter is immutable library-lifetime text;
neither operation introduces clocks/files or durable writes into the machine.
Reset NULL/unloaded returns DB_INVALID_ARGUMENT unchanged. Successful reset restores
accepted copied bytes/address/entry and initial registers, with zero retired work,
cleared pending target and no surviving guest RAM writes outside the image.

Package interface: target Dreamblast::Core, variable Dreamblast_BUILD_ID and consumer
input Dreamblast_EXPECTED_BUILD_ID. Build metadata supplies the authoritative expected
value before discovery; package success never selects its own expectation. Keep
configuration identity aligned with the installed archive, including effective flags.
Use CMAKE_CONFIGURE_DEPENDS for source hashes. Identity distinguishes artifacts and
does not establish authentication, ABI stability or hardware correctness.

Dependency graph: task 1 creates installed export/identity/consumer/harness;
task 2 needs that path and expands reset/isolation; task 3 needs both and proves
relocation plus adversarial identity behavior. Shared files require serial tasks
inside one wave/plan; no duplicate whole-core build or extra parallel lane is needed.
The tracer necessarily spans the package/API/consumer/harness seam; retaining its
single runnable path is preferable to splitting into untestable setup-only tasks.

Verification command remains `sh scripts/check.sh`. Baseline currently passes four
suites. New tests must fail before the capability is added; no source-text count
gate substitutes for the installed executable journey. No source or public-contract
implementation was changed while writing these planning artifacts.
