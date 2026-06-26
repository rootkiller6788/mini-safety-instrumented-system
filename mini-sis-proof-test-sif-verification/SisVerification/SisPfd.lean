-- SisPfd.lean — L3/L4: PFD_avg Structures & Theorems. IEC 61508-6.
import SisVerification.SisCore

structure PfdInput where
  lambdaDu : FailureRateDU
  ti : ProofTestInterval
  beta : BetaFactor
  ptc : ProofTestCoverage

structure PfdOutput where
  pfd : PfdAvg
  architecture : VotingArch
  silAchieved : SilLevel

-- PFD formulas for all 6 voting architectures (IEC 61508-6 B.2)
def pfd1oo1Val (ld : FailureRateDU) (ti : ProofTestInterval) : PfdAvg :=
  ⟨ld.perBillionHours * ti.hours, 2000000000, by decide⟩

def pfd1oo2Val (ld : FailureRateDU) (ti : ProofTestInterval) (beta : BetaFactor) : PfdAvg :=
  let lt := ld.perBillionHours * ti.hours
  let bn := beta.thousandths
  let comp := 1000 - bn
  let p1 := comp * lt * lt / 1000
  let p2 := bn * lt * 500 / 1000
  ⟨p1 / 3 + p2, 3000000000000, by decide⟩

def pfd2oo2Val (ld : FailureRateDU) (ti : ProofTestInterval) : PfdAvg :=
  let lt := ld.perBillionHours * ti.hours
  let p1 := lt * 3
  let p2 := lt * lt / 1000
  ⟨(p1 - p2) / 3, 2000000000, by decide⟩

def pfd2oo3Val (ld : FailureRateDU) (ti : ProofTestInterval) (beta : BetaFactor) : PfdAvg :=
  let lt := ld.perBillionHours * ti.hours
  let bn := beta.thousandths
  let comp := 1000 - bn
  let p1 := comp * lt * lt / 1000
  let p2 := bn * lt * 500 / 1000
  ⟨p1 + p2, 1000000000000000000, by decide⟩

def pfd1oo3Val (ld : FailureRateDU) (ti : ProofTestInterval) : PfdAvg :=
  let lt := ld.perBillionHours * ti.hours
  ⟨lt * lt * lt / 4000000000000000000, 1000000000000000000000000000, by decide⟩

def pfd2oo4Val (ld : FailureRateDU) (ti : ProofTestInterval) (beta : BetaFactor) : PfdAvg :=
  let lt := ld.perBillionHours * ti.hours
  let bn := beta.thousandths
  let comp := 1000 - bn
  let p1 := comp * 6 * lt * lt / 5000
  let p2 := bn * lt * 500 / 1000
  ⟨p1 + p2, 1000000000000000000, by decide⟩

-- PFD arch dispatcher
def pfdForArch (arch : VotingArch) (ld : FailureRateDU) (ti : ProofTestInterval) (beta : BetaFactor) : PfdAvg :=
  match arch with
  | .oneoo1 => pfd1oo1Val ld ti
  | .oneoo2 => pfd1oo2Val ld ti beta
  | .twooo2 => pfd2oo2Val ld ti
  | .twooo3 => pfd2oo3Val ld ti beta
  | .oneoo3 => pfd1oo3Val ld ti
  | .twooo4 => pfd2oo4Val ld ti beta

-- SIL for arch
def silForArch (arch : VotingArch) (ld : FailureRateDU) (ti : ProofTestInterval) (beta : BetaFactor) : SilLevel :=
  silAchievedForPfd (pfdForArch arch ld ti beta)

-- Architecture recommendation engine
def recommendArch (ld : FailureRateDU) (ti : ProofTestInterval) (beta : BetaFactor) (target : SilLevel) : VotingArch :=
  let archs := [VotingArch.oneoo1, VotingArch.oneoo2, VotingArch.twooo2, VotingArch.twooo3, VotingArch.oneoo3, VotingArch.twooo4]
  let rec find (lst : List VotingArch) : VotingArch :=
    match lst with
    | [] => VotingArch.oneoo1
    | a :: rest => if (silForArch a ld ti beta).le target then a else find rest
  find archs

-- PFD with Proof Test Coverage
def pfdWithPtc (basePfd : PfdAvg) (ptc : ProofTestCoverage) : PfdAvg :=
  have hden : 1000 * basePfd.denominator > 0 := by
    apply Nat.mul_pos (by decide) basePfd.denominator_pos
  ⟨ptc.thousandths * basePfd.numerator, 1000 * basePfd.denominator, hden⟩

-- HFT vs SIL requirements
def hftRequiredForSil (sil : SilLevel) : Nat :=
  match sil with
  | .none => 0 | .sil1 => 0 | .sil2 => 1 | .sil3 => 1 | .sil4 => 2

def hftSatisfiesSil (v : VotingArch) (sil : SilLevel) : Bool := v.hft ≥ hftRequiredForSil sil

theorem oneoo1_satisfies_sil1 : hftSatisfiesSil VotingArch.oneoo1 SilLevel.sil1 := by
  unfold hftSatisfiesSil hftRequiredForSil VotingArch.hft VotingArch.m VotingArch.n; decide

theorem oneoo2_satisfies_sil3 : hftSatisfiesSil VotingArch.oneoo2 SilLevel.sil3 := by
  unfold hftSatisfiesSil hftRequiredForSil VotingArch.hft VotingArch.m VotingArch.n; decide

theorem twooo4_satisfies_sil4 : hftSatisfiesSil VotingArch.twooo4 SilLevel.sil4 := by
  unfold hftSatisfiesSil hftRequiredForSil VotingArch.hft VotingArch.m VotingArch.n; decide

theorem oneoo1_not_sil4 : ¬ hftSatisfiesSil VotingArch.oneoo1 SilLevel.sil4 := by
  unfold hftSatisfiesSil hftRequiredForSil VotingArch.hft VotingArch.m VotingArch.n; decide

-- Architectural constraint check (IEC 61508-2 Tables 2/3)
def archConstraintCheck (d : DeviceType) (v : VotingArch) (target : SilLevel) : Bool :=
  (d.maxSil v.hft).toNat ≥ target.toNat

theorem typeA_hft0_sil2_ok (d : DeviceType) (hA : d.isTypeA) (v : VotingArch) (h_hft : v.hft = 0) :
    archConstraintCheck d v SilLevel.sil2 := by
  unfold archConstraintCheck; rw [h_hft]
  have h := typeA_hft0_sil2 d hA; rw [h]; simp [SilLevel.toNat]

-- Response time budget
structure ResponseTimeBudget where
  sensorSec : Nat
  logicSec : Nat
  finalSec : Nat
  maxTotalSec : Nat

def responseTimeOk (budget : ResponseTimeBudget) : Bool :=
  budget.sensorSec + budget.logicSec + budget.finalSec ≤ budget.maxTotalSec

theorem rt_ok_zero (budget : ResponseTimeBudget) (h1 : budget.sensorSec = 0) (h2 : budget.logicSec = 0)
    (h3 : budget.finalSec = 0) (hmax : budget.maxTotalSec ≥ 0) : responseTimeOk budget := by
  unfold responseTimeOk; simp [h1, h2, h3, hmax]

-- Safety classification
inductive SafetyClassification where | acceptable | marginal | unacceptable
deriving Repr, DecidableEq

def classifySafety (pfd : PfdAvg) (target : SilLevel) : SafetyClassification :=
  let ach := silAchievedForPfd pfd
  if ach.le target then .acceptable
  else if ach.toNat = target.toNat + 1 then .marginal
  else .unacceptable

theorem acceptable_implies_le (pfd : PfdAvg) (target : SilLevel)
    (h : classifySafety pfd target = SafetyClassification.acceptable) : (silAchievedForPfd pfd).le target := by
  unfold classifySafety at h
  by_cases hc : (silAchievedForPfd pfd).le target
  · exact hc
  · by_cases hm : (silAchievedForPfd pfd).toNat = target.toNat + 1
    · simp [hc, hm] at h
    · simp [hc, hm] at h

-- PFH from PFD
structure PfhResult where
  pfhNum : Nat
  pfhDen : Nat

def pfhFromPfd (pfd : PfdAvg) (tiHours : Nat) (h : tiHours > 0) : PfhResult :=
  ⟨pfd.numerator * 2, pfd.denominator * tiHours⟩

-- MTTF spurious
def mttfSpurious (str : SpuriousTripRate) : Nat :=
  if str.eventsPerMillionHours = 0 then 1000000000 else 1000000 / str.eventsPerMillionHours

-- Time window overlap
structure TimeWindow where
  startH : Nat
  endH : Nat
  end_gt_start : endH > startH

def windowOverlap (a b : TimeWindow) : Bool := a.startH < b.endH && b.startH < a.endH

theorem overlap_symmetric (a b : TimeWindow) : windowOverlap a b = windowOverlap b a := by
  unfold windowOverlap; by_cases h1 : a.startH < b.endH <;> by_cases h2 : b.startH < a.endH <;> simp [h1, h2]

-- Criteria decision
inductive CriteriaDecision where | passAll | remedialAction | redesign
deriving Repr, DecidableEq

def evaluateCriteria (c : VerificationCriteria) : CriteriaDecision :=
  if c.allPass then .passAll
  else if c.countPass ≥ 6 then .remedialAction
  else .redesign

theorem all_pass_gives_passAll (c : VerificationCriteria) (h : c.allPass) :
    evaluateCriteria c = CriteriaDecision.passAll := by
  unfold evaluateCriteria; rw [h]; rfl

-- PFD verification summary
structure PfdVerificationSummary where
  sifName : String
  arch : VotingArch
  pfdNum : Nat
  pfdDen : Nat
  silOk : Bool

def generatePfdSummary (name : String) (arch : VotingArch) (ld : FailureRateDU)
    (ti : ProofTestInterval) (beta : BetaFactor) (target : SilLevel) : PfdVerificationSummary :=
  let pfd := pfdForArch arch ld ti beta
  let sil := silAchievedForPfd pfd
  { sifName := name, arch := arch, pfdNum := pfd.numerator, pfdDen := pfd.denominator
    silOk := sil.le target }

-- PST Impact Factor
def pstImpactFactor (pstDc : DiagnosticCoverage) (pstHours fullTiHours lambdaPerBillion : Nat) : Nat :=
  let fullPfd := lambdaPerBillion * fullTiHours
  let pstPfd := lambdaPerBillion * pstHours
  (pstDc.thousandths * pstPfd + (1000 - pstDc.thousandths) * fullPfd) / 1000

-- Combined coverage
def combinedCov (ptc : ProofTestCoverage) (pstDc : DiagnosticCoverage) : Nat :=
  1000 - ((1000 - ptc.thousandths) * (1000 - pstDc.thousandths) / 1000)

#eval pfd2oo3Val ⟨100, by decide⟩ ⟨8760, by decide⟩ BetaFactor.tenPercent
#eval pfdForArch VotingArch.twooo3 ⟨100, by decide⟩ ⟨8760, by decide⟩ BetaFactor.tenPercent
#eval silForArch VotingArch.twooo3 ⟨100, by decide⟩ ⟨8760, by decide⟩ BetaFactor.tenPercent
#eval hftSatisfiesSil VotingArch.oneoo1 SilLevel.sil1
#eval hftSatisfiesSil VotingArch.oneoo2 SilLevel.sil3
#eval hftSatisfiesSil VotingArch.twooo4 SilLevel.sil4
#eval classifySafety (pfd1oo1Val ⟨50, by decide⟩ ⟨8760, by decide⟩) SilLevel.sil2
#eval generatePfdSummary "SIF-001" VotingArch.twooo3 ⟨100, by decide⟩ ⟨8760, by decide⟩ BetaFactor.tenPercent SilLevel.sil3
#eval combinedCov halfCoverage DiagnosticCoverage.low
