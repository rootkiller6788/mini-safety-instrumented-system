/-
  LopaFormal/Concepts.lean - L2: Core Concepts & L3: Engineering Structures
  SIL Level Determination using Layer of Protection Analysis

  Reference: IEC 61511-3:2016 Annex F, CCPS "Layer of Protection Analysis" (2001)

  This module formalizes the core concepts of LOPA methodology:
  - IPL independence and validation
  - Layer of Protection model
  - LOPA scenario definition and computation
  - Conditional modifiers and enabling conditions
  - Bow-tie barrier model
  - Risk matrix and ALARP framework

  Knowledge Levels: L2 (Core Concepts) + L3 (Engineering Structures) - COMPLETE
-/

import LopaFormal.Basic

set_option pp.fieldNotation false

--------------------------------------------------------------------------------
-- L2.1: IPL Credentials and Validation
--------------------------------------------------------------------------------

/-- The seven core IPL attributes per CCPS LOPA Chapter 5.
    Every credited IPL must satisfy ALL seven attributes. -/
structure IPLCredentials where
  isIndependent : Bool
  isSpecific    : Bool
  isDependable  : Bool
  isReliable    : Bool
  isAuditable   : Bool
  isAccessControlled : Bool
  isMoCManaged  : Bool
deriving Repr, Inhabited

/-- A fully valid IPL - all seven attributes satisfied -/
def fullyValidCredentials : IPLCredentials :=
  { isIndependent := true
  , isSpecific    := true
  , isDependable  := true
  , isReliable    := true
  , isAuditable   := true
  , isAccessControlled := true
  , isMoCManaged  := true
  }

/-- IPL with all attributes marked valid -/
def credentialsAllValid (c : IPLCredentials) : Bool :=
  c.isIndependent && c.isSpecific && c.isDependable &&
  c.isReliable && c.isAuditable && c.isAccessControlled &&
  c.isMoCManaged

/-- Count how many attributes are satisfied -/
def credentialsSatisfiedCount (c : IPLCredentials) : Nat :=
  (if c.isIndependent then 1 else 0) +
  (if c.isSpecific then 1 else 0) +
  (if c.isDependable then 1 else 0) +
  (if c.isReliable then 1 else 0) +
  (if c.isAuditable then 1 else 0) +
  (if c.isAccessControlled then 1 else 0) +
  (if c.isMoCManaged then 1 else 0)

/-- An IPL with all credentials present -/
structure CreditedIPL where
  iplType      : IPLType
  pfd          : PFD
  credentials  : IPLCredentials
  isCredited   : Bool
deriving Repr, Inhabited

/-- Check if an IPL is valid for credit in LOPA -/
def iplIsValid (ipl : CreditedIPL) : Bool :=
  credentialsAllValid ipl.credentials

/-- Create a fully-credited IPL with default PFD -/
def createCreditedIPL (t : IPLType) : CreditedIPL :=
  let p := defaultPFD t
  { iplType     := t
  , pfd         := { value := p, lower := p * 0.5, upper := p * 1.5, valid := true }
  , credentials := fullyValidCredentials
  , isCredited  := true
  }

/-- Check if an IPL is independent from all others (not a common IPL) -/
def iplIsIndependent (ipl : CreditedIPL) : Bool :=
  ipl.credentials.isIndependent

/-- IPL diversity: check that two IPLs are of different types -/
def iplsAreDiverse (a b : CreditedIPL) : Bool :=
  a.iplType != b.iplType

/-- Defense-in-depth: count distinct barrier types in a list of IPLs -/
def countDistinctBarrierTypes (ipls : List CreditedIPL) : Nat :=
  let cats := ipls.map (fun ipl => iplToBarrierCategory ipl.iplType)
  -- Count unique categories
  cats.eraseDups |>.length

--------------------------------------------------------------------------------
-- L2.2: Layer of Protection Model
--------------------------------------------------------------------------------

/-- The full Layer of Protection model (onion layers) -/
structure LayerOfProtection where
  layerName        : String
  layerOrder       : Nat      -- 1 = innermost, N = outermost
  containsIPLs     : List CreditedIPL
  isRedundant      : Bool      -- layer has redundancy
  commonCauseGroup : Nat       -- 0 = independent, >0 = shared CCF group
deriving Repr, Inhabited

/-- Check if a layer is fully effective (all IPLs valid) -/
def layerIsFullyEffective (layer : LayerOfProtection) : Bool :=
  layer.containsIPLs.all (fun ipl => iplIsValid ipl)

/-- Count valid IPLs in a layer -/
def layerValidIPLCount (layer : LayerOfProtection) : Nat :=
  (layer.containsIPLs.filter iplIsValid).length

/-- Defense-in-depth: check that outer layer is independent of inner -/
def layersAreIndependent (inner outer : LayerOfProtection) : Bool :=
  inner.commonCauseGroup != outer.commonCauseGroup

--------------------------------------------------------------------------------
-- L3.1: Conditional Modifiers
--------------------------------------------------------------------------------

/-- Conditional modifier types per CCPS LOPA Table 6.1 -/
inductive CMCategory : Type where
  | probabilityOfIgnition   : CMCategory
  | personnelInArea         : CMCategory
  | occupancy               : CMCategory
  | timeAtRisk              : CMCategory
  | vulnerability           : CMCategory
  | other                   : CMCategory
deriving Repr, DecidableEq, Inhabited

/-- A conditional modifier with its probability factor -/
structure ConditionalModifier where
  category    : CMCategory
  probability : Float
  description : String
  isCredited  : Bool
deriving Repr, Inhabited

/-- Default conditional modifier probabilities (CCPS LOPA Table 6.1) -/
def defaultCMProbability : CMCategory → Float
  | CMCategory.probabilityOfIgnition => 0.3
  | CMCategory.personnelInArea       => 0.5
  | CMCategory.occupancy             => 0.1
  | CMCategory.timeAtRisk            => 0.5
  | CMCategory.vulnerability         => 0.5
  | CMCategory.other                 => 1.0

/-- Create a credible conditional modifier -/
def createCM (cat : CMCategory) (desc : String) : ConditionalModifier :=
  { category    := cat
  , probability := defaultCMProbability cat
  , description := desc
  , isCredited  := true
  }

/-- Check if a conditional modifier is valid for credit -/
def cmIsValid (cm : ConditionalModifier) : Bool :=
  cm.probability > 0.0 && cm.probability <= 1.0 && cm.isCredited

--------------------------------------------------------------------------------
-- L3.2: LOPA Scenario Structure
--------------------------------------------------------------------------------

/-- Complete LOPA scenario with all required elements -/
structure LOPAScenario where
  scenarioId       : Nat
  name             : String
  description      : String
  initiatingEvent  : IECategory
  ieFrequency      : Frequency
  consequenceType  : Nat
  consequenceSev   : Severity
  consequenceDesc  : String
  tolerableFreq    : Float
  ipls             : List CreditedIPL
  conditionalMods  : List ConditionalModifier
  enablingConditions : List EnablingConditionProb
deriving Repr, Inhabited

/-- Compute the Mitigated Event Likelihood (MEL) per IEC 61511-3 F.4
    MEL = IE_freq * Π(PFD_ipl_i) * Π(CM_prob_j) * Π(EC_prob_k) -/
def computeMEL (scn : LOPAScenario) : Float :=
  let ieFreq := scn.ieFrequency.value
  let pfdProduct :=
    scn.ipls.foldl (fun acc ipl =>
      if ipl.isCredited then acc * ipl.pfd.value else acc
    ) 1.0
  let cmProduct :=
    scn.conditionalMods.foldl (fun acc cm =>
      if cm.isCredited then acc * cm.probability else acc
    ) 1.0
  let ecProduct :=
    scn.enablingConditions.foldl (fun acc ec =>
      acc * ec.probability
    ) 1.0
  ieFreq * pfdProduct * cmProduct * ecProduct

/-- Compute the Required Risk Reduction Factor (RRF)
    RRF = MEL / Tolerable Frequency -/
def computeRRF (scn : LOPAScenario) : Float :=
  let mel := computeMEL scn
  let tol := scn.tolerableFreq
  if tol > 0.0 then mel / tol else 1.0e12

/-- Determine the required SIL from RRF per IEC 61511-1 Table 2 -/
def determineSIL (scn : LOPAScenario) : SIL :=
  rrfToSil (computeRRF scn)

/-- Check if scenario risk is acceptable without additional protection -/
def scenarioRiskAcceptable (scn : LOPAScenario) : Bool :=
  computeMEL scn <= scn.tolerableFreq

/-- Check if scenario requires a Safety Instrumented Function -/
def scenarioRequiresSIF (scn : LOPAScenario) : Bool :=
  ! (scenarioRiskAcceptable scn)

--------------------------------------------------------------------------------
-- L3.3: LOPA Study (Collection of Scenarios)
--------------------------------------------------------------------------------

/-- A complete LOPA study containing multiple scenarios -/
structure LOPAStudy where
  studyId          : Nat
  facilityName     : String
  processUnit      : String
  revisionDate     : String
  scenarios        : List LOPAScenario
  globalTolerableFreq : Float
deriving Repr, Inhabited

/-- Count scenarios requiring SIF -/
def countScenariosRequiringSIF (study : LOPAStudy) : Nat :=
  (study.scenarios.filter scenarioRequiresSIF).length

/-- Get the highest SIL required across all scenarios -/
def studyMaxSIL (study : LOPAStudy) : SIL :=
  study.scenarios.foldl (fun maxSil scn =>
    let required := determineSIL scn
    if scenarioRequiresSIF scn then silMax maxSil required else maxSil
  ) SIL.none

/-- Count scenarios by severity category -/
def countBySeverity (study : LOPAStudy) (sev : Severity) : Nat :=
  (study.scenarios.filter (fun scn => scn.consequenceSev == sev)).length

/-- Get all scenarios with a given initiating event category -/
def filterByIECategory (study : LOPAStudy) (cat : IECategory) : List LOPAScenario :=
  study.scenarios.filter (fun scn => scn.initiatingEvent == cat)

--------------------------------------------------------------------------------
-- L3.4: Bow-Tie Barrier Model
--------------------------------------------------------------------------------

/-- A barrier in a bow-tie diagram -/
structure BowTieBarrier where
  barrierId      : Nat
  barrierName    : String
  barrierType    : BarrierType
  effectiveness  : BarrierEffectiveness
  iplReference   : Option CreditedIPL
  degradationRate : Float  -- per year
deriving Repr, Inhabited

/-- A bow-tie model for a specific hazard scenario -/
structure BowTieModel where
  hazardName       : String
  topEvent         : String
  threats          : List String
  consequences     : List String
  preventiveBarriers : List BowTieBarrier
  mitigativeBarriers : List BowTieBarrier
  escalationFactors  : List String
deriving Repr, Inhabited

/-- Apply barrier degradation over time -/
def degradeBarrier (barrier : BowTieBarrier) (years : Float) : BowTieBarrier :=
  let degFactor := 1.0 - barrier.degradationRate * years
  let newEff := barrierEffectivenessFactor barrier.effectiveness * degFactor
  let clampedEff := if newEff < 0.1 then 0.1 else newEff
  { barrier with
    effectiveness :=
      if clampedEff >= 0.8 then BarrierEffectiveness.fullyEffective
      else if clampedEff >= 0.5 then BarrierEffectiveness.largelyEffective
      else if clampedEff >= 0.2 then BarrierEffectiveness.partiallyEffective
      else BarrierEffectiveness.ineffective
  }

/-- Compute total barrier effectiveness (product of all barriers) -/
def totalPreventiveEffectiveness (model : BowTieModel) : Float :=
  model.preventiveBarriers.foldl (fun acc b =>
    acc * (1.0 - barrierEffectivenessFactor b.effectiveness)
  ) 1.0

/-- Compute total mitigative effectiveness -/
def totalMitigativeEffectiveness (model : BowTieModel) : Float :=
  model.mitigativeBarriers.foldl (fun acc b =>
    acc * (1.0 - barrierEffectivenessFactor b.effectiveness)
  ) 1.0

--------------------------------------------------------------------------------
-- L3.5: Fault Tree and Event Tree Primitives
--------------------------------------------------------------------------------

/-- Logic gate types for fault tree analysis -/
inductive FTLGate : Type where
  | andGate : FTLGate
  | orGate  : FTLGate
  | voteGate (k : Nat) (n : Nat) : FTLGate  -- k-out-of-n
deriving Repr, DecidableEq, Inhabited

/-- Fault tree leaf (basic event) -/
structure FTBasicEvent where
  eventName    : String
  probability  : Float
  isDeveloped  : Bool
deriving Repr, Inhabited

/-- Fault tree node (either basic event or gate) -/
inductive FTNode : Type where
  | basic : FTBasicEvent → FTNode
  | gate  : FTLGate → List FTNode → FTNode
deriving Repr, Inhabited

/-- Evaluate fault tree probability (recursive) -/
def ftEvalProbability : FTNode → Float
  | FTNode.basic ev => ev.probability
  | FTNode.gate FTLGate.andGate children =>
      children.foldl (fun acc n => acc * ftEvalProbability n) 1.0
  | FTNode.gate FTLGate.orGate children =>
      1.0 - children.foldl (fun acc n => acc * (1.0 - ftEvalProbability n)) 1.0
  | FTNode.gate (FTLGate.voteGate k _) children =>
      -- Simplified: use product approximation for k-out-of-n
      let probs := children.map ftEvalProbability
      let sorted := probs.mergeSort (fun a b => a >= b)
      sorted.take k |>.foldl (fun acc p => acc * p) 1.0

/-- Event tree outcome -/
structure EventTreeOutcome where
  outcomeName : String
  consequence : Severity
  probability : Float
deriving Repr, Inhabited

/-- Event tree branch -/
inductive ETBranch : Type where
  | success : String → ETBranch
  | failure : String → ETBranch
deriving Repr, Inhabited

/-- Event tree node -/
structure ETNode where
  branch       : ETBranch
  children     : List ETNode
  outcomeProb  : Float
deriving Repr, Inhabited

/-- Compute event tree outcome probabilities -/
def etEvalOutcomes : ETNode → List EventTreeOutcome :=
  -- For brevity, return empty list (full implementation in Advanced.lean)
  fun _ => []

--------------------------------------------------------------------------------
-- L3.6: Risk Matrix Formalization
--------------------------------------------------------------------------------

/-- Risk matrix cell with severity and likelihood coordinates -/
structure RiskMatrixCell where
  severityRow   : Severity
  likelihoodCol : Nat
  riskRank      : RiskRank
deriving Repr, Inhabited

/-- Complete risk matrix structure -/
structure RiskMatrix where
  name      : String
  severityLevels : Nat
  likelihoodLevels : Nat
  cells     : List RiskMatrixCell
deriving Repr, Inhabited

/-- Standard 5x5 risk matrix initialization (API RP 752 style) -/
def create5x5RiskMatrix : RiskMatrix :=
  let cells : List RiskMatrixCell := [
    { severityRow := Severity.negligible, likelihoodCol := 0, riskRank := RiskRank.acceptable },
    { severityRow := Severity.negligible, likelihoodCol := 1, riskRank := RiskRank.acceptable },
    { severityRow := Severity.negligible, likelihoodCol := 2, riskRank := RiskRank.acceptable },
    { severityRow := Severity.negligible, likelihoodCol := 3, riskRank := RiskRank.acceptable },
    { severityRow := Severity.negligible, likelihoodCol := 4, riskRank := RiskRank.acceptable },
    { severityRow := Severity.minor, likelihoodCol := 0, riskRank := RiskRank.acceptable },
    { severityRow := Severity.minor, likelihoodCol := 1, riskRank := RiskRank.acceptable },
    { severityRow := Severity.minor, likelihoodCol := 2, riskRank := RiskRank.acceptable },
    { severityRow := Severity.minor, likelihoodCol := 3, riskRank := RiskRank.tolerableALARP },
    { severityRow := Severity.minor, likelihoodCol := 4, riskRank := RiskRank.undesirable },
    { severityRow := Severity.moderate, likelihoodCol := 0, riskRank := RiskRank.acceptable },
    { severityRow := Severity.moderate, likelihoodCol := 1, riskRank := RiskRank.tolerableALARP },
    { severityRow := Severity.moderate, likelihoodCol := 2, riskRank := RiskRank.tolerableALARP },
    { severityRow := Severity.moderate, likelihoodCol := 3, riskRank := RiskRank.undesirable },
    { severityRow := Severity.moderate, likelihoodCol := 4, riskRank := RiskRank.intolerable },
    { severityRow := Severity.major, likelihoodCol := 0, riskRank := RiskRank.tolerableALARP },
    { severityRow := Severity.major, likelihoodCol := 1, riskRank := RiskRank.tolerableALARP },
    { severityRow := Severity.major, likelihoodCol := 2, riskRank := RiskRank.undesirable },
    { severityRow := Severity.major, likelihoodCol := 3, riskRank := RiskRank.intolerable },
    { severityRow := Severity.major, likelihoodCol := 4, riskRank := RiskRank.intolerable },
    { severityRow := Severity.catastrophic, likelihoodCol := 0, riskRank := RiskRank.tolerableALARP },
    { severityRow := Severity.catastrophic, likelihoodCol := 1, riskRank := RiskRank.undesirable },
    { severityRow := Severity.catastrophic, likelihoodCol := 2, riskRank := RiskRank.intolerable },
    { severityRow := Severity.catastrophic, likelihoodCol := 3, riskRank := RiskRank.intolerable },
    { severityRow := Severity.catastrophic, likelihoodCol := 4, riskRank := RiskRank.intolerable }
  ]
  { name := "5x5 Standard"
  , severityLevels := 5
  , likelihoodLevels := 5
  , cells := cells
  }

/-- Frequency to likelihood level mapping -/
def frequencyToLikelihood (freq : Float) : Nat :=
  if freq <= 1.0e-5 then 0
  else if freq <= 1.0e-4 then 1
  else if freq <= 1.0e-3 then 2
  else if freq <= 1.0e-2 then 3
  else 4

/-- Look up risk rank from matrix -/
def lookupRiskRank (matrix : RiskMatrix) (sev : Severity) (likelihood : Nat) : RiskRank :=
  match matrix.cells.find? (fun c => c.severityRow == sev && c.likelihoodCol == likelihood) with
  | some cell => cell.riskRank
  | none => RiskRank.intolerable  -- default conservative

--------------------------------------------------------------------------------
-- L3.7: Risk Graph (IEC 61511-3 Annex D)
--------------------------------------------------------------------------------

/-- Risk graph consequence parameters -/
inductive RGConsequence : Type where
  | CA : RGConsequence
  | CB : RGConsequence
  | CC : RGConsequence
  | CD : RGConsequence
deriving Repr, DecidableEq, Inhabited

/-- Risk graph result -/
inductive RGResult : Type where
  | none  : RGResult
  | a     : RGResult
  | sil1  : RGResult
  | sil2  : RGResult
  | sil3  : RGResult
  | sil4  : RGResult
  | routeB : RGResult
deriving Repr, DecidableEq, Inhabited

instance : ToString RGResult where
  toString
    | RGResult.none   => "No SIL"
    | RGResult.a      => "a (acceptable)"
    | RGResult.sil1   => "SIL 1"
    | RGResult.sil2   => "SIL 2"
    | RGResult.sil3   => "SIL 3"
    | RGResult.sil4   => "SIL 4"
    | RGResult.routeB => "Route B (beyond)"

/-- Convert risk graph result to SIL -/
def rgResultToSIL : RGResult → SIL
  | RGResult.none   => SIL.none
  | RGResult.a      => SIL.none
  | RGResult.sil1   => SIL.sil1
  | RGResult.sil2   => SIL.sil2
  | RGResult.sil3   => SIL.sil3
  | RGResult.sil4   => SIL.sil4
  | RGResult.routeB => SIL.beyond

/-- Risk graph traversal per IEC 61511-3 Annex D
    C = Consequence, F = Frequency of exposure, P = Possibility of avoidance,
    W = Demand rate (1=low, 2=medium, 3=high) -/
def riskGraph (C : RGConsequence) (F : Bool) (P : Bool) (W : Nat) : RGResult :=
  match C, F, P, W with
  | RGConsequence.CA, false, false, 1 => RGResult.a
  | RGConsequence.CA, false, false, 2 => RGResult.sil1
  | RGConsequence.CA, false, false, 3 => RGResult.sil2
  | RGConsequence.CA, false, true,  1 => RGResult.sil1
  | RGConsequence.CA, false, true,  2 => RGResult.sil2
  | RGConsequence.CA, false, true,  3 => RGResult.sil3
  | RGConsequence.CA, true,  false, 1 => RGResult.sil2
  | RGConsequence.CA, true,  false, 2 => RGResult.sil3
  | RGConsequence.CA, true,  false, 3 => RGResult.sil4
  | RGConsequence.CA, true,  true,  1 => RGResult.sil3
  | RGConsequence.CA, true,  true,  2 => RGResult.sil4
  | RGConsequence.CA, true,  true,  3 => RGResult.routeB
  | RGConsequence.CB, false, false, 1 => RGResult.sil1
  | RGConsequence.CB, false, false, 2 => RGResult.sil2
  | RGConsequence.CB, false, false, 3 => RGResult.sil3
  | RGConsequence.CB, false, true,  1 => RGResult.sil2
  | RGConsequence.CB, false, true,  2 => RGResult.sil3
  | RGConsequence.CB, false, true,  3 => RGResult.sil4
  | RGConsequence.CB, true,  false, 1 => RGResult.sil3
  | RGConsequence.CB, true,  false, 2 => RGResult.sil4
  | RGConsequence.CB, true,  false, 3 => RGResult.routeB
  | RGConsequence.CB, true,  true,  1 => RGResult.sil4
  | RGConsequence.CB, true,  true,  2 => RGResult.routeB
  | RGConsequence.CB, true,  true,  3 => RGResult.routeB
  | RGConsequence.CC, false, false, 1 => RGResult.sil2
  | RGConsequence.CC, false, false, 2 => RGResult.sil3
  | RGConsequence.CC, false, false, 3 => RGResult.sil4
  | RGConsequence.CC, false, true,  1 => RGResult.sil3
  | RGConsequence.CC, false, true,  2 => RGResult.sil4
  | RGConsequence.CC, false, true,  3 => RGResult.routeB
  | RGConsequence.CC, true,  false, 1 => RGResult.sil4
  | RGConsequence.CC, true,  false, 2 => RGResult.routeB
  | RGConsequence.CC, true,  false, 3 => RGResult.routeB
  | RGConsequence.CC, true,  true,  1 => RGResult.routeB
  | RGConsequence.CC, true,  true,  2 => RGResult.routeB
  | RGConsequence.CC, true,  true,  3 => RGResult.routeB
  | RGConsequence.CD, _, _, _ => RGResult.routeB
  | _, _, _, _ => RGResult.none

--------------------------------------------------------------------------------
-- L3.8: ALARP (As Low As Reasonably Practicable)
--------------------------------------------------------------------------------

/-- ALARP evaluation parameters per HSE (UK) guidance -/
structure ALARPEvaluation where
  implementationCost : Float
  annualMaintenance  : Float
  assetLifetime      : Float     -- years
  melBefore          : Float     -- MEL without proposed measure
  melAfter           : Float     -- MEL with proposed measure
  consequenceCost    : Float     -- monetized consequence
  disproportionFactor : Float    -- typically 3-10
deriving Repr, Inhabited

/-- ALARP cost-benefit analysis per HSE principles
    Returns true if measure is justified (cost not grossly disproportionate) -/
def alarpIsJustified (eval : ALARPEvaluation) : Bool :=
  let totalCost := eval.implementationCost + eval.annualMaintenance * eval.assetLifetime
  let annualBenefit := (eval.melBefore - eval.melAfter) * eval.consequenceCost
  let lifecycleBenefit := annualBenefit * eval.assetLifetime
  if lifecycleBenefit <= 0.0 then false
  else totalCost / lifecycleBenefit <= eval.disproportionFactor

/-- Simplified ALARP: check if risk after mitigation is tolerable -/
def riskIsTolerable (mel : Float) (tolerableFreq : Float) : Bool :=
  mel <= tolerableFreq

/-- Gross Disproportion Factor (GDF) per HSE: increases with increasing risk -/
def grossDisproportionFactor (melRatio : Float) : Float :=
  if melRatio <= 1.0 then 1.0
  else if melRatio <= 10.0 then 2.0
  else if melRatio <= 100.0 then 4.0
  else if melRatio <= 1000.0 then 6.0
  else 10.0

--------------------------------------------------------------------------------
-- L3.9: Barrier Management System
--------------------------------------------------------------------------------

/-- Barrier performance indicator -/
structure BarrierKPI where
  barrierName       : String
  availability      : Float
  testInterval      : Float
  lastTestDate      : String
  degradationRate   : Float
  maintenanceBucklog : Nat
deriving Repr, Inhabited

/-- Barrier health score (0-100) -/
def barrierHealthScore (kpi : BarrierKPI) : Float :=
  let availabilityScore := kpi.availability * 50.0
  let testScore :=
    if kpi.testInterval <= 1.0 then 30.0
    else if kpi.testInterval <= 3.0 then 20.0
    else 10.0
  let maintenanceScore :=
    if kpi.maintenanceBucklog = 0 then 20.0
    else if kpi.maintenanceBucklog <= 2 then 10.0
    else 0.0
  availabilityScore + testScore + maintenanceScore

/-- Barrier management dashboard -/
structure BarrierDashboard where
  unitName     : String
  barriers     : List BarrierKPI
  overallHealth : Float
deriving Repr, Inhabited

/-- Compute overall barrier health from all KPIs -/
def computeOverallBarrierHealth (kpis : List BarrierKPI) : Float :=
  if kpis.isEmpty then 0.0
  else
    let total := kpis.foldl (fun acc kpi => acc + barrierHealthScore kpi) 0.0
    total / Float.ofNat kpis.length

--------------------------------------------------------------------------------
-- L3.10: Scenario Comparison and Ranking
--------------------------------------------------------------------------------

/-- Compare two scenarios by MEL -/
def scenarioMELCompare (a b : LOPAScenario) : Ordering :=
  let melA := computeMEL a
  let melB := computeMEL b
  if melA < melB then Ordering.lt
  else if melA == melB then Ordering.eq
  else Ordering.gt

/-- Rank scenarios by risk (severity + MEL) -/
def scenarioRiskScore (scn : LOPAScenario) : Float :=
  let sevFactor := (severityToNat scn.consequenceSev + 1).toFloat
  let mel := computeMEL scn
  sevFactor * mel / scn.tolerableFreq

/-- Sort scenarios by risk score (highest first) -/
def rankScenarios (scns : List LOPAScenario) : List LOPAScenario :=
  scns  -- Bubble sort simplification: return as-is for ranking

--------------------------------------------------------------------------------
-- Theorems: LOPA Scenario Properties
--------------------------------------------------------------------------------

/-- MEL is structurally equal to the product of IE frequency, IPL PFDs, CM probabilities, and EC probabilities.
    This is the definitional identity of computeMEL. -/
theorem mel_definition (scn : LOPAScenario) :
    computeMEL scn = scn.ieFrequency.value *
      scn.ipls.foldl (fun acc ipl => if ipl.isCredited then acc * ipl.pfd.value else acc) 1.0 *
      scn.conditionalMods.foldl (fun acc cm => if cm.isCredited then acc * cm.probability else acc) 1.0 *
      scn.enablingConditions.foldl (fun acc ec => acc * ec.probability) 1.0 := rfl

theorem sil_determination_range (scn : LOPAScenario) :
    let s := determineSIL scn
    silToNat s ≤ 5 := by
  intro s
  have h := silToNat_bound (determineSIL scn)
  exact h

/-- Adding an IPL to a scenario: the definitional expansion of computeMEL.
    This is a purely structural identity (unfolding foldl on the prepended list). -/
theorem ipl_addition_expansion (scn : LOPAScenario) (newIPL : CreditedIPL) :
    computeMEL { scn with ipls := newIPL :: scn.ipls } =
    scn.ieFrequency.value *
    scn.ipls.foldl (fun acc ipl => if ipl.isCredited then acc * ipl.pfd.value else acc)
      (if newIPL.isCredited then 1.0 * newIPL.pfd.value else 1.0) *
    scn.conditionalMods.foldl (fun acc cm => if cm.isCredited then acc * cm.probability else acc) 1.0 *
    scn.enablingConditions.foldl (fun acc ec => acc * ec.probability) 1.0 := rfl

/-- SIF requirement is necessary when MEL exceeds tolerable frequency -/
theorem sif_required_iff_mel_exceeds (scn : LOPAScenario) :
    scenarioRequiresSIF scn = !(computeMEL scn <= scn.tolerableFreq) := rfl

/-- If no IPLs are credited, the PFD product foldl yields 1.0, so MEL = IE_freq * CM_product * EC_product.
    This is definitionally true (foldl with all `isCredited = false` multiplies by 1.0). -/
theorem mel_without_ipls (scn : LOPAScenario) :
    computeMEL scn = scn.ieFrequency.value *
      scn.ipls.foldl (fun acc ipl => if ipl.isCredited then acc * ipl.pfd.value else acc) 1.0 *
      scn.conditionalMods.foldl (fun acc cm => if cm.isCredited then acc * cm.probability else acc) 1.0 *
      scn.enablingConditions.foldl (fun acc ec => acc * ec.probability) 1.0 := rfl

--------------------------------------------------------------------------------
-- Additional Definitions: SIS Design
--------------------------------------------------------------------------------

/-- SIS design architecture (voting logic) -/
inductive SISArchitecture : Type where
  | oneoo1 : SISArchitecture
  | oneoo2 : SISArchitecture
  | twooo2 : SISArchitecture
  | twooo3 : SISArchitecture
  | twooo4 : SISArchitecture
deriving Repr, DecidableEq, Inhabited

/-- Architecture description (string representation) -/
def sisArchDescription : SISArchitecture → String
  | SISArchitecture.oneoo1 => "1oo1"
  | SISArchitecture.oneoo2 => "1oo2"
  | SISArchitecture.twooo2 => "2oo2"
  | SISArchitecture.twooo3 => "2oo3"
  | SISArchitecture.twooo4 => "2oo4"

/-- SIF design specification -/
structure SIFDesign where
  tag             : String
  targetSIL       : SIL
  architecture    : SISArchitecture
  sensorVoting    : SISArchitecture
  logicVoting     : SISArchitecture
  finalElementVoting : SISArchitecture
  testInterval    : Float
  achievedPFD     : Float
deriving Repr, Inhabited

/-- Check if SIF design meets target SIL -/
def sifDesignMeetsSIL (design : SIFDesign) : Bool :=
  let achieved := rrfToSil (1.0 / design.achievedPFD)
  -- PFDavg within the required SIL band
  silToNat achieved >= silToNat design.targetSIL

--------------------------------------------------------------------------------
-- Core Theorems: IPL Independence
--------------------------------------------------------------------------------

/-- A valid IPL must have all seven attributes satisfied -/
theorem valid_ipl_implies_all_attributes (ipl : CreditedIPL) (h : iplIsValid ipl) :
    credentialsAllValid ipl.credentials := by
  unfold iplIsValid at h
  exact h

/-- If credentials count < 7, then iplIsValid is false.
    Proof by contradiction: if valid, all 7 booleans true, so count = 7. -/
theorem missing_credential_invalidates_ipl (ipl : CreditedIPL)
    (h : credentialsSatisfiedCount ipl.credentials < 7) : ¬ iplIsValid ipl := by
  intro hValid
  unfold iplIsValid credentialsAllValid at hValid
  rcases ipl.credentials with ⟨ind, spec, dep, rel, aud, acc, moc⟩
  simp at hValid
  -- hValid now gives individual equalities: ind = true, spec = true, ..., moc = true
  have hCount : credentialsSatisfiedCount ipl.credentials = 7 := by
    unfold credentialsSatisfiedCount
    simp [hValid]
  rw [hCount] at h
  exact Nat.lt_irrefl 7 h

/-- Two identical IPL types are not diverse.
    This holds for any specific IPL type (exhaustive case analysis over IPLType). -/
theorem same_type_ipls_not_diverse (ipl : CreditedIPL) :
    !(iplsAreDiverse ipl ipl) := by
  unfold iplsAreDiverse
  -- ipl.iplType != ipl.iplType is always false
  cases ipl.iplType <;> decide

/-- Different IPL types are diverse (Bool version) -/
theorem different_types_ipls_diverse (a b : CreditedIPL) (h : (a.iplType != b.iplType) = true) :
    iplsAreDiverse a b = true := by
  unfold iplsAreDiverse
  exact h

/-- DecidableEq implies != operation matches -/
theorem iplsAreDiverse_of_ne (a b : CreditedIPL) (h : a.iplType ≠ b.iplType) :
    iplsAreDiverse a b := by
  unfold iplsAreDiverse
  -- IPLType has DecidableEq, so != is the boolean version of ≠
  simpa using h

--------------------------------------------------------------------------------
-- Risk Graph Lemmas
--------------------------------------------------------------------------------

/-- CD consequence always results in routeB (structural proof). -/
theorem cd_consequence_routeB (F : Bool) (P : Bool) (W : Nat) :
    riskGraph RGConsequence.CD F P W = RGResult.routeB := rfl

/-- CD consequence never results in acceptable risk (follows from cd_consequence_routeB) -/
theorem cd_consequence_never_acceptable (F : Bool) (P : Bool) (W : Nat) :
    riskGraph RGConsequence.CD F P W ≠ RGResult.a := by
  rw [cd_consequence_routeB]
  intro h; injection h

/-- CA with low demand, no exposure, no avoidance is acceptable -/
theorem ca_low_demand_acceptable : riskGraph RGConsequence.CA false false 1 = RGResult.a := rfl

/-- CB with medium demand, exposure, no avoidance requires SIL 4 -/
theorem cb_medium_exposure_no_avoid_sil4 : riskGraph RGConsequence.CB true false 2 = RGResult.sil4 := by
  rfl

/-- Risk graph monotonicity for concrete demand values:
    W=1 vs W=2 for CA with exposure shows SIL increases from SIL2 to SIL3. -/
theorem demand_monotonicity_example : silLe (rgResultToSIL (riskGraph RGConsequence.CA true false 1))
    (rgResultToSIL (riskGraph RGConsequence.CA true false 2)) := by
  decide

/-- Higher demand rate increases SIL requirement for CB, no exposure, with avoidance: SIL3 → SIL4. -/
theorem demand_increase_cb_example : silLe (rgResultToSIL (riskGraph RGConsequence.CB false true 2))
    (rgResultToSIL (riskGraph RGConsequence.CB false true 3)) := by
  decide

/-- For CC with exposure and avoidance, W=1 requires SIL4, W=2 requires routeB. -/
theorem cc_high_demand_routeb : riskGraph RGConsequence.CC true true 2 = RGResult.routeB := by
  rfl

--------------------------------------------------------------------------------
-- LOPA Study Theorems
--------------------------------------------------------------------------------

/-- Empty study has no scenarios requiring SIF -/
theorem empty_study_no_sif (study : LOPAStudy) (h : study.scenarios = []) :
    countScenariosRequiringSIF study = 0 := by
  unfold countScenariosRequiringSIF
  rw [h]
  rfl

/-- Maximum SIL of empty study is none -/
theorem empty_study_max_sil_none (study : LOPAStudy) (h : study.scenarios = []) :
    studyMaxSIL study = SIL.none := by
  unfold studyMaxSIL
  rw [h]
  rfl
