/-
  IEC61511/SIF.lean -- Safety Instrumented Function
  Reference: IEC 61511-1:2016 Clauses 9, 10, 11

  L1: SIF structure definition
  L2: SIF lifecycle phases
  L3: Subsystem composition (sensor, logic, final element)
  L4: SIF verification against SIL target
  L6: #eval SIF verification examples
-/

/-! ## SIF Specification

A Safety Instrumented Function (SIF) is a safety function
implemented by a SIS to achieve or maintain a safe state.
-/

structure SIFSpec where
  name           : String
  targetSIL      : Nat       -- Target SIL 1-4
  sensorArch     : String    -- Voting architecture (e.g., "2oo3")
  logicArch      : String
  finalElemArch  : String
  sensorPFD      : Nat       -- Scaled PFD_avg for sensor subsystem
  logicPFD       : Nat       -- Scaled PFD_avg for logic solver
  finalElemPFD   : Nat       -- Scaled PFD_avg for final element
  proofTestInt   : Nat       -- Proof test interval in hours
  demandRate     : Nat       -- Annual demand rate
  deriving Repr, Inhabited

namespace SIFSpec

/-- Total PFD_avg of the SIF (sum of subsystems) -/
def totalPFD (sif : SIFSpec) : Nat :=
  sif.sensorPFD + sif.logicPFD + sif.finalElemPFD

/-- PFD upper bound for each SIL (scaled x10^9) -/
def silPFDlimit : Nat -> Nat
  | 1 => 10000   -- 10^-1 scaled
  | 2 => 1000    -- 10^-2 scaled
  | 3 => 100     -- 10^-3 scaled
  | 4 => 10      -- 10^-4 scaled
  | _ => 0

/-- Does the SIF meet its PFD target? -/
def pfdOK (sif : SIFSpec) : Bool :=
  totalPFD sif <= silPFDlimit sif.targetSIL

/-- Check architectural constraints (simplified) -/
def archOK (sif : SIFSpec) : Bool :=
  -- All subsystem PFDs must be positive (indicates valid configuration)
  sif.sensorPFD > 0 && sif.logicPFD > 0 && sif.finalElemPFD > 0

/-- Full SIF verification -/
def verify (sif : SIFSpec) : Bool := pfdOK sif && archOK sif

/-- SIL 1 easiest to verify -/
theorem sil1_easiest (sif : SIFSpec) (h : verify sif) : totalPFD sif <= 10000 := by
  unfold verify pfdOK at h
  have hpfd := h.1
  unfold totalPFD silPFDlimit at hpfd
  exact hpfd

/-- Total PFD >= any subsystem PFD -/
theorem totalPFD_ge_sensor (sif : SIFSpec) : totalPFD sif >= sif.sensorPFD := by
  unfold totalPFD; omega

theorem totalPFD_ge_logic (sif : SIFSpec) : totalPFD sif >= sif.logicPFD := by
  unfold totalPFD; omega

theorem totalPFD_ge_final (sif : SIFSpec) : totalPFD sif >= sif.finalElemPFD := by
  unfold totalPFD; omega

/-! ### SIF Lifecycle Phases (IEC 61511-1 Figure 7) -/

inductive LifecyclePhase : Type where
  | hazop          : LifecyclePhase
  | allocation     : LifecyclePhase
  | srs            : LifecyclePhase  -- Safety Requirements Specification
  | design         : LifecyclePhase
  | installation   : LifecyclePhase
  | validation     : LifecyclePhase
  | operation      : LifecyclePhase
  | modification   : LifecyclePhase
  | decommissioning : LifecyclePhase
  deriving Repr, DecidableEq, Inhabited

namespace LifecyclePhase

def toString : LifecyclePhase -> String
  | hazop => "HAZOP Analysis"
  | allocation => "SIL Allocation"
  | srs => "Safety Requirements Specification"
  | design => "SIS Design & Engineering"
  | installation => "Installation & Commissioning"
  | validation => "Safety Validation"
  | operation => "Operation & Maintenance"
  | modification => "Modification Management"
  | decommissioning => "Decommissioning"

/-- Which phases require Functional Safety Assessment (FSA)? -/
def requiresFSA : LifecyclePhase -> Bool
  | hazop => false
  | allocation => true
  | srs => true
  | design => true
  | installation => true
  | validation => true
  | operation => false
  | modification => true
  | decommissioning => false

/-- All phases in order -/
def allPhases : List LifecyclePhase :=
  [hazop, allocation, srs, design, installation, validation, operation, modification, decommissioning]

theorem allPhases_length : allPhases.length = 9 := by simp [allPhases]

end LifecyclePhase

/-! ### Budget Allocation Rule (35/15/50)

Standard initial allocation for PFD budget:
  Sensor: 35%, Logic Solver: 15%, Final Element: 50%
-/

def allocateBudget (totalPFD : Nat) : Nat × Nat × Nat :=
  (totalPFD * 35 / 100, totalPFD * 15 / 100, totalPFD * 50 / 100)

/-- Budget allocation sums to <= total -/
theorem allocateBudget_sum_le (total : Nat) :
    let (s, l, f) := allocateBudget total
    s + l + f <= total := by
  intro slf
  unfold allocateBudget
  omega

/-! ### SIF Operating Modes -/

inductive OperatingMode : Type where
  | energizedToTrip : OperatingMode
  | deEnergizedToTrip : OperatingMode
  deriving Repr, DecidableEq

/-- De-energized to trip is the process industry standard -/
def defaultProcessMode : OperatingMode := OperatingMode.deEnergizedToTrip

/-! ### SIF Response Time

The SIF must respond within the process safety time.
-/

structure SIFResponseTime where
  sensorTime     : Nat   -- milliseconds
  logicTime      : Nat
  finalElemTime  : Nat
  processSafetyTime : Nat  -- Maximum allowed total time
  deriving Repr

/-- Check response time within safety time -/
def responseTimeOK (rt : SIFResponseTime) : Bool :=
  rt.sensorTime + rt.logicTime + rt.finalElemTime <= rt.processSafetyTime

/-- Total response time includes all subsystem delays -/
def totalResponseTime (rt : SIFResponseTime) : Nat :=
  rt.sensorTime + rt.logicTime + rt.finalElemTime

/-! ### SIF Performance Monitoring

Key Performance Indicators for SIF in operation.
-/

structure SIFKPI where
  demands : Nat        -- Total demands
  successful : Nat     -- Successful SIF actions
  spurious : Nat       -- Spurious trips
  failures : Nat       -- Failures on demand
  deriving Repr

/-- Reliability = successful / total demands -/
def reliability (kpi : SIFKPI) : Nat :=
  if kpi.demands = 0 then 100
  else kpi.successful * 100 / kpi.demands

/-- Spurious trip rate -/
def spuriousRate (kpi : SIFKPI) (operatingHours : Nat) : Nat :=
  if operatingHours = 0 then 0
  else kpi.spurious * 1000000 / operatingHours

/-- Perfect reliability: 100% -/
theorem perfect_reliability : reliability { demands := 100, successful := 100,
    spurious := 0, failures := 0 : SIFKPI } = 100 := by
  unfold reliability; simp

end SIFSpec
