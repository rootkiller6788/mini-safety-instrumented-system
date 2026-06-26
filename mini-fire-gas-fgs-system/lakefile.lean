import Lake
open Lake DSL

/-!
  # mini-fire-gas-fgs-system — Lake Build Configuration
  
  Fire & Gas Detection Safety System formalized in Lean 4.
  
  ## References
  - ISA TR 84.00.07:2018 — FGS Effectiveness Evaluation
  - NFPA 72:2022 — Fire Alarm and Signaling Code
  - NFPA 15:2022 — Water Spray Fixed Systems
  - NFPA 12:2022 — CO2 Extinguishing Systems
  - NFPA 2001:2022 — Clean Agent Systems
  - IEC 61508:2010 — Functional Safety of E/E/PE Systems
  - IEC 61511:2016 — SIS for Process Industry
  - ISA 18.2:2016 — Alarm Management
  - UK HSE — ALARP Framework (R2P2)
  
  ## Knowledge Coverage
  - L1: Core definitions (detector types, hazard types, voting, alarms, SIL)
  - L2: Core concepts (voting logic, alarm lifecycle, suppression design)
  - L3: Engineering structures (coverage grid, C&E matrix, alarm state machine)
  - L4: Engineering laws/standards (NFPA 72/15/12/2001, ISA 18.2, IEC 61508/61511)
  - L5: Proof techniques (induction, case analysis, constructive, combinatorial)
  - L6: Canonical examples (#eval verification)
  - L7: Industrial applications (offshore FGS, refinery tank farm, process area)
  - L8: Advanced topics (dispersion modeling, coverage optimization, CBA)
  - L9: Research frontiers (documented)
-/

package «mini-fgs» where
  -- Fire & Gas System formal verification package

@[default_target]
lean_lib «FgsFormal» where
  -- All Lean source files under FgsFormal/ directory
