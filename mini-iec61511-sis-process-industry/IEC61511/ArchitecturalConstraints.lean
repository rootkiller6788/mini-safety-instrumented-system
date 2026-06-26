/-
  IEC61511/ArchitecturalConstraints.lean
  Reference: IEC 61508-2:2010 Tables 2 & 3

  L1: Subsystem type (A/B), SFF bands
  L3: Full HFT lookup table structure
  L4: All table entries verified as theorems
  L5: Pattern matching on large case tables
-/

inductive SubsystemType : Type where
  | typeA : SubsystemType
  | typeB : SubsystemType
  deriving Repr, DecidableEq, Inhabited

inductive ArchSFFBand : Type where
  | lt60 : ArchSFFBand | ge60lt90 : ArchSFFBand | ge90lt99 : ArchSFFBand | ge99 : ArchSFFBand
  deriving Repr, DecidableEq, Inhabited

namespace ArchSFFBand

def le : ArchSFFBand -> ArchSFFBand -> Bool
  | lt60, _ => true | _, lt60 => false
  | ge60lt90, _ => true | _, ge60lt90 => false
  | ge90lt99, _ => true | _, ge90lt99 => false
  | ge99, ge99 => true

theorem le_refl (b : ArchSFFBand) : le b b := by cases b <;> simp [le]
theorem ge99_max (b : ArchSFFBand) : le b ge99 := by cases b <;> simp [le]
end ArchSFFBand

/-! ## IEC 61508-2 Table 2: Minimum HFT for Type A Subsystems -/

def minHFT_TypeA (sil : Nat) (band : ArchSFFBand) : Option Nat :=
  match sil, band with
  | 1, ArchSFFBand.lt60     => some 0
  | 1, ArchSFFBand.ge60lt90 => some 0
  | 1, ArchSFFBand.ge90lt99 => some 0
  | 1, ArchSFFBand.ge99     => some 0
  | 2, ArchSFFBand.lt60     => some 1
  | 2, ArchSFFBand.ge60lt90 => some 1
  | 2, ArchSFFBand.ge90lt99 => some 0
  | 2, ArchSFFBand.ge99     => some 0
  | 3, ArchSFFBand.lt60     => some 2
  | 3, ArchSFFBand.ge60lt90 => some 1
  | 3, ArchSFFBand.ge90lt99 => some 1
  | 3, ArchSFFBand.ge99     => some 0
  | 4, ArchSFFBand.lt60     => some 3
  | 4, ArchSFFBand.ge60lt90 => some 3
  | 4, ArchSFFBand.ge90lt99 => some 2
  | 4, ArchSFFBand.ge99     => some 1
  | _, _ => none

/-! ## IEC 61508-2 Table 3: Minimum HFT for Type B Subsystems -/

def minHFT_TypeB (sil : Nat) (band : ArchSFFBand) : Option Nat :=
  match sil, band with
  | 1, ArchSFFBand.lt60     => some 0
  | 1, ArchSFFBand.ge60lt90 => some 1
  | 1, ArchSFFBand.ge90lt99 => some 0
  | 1, ArchSFFBand.ge99     => some 0
  | 2, ArchSFFBand.lt60     => some 1
  | 2, ArchSFFBand.ge60lt90 => some 1
  | 2, ArchSFFBand.ge90lt99 => some 1
  | 2, ArchSFFBand.ge99     => some 1
  | 3, ArchSFFBand.lt60     => some 2
  | 3, ArchSFFBand.ge60lt90 => some 2
  | 3, ArchSFFBand.ge90lt99 => some 1
  | 3, ArchSFFBand.ge99     => some 1
  | 4, _                => none
  | _, _ => none

def minHFT (st : SubsystemType) (sil : Nat) (band : ArchSFFBand) : Option Nat :=
  match st with
  | SubsystemType.typeA => minHFT_TypeA sil band
  | SubsystemType.typeB => minHFT_TypeB sil band

/-! ### Type A Table Verification (16 entries) -/

theorem ta_sil1_lt60 : minHFT_TypeA 1 ArchSFFBand.lt60 = some 0 := by simp [minHFT_TypeA]
theorem ta_sil1_ge60lt90 : minHFT_TypeA 1 ArchSFFBand.ge60lt90 = some 0 := by simp [minHFT_TypeA]
theorem ta_sil1_ge90lt99 : minHFT_TypeA 1 ArchSFFBand.ge90lt99 = some 0 := by simp [minHFT_TypeA]
theorem ta_sil1_ge99 : minHFT_TypeA 1 ArchSFFBand.ge99 = some 0 := by simp [minHFT_TypeA]
theorem ta_sil2_lt60 : minHFT_TypeA 2 ArchSFFBand.lt60 = some 1 := by simp [minHFT_TypeA]
theorem ta_sil2_ge60lt90 : minHFT_TypeA 2 ArchSFFBand.ge60lt90 = some 1 := by simp [minHFT_TypeA]
theorem ta_sil2_ge90lt99 : minHFT_TypeA 2 ArchSFFBand.ge90lt99 = some 0 := by simp [minHFT_TypeA]
theorem ta_sil2_ge99 : minHFT_TypeA 2 ArchSFFBand.ge99 = some 0 := by simp [minHFT_TypeA]
theorem ta_sil3_lt60 : minHFT_TypeA 3 ArchSFFBand.lt60 = some 2 := by simp [minHFT_TypeA]
theorem ta_sil3_ge60lt90 : minHFT_TypeA 3 ArchSFFBand.ge60lt90 = some 1 := by simp [minHFT_TypeA]
theorem ta_sil3_ge90lt99 : minHFT_TypeA 3 ArchSFFBand.ge90lt99 = some 1 := by simp [minHFT_TypeA]
theorem ta_sil3_ge99 : minHFT_TypeA 3 ArchSFFBand.ge99 = some 0 := by simp [minHFT_TypeA]
theorem ta_sil4_lt60 : minHFT_TypeA 4 ArchSFFBand.lt60 = some 3 := by simp [minHFT_TypeA]
theorem ta_sil4_ge60lt90 : minHFT_TypeA 4 ArchSFFBand.ge60lt90 = some 3 := by simp [minHFT_TypeA]
theorem ta_sil4_ge90lt99 : minHFT_TypeA 4 ArchSFFBand.ge90lt99 = some 2 := by simp [minHFT_TypeA]
theorem ta_sil4_ge99 : minHFT_TypeA 4 ArchSFFBand.ge99 = some 1 := by simp [minHFT_TypeA]

/-! ### Type B Table Verification (13 entries) -/

theorem tb_sil1_lt60 : minHFT_TypeB 1 ArchSFFBand.lt60 = some 0 := by simp [minHFT_TypeB]
theorem tb_sil1_ge60lt90 : minHFT_TypeB 1 ArchSFFBand.ge60lt90 = some 1 := by simp [minHFT_TypeB]
theorem tb_sil1_ge90lt99 : minHFT_TypeB 1 ArchSFFBand.ge90lt99 = some 0 := by simp [minHFT_TypeB]
theorem tb_sil1_ge99 : minHFT_TypeB 1 ArchSFFBand.ge99 = some 0 := by simp [minHFT_TypeB]
theorem tb_sil2_lt60 : minHFT_TypeB 2 ArchSFFBand.lt60 = some 1 := by simp [minHFT_TypeB]
theorem tb_sil2_ge60lt90 : minHFT_TypeB 2 ArchSFFBand.ge60lt90 = some 1 := by simp [minHFT_TypeB]
theorem tb_sil2_ge90lt99 : minHFT_TypeB 2 ArchSFFBand.ge90lt99 = some 1 := by simp [minHFT_TypeB]
theorem tb_sil2_ge99 : minHFT_TypeB 2 ArchSFFBand.ge99 = some 1 := by simp [minHFT_TypeB]
theorem tb_sil3_lt60 : minHFT_TypeB 3 ArchSFFBand.lt60 = some 2 := by simp [minHFT_TypeB]
theorem tb_sil3_ge60lt90 : minHFT_TypeB 3 ArchSFFBand.ge60lt90 = some 2 := by simp [minHFT_TypeB]
theorem tb_sil3_ge90lt99 : minHFT_TypeB 3 ArchSFFBand.ge90lt99 = some 1 := by simp [minHFT_TypeB]
theorem tb_sil3_ge99 : minHFT_TypeB 3 ArchSFFBand.ge99 = some 1 := by simp [minHFT_TypeB]

theorem tb_sil4_not_achievable (b : ArchSFFBand) : minHFT_TypeB 4 b = none := by
  cases b <;> simp [minHFT_TypeB]

/-! ### Constraint Verification Functions -/

def hftSatisfies (actualHFT : Nat) (requiredHFT : Option Nat) : Bool :=
  match requiredHFT with
  | none => false
  | some r => actualHFT >= r

def constraintOk (st : SubsystemType) (sil : Nat) (band : ArchSFFBand) (actualHFT : Nat) : Bool :=
  hftSatisfies actualHFT (minHFT st sil band)

theorem sil1_typeA_always_ok (band : ArchSFFBand) (hft : Nat) : constraintOk SubsystemType.typeA 1 band hft := by
  unfold constraintOk minHFT; cases band <;> simp [minHFT_TypeA, hftSatisfies]

theorem sil4_typeB_never_ok (band : ArchSFFBand) (hft : Nat) : Not (constraintOk SubsystemType.typeB 4 band hft) := by
  unfold constraintOk minHFT; cases band <;> simp [minHFT_TypeB, hftSatisfies]

theorem sil3_typeA_ge99_hft0 : constraintOk SubsystemType.typeA 3 ArchSFFBand.ge99 0 := by
  unfold constraintOk minHFT; simp [minHFT_TypeA, hftSatisfies]

/-! ### Systematic Capability -/

inductive Route : Type where
  | route1H : Route | route2H : Route
  deriving Repr, DecidableEq

def route2HSILCap : SubsystemType -> Nat
  | SubsystemType.typeA => 4
  | SubsystemType.typeB => 3

structure ArchConstraint where
  sil : Nat; subType : SubsystemType; sffBand : ArchSFFBand; requiredHFT : Nat
  deriving Repr

def buildConstraint (sil : Nat) (st : SubsystemType) (band : ArchSFFBand) : Option ArchConstraint :=
  match minHFT st sil band with
  | none => none
  | some r => some { sil := sil, subType := st, sffBand := band, requiredHFT := r }

def verifyConstraint (c : ArchConstraint) (actualHFT : Nat) : Bool :=
  actualHFT >= c.requiredHFT
