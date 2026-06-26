/-
  IEC61511/HazardAnalysis.lean -- HAZOP and Hazard Analysis
  Reference: IEC 61511-3:2016; IEC 61882:2016 HAZOP

  L1: HAZOP guide word, deviation definitions
  L2: Hazard identification concepts
  L3: Risk matrix structure
  L7: Process industry hazard scenarios
  L6: #eval examples for hazard risk assessment
-/

/-! ## HAZOP Guide Words (IEC 61882) -/

inductive GuideWord : Type where
  | no         : GuideWord   -- Negation of design intent
  | more       : GuideWord   -- Quantitative increase
  | less       : GuideWord   -- Quantitative decrease
  | asWellAs   : GuideWord   -- Qualitative increase
  | partOf     : GuideWord   -- Qualitative decrease
  | reverse    : GuideWord   -- Opposite of intent
  | otherThan  : GuideWord   -- Complete substitution
  | early      : GuideWord   -- Timing too early
  | late       : GuideWord   -- Timing too late
  | before     : GuideWord   -- Sequence out of order
  | after      : GuideWord
  deriving Repr, DecidableEq, Inhabited

namespace GuideWord

def toString : GuideWord -> String
  | no => "NO / NOT"
  | more => "MORE"
  | less => "LESS"
  | asWellAs => "AS WELL AS"
  | partOf => "PART OF"
  | reverse => "REVERSE"
  | otherThan => "OTHER THAN"
  | early => "EARLY"
  | late => "LATE"
  | before => "BEFORE"
  | after => "AFTER"

/-- Guide words for continuous process parameters -/
def processGuideWords : List GuideWord := [no, more, less, asWellAs, partOf, reverse]

/-- Guide words for batch/sequential operations -/
def batchGuideWords : List GuideWord := [no, early, late, before, after, otherThan]

end GuideWord

/-! ## Process Parameters -/

inductive ProcessParameter : Type where
  | flow         : ProcessParameter
  | pressure     : ProcessParameter
  | temperature  : ProcessParameter
  | level        : ProcessParameter
  | composition  : ProcessParameter
  | pH           : ProcessParameter
  | viscosity    : ProcessParameter
  | reaction     : ProcessParameter
  deriving Repr, DecidableEq, Inhabited

namespace ProcessParameter

def toString : ProcessParameter -> String
  | flow => "Flow"
  | pressure => "Pressure"
  | temperature => "Temperature"
  | level => "Level"
  | composition => "Composition"
  | pH => "pH"
  | viscosity => "Viscosity"
  | reaction => "Reaction"

end ProcessParameter

/-! ## HAZOP Deviation -/

structure HAZOPDeviation where
  guideWord   : GuideWord
  parameter   : ProcessParameter
  cause       : String
  consequence : String
  severity    : Nat       -- 1-5 scale
  likelihood  : Nat       -- 1-5 scale
  safeguards  : List String
  deriving Repr

namespace HAZOPDeviation

/-- Risk = Severity × Likelihood -/
def riskScore (d : HAZOPDeviation) : Nat := d.severity * d.likelihood

/-- High risk = score >= 15 (on 5x5 matrix) -/
def isHighRisk (d : HAZOPDeviation) : Bool := riskScore d >= 15

/-- Requires SIF if high risk and no adequate safeguards -/
def requiresSIF (d : HAZOPDeviation) : Bool :=
  isHighRisk d && d.safeguards.length < 2

/-- Adequately safeguarded = 2+ independent safeguards -/
def adequatelySafeguarded (d : HAZOPDeviation) : Bool :=
  d.safeguards.length >= 2

end HAZOPDeviation

/-! ## Risk Matrix (5x5 per IEC 61511-3) -/

def riskMatrix : List (List String) :=
  [["L", "L", "M", "M", "H"],
   ["L", "M", "M", "H", "H"],
   ["M", "M", "H", "H", "E"],
   ["M", "H", "H", "E", "E"],
   ["H", "H", "E", "E", "E"]]

/-- L=Low, M=Medium, H=High, E=Extreme -/
inductive RiskLevel : Type where
  | low    : RiskLevel
  | medium : RiskLevel
  | high   : RiskLevel
  | extreme : RiskLevel
  deriving Repr, DecidableEq

/-- Get risk level from severity and likelihood (1-5) -/
def getRiskLevel (severity likelihood : Nat) : RiskLevel :=
  if severity >= 5 || likelihood >= 5 then RiskLevel.extreme
  else if severity >= 4 || likelihood >= 4 then RiskLevel.high
  else if severity >= 3 || likelihood >= 3 then RiskLevel.medium
  else RiskLevel.low

/-- Extreme risk requires immediate action -/
def requiresImmediateAction (r : RiskLevel) : Bool :=
  match r with
  | RiskLevel.extreme => true
  | _ => false

/-- SIF typically required for High and Extreme risks -/
def requiresSIF (r : RiskLevel) : Bool :=
  match r with
  | RiskLevel.high => true
  | RiskLevel.extreme => true
  | _ => false

/-! ## Process Industry Hazard Scenarios -/

inductive ProcessHazard : Type where
  | overpressure     : ProcessHazard
  | underpressure    : ProcessHazard
  | overtemperature  : ProcessHazard
  | undertemperature : ProcessHazard
  | overfill         : ProcessHazard
  | gasRelease       : ProcessHazard
  | fire             : ProcessHazard
  | explosion        : ProcessHazard
  | runawayReaction  : ProcessHazard
  | toxicRelease     : ProcessHazard
  deriving Repr, DecidableEq

/-- SIF functions for common process hazards -/
def sifForHazard : ProcessHazard -> String
  | ProcessHazard.overpressure => "High Pressure Protection (HIPPS)"
  | ProcessHazard.underpressure => "Low Pressure Protection"
  | ProcessHazard.overtemperature => "High Temperature Protection"
  | ProcessHazard.undertemperature => "Low Temperature Protection"
  | ProcessHazard.overfill => "High Level Protection"
  | ProcessHazard.gasRelease => "Gas Detection & ESD"
  | ProcessHazard.fire => "Fire & Gas Detection"
  | ProcessHazard.explosion => "Explosion Prevention"
  | ProcessHazard.runawayReaction => "Reactor Emergency Shutdown"
  | ProcessHazard.toxicRelease => "Toxic Gas Detection & Isolation"

/-! ## Hazard Identification Methods -/

/-- Checklist-based hazard identification -/
structure HazardChecklist where
  items     : List (String × Bool)   -- (item, checked)
  completed : Bool
  deriving Repr

/-- What-if analysis for process deviations -/
structure WhatIfAnalysis where
  scenario   : String
  causes     : List String
  effects    : List String
  protections : List String
  recommendations : List String
  deriving Repr

/-- HAZOP Node: a section of the P&ID being analyzed -/
structure HAZOPNode where
  nodeID      : String
  description : String
  designIntent : String
  deviations  : List HAZOPDeviation
  deriving Repr

/-- Count high-risk deviations in a HAZOP node -/
def countHighRiskDeviations (node : HAZOPNode) : Nat :=
  node.deviations.filter HAZOPDeviation.isHighRisk |>.length

/-- Node passes if no high-risk deviations without safeguards -/
def nodePasses (node : HAZOPNode) : Bool :=
  node.deviations.all (fun d => Not (HAZOPDeviation.requiresSIF d) || HAZOPDeviation.adequatelySafeguarded d)
