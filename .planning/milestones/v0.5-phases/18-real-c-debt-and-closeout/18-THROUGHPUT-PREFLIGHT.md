# Throughput Preflight

**Status: bounded trial only. This is not a throughput qualification or a performance result.**

## Rebuilt arms

The historical revision 5 source was checked out detached at commit
`b66c819471b59fdcb64192fac05efcb418c8551b`. That commit matches the retained
Phase 15 A/A record, and the rebuilt identity matches the identity recorded
there. The revision 6 source was built from commit
`e85a2cf11acb4155dfbd74becc4c7923a0c9d57e`.

| Arm | API | Git commit | Build identity | Throughput binary SHA-256 | Core C translation units |
| --- | ---: | --- | --- | --- | --- |
| Baseline | 5 | `b66c819471b59fdcb64192fac05efcb418c8551b` | `dreamblast-9270b099d35597a87b353909bebf1f3f016de6e713225982659f89ea0b27aa96` | `150f467d3047efb3b3d712cbe3c47df1b2cbc4d49a49aee7615345c133722f73` | `src/dreamblast.c` |
| Final trial | 6 | `e85a2cf11acb4155dfbd74becc4c7923a0c9d57e` | `dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43` | `09167b40b29e7a4145adf90ca9744169da48e8666f1fbd7a0dbfaaaf2473ce2d` | `src/db_cpu.c`, `src/dreamblast.c` |

Both builds used AppleClang `21.0.0.21000101`, the `Unix Makefiles`
generator, Release configuration, and sanitizers OFF. The configured checkout
commit and measured source scope were checked before sampling. The Core source
set legitimately differs between API revisions; the actual compile database
declares one Core row for the baseline and two for the final arm, plus one
`tools/throughput.c` row per arm.

The ordered normalized Core arguments matched for both arms:

```text
<COMPILER> -I<SOURCE_ROOT>/include -I<BUILD_ROOT>/generated/Release -O3 -DNDEBUG -std=c17 -Wall -Wextra -Wpedantic -Werror -o <OUTPUT> -c <INPUT>
```

The ordered normalized `tools/throughput.c` arguments also matched:

```text
<COMPILER> -I<SOURCE_ROOT>/include -O3 -DNDEBUG -std=c17 -Wall -Wextra -Wpedantic -Werror -o <OUTPUT> -c <INPUT>
```

The normalizer selected rows by their compiled CMake target, checked every
declared translation unit and rejected duplicates or per-target option drift.
It retained compiler switches and argument order while replacing input,
output, and dependency path values with placeholders. Source and build roots
were normalized, and unrecognized absolute paths were refused. The measured
workload driver source hash was identical for both arms:
`3195d835836a62456c4029fef6f2bb993fc074e547b56b727b98e5ba60478628`.

## One-pair smoke trial

The trial ran one alternating baseline-then-final pair per workload, with
1,000,000 retired instructions per sample. It completed in 0.088 seconds on
Darwin 25.6.0, arm64, native translation. Load averages (1, 5, and 15 minutes)
were `[5.1826171875, 4.4033203125, 4.216796875]` before and after.
For every workload, each arm reported `instructions=retired=1,000,000` and
`calls=1`. Since the trial has one pair, the displayed duration is also that
arm's median, minimum and maximum.

| Workload | Input identity | Baseline seconds | Final seconds | Final / baseline time | Inverse ratio |
| --- | --- | ---: | ---: | ---: | ---: |
| `diagnostic-branch` | 4-byte embedded program, SHA-256 `1dfae308a7f817a4d025b80e7fd5c9b028b213e853ad6c91d0bed30b899bd2f7` | 0.009028750 | 0.005375250 | 0.5953482 | 1.6796893 |
| `interactive-neutral` | `case_interactive_guest_words`, 484 bytes, SHA-256 `0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007` | 0.011751833 | 0.009044625 | 0.7696353 | 1.2993168 |
| `system-forms` | 20-byte embedded forms, SHA-256 `d79299ecb43f456284fdaeedd73466eb128ca2795d5ea806ced934f9d949372c` | 0.013249125 | 0.010976875 | 0.8284981 | 1.2070034 |

“Final / baseline time” is final-arm elapsed seconds divided by baseline-arm
elapsed seconds; the inverse is the corresponding speed ratio. The record is
explicitly labeled `trial`, carries only one pair and 1,000,000 instructions,
and `--validate-record` refuses it as a qualification. A change below 5% is
below the measurement band; there is no performance pass threshold. These
single-pair timings are only evidence that revision, identity, work, inputs,
and effective options bind correctly. They do not establish relative
performance.

## Contract checks

The synthetic validator suite passed 25 controls, including mismatched API,
driver, compiler flags, generator, workload and binary identity; missing
compile coverage; wrong work counts; too few pairs or instructions; malformed
and oversized records; absolute path refusal; incorrect ratio direction;
attempted trial promotion; and actual pair-count reporting. The public-text
group passed. The one-pair JSON
record is retained as ignored local evidence for the later freeze workflow.

The source-freeze run remains outstanding: it must use at least 10 alternating
pairs and at least 500,000,000 retired instructions per sample on the final
Release artifact. Rebuild this pinned baseline and bind that final comparison
to the frozen source before publishing any measurement claim.
