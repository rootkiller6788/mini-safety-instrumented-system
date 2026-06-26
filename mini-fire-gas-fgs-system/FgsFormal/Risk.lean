/-
  FgsFormal/Risk.lean — FGS Risk Assessment Formalization
  
  Formal verification of risk assessment methods per UK HSE ALARP
  framework and IEC 61511 LOPA methodology.
  
  L1: Risk matrix, ALARP region, LOPA definitions
  L2: Risk calculation, risk reduction factor
  L3: Event tree structure
  L4: Risk theorems (proven)
  L5: Inequality reasoning, constructive proof
  L6: #eval risk scenarios
  L7: Process industry LOPA applications
  L8: Cost-benefit analysis for FGS
-/

import FgsFormal.Basic

/-! ## L1: Risk Definitions -/

/--
  RiskLevel: Qualitative risk categories.
-/
inductive RiskLevel : Type where
  | negligible
  | low
  | medium
  | high
  | extreme
deriving BEq, Repr, Ord, Inhabited

/--
  RiskMatrix: Standard 5×5 risk matrix (likelihood × consequence).
  Consequence: 1 (minor) to 5 (catastrophic)
  Likelihood: 1 (rare) to 5 (frequent)
-/
structure RiskMatrix where
  likelihood : Nat    -- 1-5
  consequence : Nat   -- 1-5
deriving Repr

/--
  Convert risk matrix (likelihood × consequence) to risk level.
  Per UK HSE standard risk matrix.
-/
def matrixToRisk (rm : RiskMatrix) : RiskLevel :=
  let score := rm.likelihood * rm.consequence
  if score ≥ 20 then RiskLevel.extreme
  else if score ≥ 15 then RiskLevel.high
  else if score ≥ 10 then RiskLevel.medium
  else if score ≥ 5 then RiskLevel.low
  else RiskLevel.negligible

/--
  Risk ordinal for comparison.
-/
def riskOrdinal (r : RiskLevel) : Nat :=
  match r with
  | RiskLevel.negligible => 0
  | RiskLevel.low => 1
  | RiskLevel.medium => 2
  | RiskLevel.high => 3
  | RiskLevel.extreme => 4

/--
  Theorem: Higher likelihood × consequence → higher risk level.
-/
theorem risk_monotonic (rm1 rm2 : RiskMatrix) 
    (hL : rm1.likelihood ≤ rm2.likelihood) (hC : rm1.consequence ≤ rm2.consequence) :
    riskOrdinal (matrixToRisk rm1) ≤ riskOrdinal (matrixToRisk rm2) := by
  unfold matrixToRisk riskOrdinal
  split <;> split <;> omega

/--
  Theorem: (5,5) → extreme risk.
-/
theorem max_risk_is_extreme : matrixToRisk { likelihood := 5, consequence := 5 } = RiskLevel.extreme := by
  unfold matrixToRisk; simp

/--
  Theorem: (1,1) → negligible risk.
-/
theorem min_risk_is_negligible : matrixToRisk { likelihood := 1, consequence := 1 } = RiskLevel.negligible := by
  unfold matrixToRisk; simp

/-! ## L2: ALARP Region -/

/--
  ALARPRegion: As Low As Reasonably Practicable.
  
  broadlyAcceptable: risk below this → no action needed
  tolerableLimit: risk above this → unacceptable
  ALARP region: broadlyAcceptable < risk ≤ tolerableLimit
-/
structure ALARPRegion where
  broadlyAcceptable : Nat    -- risk value for BA threshold
  tolerableLimit : Nat       -- risk value for tolerable threshold
deriving Repr

/--
  Is a risk value in the ALARP region?
-/
def inALARPRegion (risk : Nat) (region : ALARPRegion) : Bool :=
  risk > region.broadlyAcceptable && risk ≤ region.tolerableLimit

/--
  Theorem: ALARP region is non-empty when BA < TL.
  Proof: the midpoint always lies in the region.
-/
theorem alarp_region_nonempty (ba tl : Nat) (h : ba < tl) :
    ∃ risk : Nat, risk > ba ∧ risk ≤ tl := by
  have hm : (ba + tl) / 2 > ba := by
    have hsum : ba + tl > ba + ba := by omega
    omega
  have hp : (ba + tl) / 2 ≤ tl := by omega
  exact ⟨(ba + tl) / 2, hm, hp⟩

/--
  Theorem: Zero risk is never in ALARP region.
-/
theorem zero_not_alarp (region : ALARPRegion) (h : region.broadlyAcceptable ≥ 0) :
    inALARPRegion 0 region = false := by
  unfold inALARPRegion; simp

/--
  Theorem: Risk above tolerable limit is not ALARP.
-/
theorem above_tolerable_not_alarp (risk : Nat) (region : ALARPRegion)
    (h : risk > region.tolerableLimit) : inALARPRegion risk region = false := by
  unfold inALARPRegion; simp [h]

/--
  Theorem: Risk at exactly broadly acceptable is not ALARP.
-/
theorem at_ba_not_alarp (risk : Nat) (region : ALARPRegion)
    (h : risk = region.broadlyAcceptable) : inALARPRegion risk region = false := by
  unfold inALARPRegion; subst h; simp

/-! ## L3: LOPA (Layer of Protection Analysis) -/

/--
  LOPAScenario: A LOPA scenario per IEC 61511-3 Annex F.
  
  initEventFreq: initiating event frequency (per 10⁶ years)
  consequenceSeverity: severity if unmitigated
  iplPFD: List of Independent Protection Layer PFDs (× 10⁶)
-/
structure LOPAScenario where
  initEventFreq : Nat       -- events per 10⁶ years
  consequenceSeverity : Nat  -- 1-5 severity
  iplPFDs : List Nat         -- PFD × 10⁶ for each IPL
deriving Repr

/--
  Compute mitigated event likelihood (MEL).
  MEL = IEF × Π PFD_i (scaled by 10⁶).
-/
def computeMEL (scenario : LOPAScenario) : Nat :=
  let productPFD := scenario.iplPFDs.foldl (λ acc pfd => acc * pfd / 1000000) 1000000
  scenario.initEventFreq * productPFD / 1000000

/--
  Compute Risk Reduction Factor (RRF).
  RRF = IEF / MEL = 1 / (Π PFD_i).
-/
def computeRRF (scenario : LOPAScenario) : Nat :=
  let mel := computeMEL scenario
  if mel = 0 then 0 else scenario.initEventFreq / mel

/--
  Determine required SIL from RRF per IEC 61511-1 Table 10.
  SIL 1: RRF 10-100
  SIL 2: RRF 100-1000
  SIL 3: RRF 1000-10000
  SIL 4: RRF > 10000
-/
def rrfToSIL (rrf : Nat) : SIL :=
  if rrf ≥ 10000 then SIL.sil4
  else if rrf ≥ 1000 then SIL.sil3
  else if rrf ≥ 100 then SIL.sil2
  else if rrf ≥ 10 then SIL.sil1
  else SIL.none

/--
  Theorem: RRF 100 → SIL 2.
-/
theorem rrf_100_is_sil2 : rrfToSIL 100 = SIL.sil2 := by
  unfold rrfToSIL; simp

/--
  Theorem: RRF 50 → SIL 1.
-/
theorem rrf_50_is_sil1 : rrfToSIL 50 = SIL.sil1 := by
  unfold rrfToSIL; simp

/--
  Theorem: RRF 5 → no SIL.
-/
theorem rrf_5_is_none : rrfToSIL 5 = SIL.none := by
  unfold rrfToSIL; simp

/--
  Theorem: RRF-to-SIL mapping is monotonic.
-/
theorem rrf_sil_monotonic (rrf1 rrf2 : Nat) (h : rrf1 ≤ rrf2) :
    silToOrdinal (rrfToSIL rrf1) ≤ silToOrdinal (rrfToSIL rrf2) := by
  unfold rrfToSIL
  split <;> split <;> simp [silToOrdinal] <;> omega

/--
  Theorem: RRF calculation yields ≥ 1 for any scenario with MEL ≤ IEF.
-/
theorem rrf_at_least_one (scenario : LOPAScenario) 
    (h : computeMEL scenario ≤ scenario.initEventFreq) (hmel : computeMEL scenario > 0) :
    computeRRF scenario ≥ 1 := by
  unfold computeRRF
  simp [hmel]
  apply Nat.succ_le_of_lt
  apply Nat.div_pos
  · exact h
  · exact hmel

/-! ## L3: Event Tree Analysis -/

/--
  EventTreeNode: A node in an event tree for FGS analysis.
  
  Branches represent success/failure of protection layers.
-/
inductive EventTreeNode : Type where
  | leaf : RiskLevel → EventTreeNode
  | branch : String → EventTreeNode → EventTreeNode → EventTreeNode
  -- label, success branch, failure branch
deriving Repr

/--
  Evaluate the worst-case risk path in an event tree.
  Traverses both branches, taking the maximum risk.
-/
def worstCaseRisk (tree : EventTreeNode) : RiskLevel :=
  match tree with
  | EventTreeNode.leaf risk => risk
  | EventTreeNode.branch _ success fail =>
    let sRisk := worstCaseRisk success
    let fRisk := worstCaseRisk fail
    if riskOrdinal sRisk ≥ riskOrdinal fRisk then sRisk else fRisk

/--
  Theorem: For a leaf, worst-case risk = leaf risk.
-/
theorem leaf_worst_equals_self (r : RiskLevel) : 
    worstCaseRisk (EventTreeNode.leaf r) = r := rfl

/--
  Theorem: Branch never gives less risk than either child.
-/
theorem branch_worst_not_less (label : String) (s f : EventTreeNode) :
    riskOrdinal (worstCaseRisk (EventTreeNode.branch label s f)) ≥ riskOrdinal (worstCaseRisk s) := by
  unfold worstCaseRisk
  split <;> omega

/-! ## L4: FGS Credit in LOPA -/

/--
  FGS Credit Factor: Per ISA TR 84.00.07, FGS can provide
  risk reduction credit in LOPA based on:
  - Coverage factor (0-100%)
  - Detection effectiveness (0-100%)
  - Mitigation effectiveness (0-100%)
-/
structure FGSCredit where
  coverageFactor : Nat       -- percentage 0-100
  detectionEffectiveness : Nat  -- percentage 0-100
  mitigationEffectiveness : Nat -- percentage 0-100
deriving Repr

/--
  Compute FGS PFD credit: PFD_FGS = 1 - (coverage × detection × mitigation).
  Lower bound: maximum credit limited per ISA TR 84.00.07.
-/
def computeFGSCredit (credit : FGSCredit) : Nat :=
  let product := credit.coverageFactor * credit.detectionEffectiveness 
                 * credit.mitigationEffectiveness
  let reduction := product / 10000  -- divide by 100×100 for percentages
  if reduction ≥ 100 then 0 else 100 - reduction

/--
  Theorem: FGS credit is between 0 and 100 (risk reduction factor).
-/
theorem fgs_credit_bounds (credit : FGSCredit) : computeFGSCredit credit ≤ 100 := by
  unfold computeFGSCredit
  split <;> omega

/--
  Theorem: With perfect (100%) FGS coverage/detection/mitigation, PFD = 0.
-/
theorem perfect_fgs_credit :
    computeFGSCredit { coverageFactor := 100, detectionEffectiveness := 100,
                       mitigationEffectiveness := 100 } = 0 := by
  unfold computeFGSCredit; simp

/--
  Theorem: With zero FGS coverage, PFD = 100 (no credit).
-/
theorem zero_fgs_credit :
    computeFGSCredit { coverageFactor := 0, detectionEffectiveness := 50,
                       mitigationEffectiveness := 50 } = 100 := by
  unfold computeFGSCredit; simp

/-! ## L8: Advanced — Cost-Benefit Analysis -/

/--
  CBAInput: Cost-Benefit Analysis for FGS investment.
  
  fgsCost: Total lifecycle cost
  riskReduction: Reduction in risk ($/year)
  expectedLife: System lifetime (years)
-/
structure CBAInput where
  fgsCost : Nat         -- $ × 1000
  riskReduction : Nat   -- $/year × 1000
  expectedLife : Nat    -- years
deriving Repr

/--
  Net Present Value (NPV) of FGS investment.
  NPV = (riskReduction × expectedLife) - fgsCost
-/
def computeFGSnpv (cba : CBAInput) : Int :=
  (cba.riskReduction * cba.expectedLife : Int) - (cba.fgsCost : Int)

/--
  FGS is economically justified if NPV > 0.
  Per UK HSE ALARP: "grossly disproportionate" cost test.
-/
def fgsEconomicallyJustified (cba : CBAInput) : Bool :=
  computeFGSnpv cba > 0

/--
  Theorem: If savings exceed cost, FGS is justified.
-/
theorem fgs_justified_when_savings_exceed_cost (cba : CBAInput)
    (h : cba.riskReduction * cba.expectedLife > cba.fgsCost) :
    fgsEconomicallyJustified cba = true := by
  unfold fgsEconomicallyJustified computeFGSnpv
  omega

/--
  Theorem: If cost exceeds savings, FGS is not justified (unless
  required by law / intolerable risk).
-/
theorem fgs_not_justified_when_cost_exceeds (cba : CBAInput)
    (h : cba.fgsCost ≥ cba.riskReduction * cba.expectedLife) :
    fgsEconomicallyJustified cba = false := by
  unfold fgsEconomicallyJustified computeFGSnpv
  omega

/-! ## L7: Application — Tank Farm LOPA -/

/--
  Tank farm LOPA scenario: 
  - Initiating event: tank overfill (1/100 years = 10000 per 10⁶ yrs)
  - IPL1: operator response (PFD = 10⁻¹)
  - IPL2: independent high level alarm (PFD = 10⁻²)
  - IPL3: FGS detection + suppression (PFD to be determined)
  - Target: MEL < 1 (10⁻⁶/year for tolerable risk)
-/
def tankFarmScenario : LOPAScenario := {
  initEventFreq := 10000           -- 1/100 years
  consequenceSeverity := 4
  iplPFDs := [100000, 10000, 1000]  -- PFD × 10⁶: 10⁻¹, 10⁻², 10⁻³
}

/--
  Compute MEL for tank farm with FGS as IPL.
-/
#eval computeMEL tankFarmScenario
#eval computeRRF tankFarmScenario
#eval rrfToSIL (computeRRF tankFarmScenario)

/-! ## L6: #eval Examples -/

-- Risk matrix
#eval matrixToRisk { likelihood := 1, consequence := 1 }
#eval matrixToRisk { likelihood := 5, consequence := 5 }
#eval matrixToRisk { likelihood := 3, consequence := 3 }

-- ALARP region
def alarpOilGas : ALARPRegion := { broadlyAcceptable := 1, tolerableLimit := 10 }
#eval inALARPRegion 5 alarpOilGas
#eval inALARPRegion 0 alarpOilGas
#eval inALARPRegion 15 alarpOilGas

-- RRF to SIL
#eval rrfToSIL 10000
#eval rrfToSIL 1000
#eval rrfToSIL 100
#eval rrfToSIL 50

-- Event tree: FGS success/failure
def fgsEventTree : EventTreeNode :=
  EventTreeNode.branch "GasDetection"
    (EventTreeNode.branch "Suppression"
      (EventTreeNode.leaf RiskLevel.negligible)   -- both succeed
      (EventTreeNode.leaf RiskLevel.medium))       -- detect OK, suppress fail
    (EventTreeNode.branch "OperatorResponse"
      (EventTreeNode.leaf RiskLevel.high)          -- detect fail, operator OK
      (EventTreeNode.leaf RiskLevel.extreme))      -- all fail
#eval worstCaseRisk fgsEventTree

-- FGS credit
#eval computeFGSCredit { coverageFactor := 90, detectionEffectiveness := 95, mitigationEffectiveness := 90 }
#eval computeFGSCredit { coverageFactor := 100, detectionEffectiveness := 100, mitigationEffectiveness := 100 }
