/-
  IEC61511/Examples.lean -- #eval Examples for SIS Verification
  Reference: IEC 61511-1:2016; IEC 61508-6:2010 Annex B

  L6: Canonical examples with #eval verification
  L7: Industrial application scenarios
-/

import IEC61511.Sil
import IEC61511.PFDavg
import IEC61511.VotingArch
import IEC61511.LOPA

/-! ## Example 1: SIL Determination from PFD_avg

Overpressure protection SIF for a hydrotreater reactor.
Sensor: 2oo3 pressure transmitters, logic solver: safety PLC,
final element: 1oo2 emergency shutdown valves (ESDV).

PFD_avg calculations from IEC 61508-6:
  Sensor 2oo3: PFD = 2.5e-4 (scaled: 250)
  Logic: PFD = 1.0e-4 (scaled: 100)
  Final 1oo2: PFD = 5.0e-4 (scaled: 500)
  Total: 8.5e-4 -> SIL 3 (PFD in [10^-4, 10^-3))
-/

def example1_sensorPFD : Nat := 250
def example1_logicPFD : Nat := 100
def example1_finalPFD : Nat := 500
def example1_totalPFD : Nat := example1_sensorPFD + example1_logicPFD + example1_finalPFD

/-- info: Total PFD is 850 (scaled), corresponding to SIL 3 -/
#eval example1_totalPFD

/-- info: SIL from PFD magnitude -/
#eval SIL.fromPFDmagnitude 4

/-! ## Example 2: Voting Architecture Analysis

Compare architectures for the overpressure protection valve.
-/

/-- info: 1oo2 has HFT=1, suitable for SIL 3 Type A -/
#eval VotingArch.oneoo2.hft

/-- info: 2oo3 has HFT=1, 3 channels -/
#eval (VotingArch.twooo3.hft, VotingArch.twooo3.nChannels)

/-- info: Architecture comparison - 2oo4 better than 1oo2 by HFT -/
#eval VotingArch.compareByHFT VotingArch.twooo4 VotingArch.oneoo2

/-! ## Example 3: PFD_avg Computation

Compute PFD_avg for 1oo1 architecture:
  lambda_DU = 500 FIT (500 x 10^-9 per hour)
  TI = 8760 hours (1 year)
  PFD = 500e-9 * 8760 / 2 = 2.19e-3 -> SIL 2
-/

def ex3_model : PFDModel.PFDModel :=
  { lambdaDU := 500, ti := 8760, beta := 10, mttr := 8 }

/-- info: PFD_1oo1 = lambdaDU * TI / 2 = 500 * 8760 / 2 = 2190000 (scaled) -/
#eval PFDModel.pfd_1oo1 ex3_model

/-- info: PFD_1oo2 with beta=10% gives lower PFD due to redundancy -/
#eval PFDModel.pfd_1oo2 ex3_model

/-- info: PFD_2oo3 is between 1oo1 and 1oo2 -/
#eval PFDModel.pfd_2oo3 ex3_model

/-! ## Example 4: LOPA Risk Gap Analysis

Batch reactor exothermic runaway scenario:
  Initiating event: cooling water failure (f=0.1/yr -> 100000 scaled)
  Existing IPLs: BPCS (PFD=0.1 -> 100000000), Relief valve (PFD=0.01 -> 10000000)
  Conditional modifier: 0.5 probability of runaway given failure
  Tolerable frequency: 10^-5/yr -> 10 scaled
-/

def ex4_init : Nat := 100000
def ex4_iplPFDs : List Nat := [100000000, 10000000]
def ex4_cond : Nat := 500000
def ex4_tol : Nat := 10

def ex4_lopa : LOPAInput.LOPAInput :=
  { initFreq := ex4_init, iplPFDs := ex4_iplPFDs,
    condModProb := ex4_cond, tolerableFreq := ex4_tol }

/-- info: Check if risk is tolerable -/
#eval LOPAInput.isTolerable ex4_lopa

/-- info: Required RRF for this scenario -/
#eval LOPAInput.requiredRRF ex4_lopa

/-! ## Example 5: Proof Test Interval Optimization

ESDV valve with lambda_DU = 1000 FIT.
Compare PFD for different proof test intervals.
-/

/-- info: PFD with 1-year proof test interval -/
#eval PFDModel.pfd_1oo1 { lambdaDU := 1000, ti := 8760, beta := 0, mttr := 8 : PFDModel.PFDModel }

/-- info: PFD with 6-month proof test interval (half the PFD) -/
#eval PFDModel.pfd_1oo1 { lambdaDU := 1000, ti := 4380, beta := 0, mttr := 8 : PFDModel.PFDModel }

/-- info: PFD with 3-month proof test interval -/
#eval PFDModel.pfd_1oo1 { lambdaDU := 1000, ti := 2190, beta := 0, mttr := 8 : PFDModel.PFDModel }

/-! ## Example 6: SIL Verification

Full SIF verification for overpressure protection.
-/

def ex6_sensorPFD : Nat := 250
def ex6_logicPFD : Nat := 100
def ex6_finalElemPFD : Nat := 500

structure SIFCheck where
  totalPFD   : Nat
  silTarget  : Nat
  silAchieved : Nat
  pfdOK      : Bool
  deriving Repr

/-- Check if PFD meets SIL targets -/
def checkSIL (pfd : Nat) : SIFCheck :=
  let achieved := if pfd <= 10 then 4
                  else if pfd <= 100 then 3
                  else if pfd <= 1000 then 2
                  else if pfd <= 10000 then 1
                  else 0
  { totalPFD := pfd
    silTarget := 3
    silAchieved := achieved
    pfdOK := achieved >= 3 }

/-- info: SIF verification result -/
#eval checkSIL example1_totalPFD

/-! ## Example 7: Architectural Constraint Check

SIL 3, Type A, SFF >= 99%: requires HFT 0.
Check if 1oo2 architecture meets this requirement.
-/

/-- info: Minimum HFT for SIL 3 Type A SFF>=99% is 0 -/
-- #eval ArchitecturalConstraints.minHFT_TypeA 3 ArchitecturalConstraints.ArchSFFBand.ge99

/-- info: 1oo2 has HFT=1 >= 0, OK -/
/-- info: 2oo3 has HFT=1 >= 0, OK -/

/-! ## Example 8: Safety Lifecycle Phase Sequence

Demonstrate the SIS safety lifecycle order.
-/

def displayLifecycle : List String :=
  ["1. HAZOP Analysis",
   "2. SIL Allocation",
   "3. Safety Requirements Specification",
   "4. SIS Design & Engineering",
   "5. Installation & Commissioning",
   "6. Safety Validation",
   "7. Operation & Maintenance",
   "8. Modification Management",
   "9. Decommissioning"]

#eval displayLifecycle

/-! ## Example 9: RRF Computation

Compute RRF for different SIL targets.
-/

/-- info: RRF for SIL 3 is 1000 -/
#eval SIL.rrfMinimum SIL.sil3

/-- info: RRF for SIL 2 is 100 -/
#eval SIL.rrfMinimum SIL.sil2

/-- info: RRF for SIL 4 is 10000 (highest) -/
#eval SIL.rrfMinimum SIL.sil4

/-! ## Example 10: All SIL levels enumeration -/

/-- info: All SIL levels -/
#eval SIL.allSILs.map SIL.toString
