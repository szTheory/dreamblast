# Phase 5 existing implementation seams

- src/dreamblast.c owns opaque copied state and retained image/reset; extend its
  bounded memory helpers into profile-aware bus paths without host I/O/clocks.
- include/dreamblast/dreamblast.h is the only consumer header. New output copies
  follow db_read_memory/refused-output semantics; source API is experimental.
- CMakeLists.txt defines strict core, CTest, SDK exports and source/config identity.
  Include new actual core inputs and fixture/test registration, no foreigndeps.
- Original fixture word listing/encoder/manifest/test admission is the closest
  pattern for a reproducible scene guest with independent pixel literals.
- tests/test_api.c uses checks that survive NDEBUG. New framebuffer assertions
  should exercise actual guest stores/mode writes through public calls.
- tools/check.py requires enabled/fresh executed evidence; extend required-suites
  with real new tests. tools/measure.py source-set identity includes nestedrecipes.
- Existing runner/harness/benchmark/consumer test current API revision3. If the
  experimental contract changes, apply revision4 consistently and preserve
  original guest behavior; do not accidentally hardcode obsolete protocol policy.
