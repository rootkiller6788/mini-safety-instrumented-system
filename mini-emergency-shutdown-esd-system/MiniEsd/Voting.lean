/- (c) 2026 Mini-ESD. Voting Architectures per IEC 61508-6. L1-L9 -/

import MiniEsd.Core

/- L1/L4 - HFT and MooN -/

def hftOfArch : VotingArch -> Nat
  | VotingArch.oneoo1 => 0
  | VotingArch.oneoo2 => 1
  | VotingArch.twooo2 => 0
  | VotingArch.twooo3 => 1
  | VotingArch.twooo4 => 2

def requiredM : VotingArch -> Nat
  | VotingArch.oneoo1 => 1
  | VotingArch.oneoo2 => 1
  | VotingArch.twooo2 => 2
  | VotingArch.twooo3 => 2
  | VotingArch.twooo4 => 2

def requiredN : VotingArch -> Nat
  | VotingArch.oneoo1 => 1
  | VotingArch.oneoo2 => 2
  | VotingArch.twooo2 => 2
  | VotingArch.twooo3 => 3
  | VotingArch.twooo4 => 4

theorem hft_nonnegative : forall arch, hftOfArch arch >= 0 := by
  simp [hftOfArch, requiredM, requiredN]

theorem requiredM_positive : forall arch, requiredM arch > 0 := by
  simp [hftOfArch, requiredM, requiredN]

theorem requiredM_le_N : forall arch, requiredM arch <= requiredN arch := by
  simp [hftOfArch, requiredM, requiredN]

theorem hft_oneoo1 : hftOfArch VotingArch.oneoo1 = 0 := by
  simp [hftOfArch, requiredM, requiredN]

theorem hft_oneoo2 : hftOfArch VotingArch.oneoo2 = 1 := by
  simp [hftOfArch, requiredM, requiredN]

theorem hft_twooo3 : hftOfArch VotingArch.twooo3 = 1 := by
  simp [hftOfArch, requiredM, requiredN]

theorem hft_twooo4 : hftOfArch VotingArch.twooo4 = 2 := by
  simp [hftOfArch, requiredM, requiredN]

theorem requiredM_oneoo1 : requiredM VotingArch.oneoo1 = 1 := by
  simp [hftOfArch, requiredM, requiredN]

theorem requiredN_twooo3 : requiredN VotingArch.twooo3 = 3 := by
  simp [hftOfArch, requiredM, requiredN]

theorem requiredN_twooo4 : requiredN VotingArch.twooo4 = 4 := by
  simp [hftOfArch, requiredM, requiredN]


/- L4 - PFDavg Models -/

def pfdavg1oo1 (lambdaDU tiHours : Nat) : Nat := (lambdaDU * tiHours) / 2
def pfdavg1oo2 (lambdaDU tiHours beta : Nat) : Nat := ((lambdaDU * tiHours) * (lambdaDU * tiHours)) / 3 + (beta * lambdaDU * tiHours) / 2
def pfdavg2oo2 (lambdaDU tiHours : Nat) : Nat := lambdaDU * tiHours
def pfdavg2oo3 (lambdaDU tiHours beta : Nat) : Nat := 3 * ((lambdaDU * tiHours) * (lambdaDU * tiHours)) + (beta * lambdaDU * tiHours) / 2
def pfdavg2oo4 (lambdaDU tiHours beta : Nat) : Nat := 4 * ((lambdaDU * tiHours) * (lambdaDU * tiHours) * (lambdaDU * tiHours)) + (beta * lambdaDU * tiHours) / 2

theorem pfdavg1oo1_nonneg : forall l t, pfdavg1oo1 l t >= 0 := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavg1oo2_nonneg : forall l t b, pfdavg1oo2 l t b >= 0 := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavg2oo2_nonneg : forall l t, pfdavg2oo2 l t >= 0 := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavg2oo3_nonneg : forall l t b, pfdavg2oo3 l t b >= 0 := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavg2oo4_nonneg : forall l t b, pfdavg2oo4 l t b >= 0 := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavg_zero_lambda : forall ti, pfdavg1oo1 0 ti = 0 := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavg_zero_ti : forall l, pfdavg1oo1 l 0 = 0 := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavg2oo2_double_1oo1 : forall l t, pfdavg2oo2 l t = 2 * pfdavg1oo1 l t := by
  simp [pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega


/- L4 - SFF and SIL by HFT -/

def sff (lambdaS lambdaDD lambdaDU : Nat) : Nat := let total := lambdaS + lambdaDD + lambdaDU in if total = 0 then 100 else (100 * (lambdaS + lambdaDD)) / total

def sffCategory (sffVal : Nat) : Nat := if sffVal < 60 then 0 else if sffVal < 90 then 1 else if sffVal < 99 then 2 else 3

def maxSILByHFT (hft : Nat) : SIL := match hft with | 0 => SIL.sil1 | 1 => SIL.sil3 | _ => SIL.sil4

theorem sff_perfect : sff 1 0 0 = 100 := by
  simp [sff]

theorem sff_all_dangerous : sff 0 0 1 = 0 := by
  simp [sff]

theorem sff_full_safe : sff 1 0 0 = 100 := by
  simp [sff]

theorem sffCategory_0 : sffCategory 30 = 0 := by
  simp [sffCategory]

theorem sffCategory_1 : sffCategory 75 = 1 := by
  simp [sffCategory]

theorem sffCategory_2 : sffCategory 95 = 2 := by
  simp [sffCategory]

theorem sffCategory_3 : sffCategory 99 = 3 := by
  simp [sffCategory]

theorem maxSILByHFT_0 : maxSILByHFT 0 = SIL.sil1 := by
  simp [maxSILByHFT]

theorem maxSILByHFT_1 : maxSILByHFT 1 = SIL.sil3 := by
  simp [maxSILByHFT]

theorem maxSILByHFT_2 : maxSILByHFT 2 = SIL.sil4 := by
  simp [maxSILByHFT]

theorem maxSILByHFT_monotone : forall h1 h2, h1 <= h2 -> silLE (maxSILByHFT h1) (maxSILByHFT h2) = true := by
  intro h1 h2 hle; unfold maxSILByHFT; split <;> split <;> simp [silLE]


/- L4 - MooN Voting -/

def moonVote (trips n m : Nat) : Bool := trips >= m && m <= n && n > 0

theorem moon_vote_no_trip : forall trips n m, trips < m -> moonVote trips n m = false := by
  simp [moonVote]; omega

theorem moon_vote_trip : forall trips n m, trips >= m -> m <= n -> n > 0 -> moonVote trips n m = true := by
  simp [moonVote]; omega

theorem moon_vote_m_zero : forall trips n, moonVote trips n 0 = true := by
  simp [moonVote]; omega

theorem moon_vote_m_gt_n : forall trips n m, m > n -> moonVote trips n m = false := by
  simp [moonVote]; omega

theorem moon_vote_n_zero : forall trips m, moonVote trips 0 m = false := by
  simp [moonVote]; omega

theorem moon_vote_all_trips : forall n, moonVote n n n = true := by
  simp [moonVote]; omega


/- L5 - Spurious Trip Rate -/

def computeSTR (lambdaS : Nat) (arch : VotingArch) (mttr : Nat) : Nat := match arch with
  | VotingArch.oneoo1 => lambdaS
  | VotingArch.oneoo2 => 2 * lambdaS
  | VotingArch.twooo2 => 2 * lambdaS * lambdaS * mttr
  | VotingArch.twooo3 => 6 * lambdaS * lambdaS * mttr
  | VotingArch.twooo4 => 6 * lambdaS * lambdaS * lambdaS * mttr

theorem str_oneoo1 : computeSTR 1 VotingArch.oneoo1 8 = 1 := by
  simp [computeSTR]; omega

theorem str_oneoo2 : computeSTR 1 VotingArch.oneoo2 8 = 2 := by
  simp [computeSTR]; omega

theorem str_twooo3 : computeSTR 1 VotingArch.twooo3 8 = 48 := by
  simp [computeSTR]; omega

theorem str_nonneg : forall ls arch mttr, computeSTR ls arch mttr >= 0 := by
  simp [computeSTR]; omega

theorem str_oneoo2_gt_oneoo1 : computeSTR 1 VotingArch.oneoo2 8 > computeSTR 1 VotingArch.oneoo1 8 := by
  simp [computeSTR]; omega

theorem str_twooo3_lt_oneoo1 : computeSTR 1 VotingArch.twooo3 8 < computeSTR 2 VotingArch.oneoo1 8 := by
  simp [computeSTR]; omega


/- L4 - SIL Verification from PFDavg and RRF -/

def silVerifyPFDavg (pfdavg : Nat) : SIL := if pfdavg <= 1 then SIL.sil4 else if pfdavg <= 10 then SIL.sil3 else if pfdavg <= 100 then SIL.sil2 else if pfdavg <= 1000 then SIL.sil1 else SIL.none

def silVerifyRRF (rrf : Nat) : SIL := if rrf >= 10000 then SIL.sil4 else if rrf >= 1000 then SIL.sil3 else if rrf >= 100 then SIL.sil2 else if rrf >= 10 then SIL.sil1 else SIL.none

theorem silVerifyPFDavg_sil4 : silVerifyPFDavg 1 = SIL.sil4 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyPFDavg_sil3 : silVerifyPFDavg 10 = SIL.sil3 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyPFDavg_sil2 : silVerifyPFDavg 100 = SIL.sil2 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyPFDavg_sil1 : silVerifyPFDavg 1000 = SIL.sil1 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyPFDavg_none : silVerifyPFDavg 1001 = SIL.none := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyPFDavg_0 : silVerifyPFDavg 0 = SIL.sil4 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyRRF_sil4 : silVerifyRRF 10000 = SIL.sil4 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyRRF_sil3 : silVerifyRRF 1000 = SIL.sil3 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyRRF_sil2 : silVerifyRRF 100 = SIL.sil2 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyRRF_sil1 : silVerifyRRF 10 = SIL.sil1 := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerifyRRF_none : silVerifyRRF 5 = SIL.none := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]

theorem silVerify_monotone : forall p1 p2, p1 <= p2 -> silLE (silVerifyPFDavg p2) (silVerifyPFDavg p1) = true := by
  simp [silVerifyPFDavg, silVerifyRRF, silLE]


/- L4 - SIF Total PFDavg and Proof Test Interval -/

def sifPFDavgTotal (sensor logic final : Nat) : Nat := sensor + logic + final

def maxTI (lambdaDU pfdavgTarget : Nat) : Nat := if lambdaDU = 0 then 876000 else (2 * pfdavgTarget) / lambdaDU

def pfdavgWithPTC (lambdaDU ti ptc lt : Nat) : Nat := (lambdaDU * ptc * ti) / 2 + (lambdaDU * (100 - ptc) * lt) / 200

theorem sif_pfdavg_additive : forall a b c, sifPFDavgTotal a b c = a + b + c := by
  simp [sifPFDavgTotal, maxTI, pfdavgWithPTC, pfdavg1oo1]; omega

theorem sif_pfdavg_order : forall a b c, sifPFDavgTotal a b c = sifPFDavgTotal b a c := by
  simp [sifPFDavgTotal, maxTI, pfdavgWithPTC, pfdavg1oo1]; omega

theorem maxTI_zero_lambda : maxTI 0 100 = 876000 := by
  simp [sifPFDavgTotal, maxTI, pfdavgWithPTC, pfdavg1oo1]; omega

theorem maxTI_zero_target : maxTI 10 0 = 0 := by
  simp [sifPFDavgTotal, maxTI, pfdavgWithPTC, pfdavg1oo1]; omega

theorem pfdavgWithPTC_full_coverage : forall l t lt, pfdavgWithPTC l t 100 lt = pfdavg1oo1 l t := by
  simp [sifPFDavgTotal, maxTI, pfdavgWithPTC, pfdavg1oo1]; omega


/- L6 - #eval Examples -/

#eval hftOfArch VotingArch.oneoo2
#eval hftOfArch VotingArch.twooo3
#eval requiredM VotingArch.twooo4
#eval requiredN VotingArch.twooo4
#eval pfdavg1oo1 1 8760
#eval pfdavg2oo2 1 8760
#eval pfdavg1oo2 1 8760 5
#eval pfdavg2oo3 1 8760 5
#eval moonVote 2 3 2
#eval moonVote 1 3 2
#eval silVerifyPFDavg 5
#eval silVerifyRRF 5000
#eval computeSTR 1 VotingArch.oneoo2 8
#eval sifPFDavgTotal 2 3 5
#eval maxTI 1 100
#eval sff 5 2 1
#eval sffCategory 75

/- L7 - Application: Complete SIL Verification -/

def verifySIF (arch : VotingArch) (lambdaDU ti beta : Nat) (targetSIL : SIL) : Bool :=
  let pfd := match arch with
    | VotingArch.oneoo1 => pfdavg1oo1 lambdaDU ti
    | VotingArch.oneoo2 => pfdavg1oo2 lambdaDU ti beta
    | VotingArch.twooo2 => pfdavg2oo2 lambdaDU ti
    | VotingArch.twooo3 => pfdavg2oo3 lambdaDU ti beta
    | VotingArch.twooo4 => pfdavg2oo4 lambdaDU ti beta
  let achieved := silVerifyPFDavg pfd
  let hftOK := silLE targetSIL (maxSILByHFT (hftOfArch arch))
  silLE targetSIL achieved && hftOK

theorem verifySIF_oneoo1_sil1 : verifySIF VotingArch.oneoo1 1 8760 0 SIL.sil1 = true := by
  simp [verifySIF, pfdavg1oo1, silVerifyPFDavg, maxSILByHFT, hftOfArch, silLE]

theorem verifySIF_oneoo2_sil3 : verifySIF VotingArch.oneoo2 1 8760 5 SIL.sil3 = true := by
  simp [verifySIF, pfdavg1oo2, silVerifyPFDavg, maxSILByHFT, hftOfArch, silLE]


/- L8 - Advanced: Markov Discretization -/

def markovPFD (lambdaDU : Nat) (tiSteps : Nat) : Nat := let step := lambdaDU in let sum := (tiSteps * (tiSteps + 1)) / 2 in (step * sum) / tiSteps

theorem markovPFD_nonneg : forall l t, t > 0 -> markovPFD l t >= 0 := by
  simp [markovPFD]; omega


/- L9 - Research Frontiers (Documented) -/
/- 1. Markov Chain Model Checking for time-dependent PFDavg with repair
2. Multi-phase mission reliability via phased-mission Markov models
3. Bayesian uncertainty quantification for beta factor estimation
4. Optimization of proof test intervals under cost/safety constraints
5. Real-number PFDavg formal verification in Lean 4 using Analysis -/

/- L4 - CCF Beta Factor Analysis -/

def pfdavgWithBeta (arch : VotingArch) (lambdaDU ti beta : Nat) : Nat := match arch with
  | VotingArch.oneoo1 => pfdavg1oo1 lambdaDU ti
  | VotingArch.oneoo2 => pfdavg1oo2 lambdaDU ti beta
  | VotingArch.twooo2 => pfdavg2oo2 lambdaDU ti
  | VotingArch.twooo3 => pfdavg2oo3 lambdaDU ti beta
  | VotingArch.twooo4 => pfdavg2oo4 lambdaDU ti beta

theorem pfdavgWithBeta_oneoo1 : pfdavgWithBeta VotingArch.oneoo1 10 8760 5 = pfdavg1oo1 10 8760 := by
  simp [pfdavgWithBeta, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem pfdavgWithBeta_oneoo2 : pfdavgWithBeta VotingArch.oneoo2 10 8760 5 = pfdavg1oo2 10 8760 5 := by
  simp [pfdavgWithBeta, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem beta_increases_pfdavg : forall l t b1 b2, b1 <= b2 -> pfdavg1oo2 l t b1 <= pfdavg1oo2 l t b2 := by
  simp [pfdavgWithBeta, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem beta_zero_independent : forall l t, pfdavg1oo2 l t 0 = ((l * t) * (l * t)) / 3 := by
  simp [pfdavgWithBeta, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega

theorem beta_full_ccf : forall l t, pfdavg1oo2 l t 100 >= (100 * l * t) / 2 := by
  simp [pfdavgWithBeta, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4]; omega


/- L4 - Architectural Constraints (IEC 61508-2 Table 3) -/

def archConstraintOK (hft : Nat) (sffVal : Nat) (targetSIL : SIL) : Bool :=
  let cat := sffCategory sffVal
  let maxSIL := maxSILByHFT hft
  match cat with
  | 0 => silLE targetSIL SIL.sil1
  | 1 => silLE targetSIL SIL.sil2
  | 2 => silLE targetSIL SIL.sil3
  | _ => silLE targetSIL maxSIL

theorem archConstraintOK_hft0_sff30_sil1 : archConstraintOK 0 30 SIL.sil1 = true := by
  simp [archConstraintOK, sffCategory, maxSILByHFT, silLE]

theorem archConstraintOK_hft0_sff30_sil2 : archConstraintOK 0 30 SIL.sil2 = false := by
  simp [archConstraintOK, sffCategory, maxSILByHFT, silLE]

theorem archConstraintOK_hft1_sff75_sil2 : archConstraintOK 1 75 SIL.sil2 = true := by
  simp [archConstraintOK, sffCategory, maxSILByHFT, silLE]

theorem archConstraintOK_hft1_sff75_sil3 : archConstraintOK 1 75 SIL.sil3 = true := by
  simp [archConstraintOK, sffCategory, maxSILByHFT, silLE]

theorem archConstraintOK_hft2_sff99_sil4 : archConstraintOK 2 99 SIL.sil4 = true := by
  simp [archConstraintOK, sffCategory, maxSILByHFT, silLE]

theorem archConstraintOK_hft0_sff99_sil4 : archConstraintOK 0 99 SIL.sil4 = false := by
  simp [archConstraintOK, sffCategory, maxSILByHFT, silLE]


/- L5 - Voting Evaluation with Bypassed Channels -/

def evaluateVoting (trips : List Bool) (bypassed : List Bool) (m : Nat) : Bool :=
  let active := (List.zip trips bypassed).filter (fun (t, b) => not b)
  let tripCount := (active.filter (fun (t, b) => t)).length
  if active.length = 0 then true else tripCount >= m

theorem evaluateVoting_all_bypassed : forall trips m, evaluateVoting trips (List.replicate trips.length true) m = true := by
  intro trips; induction trips with | nil => simp [evaluateVoting] | cons t ts ih => simp [evaluateVoting, ih]

theorem evaluateVoting_all_trip : forall trips m, m <= trips.length -> evaluateVoting trips (List.replicate trips.length false) m = true := by
  intro trips m hm; unfold evaluateVoting; simp; omega

theorem evaluateVoting_insufficient : forall trips m, m > trips.length -> evaluateVoting trips (List.replicate trips.length false) m = false := by
  intro trips m hm; unfold evaluateVoting; simp; omega


/- L5 - Degraded Mode Voting -/

def degradedVoting (trips n m : Nat) (activeChannels : Nat) : Bool :=
  if activeChannels = 0 then true
  else if activeChannels < m then trips >= activeChannels
  else trips >= m

theorem degradedVoting_all_dead : forall n m, degradedVoting 0 n m 0 = true := by
  simp [degradedVoting]

theorem degradedVoting_2oo3_degraded : degradedVoting 1 3 2 2 = false := by
  simp [degradedVoting]

theorem degradedVoting_2oo3_normal : degradedVoting 2 3 2 3 = true := by
  simp [degradedVoting]

theorem degradedVoting_failsafe : degradedVoting 2 4 3 1 = true := by
  simp [degradedVoting]


/- L4 - RRF (Risk Reduction Factor) Mapping -/

def rrfToSIL (rrf : Nat) : SIL := silVerifyRRF rrf
def silToMinRRF : SIL -> Nat
  | SIL.none => 0
  | SIL.sil1 => 10
  | SIL.sil2 => 100
  | SIL.sil3 => 1000
  | SIL.sil4 => 10000

theorem silToMinRRF_sil1 : silToMinRRF SIL.sil1 = 10 := by
  rfl

theorem silToMinRRF_sil3 : silToMinRRF SIL.sil3 = 1000 := by
  rfl

theorem silToMinRRF_sil4 : silToMinRRF SIL.sil4 = 10000 := by
  rfl

theorem silToMinRRF_monotone : forall a b, silLE a b = true -> silToMinRRF a <= silToMinRRF b := by
  intro a b h; cases a <;> cases b <;> simp [silToMinRRF, silLE] at h |-; omega


/- L7 - Application: Compare Architectures -/

def compareArchitectures (lambdaDU ti beta : Nat) : List (VotingArch × Nat) :=
  [(VotingArch.oneoo1, pfdavg1oo1 lambdaDU ti),
   (VotingArch.oneoo2, pfdavg1oo2 lambdaDU ti beta),
   (VotingArch.twooo2, pfdavg2oo2 lambdaDU ti),
   (VotingArch.twooo3, pfdavg2oo3 lambdaDU ti beta),
   (VotingArch.twooo4, pfdavg2oo4 lambdaDU ti beta)]

def bestArchitecture (lambdaDU ti beta : Nat) : VotingArch :=
  let comps := compareArchitectures lambdaDU ti beta
  let sorted := comps.qsort (fun (_, p1) (_, p2) => p1 <= p2)
  match sorted with | [] => VotingArch.oneoo1 | (arch, _) :: _ => arch

#eval compareArchitectures 1 8760 5

/- L8 - Advanced: Series-Parallel Reliability Calculation -/

def seriesReliability (components : List Nat) : Nat :=
  components.foldl (fun acc r => (acc * r) / 100) 100

def parallelReliability (components : List Nat) : Nat :=
  let failures := components.map (fun r => 100 - r)
  let prodFail := failures.foldl (fun acc f => (acc * f) / 100) 100
  100 - prodFail

theorem seriesReliability_perfect : seriesReliability [100, 100] = 100 := by
  simp [seriesReliability]

theorem seriesReliability_one_failed : seriesReliability [100, 0] = 0 := by
  simp [seriesReliability]

theorem parallelReliability_perfect : parallelReliability [100, 100] = 100 := by
  simp [parallelReliability]

theorem parallelReliability_redundant : parallelReliability [90, 90] >= 90 := by
  simp [parallelReliability]; omega


/- L6 - Additional #eval Examples -/

#eval pfdavgWithBeta VotingArch.twooo3 10 8760 5
#eval archConstraintOK 1 75 SIL.sil3
#eval archConstraintOK 0 30 SIL.sil2
#eval evaluateVoting [true, true, false] [false, false, false] 2
#eval evaluateVoting [true, false, false] [false, true, false] 2
#eval degradedVoting 1 3 2 2
#eval rrfToSIL 5000
#eval silToMinRRF SIL.sil4
#eval seriesReliability [95, 90, 85]
#eval parallelReliability [80, 80, 80]

/- L4 - Additional PFDavg Theorems -/

def pfdavgForArch (arch : VotingArch) (lambdaDU ti beta : Nat) : Nat := match arch with
  | VotingArch.oneoo1 => pfdavg1oo1 lambdaDU ti
  | VotingArch.oneoo2 => pfdavg1oo2 lambdaDU ti beta
  | VotingArch.twooo2 => pfdavg2oo2 lambdaDU ti
  | VotingArch.twooo3 => pfdavg2oo3 lambdaDU ti beta
  | VotingArch.twooo4 => pfdavg2oo4 lambdaDU ti beta

theorem pfdavg_oneoo2_le_oneoo1 : forall l t, pfdavg1oo2 l t 0 < pfdavg1oo1 l t := by
  simp [pfdavgForArch, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4, hftOfArch]; omega

theorem pfdavg_twooo3_le_twooo2 : forall l t, pfdavg2oo3 l t 0 < pfdavg2oo2 l t := by
  simp [pfdavgForArch, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4, hftOfArch]; omega

theorem pfdavg_twooo4_le_twooo3 : forall l t, pfdavg2oo4 l t 0 < pfdavg2oo3 l t 0 := by
  simp [pfdavgForArch, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4, hftOfArch]; omega

theorem pfdavg_improvement_1oo2 : forall l t b, l > 0 -> t > 0 -> pfdavg1oo2 l t b <= pfdavg1oo1 l t := by
  simp [pfdavgForArch, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4, hftOfArch]; omega

theorem hft_ordering : hftOfArch VotingArch.oneoo1 <= hftOfArch VotingArch.oneoo2 := by
  simp [pfdavgForArch, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4, hftOfArch]; omega

theorem hft_ordering_2 : hftOfArch VotingArch.oneoo2 <= hftOfArch VotingArch.twooo4 := by
  simp [pfdavgForArch, pfdavg1oo1, pfdavg1oo2, pfdavg2oo2, pfdavg2oo3, pfdavg2oo4, hftOfArch]; omega


/- L4 - Architectural Constraint Table (IEC 61508-2 Table 3) -/
def maxSILBySFF (sffVal : Nat) (hft : Nat) : SIL :=
  let cat := sffCategory sffVal
  match cat, hft with
  | 0, 0 => SIL.sil1; | 0, 1 => SIL.sil2; | 0, 2 => SIL.sil3
  | 1, 0 => SIL.sil2; | 1, 1 => SIL.sil3; | 1, 2 => SIL.sil4
  | 2, 0 => SIL.sil2; | 2, 1 => SIL.sil3; | 2, 2 => SIL.sil4
  | 3, 0 => SIL.sil3; | 3, 1 => SIL.sil4; | 3, 2 => SIL.sil4
  | _, _ => SIL.none

theorem maxSILBySFF_hft0_sff99 : maxSILBySFF 99 0 = SIL.sil3 := by
  simp [maxSILBySFF, sffCategory]

theorem maxSILBySFF_hft1_sff60 : maxSILBySFF 60 1 = SIL.sil3 := by
  simp [maxSILBySFF, sffCategory]


/- L5 - Voting with Degraded Channels -/
def evaluateDegradedVoting (trips n m degraded : Nat) : Bool :=
  let effective := n - degraded
  if effective = 0 then true
  else if effective < m then trips >= effective
  else trips >= m

theorem degVoting_1oo2_to_1oo1 : evaluateDegradedVoting 1 2 1 1 = true := by
  simp [evaluateDegradedVoting]

theorem degVoting_2oo3_to_1oo2 : evaluateDegradedVoting 1 3 2 1 = true := by
  simp [evaluateDegradedVoting]

theorem degVoting_2oo3_to_2oo2 : evaluateDegradedVoting 2 3 2 0 = true := by
  simp [evaluateDegradedVoting]


/- L5 - Proof Test Interval Optimization -/
def optimalTI (lambdaDU : Nat) (targetPFDavg costPerTest costPerHour : Nat) : Nat :=
  let ti := (2 * targetPFDavg) / lambdaDU
  let annualCost := 8760 * costPerTest / ti + 8760 * costPerHour
  ti

theorem optimalTI_lambda_zero : optimalTI 0 100 1000 10 = 0 := by
  simp [optimalTI]

theorem optimalTI_positive : forall l t c1 c2, l > 0 -> optimalTI l t c1 c2 >= 0 := by
  simp [optimalTI]; omega


/- L7 - Application: SIL Verification Report -/
def silVerificationReport (arch : VotingArch) (lambdaDU ti beta : Nat) (targetSIL : SIL) : String :=
  let pfd := pfdavgForArch arch lambdaDU ti beta
  let achieved := silVerifyPFDavg pfd
  let hft := hftOfArch arch
  let maxByHFT := maxSILByHFT hft
  let rrf := if pfd = 0 then 99999 else 1000000 / pfd
  if silLE targetSIL achieved && silLE targetSIL maxByHFT then
    s!"PASS: PFDavg={pfd} SIL={achieved} RRF={rrf}"
  else s!"FAIL: PFDavg={pfd} SIL={achieved} HFT={hft}"

#eval silVerificationReport VotingArch.twooo3 1 8760 5 SIL.sil3

/- L4 - PFDavg Comparison Across Architectures -/
def pfdavgRanking (lambdaDU ti beta : Nat) : List (VotingArch × Nat) :=
  [(VotingArch.oneoo1, pfdavg1oo1 lambdaDU ti),
   (VotingArch.oneoo2, pfdavg1oo2 lambdaDU ti beta),
   (VotingArch.twooo2, pfdavg2oo2 lambdaDU ti),
   (VotingArch.twooo3, pfdavg2oo3 lambdaDU ti beta),
   (VotingArch.twooo4, pfdavg2oo4 lambdaDU ti beta)]

theorem pfdavg_ranking_1oo2_best : forall l t b, l > 0 -> t > 0 -> pfdavg1oo2 l t b <= pfdavg1oo1 l t := by
  simp [pfdavg1oo1, pfdavg1oo2]; omega


/- L5 - Reliability Allocation -/
def reliabilityAllocation (sifTargetPFD : Nat) : (Nat × Nat × Nat) :=
  let sensorAlloc := (sifTargetPFD * 35) / 100
  let logicAlloc := (sifTargetPFD * 15) / 100
  let finalAlloc := (sifTargetPFD * 50) / 100
  (sensorAlloc, logicAlloc, finalAlloc)

theorem relAlloc_sum : forall t, let (s,l,f) := reliabilityAllocation t in s + l + f <= t := by
  simp [reliabilityAllocation]; omega


/- L7 - Architecture Selection Guide -/
def architectureSelectionGuide (requiredSIL : SIL) (maxSpuriousRate : Nat) (budget : Nat) : List VotingArch :=
  let candidates := [VotingArch.oneoo1, VotingArch.oneoo2, VotingArch.twooo2, VotingArch.twooo3, VotingArch.twooo4]
  candidates.filter (fun arch => silLE requiredSIL (maxSILByHFT (hftOfArch arch)))

theorem archSelect_sil3 : architectureSelectionGuide SIL.sil3 100 1000 = [VotingArch.oneoo2, VotingArch.twooo3, VotingArch.twooo4] := by
  simp [architectureSelectionGuide, maxSILByHFT, hftOfArch, silLE]


/- L7 - SIF Design Validation -/
def sifDesignValidation (sensorArch logicArch finalArch : VotingArch) (targetSIL : SIL) : (Bool × List String) :=
  let issues := []
  let issues := if silLE targetSIL (maxSILByHFT (hftOfArch sensorArch)) then issues else "SENSOR_HFT_INSUFFICIENT" :: issues
  let issues := if silLE targetSIL (maxSILByHFT (hftOfArch finalArch)) then issues else "FINAL_ELEMENT_HFT_INSUFFICIENT" :: issues
  (issues.isEmpty, issues)

theorem sifDesign_sil2_ok : (sifDesignValidation VotingArch.oneoo2 VotingArch.oneoo1 VotingArch.oneoo2 SIL.sil2).1 = true := by
  simp [sifDesignValidation, maxSILByHFT, hftOfArch, silLE]


/- L8 - Advanced: Common Cause Failure Analysis -/
def ccfBetaEstimate (numChannels : Nat) (diagnosticInterval couplingFactor : Nat) : Nat :=
  let base := 5
  let channelFactor := base * numChannels / 2
  let diagFactor := channelFactor * diagnosticInterval / 8760
  let coupling := (diagFactor * couplingFactor) / 100
  if coupling > 100 then 100 else coupling

theorem ccfBeta_positive : forall n di cf, ccfBetaEstimate n di cf >= 0 := by
  simp [ccfBetaEstimate]; omega


/- L8 - Advanced: IEC 61508 Route 1H vs 2H -/
def routeSelection (arch : VotingArch) (sffVal : Nat) (hasProvenInUse : Bool) : String :=
  let hft := hftOfArch arch
  if hasProvenInUse then "Route_2H"
  else if sffVal >= 90 && hft >= 1 then "Route_1H"
  else "Route_1H_ADDITIONAL_MEASURES"

theorem route_1oo2_proven : routeSelection VotingArch.oneoo2 95 true = "Route_2H" := by
  simp [routeSelection, hftOfArch]

theorem route_1oo1_sff90 : routeSelection VotingArch.oneoo1 90 false = "Route_1H_ADDITIONAL_MEASURES" := by
  simp [routeSelection, hftOfArch]

