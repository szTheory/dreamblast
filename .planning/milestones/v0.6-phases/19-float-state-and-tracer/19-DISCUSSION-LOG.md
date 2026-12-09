# Phase 19: Float State and Tracer - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-05
**Phase:** 19-float-state-and-tracer
**Areas discussed:** float source, public API, FPSCR policy, evidence order, vector lane, guest, Core bound

---

Discussion used the existing v0.6 upstream game plan (four specialist reports plus an adversarial pass, 2026-12-04) under the standing AUTONOMY.md recommendation policy. Each recommendation was adopted; no question changed scope, authority, risk or cost.

## Float source
Own C17 code in src/db_fpu.c (chosen) versus a TinyEMU SoftFP copy (fallback after license decision) versus SoftFloat (rejected: makes TestFloat circular).

## Cause/flag bits
Manual clears cause at start of nine arithmetic ops; verification report prefers not modelling cause/flag. Chosen: keep LDS-written bits, no cause/flag from arithmetic, test the stale-bit pattern.

## Guest startup FPSCR
Guest sets what it needs (chosen) versus profile pre-seed (rejected: hides guest assumptions).

## Decided autonomously
[auto] [Tracer] — Q: "Which profile hosts the tracer guest?" → Selected: "scene profile with results in RAM" (reversible).
[auto] [Debt] — Q: "When is review debt triaged?" → Selected: "Phase 21 per QUAL-15" (reversible).
[auto] [Checks] — Q: "Check ordering" → Selected: "cheap checks first, native background only" (reversible).
