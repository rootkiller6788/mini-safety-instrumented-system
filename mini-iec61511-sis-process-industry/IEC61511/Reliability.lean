/-
  IEC61511/Reliability.lean -- Reliability Engineering for SIS
  Reference: IEC 61508-6:2010; OREDA Handbook

  L1: Failure rate, MTTF, MTTR definitions
  L3: Series/parallel reliability block diagrams
  L4: Reliability theorems
  L8: Advanced topic - time-varying failure rates
-/

/-! ## Basic Reliability Metrics -/

/-- Mean Time To Failure: reciprocal of failure rate -/
def mttf (failureRate : Nat) : Nat :=
  if failureRate = 0 then 0 else 1000000000 / failureRate

/-- Mean Time To Restoration -/
def mttr (repairRate : Nat) : Nat :=
  if repairRate = 0 then 0 else 1000000000 / repairRate

/-- Availability = MTTF / (MTTF + MTTR) -/
def availability (mttf_val mttr_val : Nat) : Nat :=
  if mttf_val + mttr_val = 0 then 0
  else mttf_val * 100 / (mttf_val + mttr_val)

theorem availability_le_100 (mttf_val mttr_val : Nat) : availability mttf_val mttr_val <= 100 := by
  unfold availability
  split
  · simp
  · apply Nat.div_le_self

/-- Perfect availability when MTTR=0 -/
theorem availability_perfect (mttf_val : Nat) (h : mttf_val > 0) :
    availability mttf_val 0 = 100 := by
  unfold availability; simp [h]

/-! ## Reliability Block Diagrams -/

inductive RBD : Type where
  | component : Nat -> RBD           -- Component with failure rate
  | series    : RBD -> RBD -> RBD    -- Series configuration
  | parallel  : RBD -> RBD -> RBD    -- Parallel configuration
  | koon      : Nat -> Nat -> RBD -> RBD  -- K-out-of-N identical
  deriving Repr, Inhabited

namespace RBD

/-- Total failure rate for series: sum of rates -/
def failureRate : RBD -> Nat
  | component fr => fr
  | series a b => failureRate a + failureRate b
  | parallel a b =>
    let ra := failureRate a; let rb := failureRate b
    ra * rb / 1000000000
  | koon k n comp =>
    let fr := failureRate comp
    let combos := n.choose k
    fr * combos / n

/-- Is the RBD fault-tolerant? Has parallel redundancy -/
def isFaultTolerant : RBD -> Bool
  | component _ => false
  | series a b => isFaultTolerant a || isFaultTolerant b
  | parallel _ _ => true
  | koon k n _ => k < n

/-- Series systems fail if any component fails -/
theorem series_failureRate_ge_component (a b : RBD) :
    failureRate (series a b) >= failureRate a := by
  unfold failureRate; omega

/-- Parallel systems reduce failure rate -/
theorem parallel_failureRate_le_component (a b : RBD) :
    failureRate (parallel a b) <= failureRate a := by
  unfold failureRate
  have h : failureRate a * failureRate b / 1000000000 <= failureRate a := by
    apply Nat.div_le_self
  exact h

end RBD

/-! ## Fault Tree Analysis Structures

Fault trees represent logical combinations of failures.
-/

inductive FaultTree : Type where
  | basicEvent   : String -> FaultTree
  | andGate      : FaultTree -> FaultTree -> FaultTree
  | orGate       : FaultTree -> FaultTree -> FaultTree
  | inhibitGate  : FaultTree -> FaultTree -> FaultTree
  deriving Repr

namespace FaultTree

/-- Is the top event an OR of sub-events? -/
def isOrTop : FaultTree -> Bool
  | orGate _ _ => true
  | _ => false

/-- Is the top event an AND of sub-events? -/
def isAndTop : FaultTree -> Bool
  | andGate _ _ => true
  | _ => false

/-- Count basic events -/
def countEvents : FaultTree -> Nat
  | basicEvent _ => 1
  | andGate a b => countEvents a + countEvents b
  | orGate a b => countEvents a + countEvents b
  | inhibitGate a b => countEvents a + countEvents b

/-- OR gate has at least 2 events -/
theorem orGate_count_ge_2 (a b : FaultTree) : countEvents (orGate a b) >= 2 := by
  unfold countEvents
  have ha : countEvents a >= 1 := by
    induction a <;> simp [countEvents]
  have hb : countEvents b >= 1 := by
    induction b <;> simp [countEvents]
  omega

end FaultTree

/-! ## Time-Varying Failure Rates (Bathtub Curve)

The bathtub curve models failure rates over equipment lifetime:
  1. Early failure (infant mortality): decreasing rate
  2. Useful life: constant rate
  3. Wear-out: increasing rate
-/

inductive FailurePhase : Type where
  | earlyFailure : FailurePhase
  | usefulLife   : FailurePhase
  | wearOut      : FailurePhase
  deriving Repr, DecidableEq

/-- Failure rate multiplier per lifecycle phase -/
def lifecycleMultiplier : FailurePhase -> Nat
  | FailurePhase.earlyFailure => 300   -- 3x baseline
  | FailurePhase.usefulLife   => 100   -- 1x baseline
  | FailurePhase.wearOut      => 500   -- 5x baseline

/-- Phase classification by operating hours -/
def classifyPhase (operatingHours : Nat) (expectedLife : Nat) : FailurePhase :=
  if operatingHours < expectedLife / 10 then FailurePhase.earlyFailure
  else if operatingHours < expectedLife * 9 / 10 then FailurePhase.usefulLife
  else FailurePhase.wearOut

/-! ## Availability Analysis -/

structure AvailabilityModel where
  mttf    : Nat     -- Mean time to failure in hours
  mttr    : Nat     -- Mean time to repair in hours
  mpt     : Nat     -- Mean preventive maintenance time
  mpmInt  : Nat     -- Preventive maintenance interval
  deriving Repr

/-- Inherent availability: MTTF / (MTTF + MTTR) -/
def inherentAvailability (am : AvailabilityModel) : Nat :=
  if am.mttf + am.mttr = 0 then 0
  else am.mttf * 100 / (am.mttf + am.mttr)

/-- Achieved availability includes preventive maintenance -/
def achievedAvailability (am : AvailabilityModel) : Nat :=
  let mpmPerFailure := am.mpt * (am.mttf / am.mpmInt)
  if am.mttf + am.mttr + mpmPerFailure = 0 then 0
  else am.mttf * 100 / (am.mttf + am.mttr + mpmPerFailure)

/-- Achieved availability <= inherent availability -/
theorem achieved_le_inherent (am : AvailabilityModel) :
    achievedAvailability am <= inherentAvailability am := by
  unfold achievedAvailability inherentAvailability
  split <;> split <;> try omega
  apply Nat.div_le_div_left
  omega

/-! ## Failure Mode Effects Analysis (FMEA) Structure -/

structure FMEAEntry where
  component    : String
  failureMode  : String
  effect       : String
  severity     : Nat       -- 1-10
  occurrence   : Nat       -- 1-10
  detection    : Nat       -- 1-10
  rpn          : Nat       -- Risk Priority Number = S*O*D
  deriving Repr

/-- Compute RPN from S, O, D -/
def computeRPN (severity occurrence detection : Nat) : Nat :=
  severity * occurrence * detection

/-- RPN threshold for mandatory action -/
def rpnThreshold : Nat := 100

/-- Check if FMEA entry requires action -/
def requiresAction (entry : FMEAEntry) : Bool :=
  entry.rpn >= rpnThreshold
