import Lake
open Lake DSL

/-!
# IEC 61511 SIS Process Industry — Lean 4 Formalization

## Package Structure

- `IEC61511/` — Core Lean 4 library
  - Sil.lean — SIL definitions and properties (L1)
  - SFF.lean — Safe Failure Fraction (L1)
  - DemandMode.lean — Demand mode classification (L2)
  - VotingArch.lean — Voting architectures MooN (L3)
  - ArchitecturalConstraints.lean — IEC 61508-2 Tables 2&3 (L4)
  - PFDavg.lean — PFD_avg computational formulas (L5)
  - ProofTest.lean — Proof test interval optimization (L5)
  - SIF.lean — Safety Instrumented Function verification (L6)
  - LOPA.lean — Layer of Protection Analysis (L7)
  - Markov.lean — Markov reliability models (L8)
  - Reliability.lean — Failure rate and availability models (L8)
  - HazardAnalysis.lean — HAZOP/LOPA integration (L7)
  - Examples.lean — #eval examples (L6)
  - Applications.lean — Industrial application scenarios (L7)
  - ResearchFrontiers.lean — Research topics (L9)

## Dependencies

This package uses only Lean 4 core (`Init`).
No external dependencies (mathlib not required).

## Reference Standards

- IEC 61511-1:2016 — Framework, definitions, system, hardware and software requirements
- IEC 61511-2:2016 — Guidelines for the application of IEC 61511-1
- IEC 61511-3:2016 — Guidance for the determination of the required SIL
- IEC 61508-2:2010 — Requirements for E/E/PE safety-related systems
- IEC 61508-6:2010 — Guidelines on the application of IEC 61508-2 and IEC 61508-3
- IEC 61508-7:2010 — Overview of techniques and measures
-/

package «IEC61511» where

@[default_target]
lean_lib «IEC61511»
