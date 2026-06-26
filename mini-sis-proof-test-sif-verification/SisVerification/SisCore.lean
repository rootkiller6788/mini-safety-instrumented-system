-- SIS Proof Test & SIF Verification — Lean 4 Core Definitions
-- L1/L2: IEC 61508/61511. No Mathlib.

inductive SilLevel where | none | sil1 | sil2 | sil3 | sil4
deriving Repr, DecidableEq, Inhabited

def SilLevel.toNat : SilLevel → Nat
  | .none => 0 | .sil1 => 1 | .sil2 => 2 | .sil3 => 3 | .sil4 => 4

def SilLevel.le (a b : SilLevel) : Bool := a.toNat ≤ b.toNat
def SilLevel.lt (a b : SilLevel) : Bool := a.toNat < b.toNat

def silPfdBoundQ : SilLevel → Nat
  | .sil4 => 1 | .sil3 => 10 | .sil2 => 100 | .sil1 => 1000 | .none => 10000

theorem sil_le_refl (s : SilLevel) : s.le s := by cases s <;> decide
theorem sil_none_minimal (s : SilLevel) : SilLevel.none.le s := by cases s <;> decide
theorem sil4_maximal (s : SilLevel) : s.le SilLevel.sil4 := by cases s <;> decide

theorem sil_le_trans {a b c : SilLevel} (h1 : a.le b) (h2 : b.le c) : a.le c := by
  cases a <;> cases b <;> cases c <;> simp [SilLevel.le, SilLevel.toNat] at * <;> decide

inductive VotingArch where
  | oneoo1 | oneoo2 | twooo2 | twooo3 | oneoo3 | twooo4
deriving Repr, DecidableEq, Inhabited

def VotingArch.m : VotingArch → Nat
  | .oneoo1 => 1 | .oneoo2 => 1 | .twooo2 => 2
  | .twooo3 => 2 | .oneoo3 => 1 | .twooo4 => 2

def VotingArch.n : VotingArch → Nat
  | .oneoo1 => 1 | .oneoo2 => 2 | .twooo2 => 2
  | .twooo3 => 3 | .oneoo3 => 3 | .twooo4 => 4

def VotingArch.hft (v : VotingArch) : Nat := v.n - v.m
def VotingArch.channels (v : VotingArch) : Nat := v.n
def VotingArch.isSafetyOriented (v : VotingArch) : Bool := v.hft > 0

theorem hft_nonneg (v : VotingArch) : v.hft ≥ 0 := by
  dsimp [VotingArch.hft, VotingArch.m, VotingArch.n]; cases v <;> decide

theorem hft_channels_relation (v : VotingArch) : v.hft + v.m = v.channels := by
  dsimp [VotingArch.hft, VotingArch.channels, VotingArch.m, VotingArch.n]; cases v <;> decide

theorem hft_lt_channels (v : VotingArch) : v.hft < v.channels := by
  dsimp [VotingArch.hft, VotingArch.channels, VotingArch.m, VotingArch.n]; cases v <;> decide

theorem safety_arch_has_redundancy (v : VotingArch) (h : v.isSafetyOriented) : v.channels > 1 := by
  cases v
  · -- oneoo1: isSafetyOriented = false, channels = 1 → h : False
    simp [VotingArch.isSafetyOriented, VotingArch.channels, VotingArch.hft, VotingArch.m, VotingArch.n] at h
  · -- oneoo2: isSafetyOriented = true, channels = 2
    simp [VotingArch.isSafetyOriented, VotingArch.channels, VotingArch.hft, VotingArch.m, VotingArch.n]
  · -- twooo2: isSafetyOriented = false
    simp [VotingArch.isSafetyOriented, VotingArch.channels, VotingArch.hft, VotingArch.m, VotingArch.n] at h
  · -- twooo3: isSafetyOriented = true, channels = 3
    simp [VotingArch.isSafetyOriented, VotingArch.channels, VotingArch.hft, VotingArch.m, VotingArch.n]
  · -- oneoo3: isSafetyOriented = true, channels = 3
    simp [VotingArch.isSafetyOriented, VotingArch.channels, VotingArch.hft, VotingArch.m, VotingArch.n]
  · -- twooo4: isSafetyOriented = true, channels = 4
    simp [VotingArch.isSafetyOriented, VotingArch.channels, VotingArch.hft, VotingArch.m, VotingArch.n]

theorem oneoo1_hft_zero : VotingArch.oneoo1.hft = 0 := by decide
theorem oneoo2_hft_one : VotingArch.oneoo2.hft = 1 := by decide
theorem twooo3_hft_one : VotingArch.twooo3.hft = 1 := by decide
theorem oneoo3_hft_two : VotingArch.oneoo3.hft = 2 := by decide
theorem twooo4_hft_two : VotingArch.twooo4.hft = 2 := by decide

structure ProofTestInterval where
  hours : Nat
  hours_pos : hours > 0

structure ProofTestCoverage where
  thousandths : Nat
  thousandths_le_1000 : thousandths ≤ 1000

def perfectCoverage : ProofTestCoverage := ⟨1000, by decide⟩
def noCoverage : ProofTestCoverage := ⟨0, by decide⟩
def halfCoverage : ProofTestCoverage := ⟨500, by decide⟩

structure FailureRateDU where
  perBillionHours : Nat
  perBillion_pos : perBillionHours > 0

structure FailureRateDD where
  perBillionHours : Nat

structure BetaFactor where
  thousandths : Nat
  thousandths_le_1000 : thousandths ≤ 1000

def BetaFactor.zero : BetaFactor := ⟨0, by decide⟩
def BetaFactor.fivePercent : BetaFactor := ⟨50, by decide⟩
def BetaFactor.tenPercent : BetaFactor := ⟨100, by decide⟩

structure PfdAvg where
  numerator : Nat
  denominator : Nat
  denominator_pos : denominator > 0

def PfdAvg.zero : PfdAvg := ⟨0, 1, by decide⟩
def PfdAvg.one : PfdAvg := ⟨1, 1, by decide⟩
def PfdAvg.half : PfdAvg := ⟨1, 2, by decide⟩

def PfdAvg.leFrac (a b : PfdAvg) : Bool := a.numerator * b.denominator ≤ b.numerator * a.denominator

def pfd1oo1 (lambdaDu : FailureRateDU) (ti : ProofTestInterval) : PfdAvg :=
  ⟨lambdaDu.perBillionHours * ti.hours, 2000000000, by decide⟩

inductive SifVerificationStatus where
  | pass | failPfd | failPfh | failArch | failSysCap | failResponseTime | failPtc | failIndependence
deriving Repr, DecidableEq, Inhabited

def SifVerificationStatus.hasFailed (s : SifVerificationStatus) : Bool :=
  match s with | .pass => false | _ => true

structure VerificationCriteria where
  pfdPass : Bool
  pfhPass : Bool
  archPass : Bool
  sysCapPass : Bool
  responseTimePass : Bool
  ptcPass : Bool
  spuriousTripPass : Bool
  independencePass : Bool

def VerificationCriteria.allPass (c : VerificationCriteria) : Bool :=
  c.pfdPass && c.pfhPass && c.archPass && c.sysCapPass &&
  c.responseTimePass && c.ptcPass && c.spuriousTripPass && c.independencePass

def VerificationCriteria.countPass (c : VerificationCriteria) : Nat :=
  (if c.pfdPass then 1 else 0) + (if c.pfhPass then 1 else 0) +
  (if c.archPass then 1 else 0) + (if c.sysCapPass then 1 else 0) +
  (if c.responseTimePass then 1 else 0) + (if c.ptcPass then 1 else 0) +
  (if c.spuriousTripPass then 1 else 0) + (if c.independencePass then 1 else 0)

theorem all_pass_implies_count_8 (c : VerificationCriteria) (h : c.allPass) : c.countPass = 8 := by
  unfold VerificationCriteria.allPass at h
  unfold VerificationCriteria.countPass
  cases c
  simp at h
  simp [h]

structure ProofTestRecord where
  tag : String
  durationMinutes : Nat
  duration_pos : durationMinutes > 0
  failuresDetected : Nat
  ptcAchieved : ProofTestCoverage
  resultCode : Nat

structure ProofTestSchedule where
  scheduleId : String
  ti : ProofTestInterval
  nextTestHours : Nat
  testsCompleted : Nat

def ProofTestSchedule.hasOverdueTest (s : ProofTestSchedule) (currentHours : Nat) : Bool :=
  currentHours > s.nextTestHours

def scheduleNextTest (s : ProofTestSchedule) : ProofTestSchedule :=
  { s with nextTestHours := s.nextTestHours + s.ti.hours, testsCompleted := s.testsCompleted + 1 }

theorem schedule_next_advances (s : ProofTestSchedule) :
    (scheduleNextTest s).nextTestHours = s.nextTestHours + s.ti.hours := rfl

theorem schedule_next_increments (s : ProofTestSchedule) :
    (scheduleNextTest s).testsCompleted = s.testsCompleted + 1 := rfl

inductive PtLifecycleState where
  | planned | scheduled | executing | completed | reviewed | closed | overdue | cancelled
deriving Repr, DecidableEq, Inhabited

def canTransitionTo (f t : PtLifecycleState) : Bool :=
  match f, t with
  | .planned, .scheduled => true | .planned, .cancelled => true
  | .scheduled, .executing => true | .scheduled, .overdue => true | .scheduled, .cancelled => true
  | .executing, .completed => true | .completed, .reviewed => true
  | .reviewed, .closed => true | .overdue, .executing => true | .overdue, .cancelled => true
  | _, _ => false

theorem lifecycle_no_self_transition (s : PtLifecycleState) : ¬ (canTransitionTo s s) := by
  cases s <;> decide

theorem lifecycle_closed_terminal (s : PtLifecycleState) : ¬ (canTransitionTo .closed s) := by
  cases s <;> decide

def nominalLifecyclePath : List PtLifecycleState :=
  [.planned, .scheduled, .executing, .completed, .reviewed, .closed]

def pathValid : List PtLifecycleState → Bool
  | [] => true
  | [_] => true
  | s1 :: s2 :: rest => canTransitionTo s1 s2 && pathValid (s2 :: rest)

theorem nominal_path_valid : pathValid nominalLifecyclePath := by
  unfold nominalLifecyclePath pathValid; decide

structure DiagnosticCoverage where
  thousandths : Nat
  thousandths_le_1000 : thousandths ≤ 1000

def DiagnosticCoverage.low : DiagnosticCoverage := ⟨600, by decide⟩
def DiagnosticCoverage.medium : DiagnosticCoverage := ⟨900, by decide⟩
def DiagnosticCoverage.high : DiagnosticCoverage := ⟨990, by decide⟩

structure SensorConfig where
  voting : VotingArch
  lambdaDu : FailureRateDU
  ptc : ProofTestCoverage

structure LogicSolverConfig where
  lambdaDu : FailureRateDU
  ptc : ProofTestCoverage

structure FinalElementConfig where
  voting : VotingArch
  lambdaDu : FailureRateDU
  ptc : ProofTestCoverage
  pstApplicable : Bool

structure SifConfig where
  sensor : SensorConfig
  logic : LogicSolverConfig
  final : FinalElementConfig
  requiredSil : SilLevel
  requiredRrf : Nat
  name : String

structure DeviceType where
  isTypeA : Bool

def DeviceType.maxSil (d : DeviceType) (hft : Nat) : SilLevel :=
  match d.isTypeA, hft with
  | true, 0 => SilLevel.sil2 | true, 1 => SilLevel.sil3 | true, _ => SilLevel.sil4
  | false, 0 => SilLevel.sil1 | false, 1 => SilLevel.sil2
  | false, 2 => SilLevel.sil3 | false, _ => SilLevel.sil4

theorem typeA_hft0_sil2 (d : DeviceType) (h : d.isTypeA) : d.maxSil 0 = SilLevel.sil2 := by
  unfold DeviceType.maxSil; simp [h]

theorem typeB_hft0_sil1 (d : DeviceType) (h : ¬ d.isTypeA) : d.maxSil 0 = SilLevel.sil1 := by
  unfold DeviceType.maxSil; simp [h]

inductive PstApplicability where
  | applicable | notApplicable | partiallyApplicable
deriving DecidableEq

structure RiskReductionFactor where
  factor : Nat
  factor_pos : factor > 0

def rrfFromPfd (pfd : PfdAvg) : RiskReductionFactor :=
  if hzero : pfd.numerator = 0 then ⟨100000, by decide⟩
  else if hgt : pfd.numerator > pfd.denominator then ⟨1, by decide⟩
  else
    have hnum : pfd.numerator > 0 := Nat.pos_of_ne_zero hzero
    have hle : pfd.numerator ≤ pfd.denominator := by omega
    have hdiv : pfd.denominator / pfd.numerator > 0 := Nat.div_pos hle hnum
    ⟨pfd.denominator / pfd.numerator, hdiv⟩

structure PstStrokePercent where
  percent : Nat
  percent_le_100 : percent ≤ 100

def PstStrokePercent.isPartial (p : PstStrokePercent) : Bool := p.percent ≤ 20
def PstStrokePercent.isFull (p : PstStrokePercent) : Bool := p.percent ≥ 90

theorem partial_not_full (p : PstStrokePercent) (hp : p.percent ≤ 20) : p.isFull = false := by
  unfold PstStrokePercent.isFull
  have h100 := p.percent_le_100
  have : 20 < 90 := by decide
  have h_lt : p.percent < 90 := by omega
  have : ¬ (p.percent ≥ 90) := by omega
  simp [this]

structure DemandRate where
  perYear : Nat

def DemandRate.low : DemandRate := ⟨1⟩
def DemandRate.medium : DemandRate := ⟨10⟩
def DemandRate.high : DemandRate := ⟨100⟩

structure SpuriousTripRate where
  eventsPerMillionHours : Nat

structure SystematicCapability where
  maxSil : SilLevel

def SystematicCapability.sufficientFor (sc : SystematicCapability) (required : SilLevel) : Bool :=
  sc.maxSil.toNat ≥ required.toNat

def silAchievedForPfd (pfd : PfdAvg) : SilLevel :=
  let ratio := pfd.numerator * 100000 / pfd.denominator
  if ratio ≤ 1 then SilLevel.sil4 else if ratio ≤ 10 then SilLevel.sil3
  else if ratio ≤ 100 then SilLevel.sil2 else if ratio ≤ 1000 then SilLevel.sil1
  else SilLevel.none

structure VerificationReport where
  sifName : String
  overallPass : Bool
  silAchieved : SilLevel
  tiRecommended : Nat

def generateReport (sifName : String) (pfd : PfdAvg) (ti : Nat) : VerificationReport :=
  let sil := silAchievedForPfd pfd
  { sifName := sifName, overallPass := sil.toNat ≥ 2, silAchieved := sil, tiRecommended := ti }

#eval SilLevel.sil3.toNat
#eval SilLevel.sil3.le SilLevel.sil4
#eval VotingArch.twooo3.hft
#eval VotingArch.twooo3.channels
#eval VotingArch.oneoo2.hft
#eval SifVerificationStatus.pass.hasFailed
#eval perfectCoverage.thousandths
#eval nominalLifecyclePath
#eval silAchievedForPfd PfdAvg.zero
