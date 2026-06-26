/-
  IEC61511/Sil.lean -- Safety Integrity Level (SIL) Formal Definitions
  Reference: IEC 61511-1:2016 Tables 4 & 5
-/

inductive SIL : Type where
  | none : SIL
  | sil1 : SIL
  | sil2 : SIL
  | sil3 : SIL
  | sil4 : SIL
  deriving Repr, DecidableEq, Inhabited

namespace SIL

def toNat : SIL -> Nat
  | none => 0 | sil1 => 1 | sil2 => 2 | sil3 => 3 | sil4 => 4

def ofNat : Nat -> SIL
  | 0 => none | 1 => sil1 | 2 => sil2 | 3 => sil3 | _ => sil4

theorem toNat_ofNat (n : Nat) : toNat (ofNat n) = n := by
  cases n <;> simp [toNat, ofNat]

theorem ofNat_sil1 : ofNat 1 = sil1 := by simp [ofNat]
theorem ofNat_sil2 : ofNat 2 = sil2 := by simp [ofNat]
theorem ofNat_sil3 : ofNat 3 = sil3 := by simp [ofNat]
theorem ofNat_sil4 : ofNat 4 = sil4 := by simp [ofNat]

theorem toNat_inj {a b : SIL} (h : toNat a = toNat b) : a = b := by
  cases a <;> cases b <;> simp [toNat] at h

theorem ofNat_toNat (s : SIL) : ofNat (toNat s) = s := by
  cases s <;> simp [toNat, ofNat]

def le : SIL -> SIL -> Bool
  | none, _ => true | _, none => false
  | sil1, _ => true | _, sil1 => false
  | sil2, _ => true | _, sil2 => false
  | sil3, _ => true | _, sil3 => false
  | sil4, sil4 => true

def lt (a b : SIL) : Bool := le a b && a != b

theorem le_refl (s : SIL) : le s s := by cases s <;> simp [le]

theorem le_antisymm (a b : SIL) (h1 : le a b) (h2 : le b a) : a = b := by
  cases a <;> cases b <;> simp [le] at h1 h2

theorem le_trans (a b c : SIL) (h1 : le a b) (h2 : le b c) : le a c := by
  cases a <;> cases b <;> cases c <;> simp [le] at h1 h2 <;> try assumption

theorem le_total (a b : SIL) : le a b \/ le b a := by
  cases a <;> cases b <;> simp [le]

theorem sil4_max (s : SIL) : le s sil4 := by cases s <;> simp [le]
theorem none_min (s : SIL) : le none s := by cases s <;> simp [le]
theorem sil1_le_sil2 : le sil1 sil2 := by simp [le]
theorem sil2_le_sil3 : le sil2 sil3 := by simp [le]
theorem sil3_le_sil4 : le sil3 sil4 := by simp [le]
theorem sil1_lt_sil4 : lt sil1 sil4 := by simp [lt, le]
theorem not_lt_refl (s : SIL) : Not (lt s s) := by simp [lt, le_refl s]
theorem lt_implies_le (a b : SIL) (h : lt a b) : le a b := by
  simp [lt] at h; exact h.1

def fromPFDmagnitude (mag : Nat) : SIL :=
  if mag >= 5 then sil4 else if mag >= 4 then sil3
  else if mag >= 3 then sil2 else if mag >= 2 then sil1 else none

theorem fromPFDmagnitude_5 : fromPFDmagnitude 5 = sil4 := by simp [fromPFDmagnitude]
theorem fromPFDmagnitude_4 : fromPFDmagnitude 4 = sil3 := by simp [fromPFDmagnitude]
theorem fromPFDmagnitude_3 : fromPFDmagnitude 3 = sil2 := by simp [fromPFDmagnitude]
theorem fromPFDmagnitude_2 : fromPFDmagnitude 2 = sil1 := by simp [fromPFDmagnitude]
theorem fromPFDmagnitude_1 : fromPFDmagnitude 1 = none := by simp [fromPFDmagnitude]

def pfdUpperBound : SIL -> Nat
  | none => 0 | sil1 => 2 | sil2 => 3 | sil3 => 4 | sil4 => 5

def pfdLowerBound : SIL -> Nat
  | none => 0 | sil1 => 1 | sil2 => 2 | sil3 => 3 | sil4 => 4

theorem pfdUpperBound_sil4_strictest (s : SIL) : pfdUpperBound sil4 >= pfdUpperBound s := by
  cases s <;> simp [pfdUpperBound]

theorem pfdLowerBound_sil4_strictest (s : SIL) : pfdLowerBound sil4 >= pfdLowerBound s := by
  cases s <;> simp [pfdLowerBound]

theorem pfdUpperBound_monotone (a b : SIL) (h : le a b) : pfdUpperBound a <= pfdUpperBound b := by
  cases a <;> cases b <;> simp [le] at h <;> simp [pfdUpperBound]

theorem pfdLowerBound_monotone (a b : SIL) (h : le a b) : pfdLowerBound a <= pfdLowerBound b := by
  cases a <;> cases b <;> simp [le] at h <;> simp [pfdLowerBound]

theorem pfdLower_le_upper (s : SIL) : pfdLowerBound s <= pfdUpperBound s := by
  cases s <;> simp [pfdLowerBound, pfdUpperBound]

def pfdWithinBounds (mag : Nat) (s : SIL) : Bool :=
  pfdLowerBound s <= mag && mag <= pfdUpperBound s

theorem pfdWithinBounds_sil1_2 : pfdWithinBounds 2 sil1 := by simp [pfdWithinBounds, pfdLowerBound, pfdUpperBound]
theorem pfdWithinBounds_sil2_3 : pfdWithinBounds 3 sil2 := by simp [pfdWithinBounds, pfdLowerBound, pfdUpperBound]
theorem pfdWithinBounds_sil3_4 : pfdWithinBounds 4 sil3 := by simp [pfdWithinBounds, pfdLowerBound, pfdUpperBound]
theorem pfdWithinBounds_sil4_5 : pfdWithinBounds 5 sil4 := by simp [pfdWithinBounds, pfdLowerBound, pfdUpperBound]

def rrfMinimum : SIL -> Nat
  | none => 1 | sil1 => 10 | sil2 => 100 | sil3 => 1000 | sil4 => 10000

theorem rrf_sil4_highest (s : SIL) : rrfMinimum sil4 >= rrfMinimum s := by
  cases s <;> simp [rrfMinimum]

theorem rrf_monotone (a b : SIL) (h : le a b) : rrfMinimum a <= rrfMinimum b := by
  cases a <;> cases b <;> simp [le] at h <;> simp [rrfMinimum]

def fromRRF (rrf : Nat) : SIL :=
  if rrf >= 10000 then sil4 else if rrf >= 1000 then sil3
  else if rrf >= 100 then sil2 else if rrf >= 10 then sil1 else none

theorem fromRRF_10000 : fromRRF 10000 = sil4 := by simp [fromRRF]
theorem fromRRF_1000 : fromRRF 1000 = sil3 := by simp [fromRRF]
theorem fromRRF_100 : fromRRF 100 = sil2 := by simp [fromRRF]
theorem fromRRF_10 : fromRRF 10 = sil1 := by simp [fromRRF]

def pfhUpperBound : SIL -> Nat
  | none => 0 | sil1 => 10000 | sil2 => 1000 | sil3 => 100 | sil4 => 10

theorem pfhUpperBound_sil4_strictest (s : SIL) : pfhUpperBound sil4 <= pfhUpperBound s := by
  cases s <;> simp [pfhUpperBound]

theorem pfhUpperBound_antitone (a b : SIL) (h : le a b) : pfhUpperBound a >= pfhUpperBound b := by
  cases a <;> cases b <;> simp [le] at h <;> simp [pfhUpperBound]

def fromPFH (pfh : Nat) : SIL :=
  if pfh <= 10 then sil4 else if pfh <= 100 then sil3
  else if pfh <= 1000 then sil2 else if pfh <= 10000 then sil1 else none

theorem fromPFH_0_sil4 : fromPFH 0 = sil4 := by simp [fromPFH]
theorem fromPFH_100_sil3 : fromPFH 100 = sil3 := by simp [fromPFH]
theorem fromPFH_1000_sil2 : fromPFH 1000 = sil2 := by simp [fromPFH]
theorem fromPFH_10000_sil1 : fromPFH 10000 = sil1 := by simp [fromPFH]

def isAchievable : SIL -> Bool
  | none => true | sil1 => true | sil2 => true | sil3 => true | sil4 => false

theorem sil1_achievable : isAchievable sil1 := by simp [isAchievable]
theorem sil2_achievable : isAchievable sil2 := by simp [isAchievable]
theorem sil3_achievable : isAchievable sil3 := by simp [isAchievable]
theorem sil4_not_achievable : Not (isAchievable sil4) := by simp [isAchievable]

def isAchievableSIL (s : SIL) : Prop := s != sil4
theorem achievableSIL_sil1 : isAchievableSIL sil1 := by simp [isAchievableSIL]
theorem achievableSIL_sil2 : isAchievableSIL sil2 := by simp [isAchievableSIL]
theorem achievableSIL_sil3 : isAchievableSIL sil3 := by simp [isAchievableSIL]

def max (a b : SIL) : SIL := if le a b then b else a
def min (a b : SIL) : SIL := if le a b then a else b

theorem max_sil4_right (s : SIL) : max s sil4 = sil4 := by unfold max; simp [sil4_max s, le]
theorem max_sil4_left (s : SIL) : max sil4 s = sil4 := by unfold max; simp [sil4_max s, le]
theorem min_none_right (s : SIL) : min s none = none := by unfold min; simp [none_min s, le]
theorem min_none_left (s : SIL) : min none s = none := by unfold min; simp [none_min s, le]
theorem max_idem (s : SIL) : max s s = s := by unfold max; simp [le_refl s]
theorem min_idem (s : SIL) : min s s = s := by unfold min; simp [le_refl s]

def succ : SIL -> SIL
  | none => sil1 | sil1 => sil2 | sil2 => sil3 | sil3 => sil4 | sil4 => sil4

theorem succ_sil1 : succ sil1 = sil2 := rfl
theorem succ_sil2 : succ sil2 = sil3 := rfl
theorem succ_sil3 : succ sil3 = sil4 := rfl
theorem succ_le (s : SIL) : le s (succ s) := by cases s <;> simp [succ, le]

theorem succ_increases_rrf (s : SIL) (h : s != sil4) : rrfMinimum (succ s) = 10 * rrfMinimum s := by
  cases s <;> simp [succ, rrfMinimum] at h

theorem succ_succ_le (s : SIL) : le s (succ (succ s)) := by
  cases s <;> simp [succ, le]

def toString : SIL -> String
  | none => "SIL 0" | sil1 => "SIL 1" | sil2 => "SIL 2" | sil3 => "SIL 3" | sil4 => "SIL 4"

def toAbbrev : SIL -> String
  | none => "---" | sil1 => "S1" | sil2 => "S2" | sil3 => "S3" | sil4 => "S4"

def allSILs : List SIL := [none, sil1, sil2, sil3, sil4]
theorem allSILs_complete (s : SIL) : s in allSILs := by cases s <;> simp [allSILs]
theorem allSILs_length : allSILs.length = 5 := by simp [allSILs]

end SIL

export SIL (SIL sil1 sil2 sil3 sil4 none)
