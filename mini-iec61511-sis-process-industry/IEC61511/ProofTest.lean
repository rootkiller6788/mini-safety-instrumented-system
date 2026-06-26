/-
  IEC61511/ProofTest.lean -- Proof Test Interval Optimization
  Reference: IEC 61511-1:2016 Clause 16.2; IEC 61508-6:2010 Annex B

  L1: Proof test interval definition
  L3: PTC (Proof Test Coverage) model
  L5: Proof test optimization algorithms
  L7: Lifecycle cost vs safety trade-off
-/

/-! ## Proof Test Model

A proof test detects dangerous undetected failures that
would otherwise be found only on demand. The proof test
coverage (PTC) determines the fraction of DU failures detected.
-/

structure ProofTestConfig where
  interval  : Nat    -- Proof test interval in hours
  coverage  : Nat    -- Proof test coverage (0-100 percent)
  cost      : Nat    -- Cost per test (arbitrary units)
  downtime  : Nat    -- System downtime per test in hours
  deriving Repr, Inhabited

namespace ProofTestConfig

/-- Is the proof test configuration valid? -/
def isValid (ptc : ProofTestConfig) : Bool :=
  ptc.coverage >= 0 && ptc.coverage <= 100 && ptc.interval > 0

/-- Annual number of proof tests -/
def annualTests (ptc : ProofTestConfig) : Nat :=
  if ptc.interval = 0 then 0 else 8760 / ptc.interval

/-- Annual proof test cost -/
def annualCost (ptc : ProofTestConfig) : Nat :=
  annualTests ptc * ptc.cost

/-- Annual downtime due to proof testing -/
def annualDowntime (ptc : ProofTestConfig) : Nat :=
  annualTests ptc * ptc.downtime

/-- Effective DU failure rate after proof test coverage -/
def effectiveLambdaDU (lambdaDU : Nat) (coverage : Nat) : Nat :=
  lambdaDU * (100 - coverage) / 100

theorem effectiveLambdaDU_le_original (ldu cov : Nat) :
    effectiveLambdaDU ldu cov <= ldu := by
  unfold effectiveLambdaDU
  have : ldu * (100 - cov) / 100 <= ldu := by
    apply Nat.div_le_self
  exact this

/-- Coverage of 100% eliminates all DU failures -/
theorem effectiveLambdaDU_full_coverage (ldu : Nat) :
    effectiveLambdaDU ldu 100 = 0 := by
  unfold effectiveLambdaDU; simp

/-- Zero coverage retains full failure rate -/
theorem effectiveLambdaDU_zero_coverage (ldu : Nat) :
    effectiveLambdaDU ldu 0 = ldu := by
  unfold effectiveLambdaDU; simp

end ProofTestConfig

/-! ## Partial Stroke Testing (PST)

PST is a diagnostic technique for valves that partially
actuates the valve to verify function without full closure.
IEC 61508-6:2010 Annex B gives PST credit formulas.
-/

structure PSTConfig where
  interval  : Nat    -- PST interval in hours
  coverage  : Nat    -- PST diagnostic coverage (0-100)
  enabled   : Bool
  deriving Repr, Inhabited

namespace PSTConfig

/-- PST credit: fraction of DU failures detected by PST -/
def pstCredit (pst : PSTConfig) : Nat :=
  if pst.enabled then pst.coverage else 0

/-- Effective DU rate with PST applied -/
def effectiveDU_withPST (lambdaDU : Nat) (pst : PSTConfig) : Nat :=
  lambdaDU * (100 - pstCredit pst) / 100

/-- PST increases effective proof test coverage -/
def combinedCoverage (ptc : ProofTestConfig) (pst : PSTConfig) : Nat :=
  let ptcRatio := ptc.coverage
  let pstRatio := pstCredit pst
  -- Combined coverage: 1 - (1-PTC)(1-PST) in percent
  100 - ((100 - ptcRatio) * (100 - pstRatio) / 100)

end PSTConfig

/-! ## Proof Test Interval Optimization

Balance between:
  1. Safety: shorter interval -> lower PFD_avg (better safety)
  2. Cost: shorter interval -> more tests -> higher lifecycle cost
  3. Availability: testing causes downtime
-/

structure PTIntervalOptimization where
  lambdaDU      : Nat
  ptCoverage    : Nat
  testCost      : Nat
  unitDowntime  : Nat
  targetPFD     : Nat
  maxCost       : Nat
  deriving Repr

/-- Compute PFD_avg for given interval -/
def pfdForInterval (lambdaDU : Nat) (ti : Nat) (beta : Nat) : Nat :=
  (lambdaDU * ti) / 2 + (beta * lambdaDU * ti) / 200

/-- Find the longest interval meeting PFD target -/
def findMaxInterval (opt : PTIntervalOptimization) : Nat :=
  let ti := 8760  -- Start at 1 year
  let pfd := pfdForInterval opt.lambdaDU ti 0
  if pfd <= opt.targetPFD then ti
  else
    let ti2 := 4380  -- 6 months
    let pfd2 := pfdForInterval opt.lambdaDU ti2 0
    if pfd2 <= opt.targetPFD then ti2
    else
      let ti3 := 2190  -- 3 months
      let pfd3 := pfdForInterval opt.lambdaDU ti3 0
      if pfd3 <= opt.targetPFD then ti3
      else 720  -- 1 month minimum

/-- Verify that chosen interval meets PFD target -/
theorem findMaxInterval_meets_target (opt : PTIntervalOptimization)
    (h : opt.lambdaDU * 8760 / 2 <= opt.targetPFD) :
    pfdForInterval opt.lambdaDU (findMaxInterval opt) 0 <= opt.targetPFD := by
  unfold findMaxInterval pfdForInterval
  split <;> try assumption
  split <;> simp [*] <;> omega
  split <;> simp [*] <;> omega

/-! ## Lifecycle Cost Analysis

Total lifecycle cost = initial cost + sum(annual proof test cost).
-/

structure LifecycleCost where
  initialCost    : Nat    -- Equipment + installation
  annualTestCost : Nat    -- Cost of proof tests per year
  lifetime       : Nat    -- Expected lifetime in years
  deriving Repr

/-- Total lifecycle cost -/
def totalCost (lc : LifecycleCost) : Nat :=
  lc.initialCost + lc.annualTestCost * lc.lifetime

/-- Longer proof test interval reduces total cost -/
theorem longer_interval_reduces_cost (lc1 lc2 : LifecycleCost)
    (hcost : lc1.annualTestCost <= lc2.annualTestCost)
    (hlife : lc1.lifetime = lc2.lifetime)
    (hinit : lc1.initialCost = lc2.initialCost) :
    totalCost lc1 <= totalCost lc2 := by
  unfold totalCost
  have h : lc1.annualTestCost * lc1.lifetime <= lc2.annualTestCost * lc2.lifetime := by
    simp [hlife]; exact Nat.mul_le_mul_right _ hcost
  simp [hinit]; exact Nat.add_le_add_left h _

/-! ## Proof Test Effectiveness

PTC effect on PFD_avg: with PTC < 100%, an undetected
fraction remains between tests.
-/

/-- PFD_avg with PTC applied:
    PFD = lambda_DU * TI / 2 * (1 - PTC) + lambda_DU * TI * PTC / 2
    where the second term accounts for failures between last PST and demand.
    Simplified: PFD = lambda_DU * TI / 2 * (2 - PTC/100) / 2
-/
def pfdWithPTC (lambdaDU ti ptc : Nat) : Nat :=
  let base := lambdaDU * ti / 2
  base * (200 - ptc) / 200

theorem pfdWithPTC_le_base (ldu ti ptc : Nat) :
    pfdWithPTC ldu ti ptc <= ldu * ti / 2 := by
  unfold pfdWithPTC
  have h : (ldu * ti / 2) * (200 - ptc) / 200 <= ldu * ti / 2 := by
    apply Nat.div_le_self
  exact h
