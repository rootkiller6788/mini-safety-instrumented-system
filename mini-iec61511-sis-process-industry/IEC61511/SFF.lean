/-
  IEC61511/SFF.lean -- Safe Failure Fraction & Diagnostic Coverage
  Reference: IEC 61508-2:2010 Tables 2 & 3; IEC 61511-1 Clause 11.4

  L1: SFF, DC, lambda definitions
  L2: SFF band classification
  L4: SFF/HFT constraint theorems
  L5: Case analysis proofs on SFF bands
-/

/-! ## Failure Rate Categories

Per IEC 61508-4 Clause 3.6:
  lambda_S  = safe failure rate
  lambda_DD = dangerous detected failure rate
  lambda_DU = dangerous undetected failure rate
  lambda_total = lambda_S + lambda_DD + lambda_DU
-/

structure FailureRates where
  lambdaS  : Nat   -- Safe failures
  lambdaDD : Nat   -- Dangerous detected
  lambdaDU : Nat   -- Dangerous undetected
  deriving Repr, Inhabited

namespace FailureRates

/-- Total failure rate -/
def total (fr : FailureRates) : Nat :=
  fr.lambdaS + fr.lambdaDD + fr.lambdaDU

/-- Dangerous failure rate (detected + undetected) -/
def dangerous (fr : FailureRates) : Nat :=
  fr.lambdaDD + fr.lambdaDU

/-- Safe failure rate -/
def safe (fr : FailureRates) : Nat := fr.lambdaS

/-- Safe Failure Fraction per IEC 61508-4 Clause 3.6.15 -/
def sff (fr : FailureRates) : Nat :=
  fr.lambdaS + fr.lambdaDD

/-- Diagnostic Coverage per IEC 61508-4 Clause 3.8.6 -/
def dc (fr : FailureRates) : Nat :=
  fr.lambdaDD

/-- Total dangerous failures -/
def totalDangerous (fr : FailureRates) : Nat :=
  fr.lambdaDD + fr.lambdaDU

theorem sff_le_total (fr : FailureRates) : sff fr <= total fr := by
  unfold sff total; omega

theorem dc_le_totalDangerous (fr : FailureRates) : dc fr <= totalDangerous fr := by
  unfold dc totalDangerous; omega

theorem total_eq_sff_plus_lambdaDU (fr : FailureRates) : total fr = sff fr + fr.lambdaDU := by
  unfold total sff; omega

theorem sff_zero_iff_all_dangerous_undetected (fr : FailureRates) :
    sff fr = 0 <-> fr.lambdaS = 0 /\ fr.lambdaDD = 0 := by
  unfold sff; omega

theorem sff_eq_total_iff_lambdaDU_zero (fr : FailureRates) :
    sff fr = total fr <-> fr.lambdaDU = 0 := by
  unfold sff total; omega

/-- High diagnostic coverage means most dangerous failures are detected -/
def highDC (fr : FailureRates) : Bool :=
  totalDangerous fr > 0 && dc fr * 100 >= 99 * totalDangerous fr

end FailureRates

/-! ## SFF Band Classification

Per IEC 61508-2 Tables 2 & 3, SFF is divided into 4 bands:
  Band 1: SFF < 60%
  Band 2: 60% <= SFF < 90%
  Band 3: 90% <= SFF < 99%
  Band 4: SFF >= 99%
-/

inductive SFFBand : Type where
  | lt60     : SFFBand   -- SFF < 60%
  | ge60lt90 : SFFBand   -- 60% <= SFF < 90%
  | ge90lt99 : SFFBand   -- 90% <= SFF < 99%
  | ge99     : SFFBand   -- SFF >= 99%
  deriving Repr, DecidableEq, Inhabited

namespace SFFBand

/-- SFF percentage to band classification.
    Input: sff_numerator (lambda_S + lambda_DD), total_failures -/
def classify (sffNum total : Nat) : SFFBand :=
  if total = 0 then ge99
  else
    let ratio := (sffNum * 100) / total
    if ratio < 60 then lt60
    else if ratio < 90 then ge60lt90
    else if ratio < 99 then ge90lt99
    else ge99

/-- Band ordering: lt60 < ge60lt90 < ge90lt99 < ge99 -/
def le : SFFBand -> SFFBand -> Bool
  | lt60, _ => true
  | _, lt60 => false
  | ge60lt90, _ => true
  | _, ge60lt90 => false
  | ge90lt99, _ => true
  | _, ge90lt99 => false
  | ge99, ge99 => true

theorem le_refl (b : SFFBand) : le b b := by
  cases b <;> simp [le]

theorem le_trans (a b c : SFFBand) (h1 : le a b) (h2 : le b c) : le a c := by
  cases a <;> cases b <;> cases c <;> simp [le] at h1 h2 <;> try assumption

theorem le_total (a b : SFFBand) : le a b \/ le b a := by
  cases a <;> cases b <;> simp [le]

theorem ge99_max (b : SFFBand) : le b ge99 := by cases b <;> simp [le]
theorem lt60_min (b : SFFBand) : le lt60 b := by cases b <;> simp [le]

/-- Higher SFF band is less restrictive for HFT -/
def isLessRestrictive : SFFBand -> SFFBand -> Bool := le

end SFFBand

/-! ## Diagnostic Coverage Bands

Per IEC 61508-2 Table 2 Note, DC can be used to classify
subsystems. We define DC bands consistent with the standard.
-/

inductive DCBand : Type where
  | none   : DCBand   -- DC < 60%
  | low    : DCBand   -- 60% <= DC < 90%
  | medium : DCBand   -- 90% <= DC < 99%
  | high   : DCBand   -- DC >= 99%
  deriving Repr, DecidableEq

namespace DCBand

def classify (dcNum totalDangerous : Nat) : DCBand :=
  if totalDangerous = 0 then high
  else
    let ratio := (dcNum * 100) / totalDangerous
    if ratio < 60 then none
    else if ratio < 90 then low
    else if ratio < 99 then medium
    else high

end DCBand

/-! ## SFF/DC Relationship

Key relationship: SFF >= DC for any system where
lambda_S >= 0 (always true in practice).
-/

theorem sff_ge_dc (fr : FailureRates) : FailureRates.sff fr >= FailureRates.dc fr := by
  unfold FailureRates.sff FailureRates.dc
  omega

/-- If SFF is in ge99 band, DC may be lower due to safe failures -/
theorem sff_ge99_dc_any (fr : FailureRates) (h : FailureRates.sff fr * 100 >= 99 * FailureRates.total fr) :
    FailureRates.dc fr <= FailureRates.sff fr := by
  unfold FailureRates.sff FailureRates.dc
  omega

/-! ## Hardware Fault Tolerance (HFT) from SFF

IEC 61508-2 Table 2 (Type A) and Table 3 (Type B):
  minimum HFT depends on SIL and SFF band.
  This is formalized in ArchitecturalConstraints.lean.
  Here we provide the SFF-dependent HFT lookup structure.
-/

/-- HFT requirement keyed by (SIL, SFF band) -/
def hftFromSFF (sil : Nat) (band : SFFBand) : Option Nat :=
  match sil, band with
  | 1, SFFBand.lt60 => some 0
  | 1, SFFBand.ge60lt90 => some 0
  | 1, SFFBand.ge90lt99 => some 0
  | 1, SFFBand.ge99 => some 0
  | 2, SFFBand.lt60 => some 1
  | 2, SFFBand.ge60lt90 => some 1
  | 2, SFFBand.ge90lt99 => some 0
  | 2, SFFBand.ge99 => some 0
  | 3, SFFBand.lt60 => some 2
  | 3, SFFBand.ge60lt90 => some 1
  | 3, SFFBand.ge90lt99 => some 1
  | 3, SFFBand.ge99 => some 0
  | 4, SFFBand.lt60 => some 3
  | 4, SFFBand.ge60lt90 => some 3
  | 4, SFFBand.ge90lt99 => some 2
  | 4, SFFBand.ge99 => some 1
  | _, _ => none

theorem hftFromSFF_sil1_any_0 (b : SFFBand) : hftFromSFF 1 b = some 0 := by
  cases b <;> simp [hftFromSFF]

theorem hftFromSFF_sil4_ge99_1 : hftFromSFF 4 SFFBand.ge99 = some 1 := by
  simp [hftFromSFF]
