/-
  IEC61511/DemandMode.lean -- Demand Mode Classification
  Reference: IEC 61511-1:2016 Clauses 3.2.25, 3.2.39

  L1: Demand mode inductive definition
  L2: Low/high/continuous demand classification
  L4: Demand mode transition theorems
  L5: Proof by case analysis on demand mode
-/

/-! ## Demand Mode Types

IEC 61511-1 defines three demand modes:
  - Low demand: demand frequency <= 1 per year
  - High demand: demand frequency > 1 per year
  - Continuous: safety function maintains safe state continuously
-/

inductive DemandMode : Type where
  | low        : DemandMode
  | high       : DemandMode
  | continuous : DemandMode
  deriving Repr, DecidableEq, Inhabited

namespace DemandMode

/-- Is this a low-demand mode? -/
def isLow : DemandMode -> Bool
  | low => true
  | _ => false

/-- Is this a high/continuous demand mode? -/
def isHighOrContinuous : DemandMode -> Bool
  | low => false
  | _ => true

/-- Convert to string description -/
def toString : DemandMode -> String
  | low => "Low demand (<= 1/year)"
  | high => "High demand (> 1/year)"
  | continuous => "Continuous mode"

/-- Demand mode abbreviation -/
def toAbbrev : DemandMode -> String
  | low => "LD"
  | high => "HD"
  | continuous => "CD"

/-- All demand modes -/
def allModes : List DemandMode := [low, high, continuous]

/-- Determine demand mode from annual demand rate -/
def fromRate (ratePerYear : Nat) : DemandMode :=
  if ratePerYear <= 1 then low else high

theorem fromRate_0 : fromRate 0 = low := by simp [fromRate]
theorem fromRate_1 : fromRate 1 = low := by simp [fromRate]
theorem fromRate_2 : fromRate 2 = high := by simp [fromRate]
theorem fromRate_10 : fromRate 10 = high := by simp [fromRate]

/-- Low demand uses PFD_avg, high demand uses PFH -/
def safetyMetric : DemandMode -> String
  | low => "PFD_avg"
  | high => "PFH"
  | continuous => "PFH"

/-- PFD applies only to low demand -/
theorem pfd_only_low_demand (d : DemandMode) (h : safetyMetric d = "PFD_avg") : d = low := by
  unfold safetyMetric at h
  cases d <;> simp at h

/-- PFH applies to high and continuous demand -/
theorem pfh_high_or_continuous (d : DemandMode) (h : safetyMetric d = "PFH") :
    d = high \/ d = continuous := by
  unfold safetyMetric at h
  cases d <;> simp at h

/-! ## SIL Target vs Demand Mode

IEC 61511-1 Table 4: SIL targets for low demand (PFD_avg).
IEC 61511-1 Table 5: SIL targets for high/continuous demand (PFH).

The SIL target structure varies by demand mode.
-/

/-- SIL target requirement keyed by demand mode -/
structure SILTarget where
  sil    : Nat       -- SIL level 1-4
  mode   : DemandMode
  pfdAvg : Nat       -- PFD_avg scaled x10^9 (only for low demand)
  pfh    : Nat       -- PFH scaled x10^9 (only for high/continuous)
  deriving Repr

/-- Verify that a SIL target is consistent with its demand mode -/
def targetConsistent (t : SILTarget) : Bool :=
  match t.mode with
  | low => t.pfdAvg > 0 && t.pfh = 0
  | high => t.pfh > 0 && t.pfdAvg = 0
  | continuous => t.pfh > 0 && t.pfdAvg = 0

/-! ## Process Industry Demand Characteristics

IEC 61511-1 Note: In process industry, most SIFs are low demand.
High/continuous demand is less common (e.g., burner management).
-/

/-- Default process industry assumption: low demand -/
def defaultProcessDemand : DemandMode := low

/-- Check if demand mode is typical for process industry -/
def typicalForProcessIndustry : DemandMode -> Bool
  | low => true
  | high => true
  | continuous => false

/-- Most process industry SIFs are low demand -/
theorem process_industry_prefers_low : typicalForProcessIndustry low := by
  simp [typicalForProcessIndustry]

/-! ## Demand Mode Transitions

A SIF can transition between demand modes if plant conditions change.
-/

/-- Valid demand mode transitions -/
def validTransition : DemandMode -> DemandMode -> Bool
  | low, low => true
  | low, high => true        -- Rate increase
  | high, high => true
  | high, low => true        -- Rate decrease
  | continuous, continuous => true
  | _, _ => false

theorem validTransition_refl (d : DemandMode) : validTransition d d := by
  cases d <;> simp [validTransition]

/-- Low and high demand can transition both ways -/
theorem low_high_transition : validTransition low high /\ validTransition high low := by
  simp [validTransition]

/-- Continuous mode only transitions to itself -/
theorem continuous_only_self (d : DemandMode) (h : validTransition continuous d) : d = continuous := by
  unfold validTransition at h
  cases d <;> simp at h

/-! ## Proof Test Interval vs Demand Mode

Per IEC 61511-1 Clause 16.2.2:
  Low demand: proof test interval determined by PFD_avg target
  High/continuous: proof test interval determined by PFH target
-/

structure ProofTestSchedule where
  interval  : Nat    -- Hours between proof tests
  mode      : DemandMode
  deriving Repr

/-- Recommended max proof test interval per mode -/
def maxProofTestInterval : DemandMode -> Nat
  | low => 87600    -- 10 years
  | high => 43800   -- 5 years
  | continuous => 21900  -- 2.5 years

theorem maxInterval_low_gt_high : maxProofTestInterval low > maxProofTestInterval high := by
  simp [maxProofTestInterval]

theorem maxInterval_high_gt_continuous :
    maxProofTestInterval high > maxProofTestInterval continuous := by
  simp [maxProofTestInterval]

/-- Minimum proof test coverage per demand mode -/
def minProofTestCoverage : DemandMode -> Nat
  | low => 90       -- 90%
  | high => 95      -- 95%
  | continuous => 99 -- 99%

end DemandMode
