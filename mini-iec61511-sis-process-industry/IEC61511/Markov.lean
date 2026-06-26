/-
  IEC61511/Markov.lean -- Markov Reliability Models for SIS
  Reference: IEC 61508-6:2010 Annex B; IEC 61511-3:2016

  L1: Markov state definitions
  L3: CTMC state-space structure
  L4: Absorbing state theorems
  L5: State classification proofs
  L8: Advanced topic - Markov chain reliability analysis
-/

/-! ## Markov State Definitions

A Continuous-Time Markov Chain (CTMC) models the SIS
transitioning between operational, degraded, and failed states.
-/

inductive MarkovState : Type where
  | ok              : MarkovState  -- All channels operational
  | degraded1       : MarkovState  -- 1 channel failed
  | degraded2       : MarkovState  -- 2 channels failed
  | failedSafe      : MarkovState  -- Failed safe (spurious trip)
  | failedDangerous : MarkovState  -- Failed dangerous (absorbing)
  | failedDetected  : MarkovState  -- Failed but detected by diagnostics
  deriving Repr, DecidableEq, Inhabited

namespace MarkovState

/-- Is this state operational? -/
def isOperational : MarkovState -> Bool
  | ok => true
  | degraded1 => true
  | degraded2 => true
  | _ => false

/-- Is this state absorbing? -/
def isAbsorbing : MarkovState -> Bool
  | failedDangerous => true
  | _ => false

/-- Is this state a safe failure? -/
def isSafeFailure : MarkovState -> Bool
  | failedSafe => true
  | _ => false

/-- Is this state detected? -/
def isDetected : MarkovState -> Bool
  | failedDetected => true
  | _ => false

/-- Ordering of degradation -/
def degradationLevel : MarkovState -> Nat
  | ok => 0
  | degraded1 => 1
  | degraded2 => 2
  | failedSafe => 3
  | failedDetected => 3
  | failedDangerous => 4

theorem operational_not_absorbing (s : MarkovState) (h : isOperational s) : Not (isAbsorbing s) := by
  unfold isOperational isAbsorbing at h
  cases s <;> simp at h

theorem absorbing_not_operational (s : MarkovState) (h : isAbsorbing s) : Not (isOperational s) := by
  unfold isAbsorbing isOperational at h
  cases s <;> simp at h

theorem failedDangerous_is_absorbing : isAbsorbing failedDangerous := by
  simp [isAbsorbing]

theorem ok_is_operational : isOperational ok := by simp [isOperational]
theorem degraded1_is_operational : isOperational degraded1 := by simp [isOperational]
theorem degraded2_is_operational : isOperational degraded2 := by simp [isOperational]

end MarkovState

/-! ## Markov Model Structure

A CTMC is defined by:
  - State space (list of states)
  - Transition rate matrix Q (Q[i][j] = rate from state i to j)
  - Initial state distribution P0
-/

structure MarkovModel where
  states      : List MarkovState
  nStates     : Nat
  transitions : List (List Nat)  -- Q matrix, flattened, scaled for Nat
  initial     : List Nat         -- Initial probability distribution (scaled)
  deriving Repr

namespace MarkovModel

/-- Number of states for M-out-of-N architecture -/
def numStatesForArch (nChannels : Nat) : Nat := nChannels + 2

theorem numStates_1oo1 : numStatesForArch 1 = 3 := by simp [numStatesForArch]
theorem numStates_1oo2 : numStatesForArch 2 = 4 := by simp [numStatesForArch]
theorem numStates_2oo3 : numStatesForArch 3 = 5 := by simp [numStatesForArch]
theorem numStates_2oo4 : numStatesForArch 4 = 6 := by simp [numStatesForArch]

/-- Generate state list for MooN architecture -/
def generateStates (nChannels : Nat) : List MarkovState :=
  let base := [MarkovState.ok]
  let degraded :=
    if nChannels >= 2 then [MarkovState.degraded1] else []
  let degraded2 :=
    if nChannels >= 3 then [MarkovState.degraded2] else []
  base ++ degraded ++ degraded2 ++
    [MarkovState.failedSafe, MarkovState.failedDangerous]

/-- Check if a model has an absorbing state -/
def hasAbsorbingState (m : MarkovModel) : Bool :=
  m.states.any MarkovState.isAbsorbing

/-- Find the index of the failed dangerous state -/
def findDangerousState (m : MarkovModel) : Option Nat :=
  m.states.findIdx? (fun s => s == MarkovState.failedDangerous)

end MarkovModel

/-! ## Transition Rate Definitions

Common failure and repair rates used in Markov models.
All rates scaled for Nat arithmetic (x10^9 for failure rates).
-/

structure TransitionRates where
  lambdaS      : Nat   -- Safe failure rate
  lambdaDD     : Nat   -- Dangerous detected failure rate
  lambdaDU     : Nat   -- Dangerous undetected failure rate
  muSD         : Nat   -- Repair rate from safe detected
  muDD         : Nat   -- Repair rate from dangerous detected
  beta         : Nat   -- CCF beta factor (x100)
  betaD        : Nat   -- CCF beta factor for diagnostics (x100)
  deriving Repr, Inhabited

namespace TransitionRates

/-- Total dangerous failure rate -/
def lambdaD (r : TransitionRates) : Nat := r.lambdaDD + r.lambdaDU

/-- Total failure rate -/
def lambdaTotal (r : TransitionRates) : Nat := r.lambdaS + r.lambdaDD + r.lambdaDU

/-- Independent failure rate (excluding CCF) -/
def lambdaInd (r : TransitionRates) (component : String) : Nat :=
  match component with
  | "S" => r.lambdaS * (100 - r.beta) / 100
  | "DD" => r.lambdaDD * (100 - r.betaD) / 100
  | "DU" => r.lambdaDU * (100 - r.beta) / 100
  | _ => 0

/-- CCF failure rate -/
def lambdaCCF (r : TransitionRates) (component : String) : Nat :=
  match component with
  | "S" => r.lambdaS * r.beta / 100
  | "DD" => r.lambdaDD * r.betaD / 100
  | "DU" => r.lambdaDU * r.beta / 100
  | _ => 0

theorem lambdaInd_CCF_sum_eq (r : TransitionRates) (comp : String) :
    lambdaInd r comp + lambdaCCF r comp = r.lambdaTotal := by
  unfold lambdaInd lambdaCCF
  split <;> unfold lambdaTotal
  · omega
  · omega
  · omega
  · simp

end TransitionRates

/-! ## Structural Properties of Markov Models

Key properties that can be proven structurally without
numerical computation.
-/

/-- Any model with at least one channel has an OK state -/
theorem has_ok_state (nCh : Nat) (h : nCh >= 1) :
    MarkovState.ok in MarkovModel.generateStates nCh := by
  unfold MarkovModel.generateStates
  simp

/-- Any model has a failed dangerous state (absorbing) -/
theorem has_failed_dangerous (nCh : Nat) :
    MarkovState.failedDangerous in MarkovModel.generateStates nCh := by
  unfold MarkovModel.generateStates
  simp

/-- The failed dangerous state is always the last operational interest -/
theorem dangerous_is_absorbing_in_model (nCh : Nat) :
    (MarkovModel.generateStates nCh).any MarkovState.isAbsorbing := by
  unfold MarkovModel.generateStates
  simp [MarkovState.isAbsorbing]
