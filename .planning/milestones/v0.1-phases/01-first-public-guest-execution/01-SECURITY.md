# Phase 1 security dispositions

All plan threats have local implementation evidence; no high threat remains open.

| Threat | Mitigation evidence | Status |
|--------|---------------------|--------|
| T-01-01 | Subtraction-based range checks, alignment preflight, api_contract boundary/refusal/fault cases | Implemented; reviewer checks source |
| T-01-02 | 257-byte host read, million-instruction API cap, 20s CTest timeout | Implemented; broader timeout classification Phase4 |
| T-01-03 | Zero state, copied inspection/RAM, disjoint-span native precondition | Implemented and tested |
| T-01-04 | Independent42, exact child verdicts, fixture digests, three mandatory semantic controls | Implemented and observed |
| T-01-05 | Valid native pointers required; no sandbox claim | Accepted native precondition, documented |
| T-01-SC | No downloaded/installed packages or external runtime dependencies | Not applicable to an install-free build |
