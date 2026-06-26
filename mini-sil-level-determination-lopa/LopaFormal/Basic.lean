/-
  LopaFormal/Basic.lean — L1: Core Definitions
  Safety Integrity Level (SIL) determination via LOPA

  Reference: IEC 61511-3:2016 Annex F, CCPS "Layer of Protection Analysis" (2001)

  This module provides the foundational type definitions for the
  formal verification of SIL determination using Layer of Protection
  Analysis methodology. All core inductive types, structures, and
  basic operations are defined here.

  Knowledge Level: L1 (Definitions) — COMPLETE
-/

set_option pp.fieldNotation false

--------------------------------------------------------------------------------
-- L1.1: Safety Integrity Level (SIL)
--------------------------------------------------------------------------------

/-- Safety Integrity Level as defined in IEC 61511-1 Table 2.
    SIL 1-4 provide increasing levels of risk reduction.
    SIL.none represents no safety requirement.
    SIL.beyond represents risk beyond SIL 4 capability. -/
inductive SIL : Type where
  | none   : SIL
  | sil1   : SIL
  | sil2   : SIL
  | sil3   : SIL
  | sil4   : SIL
  | beyond : SIL
deriving Repr, DecidableEq, Inhabited

instance : ToString SIL where
  toString
    | SIL.none   => "None"
    | SIL.sil1   => "SIL 1"
    | SIL.sil2   => "SIL 2"
    | SIL.sil3   => "SIL 3"
    | SIL.sil4   => "SIL 4"
    | SIL.beyond => "Beyond SIL 4"

/-- Convert SIL to numeric level (0 = none, 1-4 = SIL1-4, 5 = beyond) -/
def silToNat (s : SIL) : Nat :=
  match s with
  | SIL.none   => 0
  | SIL.sil1   => 1
  | SIL.sil2   => 2
  | SIL.sil3   => 3
  | SIL.sil4   => 4
  | SIL.beyond => 5

/-- Convert Nat back to SIL (clamped to valid range) -/
def natToSil (n : Nat) : SIL :=
  match n with
  | 0 => SIL.none
  | 1 => SIL.sil1
  | 2 => SIL.sil2
  | 3 => SIL.sil3
  | 4 => SIL.sil4
  | _ => SIL.beyond

/-- The Risk Reduction Factor (RRF) ranges for each SIL per IEC 61511-1 Table 2 -/
def rrfRange : SIL → Float × Float
  | SIL.none   => (0.0, 10.0)
  | SIL.sil1   => (10.0, 100.0)
  | SIL.sil2   => (100.0, 1000.0)
  | SIL.sil3   => (1000.0, 10000.0)
  | SIL.sil4   => (10000.0, 100000.0)
  | SIL.beyond => (100000.0, 1.0e30)

def rrfToSil (rrf : Float) : SIL :=
  if rrf <= 10.0 then SIL.none
  else if rrf <= 100.0 then SIL.sil1
  else if rrf <= 1000.0 then SIL.sil2
  else if rrf <= 10000.0 then SIL.sil3
  else if rrf <= 100000.0 then SIL.sil4
  else SIL.beyond

/-- SIL level ordering (partial order by risk reduction capability) -/
def silLe (a b : SIL) : Bool :=
  silToNat a <= silToNat b

/-- SIL strict ordering -/
def silLt (a b : SIL) : Bool :=
  silToNat a < silToNat b

/-- Maximum of two SIL levels (more stringent) -/
def silMax (a b : SIL) : SIL :=
  if silToNat a >= silToNat b then a else b

/-- Minimum of two SIL levels (less stringent) -/
def silMin (a b : SIL) : SIL :=
  if silToNat a <= silToNat b then a else b

/-- Next higher SIL level -/
def silSucc (s : SIL) : SIL :=
  natToSil (silToNat s + 1)

/-- Previous lower SIL level -/
def silPred (s : SIL) : SIL :=
  let n := silToNat s
  if n > 0 then natToSil (n - 1) else SIL.none

--------------------------------------------------------------------------------
-- L1.2: Consequence Severity
--------------------------------------------------------------------------------

/-- Consequence severity categories per CCPS LOPA and IEC 61511 risk assessment -/
inductive Severity : Type where
  | negligible   : Severity
  | minor        : Severity
  | moderate     : Severity
  | major        : Severity
  | catastrophic : Severity
deriving Repr, DecidableEq, Inhabited

/-- Severity to numeric scale (0-4) for risk matrix lookup -/
def severityToNat (s : Severity) : Nat :=
  match s with
  | Severity.negligible   => 0
  | Severity.minor        => 1
  | Severity.moderate     => 2
  | Severity.major        => 3
  | Severity.catastrophic => 4

/-- Severity ordering -/
def severityLe (a b : Severity) : Bool :=
  severityToNat a <= severityToNat b

/-- Severity strict ordering -/
def severityLt (a b : Severity) : Bool :=
  severityToNat a < severityToNat b

/-- Severity label for reporting -/
def severityLabel (s : Severity) : String :=
  match s with
  | Severity.negligible   => "Negligible"
  | Severity.minor        => "Minor"
  | Severity.moderate     => "Moderate"
  | Severity.major        => "Major"
  | Severity.catastrophic => "Catastrophic"

--------------------------------------------------------------------------------
-- L1.3: Initiating Event Categories
--------------------------------------------------------------------------------

/-- Initiating event categories per CCPS LOPA Chapter 4 -/
inductive IECategory : Type where
  | genericFailure      : IECategory
  | controlLoopFailure  : IECategory
  | humanError          : IECategory
  | externalEvent       : IECategory
  | processUpset        : IECategory
  | utilityFailure      : IECategory
  | isolationFailure    : IECategory
  | corrosionErosion    : IECategory
  | vibrationFatigue    : IECategory
  | other               : IECategory
deriving Repr, DecidableEq, Inhabited

--------------------------------------------------------------------------------
-- L1.4: Independent Protection Layer Types
--------------------------------------------------------------------------------

/-- IPL types as per CCPS LOPA Table 5.1 and IEC 61511-3 F.1 -/
inductive IPLType : Type where
  | bpcsControlLoop  : IPLType
  | operatorAlarm    : IPLType
  | pressureRelief   : IPLType
  | ruptureDisk      : IPLType
  | dikeBund         : IPLType
  | flareScrubber    : IPLType
  | checkValve       : IPLType
  | sis_SIF          : IPLType
  | esdValve         : IPLType
  | firewater        : IPLType
  | firewall         : IPLType
  | gasDetection     : IPLType
  | delugeSystem     : IPLType
  | inertGasBlanket  : IPLType
  | quenchSystem     : IPLType
  | barrierWall      : IPLType
deriving Repr, DecidableEq, Inhabited

/-- Default PFD value per IPL type (IEC 61511-3 Table F.1) -/
def defaultPFD : IPLType → Float
  | IPLType.bpcsControlLoop  => 0.1
  | IPLType.operatorAlarm    => 0.1
  | IPLType.pressureRelief   => 0.01
  | IPLType.ruptureDisk      => 0.01
  | IPLType.dikeBund         => 0.01
  | IPLType.flareScrubber    => 0.01
  | IPLType.checkValve       => 0.1
  | IPLType.sis_SIF          => 0.01
  | IPLType.esdValve         => 0.01
  | IPLType.firewater        => 0.01
  | IPLType.firewall         => 0.01
  | IPLType.gasDetection     => 0.1
  | IPLType.delugeSystem     => 0.01
  | IPLType.inertGasBlanket  => 0.01
  | IPLType.quenchSystem     => 0.01
  | IPLType.barrierWall      => 0.1

/-- Categorize IPL by barrier type for bow-tie analysis (0=preventive, 2=mitigative) -/
def iplToBarrierCategory (ipl : IPLType) : Nat :=
  match ipl with
  | IPLType.bpcsControlLoop  => 0
  | IPLType.operatorAlarm    => 1
  | IPLType.pressureRelief   => 2
  | IPLType.ruptureDisk      => 2
  | IPLType.dikeBund         => 3
  | IPLType.flareScrubber    => 3
  | IPLType.checkValve       => 0
  | IPLType.sis_SIF          => 0
  | IPLType.esdValve         => 0
  | IPLType.firewater        => 3
  | IPLType.firewall         => 3
  | IPLType.gasDetection     => 1
  | IPLType.delugeSystem     => 3
  | IPLType.inertGasBlanket  => 0
  | IPLType.quenchSystem     => 3
  | IPLType.barrierWall      => 3

--------------------------------------------------------------------------------
-- L1.5: Risk Classification
--------------------------------------------------------------------------------

/-- Risk ranking per CCPS LOPA risk tolerance criteria -/
inductive RiskRank : Type where
  | acceptable    : RiskRank
  | tolerableALARP: RiskRank
  | undesirable   : RiskRank
  | intolerable   : RiskRank
deriving Repr, DecidableEq, Inhabited

/-- Risk rank ordering (acceptability decreases) -/
def riskRankToNat (r : RiskRank) : Nat :=
  match r with
  | RiskRank.acceptable     => 0
  | RiskRank.tolerableALARP => 1
  | RiskRank.undesirable    => 2
  | RiskRank.intolerable    => 3

def riskRankLe (a b : RiskRank) : Bool :=
  riskRankToNat a <= riskRankToNat b

--------------------------------------------------------------------------------
-- L1.6: Safety Lifecycle Phases
--------------------------------------------------------------------------------

/-- Safety lifecycle phases per IEC 61511-1 Figure 7 -/
inductive SafetyLifecycle : Type where
  | hazardIdentification  : SafetyLifecycle
  | riskAssessment        : SafetyLifecycle
  | silDetermination      : SafetyLifecycle
  | sisDesign             : SafetyLifecycle
  | sisInstallation       : SafetyLifecycle
  | sisValidation         : SafetyLifecycle
  | sisOperation          : SafetyLifecycle
  | sisModification       : SafetyLifecycle
  | sisDecommissioning    : SafetyLifecycle
deriving Repr, DecidableEq, Inhabited

/-- Check if a lifecycle phase occurs before another -/
def lifecycleBefore (a b : SafetyLifecycle) : Bool :=
  let n (p : SafetyLifecycle) : Nat :=
    match p with
    | SafetyLifecycle.hazardIdentification => 0
    | SafetyLifecycle.riskAssessment       => 1
    | SafetyLifecycle.silDetermination     => 2
    | SafetyLifecycle.sisDesign            => 3
    | SafetyLifecycle.sisInstallation      => 4
    | SafetyLifecycle.sisValidation        => 5
    | SafetyLifecycle.sisOperation         => 6
    | SafetyLifecycle.sisModification      => 7
    | SafetyLifecycle.sisDecommissioning   => 8
  n a < n b

--------------------------------------------------------------------------------
-- L1.7: Probability of Failure on Demand
--------------------------------------------------------------------------------

/-- Probability of Failure on Demand (PFD) with uncertainty bounds -/
structure PFD where
  value : Float
  lower : Float
  upper : Float
  valid : Bool
deriving Repr, Inhabited

/-- Create a valid PFD from a single point value -/
def pfdPoint (v : Float) : PFD :=
  { value := v, lower := v, upper := v, valid := true }

/-- Create a PFD with symmetric uncertainty -/
def pfdWithUncertainty (v : Float) : PFD :=
  { value := v, lower := v * 0.5, upper := v * 1.5, valid := true }

/-- PFD is within valid range (0, 1] -/
def pfdInRange (p : PFD) : Bool :=
  p.value > 0.0 && p.value <= 1.0 && p.valid

/-- Combine two independent PFDs (series multiplication) -/
def pfdCombine (a b : PFD) : PFD :=
  { value := a.value * b.value
  , lower := a.lower * b.lower
  , upper := a.upper * b.upper
  , valid := a.valid && b.valid
  }

/-- PFD neutral element (1.0 means no protection) -/
def pfdNeutral : PFD :=
  { value := 1.0, lower := 1.0, upper := 1.0, valid := true }

--------------------------------------------------------------------------------
-- L1.8: Event Frequency
--------------------------------------------------------------------------------

/-- Initiating event frequency [events/year] -/
structure Frequency where
  value   : Float
  lower   : Float
  upper   : Float
  credible : Bool
deriving Repr, Inhabited

/-- Frequency is credible (non-zero and within valid range) -/
def freqIsCredible (f : Frequency) : Bool :=
  f.credible && f.value > 0.0

/-- Scale frequency by a conditional modifier probability -/
def freqScale (f : Frequency) (prob : Float) : Frequency :=
  { value    := f.value * prob
  , lower    := f.lower * prob
  , upper    := f.upper * prob
  , credible := f.credible && prob > 0.0
  }

--------------------------------------------------------------------------------
-- L1.9: Reliability Data
--------------------------------------------------------------------------------

/-- Reliability data for an IPL or SIF component -/
structure ReliabilityData where
  pfd          : Float
  proofTestInt : Float
  mttfSpurious : Float
  mttfDanger   : Float
  sff          : Float
  hft          : Nat
deriving Repr, Inhabited

/-- Determine maximum SIL achievable with given HFT and SFF
    per IEC 61508-2 Table 3 (architectural constraints) -/
def architecturalSilCap (reldata : ReliabilityData) : SIL :=
  match reldata.sff, reldata.hft with
  | _, 2 => SIL.sil4
  | s, 1 => if s >= 0.9 then SIL.sil4 else if s >= 0.6 then SIL.sil3 else SIL.sil2
  | s, 0 => if s >= 0.99 then SIL.sil3 else if s >= 0.9 then SIL.sil2 else SIL.sil1
  | _, _ => SIL.none

--------------------------------------------------------------------------------
-- L1.10: Consequence Types
--------------------------------------------------------------------------------

/-- Consequence categories for LOPA analysis -/
inductive ConsequenceCategory : Type where
  | personnelSafety  : ConsequenceCategory
  | environmental    : ConsequenceCategory
  | assetDamage      : ConsequenceCategory
  | productionLoss   : ConsequenceCategory
  | reputationDamage : ConsequenceCategory
deriving Repr, DecidableEq, Inhabited

/-- Consequence impact area classification -/
inductive OccupancyType : Type where
  | continuous      : OccupancyType
  | frequent        : OccupancyType
  | occasional      : OccupancyType
  | remote          : OccupancyType
  | uninhabited     : OccupancyType
deriving Repr, DecidableEq, Inhabited

/-- Occupancy probability factor (CCPS LOPA Table 6.1) -/
def occupancyFactor : OccupancyType → Float
  | OccupancyType.continuous  => 1.0
  | OccupancyType.frequent    => 0.5
  | OccupancyType.occasional  => 0.1
  | OccupancyType.remote      => 0.01
  | OccupancyType.uninhabited => 0.0

--------------------------------------------------------------------------------
-- L1.11: Safety Requirement Specification
--------------------------------------------------------------------------------

/-- Safety requirement specification for a SIF -/
structure SafetyRequirement where
  targetSil     : SIL
  requiredRrf   : Float
  processSafeTime : Float
  sisResponseTime : Float
  spuriousTripRate : Float
deriving Repr, Inhabited

/-- Check if SIS response time is adequate -/
def responseTimeAdequate (req : SafetyRequirement) : Bool :=
  req.sisResponseTime <= req.processSafeTime

/-- Check if target SIL is met -/
def silRequirementMet (required : SIL) (achieved : SIL) : Bool :=
  silToNat achieved >= silToNat required

--------------------------------------------------------------------------------
-- L1.12: Common Cause Failure Model
--------------------------------------------------------------------------------

/-- Common cause failure (CCF) model parameters -/
structure CCFModel where
  beta          : Float
  betaD         : Float
  architecture  : Nat
  totalChannels : Nat
deriving Repr, Inhabited

/-- Apply CCF to PFD (simplified beta model per IEC 61508-6) -/
def applyCCF (beta : Float) (pfd : Float) : Float :=
  (1.0 - beta) * pfd + beta * 0.5

--------------------------------------------------------------------------------
-- L1.13: Safety Metrics
--------------------------------------------------------------------------------

/-- Safety system performance metrics -/
structure SafetyMetrics where
  demandRate      : Float
  spuriousTrips   : Float
  testsCompleted  : Nat
  testsOnTime     : Nat
  failuresFound   : Nat
  availability    : Float
deriving Repr, Inhabited

/-- Calculate on-time test compliance ratio -/
def testCompliance (m : SafetyMetrics) : Float :=
  if m.testsCompleted = 0 then 1.0
  else (Float.ofNat m.testsOnTime) / (Float.ofNat m.testsCompleted)

/-- Calculate empirical PFD from test data -/
def empiricalPFD (m : SafetyMetrics) : Float :=
  if m.testsCompleted = 0 then 0.0
  else (Float.ofNat m.failuresFound) / (Float.ofNat (2 * m.testsCompleted))

--------------------------------------------------------------------------------
-- L1.14: Operating Mode
--------------------------------------------------------------------------------

/-- SIS operating mode (IEC 61511-1) -/
inductive OperatingMode : Type where
  | lowDemand   : OperatingMode
  | highDemand  : OperatingMode
  | continuous  : OperatingMode
deriving Repr, DecidableEq, Inhabited

/-- Map operating mode to target failure measure -/
def modeToTargetMeasure : OperatingMode → String
  | OperatingMode.lowDemand  => "PFDavg"
  | OperatingMode.highDemand => "PFH"
  | OperatingMode.continuous => "PFH"

--------------------------------------------------------------------------------
-- L1.15: Systematic Capability
--------------------------------------------------------------------------------

/-- Systematic capability levels (IEC 61508-2) -/
inductive SystematicCapability : Type where
  | sc1 : SystematicCapability
  | sc2 : SystematicCapability
  | sc3 : SystematicCapability
  | sc4 : SystematicCapability
deriving Repr, DecidableEq, Inhabited

/-- Systematic capability must be >= target SIL for architectural compliance -/
def scToNat (sc : SystematicCapability) : Nat :=
  match sc with
  | SystematicCapability.sc1 => 1
  | SystematicCapability.sc2 => 2
  | SystematicCapability.sc3 => 3
  | SystematicCapability.sc4 => 4

def systematicCapabilityAdequate (sc : SystematicCapability) (target : SIL) : Bool :=
  scToNat sc >= silToNat target && silToNat target > 0

--------------------------------------------------------------------------------
-- L1.16: Barrier Type Classification
--------------------------------------------------------------------------------

/-- Barrier types for bow-tie modeling -/
inductive BarrierType : Type where
  | preventive   : BarrierType
  | mitigative   : BarrierType
  | detection    : BarrierType
  | recovery     : BarrierType
deriving Repr, DecidableEq, Inhabited

/-- Barrier effectiveness levels -/
inductive BarrierEffectiveness : Type where
  | fullyEffective    : BarrierEffectiveness
  | largelyEffective  : BarrierEffectiveness
  | partiallyEffective : BarrierEffectiveness
  | ineffective       : BarrierEffectiveness
deriving Repr, DecidableEq, Inhabited

/-- Effectiveness to numeric factor -/
def barrierEffectivenessFactor : BarrierEffectiveness → Float
  | BarrierEffectiveness.fullyEffective     => 1.0
  | BarrierEffectiveness.largelyEffective   => 0.8
  | BarrierEffectiveness.partiallyEffective => 0.5
  | BarrierEffectiveness.ineffective        => 0.1

--------------------------------------------------------------------------------
-- Core Lemmas: SIL Structure Properties
--------------------------------------------------------------------------------

theorem silToNat_none_val : silToNat SIL.none = 0 := rfl
theorem silToNat_sil1_val : silToNat SIL.sil1 = 1 := rfl
theorem silToNat_sil2_val : silToNat SIL.sil2 = 2 := rfl
theorem silToNat_sil3_val : silToNat SIL.sil3 = 3 := rfl
theorem silToNat_sil4_val : silToNat SIL.sil4 = 4 := rfl
theorem silToNat_beyond_val : silToNat SIL.beyond = 5 := rfl

theorem silToNat_injective : Function.Injective silToNat := by
  intro a b h
  cases a <;> cases b <;> simp [silToNat] at h ⊢

theorem silToNat_bound (s : SIL) : silToNat s ≤ 5 := by
  cases s <;> decide

theorem natToSil_nonbeyond (s : SIL) (h : s ≠ SIL.beyond) : natToSil (silToNat s) = s := by
  cases s
  · rfl
  · rfl
  · rfl
  · rfl
  · rfl
  · exact absurd rfl h

theorem silLe_refl (s : SIL) : silLe s s := by
  cases s <;> decide

theorem silLe_trans (a b c : SIL) (hab : silLe a b) (hbc : silLe b c) : silLe a c := by
  cases a <;> cases b <;> cases c <;> simp [silLe, silToNat] at hab hbc ⊢ <;> decide

theorem silLe_antisymm (a b : SIL) (hab : silLe a b) (hba : silLe b a) : a = b := by
  cases a <;> cases b <;> simp [silLe, silToNat] at hab hba ⊢ <;> decide

theorem silMax_selects_max (a b : SIL) : silLe a (silMax a b) := by
  cases a <;> cases b <;> decide

theorem silMax_selects_other (a b : SIL) : silLe b (silMax a b) := by
  cases a <;> cases b <;> decide

theorem silMin_selects_min (a b : SIL) : silLe (silMin a b) a := by
  cases a <;> cases b <;> decide

theorem silMin_selects_other_min (a b : SIL) : silLe (silMin a b) b := by
  cases a <;> cases b <;> decide

theorem silSucc_increases (s : SIL) (h : s ≠ SIL.beyond) : silLt s (silSucc s) := by
  cases s
  · decide
  · decide
  · decide
  · decide
  · decide
  · exact absurd rfl h

theorem silPred_decreases_or_same (s : SIL) : silLe (silPred s) s := by
  cases s <;> decide

--------------------------------------------------------------------------------
-- Core Lemmas: Severity Structure Properties
--------------------------------------------------------------------------------

theorem severityToNat_bound (s : Severity) : severityToNat s ≤ 4 := by
  cases s <;> decide

theorem severityLe_refl (s : Severity) : severityLe s s := by
  cases s <;> decide

theorem severityLe_trans (a b c : Severity) (hab : severityLe a b) (hbc : severityLe b c) :
    severityLe a c := by
  cases a <;> cases b <;> cases c <;> simp [severityLe, severityToNat] at hab hbc ⊢ <;> decide

--------------------------------------------------------------------------------
-- Core Lemmas: Risk Rank Properties
--------------------------------------------------------------------------------

theorem riskRankToNat_bound (r : RiskRank) : riskRankToNat r ≤ 3 := by
  cases r <;> decide

theorem riskRankLe_refl (r : RiskRank) : riskRankLe r r := by
  cases r <;> decide

theorem riskRankLe_trans (a b c : RiskRank) (hab : riskRankLe a b) (hbc : riskRankLe b c) :
    riskRankLe a c := by
  cases a <;> cases b <;> cases c <;> simp [riskRankLe, riskRankToNat] at hab hbc ⊢ <;> decide

--------------------------------------------------------------------------------
-- L1.17: Ignition Probability Model
--------------------------------------------------------------------------------

/-- Ignition probability model for fire/explosion scenarios -/
inductive IgnitionProbability : Type where
  | immediate  : IgnitionProbability
  | delayed    : IgnitionProbability
  | none       : IgnitionProbability
deriving Repr, DecidableEq, Inhabited

/-- Ignition probability factors -/
def ignitionFactor : IgnitionProbability → Float
  | IgnitionProbability.immediate => 0.3
  | IgnitionProbability.delayed   => 0.1
  | IgnitionProbability.none      => 0.0

--------------------------------------------------------------------------------
-- L1.18: Enabling Conditions
--------------------------------------------------------------------------------

/-- Enabling condition types -/
inductive EnablingCondition : Type where
  | timeAtRisk    : EnablingCondition
  | personnelPresent : EnablingCondition
  | processMode   : EnablingCondition
  | weatherDependent : EnablingCondition
  | otherCondition : EnablingCondition
deriving Repr, DecidableEq, Inhabited

/-- Enabling condition probability -/
structure EnablingConditionProb where
  condition : EnablingCondition
  probability : Float
deriving Repr, Inhabited
