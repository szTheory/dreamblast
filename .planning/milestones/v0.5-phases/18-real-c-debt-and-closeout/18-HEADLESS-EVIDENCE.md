# Plan 18-06 headless evidence

**Frozen ref:** 3f78d9a92a18fffa48fac13b880e6f82b8144294
**Core identity:** dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43
**Core SHA-256:** f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769
**Core source lines:** 2,294 / 2,517

The non-planning tracked tree matches the frozen ref. The public-text controls
and pinned 167-file vector verification passed. Full Release and Clang/Debug
sanitizer checks used the same 140-entry verification-source set; the sorted
source-set digest is f7c4628169a3886fd33a6c206ee4fc08513f70140f49a801aed493c9268800bd.
The full reports and copied controls are retained under
build-p18/plan18-06/evidence/.

## Portable and full checks

| Configuration | Outcome | Required cases | Check time | Test time | Build identity | Archive SHA-256 |
|---|---|---:|---:|---:|---|---|
| Clean detached clone, Release portable | passed | 36/36 | 43.050 s | 38.335 s | dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43 | 31e43c60a4c6477080c4d5d36ae13d664b946a74626db42212faa3414223d243 |
| Full Release | passed | 50/50 | 51.815 s | 46.530 s | dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43 | 89f0618ce0cb9ba0852337e7185afd136be0c32d3f7157d979bacd21cc95726e |
| Clang/Debug with sanitizers | passed | 50/50 | 83.135 s | 78.820 s | dreamblast-8738a2d7d420e6b74d75802813245178ee8cdb30520b7b45209a1acbecd1c3e0 | b273ce7c58d60df09a49cb599978729aa99f64f36856bb86633020c02d273141 |

Exact local check configurations, each run with CTEST_PARALLEL_LEVEL=1:

- Clean clone: DREAMBLAST_BUILD_DIR=build-p18-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable; Release, portable tier.
- Full Release: DREAMBLAST_BUILD_DIR=build-p18-final-release sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF; AppleClang 21.0.0, Release, full tier, sanitizers off.
- Sanitizer: DREAMBLAST_BUILD_DIR=build-p18-final-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON; Clang 21.0.0, Debug, full tier, sanitizers on.

The full configurations use the same 344-entry required-control ledger,
SHA-256 4a7c2b671caa618df2b52f5c3972af7ed0db873c52d757c56be61503d21b5807.
The portable clone was detached at the frozen ref and had no retained toolchain
or build directory. It passed the portable tier only.

The full Release and sanitizer JUnit reports each show passing executions for
integer_vectors, outside_program_admission, outside_program_run and
outside_program_consumers. The vector run judged 151 files: 57,897 admitted and
17,603 excluded records; the 16-file input-only census remains separate at
4,006 admitted and 3,994 excluded. The full B9 reconciler passed with 109
candidate forms, 167 manifest files and zero unresolved forms on the final
Release harness.

Named vector controls rejected wrong_register, missing_access and extra_access.
The outside-program run rejected wrong_byte, missing_output, extra_byte,
wrong_retired, wrong_bit_rate, wrong_final_register, return_alone and
wrong_profile. Installed and relocated outside consumers both received the
15-byte greeting; their wrong-byte, missing-output, extra-byte, image-size and
image-path controls each failed for the named reason. The CTest suites and the
required-control ledger passed in both full configurations.

The compiled guest, interactive guest and paced guest image and manifest
hashes match between Release and sanitizer reports:

| Guest lane | Image SHA-256 | Manifest SHA-256 | Installed/relocated result |
|---|---|---|---|
| Compiled guest | 4af23063b51d23b4c88049e29d4a226460f814550990cdb2cd7f532fad998b87 | ae61109faa7a177ad4ec6c265232327c35ce90fd081da26eb27e532f3cbed022 | passed / passed |
| Interactive guest | f43c3ce1707586e77ef7bea61cbba9e66a45c52040b4e5b46c0425e65dc02d72 | 741b4296ccdfa1b1721bd48f1c93f8bb68e4d4e357bfb0211b69de54810d7bda | passed / passed |
| Paced guest | 33108bf5d4f32ec16fe8f90b62152f21c981fa1285f117196b84960a51afc64d | 36b8fe9eea5da17055a400eadf24e57cde817f967a7852061affe94e389cd197 | passed / passed |

The compiled, interactive and paced controls also rejected their wrong-pixel
and unsupported-instruction cases; the paced controls rejected missing-tick
cases. These results are software-runner observations. The separate native
paced observation remains for Plan 18-07.

## Final GCC corpus

The final Release runner was 52,128 bytes with SHA-256
5197a319b29439f2d0cd5b097253903453ada29a6005c10d5ec73503f5e137ef and the
frozen Core identity above. It used the retained 107,200,820-byte pinned GCC 16.2.0 archive and
SH-4 Binutils 2.47. Archive SHA-512 is
c51c30ca7422d0cbecf504b2e0f33c3aca31e0f90a76b65217f465163fa6fa17b3f5de39e145c47e5bab90ac0ce7fff3b03c8d553ae36e01faaea5a50f8648d1.
The run took 60.441 seconds and completed the exact 1,692-case manifest at
both optimization levels. The first-run floors match the reviewed manifest:
-Os passed 1,265, skipped 348 and recorded 79 failures; -O0 passed 1,224,
skipped 372 and
recorded 96 failures. Repeat validation completed with the named budget
conflicts retained; the harness did not reclassify them as passes.

The two named guest faults remain unqualified. At -Os,
20090113-1.c stopped on a load from 0x8D000000; at -O0,
20020503-1.c stopped on a store to 0x90FFFF62. Both are outside the program
profile's 16 MiB RAM at 0x8C000000. Four -O0 base-budget outcomes and five
repeat-budget conflicts remain named and excluded from the pass floors. These
observations do not identify the guest programs' intent and do not justify a
Core memory-map change.

## Approved Linux portable route

The host command was python3 -I tools/linux_portable.py run --ref
3f78d9a92a18fffa48fac13b880e6f82b8144294 --scratch
build-p18/plan18-06/linux-final --record
build-p18/plan18-06/linux-final/final.json. It used the retained
Ubuntu 24.04 linux/amd64 image ID
sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f.
The base image digest was
ubuntu@sha256:168a88cc61bdd95c8f871e3903d4e0a525e340c2b28a70dadd6d1503ecc7c391.
The arm64 host ran the x86-64 container; Docker used no host mounts and disabled
container networking. GCC 13.3.0, CMake 3.28.3 and Python 3.12.3 were recorded.
The executed Release/portable check had build identity
dreamblast-08bdf9219ee906704852edd428b7893fc2e2588cbb72162c53b9eb5103236aad
and the same 140-entry source-set digest recorded above. It passed all 36
required cases with zero failures in 140.703 seconds; total driver time was
142.68 seconds. Source-bundle SHA-256 is
c8371da606d9a68935e17017fa38f31c9571edf5770e785afe9e07225458ca8c8, check
SHA-256 is 93457546e1179a677050dea7c53e7ede16cbc11ed3b0f69cc6913e9e60d8d982,
and JUnit SHA-256 is
96813eda49e9644b75605b0819813b3f8568f521c2805dc9ba7d8e861b1886af. This
closes the portable route for the frozen ref.

The first helper invocation used an empty task image cache and completed an
image build, then stopped before tests because cleanup referenced an undefined
buildx_config variable. No tests ran in that attempt. A separate retained
image with the same approved base digest and Dockerfile was used for the final
network-disabled run. The duplicate task-created image and its buildx scratch
were removed; the initial diagnostic is retained at
build-p18/plan18-06/linux/attempt-1.json. This helper cleanup defect is outside
the executed cached-image path and remains a tooling limitation.

## Retained report digests

| Evidence | SHA-256 |
|---|---|
| Portable check.json | e2973e8cee1020655af310f6834f253b2e5cb4cea7aec670d2c6e960fd71fd99 |
| Portable ctest.xml | 385319af75e139671ed2798534f85a1d802adc3d4c11d3a64f2a10c93046ef3d |
| Release check.json | 1c1d249c1af76bd3cbcba169106fb410e61181e16a3e4017e8be063d6b5d6c79 |
| Release ctest.xml | e510827e93cd064877e7e36efc78221061f996654b0783133f9100100de9fdbc |
| Release compiled controls | 95b5dc63e9b131486304ebd09c153ed571abb9a9ecb9289e5c8b73918fe8be07 |
| Release interactive controls | dd7ac8fd4ab7eeb0da5c80c9e5f1751d03ae19c23a7010c380fe8656e6437960 |
| Release paced controls | c3c4cc3763f86fcf307f272226f3a8034686281068c69a954d4c3394a5eb4094 |
| Sanitizer check.json | d7f8aaad3e123c17ffc7891a55780440a7ee762b5a45eec6b1bacfed6eece491 |
| Sanitizer ctest.xml | 9999d7805dbdaa10c6eebdf63930da1bddb912ea4d563bfe230deb6aecf2c435 |
| Sanitizer compiled controls | 9c988f169f4420ef44ad500d2ab660b04b0471626f2ed7e0f2646d9aa24dadd8 |
| Sanitizer interactive controls | de5ea38d3a6fd05c46cabcd5ed8f6e1e63ea12ad3b4d898a0b692d4fb702a018 |
| Sanitizer paced controls | 9e96f49e4c806b7b7939eb76fb96a8ab2743b0c52bec7239fd6a7fc0443f7ed4 |
| GCC final.json | de7897f54b9c20a0d26ba3a4f8bfa1da644ca5082294431f0a5c5049cbcf2cae |
| Linux final.json | c45b2e8fb9c0d2dc48f5205a1e2514ea65535b28d8d36d24700cda8f64a0f06f |
| Linux check.json | 93457546e1179a677050dea7c53e7ede16cbc11ed3b0f69cc6913e9e60d8d982 |
| Linux JUnit | 96813eda49e9644b75605b0819813b3f8568f521c2805dc9ba7d8e861b1886af |
| Preserved API-revision-3 measurement | cc82b7eb53aeff487d2e1ec76d3f8f457f4c3e8fa7a65cc7847aeb3ebb904f6f |

Reports are retained below build-p18/plan18-06. The Linux image-build cleanup
attempt is separately recorded in build-p18/plan18-06/linux/attempt-1.json.

## Closing throughput comparison

The closing A/B record is schema 2 and `qualified`. On the native arm64 host
running Darwin 25.6.0, the harness completed 10 alternating pairs for each of
three workloads. Every baseline and final sample retired exactly 500,000,000
instructions. The run took 122.170 seconds. Load averages (1/5/15 minutes)
were 3.009/3.392/4.082 before and 2.539/3.101/3.874 after.

Both arms used AppleClang 21.0.0.21000101, Release, sanitizers off, with equal
effective options: `-O3 -DNDEBUG -std=c17 -Wall -Wextra -Wpedantic -Werror`.
The baseline is API revision 5, build identity
`dreamblast-9270b099d35597a87b353909bebf1f3f016de6e713225982659f89ea0b27aa96`;
the final arm is API revision 6, frozen build identity
`dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43`.
The throughput source digest is the same for both arms:
`3195d835836a62456c4029fef6f2bb993fc074e547b56b727b98e5ba60478628`.

| Workload | Baseline median (s) | Final median (s) | Median paired final/baseline time ratio | Paired ratio range |
|---|---:|---:|---:|---:|
| diagnostic-branch | 2.2374 | 1.1503 | 0.5172 | 0.4763–0.5650 |
| interactive-neutral | 2.2370 | 1.5248 | 0.6762 | 0.6509–0.7023 |
| system-forms | 3.1402 | 1.9029 | 0.6153 | 0.5903–0.6449 |

The record's 5% measurement band means smaller changes are below the
measurement band; the contract defines no performance pass threshold. These
results describe only these deterministic workloads and builds. The record
validator and public evidence contract both passed. SHA-256 of
`docs/measurement.json` is
`e05aa548d3a1dcf0ccdf098adef5bf2eb594db8f3d32ec863f45027b23af3cd0`; the
validated copy is retained as
`build-p18/plan18-06/evidence/measurement-closing.json`. The earlier one-pair
smoke remains trial evidence only.
