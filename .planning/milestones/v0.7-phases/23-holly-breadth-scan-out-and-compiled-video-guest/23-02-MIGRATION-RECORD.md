# Plan 23-02 migration record

The scratch refusal Core is a copy of src and include made at the commit below (src and include are byte-identical to the fixed phase base 367520f at that commit), with the patch below applied to src/db_holly.c. The patch is the refusal plan 23-03 lands: SPG_LOAD is refused while the SPG is stopped and FB_R_CTRL bit 23 is clear. Plan 23-03 compares its Core diff with this text. The digest is the SHA-256 of the patch text exactly as it appears between the fences (the final newline included); re-create the Core by copying src and include to a directory named orig and again to a directory named mod, applying the patch to mod with `git apply -p2` from a directory above both, and the same patch text results from `git diff --no-index orig mod`.

SOURCE 686a9de5041b4f1ea66916882741f47a242171aa
PATCH-SHA256 6b239ac26188186e1e94080c7f9180ebf1d0d28bf2974a953c94e70682165a30

```diff
diff --git a/orig/src/db_holly.c b/mod/src/db_holly.c
index 67f1aa6..375942f 100644
--- a/orig/src/db_holly.c
+++ b/mod/src/db_holly.c
@@ -78,6 +78,7 @@ static int spg_accept(const db_holly *h, int index, uint32_t value) {
  * anchor at retired + 1 (the timer's convention). */
 int holly_write(db_machine *machine, int index, uint32_t value) {
     db_holly *h = &machine->holly;
+    if (index == 7 && h->running == 0U && (machine->pvr_fb_cfg_1 & UINT32_C(0x00800000)) == 0U) return 0;
     if (index == 8 || (index >= 3 && index < 6 && (value & ~UINT32_C(0x18)) != 0U) || (index >= 6 && !spg_accept(h, index, value)))
         return 0;
     if (index == 0) h->ist &= ~value;
```

## Runs

Scratch Core build command (the suite is built straight against the scratch sources, not through CMake): `cc -std=c17 -Wall -Wextra -Wpedantic -Werror -I<scratch>/include -Ibuild-p23/generated/Release <suite> <scratch>/src/db_cpu.c <scratch>/src/db_fpu.c <scratch>/src/db_holly.c <scratch>/src/dreamblast.c -o <out>`.

RUN negatives-scratch exit=0 GROUP negatives pass checks=102 (migrated negative guest, group negatives only, scratch refusal Core)

Scratch Core re-created for these runs from `git archive` of the SOURCE commit (src and include) with the patch above applied by `git apply -p2 --directory=mod`; the recorded text hashed to the PATCH-SHA256 above and the re-created src tree was identical to the first scratch tree. All three builds used `-std=c17 -Wall -Wextra -Wpedantic -Werror` and the generated include of build-p23 (Release); the sanitizer run added `-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined`. The suite prints one `GROUP <name> pass checks=<n>` line per group; the check count below is the sum over the 16 groups.

Migrated suite (tests/test_holly_state.c at the Task 2 commit 098dab4) against the scratch refusal Core, whole suite, no arguments:

RUN migrated-scratch exit=0 PASS: holly_state video profile schedule and level-6 vblank through the public API at the declared boundaries controls=6 (16 groups, 1919 checks)

The suite at the phase base commit (git show 367520f:tests/test_holly_state.c, unmigrated) against the same scratch Core, whole suite; the first group tracer starts the SPG with FB_R_CTRL bit 23 clear, the SPG_LOAD store is refused and the first run call stops early:

RUN base-scratch exit=1 FAIL group=tracer row=call base_suite.c:196: result.stop == DB_STOP_BUDGET && result.retired == SUITE_CALL_BUDGET (no group passed; nothing past the first check of group tracer ran)

Migrated suite against the repository Core (src and include unchanged since 367520f) built with address and undefined behaviour sanitizers, whole suite:

RUN migrated-sanitizer exit=0 PASS: holly_state video profile schedule and level-6 vblank through the public API at the declared boundaries controls=6 (16 groups, 1919 checks)

Notes for the plan that lands the refusal: the migrated suite passes on the unchanged repository Core as well (the Release run of the same sources is the plan 23-02 Task 2 verification), so the migration is order-independent of the Core edit. Every guest that starts the SPG stores FB_R_CTRL with bit 23 set before its SPG_LOAD store: the tracer and bits guests by their data halfword (0x00800005), the other ten through the four-instruction prologue.
