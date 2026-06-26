/- (c) 2026 Mini-ESD. Safety Lifecycle per IEC 61511-1. L1-L9 -/
import MiniEsd.Core

/- L1 - Lifecycle Phases (IEC 61511-1 Clause 6-16) -/
inductive LifecyclePhase : Type where
  | hazardAssessment : LifecyclePhase
  | allocation : LifecyclePhase
  | srs : LifecyclePhase
  | design : LifecyclePhase
  | fat : LifecyclePhase
  | installation : LifecyclePhase
  | sat : LifecyclePhase
  | validation : LifecyclePhase
  | operation : LifecyclePhase
  | modification : LifecyclePhase
  | decommissioning : LifecyclePhase
  deriving DecidableEq, Repr, Inhabited

def phaseWeight : LifecyclePhase -> Nat
  | LifecyclePhase.hazardAssessment => 15
  | LifecyclePhase.allocation => 10
  | LifecyclePhase.srs => 20
  | LifecyclePhase.design => 15
  | LifecyclePhase.fat => 5
  | LifecyclePhase.installation => 5
  | LifecyclePhase.sat => 5
  | LifecyclePhase.validation => 15
  | LifecyclePhase.operation => 5
  | LifecyclePhase.modification => 3
  | LifecyclePhase.decommissioning => 2

def phaseDocuments : LifecyclePhase -> Nat
  | LifecyclePhase.hazardAssessment => 3
  | LifecyclePhase.allocation => 2
  | LifecyclePhase.srs => 5
  | LifecyclePhase.design => 4
  | LifecyclePhase.fat => 2
  | LifecyclePhase.installation => 2
  | LifecyclePhase.sat => 2
  | LifecyclePhase.validation => 3
  | LifecyclePhase.operation => 3
  | LifecyclePhase.modification => 2
  | LifecyclePhase.decommissioning => 1

theorem phaseWeight_sum : phaseWeight LifecyclePhase.srs = 20 := by
  rfl

theorem phaseDocuments_srs : phaseDocuments LifecyclePhase.srs = 5 := by
  rfl


/- L2 - LOPA (Layer of Protection Analysis) per CCPS 2001 -/
def lopaAnalyse (ieFreq : Nat) (iplPfds : List Nat) (tolerableRisk : Nat) : (Nat × SIL) :=
  let iplProduct := iplPfds.foldl (fun a p => (a * p) / 100) 100
  let mel := (ieFreq * iplProduct) / 100
  if tolerableRisk = 0 then (99999, SIL.sil4)
  else let rrf := mel / tolerableRisk
       let sil := if rrf >= 10000 then SIL.sil4 else if rrf >= 1000 then SIL.sil3 else if rrf >= 100 then SIL.sil2 else if rrf >= 10 then SIL.sil1 else SIL.none
       (rrf, sil)

theorem lopa_no_ipl : lopaAnalyse 10 [] 1 = (10, SIL.sil1) := by
  simp [lopaAnalyse]

theorem lopa_high_risk : (lopaAnalyse 100 [] 1).2 = SIL.sil2 := by
  simp [lopaAnalyse]


/- L2 - Risk Graph (IEC 61511-3 Annex D) -/
inductive RiskConsequence : Type where
  | CA | CB | CC | CD
  deriving DecidableEq, Repr
inductive RiskExposure : Type where | FA | FB deriving DecidableEq, Repr
inductive RiskAvoidance : Type where | PA | PB deriving DecidableEq, Repr
inductive RiskDemand : Type where | W1 | W2 | W3 deriving DecidableEq, Repr

def riskGraphSIL (C : RiskConsequence) (F : RiskExposure) (P : RiskAvoidance) (W : RiskDemand) : SIL :=
  match C with
  | RiskConsequence.CA => SIL.none
  | RiskConsequence.CD => SIL.sil4
  | RiskConsequence.CB => match F, P, W with
    | RiskExposure.FA, RiskAvoidance.PA, RiskDemand.W1 => SIL.sil1
    | RiskExposure.FA, RiskAvoidance.PA, RiskDemand.W2 => SIL.sil1
    | RiskExposure.FA, RiskAvoidance.PA, RiskDemand.W3 => SIL.sil2
    | RiskExposure.FA, RiskAvoidance.PB, RiskDemand.W1 => SIL.sil1
    | RiskExposure.FA, RiskAvoidance.PB, RiskDemand.W2 => SIL.sil2
    | RiskExposure.FA, RiskAvoidance.PB, RiskDemand.W3 => SIL.sil3
    | RiskExposure.FB, RiskAvoidance.PA, RiskDemand.W1 => SIL.sil2
    | RiskExposure.FB, RiskAvoidance.PA, RiskDemand.W2 => SIL.sil3
    | RiskExposure.FB, RiskAvoidance.PA, RiskDemand.W3 => SIL.sil3
    | RiskExposure.FB, RiskAvoidance.PB, RiskDemand.W1 => SIL.sil2
    | RiskExposure.FB, RiskAvoidance.PB, RiskDemand.W2 => SIL.sil3
    | RiskExposure.FB, RiskAvoidance.PB, RiskDemand.W3 => SIL.sil4
  | RiskConsequence.CC => match F, P, W with
    | RiskExposure.FA, RiskAvoidance.PA, RiskDemand.W1 => SIL.sil2
    | RiskExposure.FA, RiskAvoidance.PA, RiskDemand.W2 => SIL.sil3
    | RiskExposure.FA, RiskAvoidance.PA, RiskDemand.W3 => SIL.sil3
    | RiskExposure.FA, RiskAvoidance.PB, RiskDemand.W1 => SIL.sil3
    | RiskExposure.FA, RiskAvoidance.PB, RiskDemand.W2 => SIL.sil3
    | RiskExposure.FA, RiskAvoidance.PB, RiskDemand.W3 => SIL.sil4
    | RiskExposure.FB, RiskAvoidance.PA, RiskDemand.W1 => SIL.sil3
    | RiskExposure.FB, RiskAvoidance.PA, RiskDemand.W2 => SIL.sil4
    | RiskExposure.FB, RiskAvoidance.PA, RiskDemand.W3 => SIL.sil4
    | _, _, _ => SIL.sil4

theorem riskGraph_CA_none : riskGraphSIL RiskConsequence.CA RiskExposure.FA RiskAvoidance.PA RiskDemand.W1 = SIL.none := by
  rfl

theorem riskGraph_CD_sil4 : riskGraphSIL RiskConsequence.CD RiskExposure.FA RiskAvoidance.PA RiskDemand.W1 = SIL.sil4 := by
  rfl

theorem riskGraph_CB_FA_PA_W3 : riskGraphSIL RiskConsequence.CB RiskExposure.FA RiskAvoidance.PA RiskDemand.W3 = SIL.sil2 := by
  rfl

theorem riskGraph_CC_FB_PB_W3 : riskGraphSIL RiskConsequence.CC RiskExposure.FB RiskAvoidance.PB RiskDemand.W3 = SIL.sil4 := by
  rfl


/- L4 - SRS Completeness Verification (IEC 61511-1 Clause 10) -/
structure SRSEntry where
  sifName : String; hazardDesc : String; safeStateDesc : String
  silTarget : SIL; responseTimeSec : Nat; proofTestHours : Nat
  approved : Bool; sensorArch : VotingArch; finalElemArch : VotingArch
  deriving DecidableEq, Repr

def srsCompletenessCheck (srs : SRSEntry) : (Bool × Nat) :=
  let missing := 0
  let missing := if srs.sifName = "" then missing + 1 else missing
  let missing := if srs.hazardDesc = "" then missing + 1 else missing
  let missing := if srs.safeStateDesc = "" then missing + 1 else missing
  let missing := if srs.silTarget = SIL.none then missing + 1 else missing
  let missing := if srs.responseTimeSec = 0 then missing + 1 else missing
  let missing := if srs.proofTestHours = 0 then missing + 1 else missing
  let missing := if not srs.approved then missing + 1 else missing
  (missing = 0, missing)

theorem srsCompleteness_empty : (srsCompletenessCheck {sifName:="",hazardDesc:="",safeStateDesc:="",silTarget:=SIL.none,responseTimeSec:=0,proofTestHours:=0,approved:=false,sensorArch:=VotingArch.oneoo1,finalElemArch:=VotingArch.oneoo1:SRSEntry}).2 = 7 := by
  simp [srsCompletenessCheck]

theorem srsCompleteness_full : (srsCompletenessCheck {sifName:="SIF-001",hazardDesc:="Overpressure",safeStateDesc:="Depressurize",silTarget:=SIL.sil2,responseTimeSec:=5,proofTestHours:=8760,approved:=true,sensorArch:=VotingArch.twooo3,finalElemArch:=VotingArch.oneoo2:SRSEntry}).1 = true := by
  simp [srsCompletenessCheck]


/- L4 - Lifecycle Compliance Score -/
def lifecycleComplianceScore (completedPhases : List LifecyclePhase) : Nat :=
  completedPhases.foldl (fun score ph => score + phaseWeight ph) 0

theorem complianceScore_empty : lifecycleComplianceScore [] = 0 := by
  simp [lifecycleComplianceScore]

theorem complianceScore_srs : lifecycleComplianceScore [LifecyclePhase.srs] = 20 := by
  simp [lifecycleComplianceScore, phaseWeight]


/- L4 - Proof Test Interval Adequacy -/
def tiAdequacyCheck (lambdaDU tiHours : Nat) (targetPFDavg : Nat) : Bool :=
  let achieved := (lambdaDU * tiHours) / 2
  achieved <= targetPFDavg

theorem tiAdequacy_ok : tiAdequacyCheck 1 100 100 = true := by
  simp [tiAdequacyCheck]; omega

theorem tiAdequacy_fail : tiAdequacyCheck 1 8760 100 = false := by
  simp [tiAdequacyCheck]; omega


/- L5 - Lifecycle Cost Estimate (ISA-TR84.00.02 Annex H) -/
def lifecycleCost (numChannels : Nat) (lifetimeYears tiHours : Nat) (costPerProofTest costPerSpurious : Nat) (strPerYear : Nat) (engineeringCost hardwareCostPerChannel : Nat) : Nat :=
  let capex := engineeringCost + numChannels * hardwareCostPerChannel
  let numTests := lifetimeYears * 8760 / tiHours
  let proofTestCost := numTests * costPerProofTest
  let spuriousCost := lifetimeYears * strPerYear * costPerSpurious
  capex + proofTestCost + spuriousCost

theorem lifecycleCost_nonneg : forall nc ly ti cpt cps spy ec hc, lifecycleCost nc ly ti cpt cps spy ec hc >= 0 := by
  simp [lifecycleCost]; omega


/- L7 - SIS Design Verification Checklist -/
def sisDesignChecklist (arch : VotingArch) (sil : SIL) (sffVal : Nat) : List String :=
  let checks := []
  let checks := if sil == SIL.sil4 && hftOfArch arch < 2 then "FAIL: SIL4 needs HFT>=2" :: checks else checks
  let checks := if sffVal < 60 && sil != SIL.none then "WARN: Low SFF" :: checks else checks
  if checks.isEmpty then ["PASS"] else checks

theorem sisDesignCheck_sil4_hft0 : sisDesignChecklist VotingArch.oneoo1 SIL.sil4 90 = ["FAIL: SIL4 needs HFT>=2"] := by
  simp [sisDesignChecklist, hftOfArch]

theorem sisDesignCheck_sil3_ok : sisDesignChecklist VotingArch.twooo3 SIL.sil3 90 = ["PASS"] := by
  simp [sisDesignChecklist, hftOfArch]


/- L7 - Verification Planning -/
def verificationPlan (sil : SIL) : List String :=
  match sil with
  | SIL.none => ["No SIS required"]
  | SIL.sil1 => ["PFDavg calculation", "Architecture review", "FAT procedure"]
  | SIL.sil2 => ["PFDavg calculation", "Architecture review", "FAT procedure", "SAT procedure", "Proof test procedure"]
  | SIL.sil3 => ["PFDavg calculation", "Architecture review", "FAT procedure", "SAT procedure", "Proof test procedure", "FMEDA", "Software FMEA"]
  | SIL.sil4 => ["PFDavg calculation", "Architecture review", "FAT procedure", "SAT procedure", "Proof test procedure", "FMEDA", "Software FMEA", "Formal verification", "Third-party assessment"]

#eval verificationPlan SIL.sil3

/- L8 - ALARP Demonstration -/
def alarpCheck (riskWithoutSIS riskWithSIS costOfFurtherReduction : Nat) : String :=
  let riskReduction := if riskWithoutSIS >= riskWithSIS then riskWithoutSIS - riskWithSIS else 0
  if riskReduction = 0 then "NO_REDUCTION"
  else let costPerUnit := costOfFurtherReduction / riskReduction
       if costPerUnit <= 10 then "GROSSLY_DISPROPORTIONATE"
       else "ALARP_ACHIEVED"

theorem alarp_no_reduction : alarpCheck 100 100 1000 = "NO_REDUCTION" := by
  simp [alarpCheck]

theorem alarp_achieved : alarpCheck 100 10 100 = "ALARP_ACHIEVED" := by
  simp [alarpCheck]; omega


/- L6 - Canonical Examples -/
#eval lopaAnalyse 10 [90, 80] 1
#eval riskGraphSIL RiskConsequence.CB RiskExposure.FA RiskAvoidance.PA RiskDemand.W3
#eval riskGraphSIL RiskConsequence.CD RiskExposure.FB RiskAvoidance.PB RiskDemand.W3
#eval srsCompletenessCheck {sifName:="SIF-001",hazardDesc:="Fire",safeStateDesc:="ESD",silTarget:=SIL.sil2,responseTimeSec:=5,proofTestHours:=8760,approved:=true,sensorArch:=VotingArch.twooo3,finalElemArch:=VotingArch.oneoo2:SRSEntry}
#eval lifecycleComplianceScore [LifecyclePhase.hazardAssessment, LifecyclePhase.srs, LifecyclePhase.design]
#eval tiAdequacyCheck 1 8760 100
#eval lifecycleCost 4 15 8760 1000 50000 1 100000 25000
#eval sisDesignChecklist VotingArch.twooo3 SIL.sil3 90
#eval alarpCheck 100 10 1000

/- L9 Research Frontiers -/
/- 1. Automated functional safety lifecycle management with blockchain audit trail
2. Digital twin integration for real-time SIL verification and re-assessment
3. Machine learning for LOPA scenario identification from process data
4. Formal methods for ALARP demonstration with quantified uncertainty
5. Model-based safety engineering with SysML/UML to IEC 61511 traceability -/

/- L4 - Verification and Validation Planning per SIL -/
def vvActivities (sil : SIL) : Nat :=
  match sil with
  | SIL.none => 0; | SIL.sil1 => 3; | SIL.sil2 => 5
  | SIL.sil3 => 8; | SIL.sil4 => 12

theorem vv_sil1 : vvActivities SIL.sil1 = 3 := by
  rfl

theorem vv_sil4 : vvActivities SIL.sil4 = 12 := by
  rfl


/- L4 - Functional Safety Assessment (FSA) Stages -/
def fsaStages (phase : LifecyclePhase) : Bool :=
  match phase with
  | LifecyclePhase.hazardAssessment => true
  | LifecyclePhase.srs => true
  | LifecyclePhase.design => true
  | LifecyclePhase.validation => true
  | _ => false

theorem fsa_hazard : fsaStages LifecyclePhase.hazardAssessment = true := by
  rfl

theorem fsa_operation : fsaStages LifecyclePhase.operation = false := by
  rfl


/- L2 - Demand Mode Classification -/
def demandMode (demandRatePerYear : Nat) : String :=
  if demandRatePerYear <= 1 then "LOW_DEMAND"
  else if demandRatePerYear <= 365 then "HIGH_DEMAND"
  else "CONTINUOUS"

theorem demandMode_low : demandMode 0 = "LOW_DEMAND" := by
  simp [demandMode]

theorem demandMode_high : demandMode 100 = "HIGH_DEMAND" := by
  simp [demandMode]

theorem demandMode_continuous : demandMode 500 = "CONTINUOUS" := by
  simp [demandMode]


/- L4 - SIS Performance Tracking -/
def sisPerformanceMetrics (trips : List (Bool × Nat)) : (Nat × Nat × Nat) :=
  let total := trips.length
  let genuine := (trips.filter (fun (g, _) => g)).length
  let totalTime := trips.foldl (fun a (_, t) => a + t) 0
  (total, genuine, if total = 0 then 0 else totalTime / total)

theorem sisPerf_empty : sisPerformanceMetrics [] = (0,0,0) := by
  simp [sisPerformanceMetrics]


/- L5 - Modification Impact Analysis -/
def modificationImpact (originalArch newArch : VotingArch) (originalSIL newSIL : SIL) : String :=
  if originalSIL = newSIL && originalArch = newArch then "NO_IMPACT"
  else if silLE originalSIL newSIL = true then "POTENTIAL_IMPROVEMENT"
  else "IMPACT_ASSESSMENT_REQUIRED"

theorem modImpact_no_change : modificationImpact VotingArch.oneoo2 VotingArch.oneoo2 SIL.sil2 SIL.sil2 = "NO_IMPACT" := by
  simp [modificationImpact]

theorem modImpact_improvement : modificationImpact VotingArch.oneoo1 VotingArch.oneoo2 SIL.sil1 SIL.sil2 = "POTENTIAL_IMPROVEMENT" := by
  simp [modificationImpact, silLE]


/- L5 - Decommissioning Plan -/
def decommissioningCheck (lastTestYears : Nat) (hazardousMaterial : Bool) : String :=
  if lastTestYears > 2 then "OVERDUE_PROOF_TEST"
  else if hazardousMaterial then "HAZMAT_PROCEDURE_REQUIRED"
  else "STANDARD_DECOMMISSIONING"

theorem decom_overdue : decommissioningCheck 3 false = "OVERDUE_PROOF_TEST" := by
  simp [decommissioningCheck]

theorem decom_hazmat : decommissioningCheck 1 true = "HAZMAT_PROCEDURE_REQUIRED" := by
  simp [decommissioningCheck]


/- L7 - Application: Bypass Authorization Workflow -/
def bypassAuthorization (sensorTag : String) (reason : String) (durationHours : Nat) : (Bool × String) :=
  if durationHours > 720 then (false, "Duration exceeds 30 days - management approval required"
  else if reason = "" then (false, "Reason required"
  else (true, s!"Bypass approved: {sensorTag} for {durationHours}h - {reason}")

#eval bypassAuthorization "PT-001" "Maintenance" 24
#eval bypassAuthorization "PT-002" "" 100

/- L7 - Application: SIL Deviation Report -/
def silDeviationReport (targetSIL achievedSIL : SIL) (reason : String) : String :=
  if targetSIL = achievedSIL then s!"COMPLIANT: Target={targetSIL} Achieved={achievedSIL}"
  else if silLE targetSIL achievedSIL = true then s!"EXCEEDS: Target={targetSIL} Achieved={achievedSIL}"
  else s!"DEVIATION: Target={targetSIL} Achieved={achievedSIL} - {reason}"

#eval silDeviationReport SIL.sil3 SIL.sil3 ""
#eval silDeviationReport SIL.sil3 SIL.sil2 "Insufficient redundancy"

/- L8 - Advanced: Safety Lifecycle Optimization -/
def lifecycleOptimization (numSIFs : Nat) (avgSIL : SIL) (budget : Nat) : (Nat × String) :=
  let costPerSIL := match avgSIL with
    | SIL.none => 10; | SIL.sil1 => 50; | SIL.sil2 => 200
    | SIL.sil3 => 500; | SIL.sil4 => 2000
  let totalCost := numSIFs * costPerSIL
  if totalCost <= budget then (totalCost, "WITHIN_BUDGET")
  else (totalCost, "OVER_BUDGET")

theorem lifecycleOpt_within : lifecycleOptimization 5 SIL.sil2 2000 = (1000, "WITHIN_BUDGET") := by
  simp [lifecycleOptimization]

theorem lifecycleOpt_over : (lifecycleOptimization 5 SIL.sil3 2000).2 = "OVER_BUDGET" := by
  simp [lifecycleOptimization]


/- L8 - IEC 61511 Compliance Matrix -/
def iec61511Compliance (clauses : List Bool) : (Nat × Nat × String) :=
  let total := clauses.length
  let compliant := (clauses.filter id).length
  let pct := if total = 0 then 100 else (100 * compliant) / total
  (compliant, total, if pct >= 90 then "COMPLIANT" else if pct >= 70 then "PARTIAL" else "NON_COMPLIANT")

theorem iec61151_full : iec61511Compliance [true,true,true,true,true] = (5,5,"COMPLIANT") := by
  simp [iec61511Compliance]


/- L7 - Safety Requirement Allocation -/
def allocateSafetyRequirements (hazardRisk : Nat) (existingLayers : Nat) : (Nat × SIL) :=
  let mitigatedRisk := hazardRisk / (existingLayers + 1)
  let rrf := if mitigatedRisk = 0 then 10000 else hazardRisk / mitigatedRisk
  let sil := if rrf >= 10000 then SIL.sil4 else if rrf >= 1000 then SIL.sil3 else if rrf >= 100 then SIL.sil2 else if rrf >= 10 then SIL.sil1 else SIL.none
  (rrf, sil)

theorem alloc_no_layers : allocateSafetyRequirements 1000 0 = (1, SIL.none) := by
  simp [allocateSafetyRequirements]


/- L7 - SIF Performance Monitoring -/
def sifPerformance (demands trips failures : Nat) : (Nat × Nat × Nat) :=
  let pfd := if demands = 0 then 0 else (10000 * failures) / demands
  let availability := if demands = 0 then 100 else (100 * trips) / demands
  let rrf := if pfd = 0 then 99999 else 10000 / pfd
  (pfd, availability, rrf)

theorem sifPerf_no_demands : sifPerformance 0 0 0 = (0,100,99999) := by
  simp [sifPerformance]


/- L7 - Safety Lifecycle Audit Checklist -/
def auditChecklist (phase : LifecyclePhase) (documentsComplete reviewDone approved : Bool) : (Bool × String) :=
  if not documentsComplete then (false, "DOCUMENTS_INCOMPLETE"
  else if not reviewDone then (false, "REVIEW_PENDING"
  else if not approved then (false, "APPROVAL_PENDING"
  else (true, s!"{phase} audit PASSED")

theorem audit_pass : (auditChecklist LifecyclePhase.srs true true true).1 = true := by
  simp [auditChecklist]

theorem audit_fail_docs : (auditChecklist LifecyclePhase.design false true true).2 = "DOCUMENTS_INCOMPLETE" := by
  simp [auditChecklist]


/- L5 - Risk Matrix Evaluation -/
def riskMatrix (likelihood consequence : Nat) : String :=
  let risk := likelihood * consequence
  if risk >= 20 then "INTOLERABLE"
  else if risk >= 10 then "ALARP_REGION"
  else if risk >= 5 then "TOLERABLE"
  else "BROADLY_ACCEPTABLE"

theorem riskMatrix_intolerable : riskMatrix 5 5 = "INTOLERABLE" := by
  simp [riskMatrix]

theorem riskMatrix_acceptable : riskMatrix 1 2 = "BROADLY_ACCEPTABLE" := by
  simp [riskMatrix]


/- L5 - SIL Determination Flowchart -/
def silDetermination (lopaRRF : Nat) (riskGraphSIL : SIL) : SIL :=
  let lopaSIL := if lopaRRF >= 10000 then SIL.sil4 else if lopaRRF >= 1000 then SIL.sil3 else if lopaRRF >= 100 then SIL.sil2 else if lopaRRF >= 10 then SIL.sil1 else SIL.none
  worstLevel (shutdownLevelToNat := (fun _ => 0)) lopaSIL riskGraphSIL

theorem silDet_lopa_higher : silDetermination 5000 SIL.sil2 = SIL.sil3 := by
  simp [silDetermination, worstLevel, shutdownLevelToNat]


/- L5 - MOC (Management of Change) Process -/
def mocProcess (changeType : String) (safetyImpact : Bool) (reviewed approved : Bool) : (Bool × String) :=
  if not reviewed then (false, "REVIEW_REQUIRED"
  else if not approved then (false, "APPROVAL_REQUIRED"
  else if safetyImpact then (false, "HAZOP_REQUIRED"
  else (true, "MOC_APPROVED")

theorem moc_approved : mocProcess "sensor" false true true = (true, "MOC_APPROVED") := by
  simp [mocProcess]


/- L8 - Safety Lifecycle Data Model -/
def lifecycleDataCompleteness (phases : List (Bool × Bool × Bool)) : (Nat × Nat) :=
  let total := phases.length
  let complete := (phases.filter (fun (d, r, a) => d && r && a)).length
  (complete, total)

theorem lcData_all_complete : lifecycleDataCompleteness [(true,true,true),(true,true,true)] = (2,2) := by
  simp [lifecycleDataCompleteness]


/- L7 - Safety Requirement Traceability -/
def requirementTraceability (srsId : Nat) (cePairs : List Nat) (testCases : List Nat) : (Bool × String) :=
  if cePairs.isEmpty then (false, "NO_CE_PAIRS")
  else if testCases.isEmpty then (false, "NO_TEST_CASES")
  else (true, s!"SRS-{srsId}: {cePairs.length} CE pairs, {testCases.length} test cases")

theorem reqTrace_full : (requirementTraceability 1 [1,2,3] [10,11,12]).1 = true := by
  simp [requirementTraceability]


/- L7 - Operational Readiness Check -/
def operationalReadiness (bypassCount : Nat) (activeAlarms : Nat) (overdueTests : Nat) (operatorOnDuty : Bool) : (Bool × String) :=
  if not operatorOnDuty then (false, "NO_OPERATOR")
  else if bypassCount > 3 then (false, "TOO_MANY_BYPASSES")
  else if activeAlarms > 0 then (false, "ACTIVE_ALARMS")
  else if overdueTests > 0 then (false, "OVERDUE_TESTS")
  else (true, "READY_FOR_OPERATION")

theorem opReadiness_ok : operationalReadiness 1 0 0 true = (true, "READY_FOR_OPERATION") := by
  simp [operationalReadiness]

theorem opReadiness_bypasses : (operationalReadiness 5 0 0 true).2 = "TOO_MANY_BYPASSES" := by
  simp [operationalReadiness]


/- L7 - Safety Performance Indicators -/
def safetyPerformanceIndicators (trips : Nat) (spuriousTrips : Nat) (failedDangerous : Nat) (operatingHours : Nat) : (Nat × Nat × Nat) :=
  let str := if operatingHours = 0 then 0 else (spuriousTrips * 8760) / operatingHours
  let pfd := if trips + failedDangerous = 0 then 0 else (10000 * failedDangerous) / (trips + failedDangerous)
  let availability := if trips = 0 then 100 else (100 * (trips - spuriousTrips)) / trips
  (str, pfd, availability)

theorem spi_no_hours : safetyPerformanceIndicators 10 2 1 0 = (0, 909, 80) := by
  simp [safetyPerformanceIndicators]


/- L5 - Safety Lifecycle Gate Review -/
def gateReview (phase : LifecyclePhase) (deliverablesSubmitted reviewComplete approverPresent : Bool) : (Bool × List String) :=
  let issues := []
  let issues := if not deliverablesSubmitted then "MISSING_DELIVERABLES" :: issues else issues
  let issues := if not reviewComplete then "REVIEW_INCOMPLETE" :: issues else issues
  let issues := if not approverPresent then "NO_APPROVER" :: issues else issues
  (issues.isEmpty, issues)

theorem gateReview_pass : (gateReview LifecyclePhase.srs true true true).1 = true := by
  simp [gateReview]


/- L8 - Safety Case Assembly -/
def safetyCaseAssembly (hazardAnalysis riskAssessment silVerification validation : Bool) : (Bool × Nat) :=
  let score := (if hazardAnalysis then 1 else 0) + (if riskAssessment then 1 else 0) + (if silVerification then 1 else 0) + (if validation then 1 else 0)
  let complete := score = 4
  (complete, score)

theorem safetyCase_full : safetyCaseAssembly true true true true = (true, 4) := by
  simp [safetyCaseAssembly]

theorem safetyCase_partial : (safetyCaseAssembly true true false false).2 = 2 := by
  simp [safetyCaseAssembly]


/- L8 - Continuous Improvement Model -/
def continuousImprovement (incidents : Nat) (nearMisses : Nat) (auditFindings : Nat) (improvementsImplemented : Nat) : Nat :=
  let totalIssues := incidents + nearMisses + auditFindings
  if totalIssues = 0 then 100 else (100 * improvementsImplemented) / totalIssues

theorem contImprove_perfect : continuousImprovement 0 0 0 0 = 100 := by
  simp [continuousImprovement]

theorem contImprove_half : continuousImprovement 2 2 2 3 = 50 := by
  simp [continuousImprovement]

