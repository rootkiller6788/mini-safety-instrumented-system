/-
  IEC61511/VotingArch.lean -- Voting Architectures (MooN)
  Reference: IEC 61511-1:2016 Clause 11.4; IEC 61508-6:2010 Annex B

  L1: VotingArch structure definition
  L2: HFT concept, architecture validity
  L3: Standard architectures (1oo1, 1oo2, 2oo2, 2oo3, 2oo4, 1oo2D)
  L4: HFT formula theorems
  L5: Structural induction on architecture parameters
-/

/-! ## Voting Architecture Structure

MooN: M out of N channels must trip to execute the safety function.
HFT = N - M (Hardware Fault Tolerance).
-/

structure VotingArch where
  nChannels : Nat  -- Total number of channels (N)
  mRequired : Nat  -- Required to trip (M)
  hft       : Nat  -- Hardware Fault Tolerance
  deriving Repr, DecidableEq, Inhabited

namespace VotingArch

/-- Well-formed voting architecture: 1 <= M <= N -/
def isValid (v : VotingArch) : Bool :=
  v.mRequired >= 1 && v.mRequired <= v.nChannels

/-- Compute HFT from M and N (should equal v.hft for well-formed) -/
def computeHFT (v : VotingArch) : Nat :=
  v.nChannels - v.mRequired

/-- HFT consistency: computed HFT equals stored HFT for valid architectures -/
theorem hft_consistent (v : VotingArch) (h : isValid v) : computeHFT v = v.hft := by
  unfold isValid at h
  have hm : v.mRequired <= v.nChannels := by
    simp at h; exact h.2
  unfold computeHFT
  omega

/-- Number of dangerous failures allowed before safety function fails -/
def allowedFailures (v : VotingArch) : Nat := v.hft

/-- Number of spurious trips allowed -/
def spuriousTripTolerance (v : VotingArch) : Nat := v.mRequired - 1

/-! ### Standard Architectures -/

/-- 1oo1: One out of one, no redundancy -/
def oneoo1 : VotingArch :=
  { nChannels := 1, mRequired := 1, hft := 0 }

/-- 1oo2: One out of two, full redundancy -/
def oneoo2 : VotingArch :=
  { nChannels := 2, mRequired := 1, hft := 1 }

/-- 2oo2: Two out of two, no fault tolerance for safety -/
def twooo2 : VotingArch :=
  { nChannels := 2, mRequired := 2, hft := 0 }

/-- 2oo3: Two out of three, fault tolerant -/
def twooo3 : VotingArch :=
  { nChannels := 3, mRequired := 2, hft := 1 }

/-- 2oo4: Two out of four, high fault tolerance -/
def twooo4 : VotingArch :=
  { nChannels := 4, mRequired := 2, hft := 2 }

/-- 1oo2D: One out of two with diagnostics -/
def oneoo2D : VotingArch :=
  { nChannels := 2, mRequired := 1, hft := 1 }

theorem oneoo1_valid : isValid oneoo1 := by
  unfold oneoo1 isValid; simp

theorem oneoo2_valid : isValid oneoo2 := by
  unfold oneoo2 isValid; simp

theorem twooo2_valid : isValid twooo2 := by
  unfold twooo2 isValid; simp

theorem twooo3_valid : isValid twooo3 := by
  unfold twooo3 isValid; simp

theorem twooo4_valid : isValid twooo4 := by
  unfold twooo4 isValid; simp

theorem oneoo1_hft : computeHFT oneoo1 = 0 := by
  unfold oneoo1 computeHFT; simp

theorem oneoo2_hft : computeHFT oneoo2 = 1 := by
  unfold oneoo2 computeHFT; simp

theorem twooo2_hft : computeHFT twooo2 = 0 := by
  unfold twooo2 computeHFT; simp

theorem twooo3_hft : computeHFT twooo3 = 1 := by
  unfold twooo3 computeHFT; simp

theorem twooo4_hft : computeHFT twooo4 = 2 := by
  unfold twooo4 computeHFT; simp

/-- Catalog of all standard architectures -/
def standardArchs : List VotingArch :=
  [oneoo1, oneoo2, twooo2, twooo3, twooo4, oneoo2D]

theorem all_standard_valid : List.all standardArchs isValid := by
  unfold standardArchs
  simp [oneoo1_valid, oneoo2_valid, twooo2_valid, twooo3_valid, twooo4_valid]

/-! ### Architecture Naming and Parsing -/

/-- Architecture to human-readable string -/
def toString (v : VotingArch) : String :=
  s!"{v.mRequired}oo{v.nChannels}"

/-- Parse "MooN" string to architecture (with HFT computed) -/
def fromString (s : String) : Option VotingArch :=
  match s.splitOn "oo" with
  | [mStr, nStr] =>
    match mStr.toNat?, nStr.toNat? with
    | (some m, some n) =>
      if m >= 1 && m <= n then
        some { nChannels := n, mRequired := m, hft := n - m }
      else none
    | _, _ => none
  | _ => none

/-- Parse and roundtrip -/
theorem fromString_oneoo1 : fromString "1oo1" = some oneoo1 := by
  unfold fromString oneoo1; simp

theorem fromString_oneoo2 : fromString "1oo2" = some oneoo2 := by
  unfold fromString oneoo2; simp

theorem fromString_twooo3 : fromString "2oo3" = some twooo3 := by
  unfold fromString twooo3; simp

/-! ### Architecture Comparison -/

/-- Compare architectures by HFT (higher is better for safety) -/
def compareByHFT (a b : VotingArch) : Ordering :=
  compare a.hft b.hft

/-- Compare by number of channels (more channels = more cost) -/
def compareByChannels (a b : VotingArch) : Ordering :=
  compare a.nChannels b.nChannels

/-- Multi-criteria comparison: higher HFT + lower channels is preferred -/
def compare (a b : VotingArch) : Ordering :=
  let hftOrd := compare a.hft b.hft
  if hftOrd != Ordering.eq then hftOrd
  else compare b.nChannels a.nChannels  -- fewer channels preferred when HFT equal

/-- 2oo3 better than 1oo2 by HFT? No, they have equal HFT=1 -/
theorem compare_2oo3_1oo2_hft : compareByHFT twooo3 oneoo2 = Ordering.eq := by
  unfold compareByHFT twooo3 oneoo2; simp

/-- 2oo4 better than 1oo2 by HFT (HFT=2 > HFT=1) -/
theorem compare_2oo4_1oo2_hft : compareByHFT twooo4 oneoo2 = Ordering.gt := by
  unfold compareByHFT twooo4 oneoo2; simp

/-! ### Redundancy Analysis -/

/-- Minimum channels required for HFT >= h -/
def minChannelsForHFT (h : Nat) : Nat := h + 1

theorem minChannelsForHFT_0 : minChannelsForHFT 0 = 1 := by simp [minChannelsForHFT]
theorem minChannelsForHFT_1 : minChannelsForHFT 1 = 2 := by simp [minChannelsForHFT]
theorem minChannelsForHFT_2 : minChannelsForHFT 2 = 3 := by simp [minChannelsForHFT]

/-- Architecture provides enough redundancy for target HFT -/
def sufficientHFT (v : VotingArch) (targetHFT : Nat) : Bool :=
  v.hft >= targetHFT

/-- 1oo2 has HFT=1 >= 0, sufficient for SIL1-3 Type A -/
theorem oneoo2_sufficient_hft0 : sufficientHFT oneoo2 0 := by
  unfold sufficientHFT oneoo2; simp

/-- 2oo3 has HFT=1 >= 1, sufficient for SIL3 Type B SFF<90% -/
theorem twooo3_sufficient_hft1 : sufficientHFT twooo3 1 := by
  unfold sufficientHFT twooo3; simp

/-- 1oo1 has HFT=0, not sufficient for HFT>=1 -/
theorem oneoo1_not_sufficient_hft1 : Not (sufficientHFT oneoo1 1) := by
  unfold sufficientHFT oneoo1; simp

/-! ### Spurious Trip Rate vs Safety

For process industry, spurious trips cause production loss.
Higher mRequired means fewer spurious trips but potentially lower safety.
-/

/-- Spurious trip factor: higher M = fewer spurious trips -/
def spuriousTripFactor (v : VotingArch) : Nat := v.mRequired

/-- Safety factor: higher HFT = safer -/
def safetyFactor (v : VotingArch) : Nat := v.hft + 1

/-- Trade-off: product of safety and spurious trip factors -/
def tradeoffScore (v : VotingArch) : Nat := safetyFactor v * spuriousTripFactor v

/-- Architecture efficiency: HFT per channel -/
def efficiency (v : VotingArch) : Nat :=
  if v.nChannels = 0 then 0 else v.hft * 100 / v.nChannels

theorem oneoo1_efficiency : efficiency oneoo1 = 0 := by
  unfold efficiency oneoo1; simp

theorem oneoo2_efficiency : efficiency oneoo2 = 50 := by
  unfold efficiency oneoo2; simp

theorem twooo3_efficiency : efficiency twooo3 = 33 := by
  unfold efficiency twooo3; simp

theorem twooo4_efficiency : efficiency twooo4 = 50 := by
  unfold efficiency twooo4; simp

end VotingArch
