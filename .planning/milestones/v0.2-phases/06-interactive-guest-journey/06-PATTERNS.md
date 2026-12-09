# Phase6 code seams

src/dreamblast.c already centralizes profile-aware resolve_memory/read/write,
RAM-only instructionfetch, initialize/load/reset andscene-onlyallocations. Extend
those seams for narrowly selectedMaple/AICA, preservingzeroedcopiedstate and
fault-before-mutation. Currentpublic structs/layouts remain unchanged; newcalls/
structs addcopyinput andsample-time output. ExistingTstate/branches needonlyTST
if the newguestrequiresit. Existingframebuffer path mustremainrequiredregression.

Originalwordarrays+boundedstdlibencoder+strictJSON/admission+actualgeneratedbinary
execution are the closestfixturepattern. Preserveits reviewedpins in separate
newinteractivefixture tooling. Existingcanon check requiresfreshJUnit andhashes
allsource/test/recipe inputs; updateactualcoreidentityifmodularized. Currentstrict
validators/consumer requireAPI4; moveallcoherently to5 with valid-recordstale4tests.
