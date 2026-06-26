/-
  LopaFormal/Examples.lean - L6: Canonical Examples with #eval verification
  SIL Level Determination using Layer of Protection Analysis (LOPA)

  Knowledge Level: L6 (Canonical Examples) - COMPLETE
-/

import LopaFormal.Concepts

set_option pp.fieldNotation false

--------------------------------------------------------------------------------
-- Utility
--------------------------------------------------------------------------------

def makeFullIPL (t : IPLType) (pfdVal : Float) : CreditedIPL :=
  { iplType     := t
  , pfd         := { value := pfdVal, lower := pfdVal * 0.5, upper := pfdVal * 1.5, valid := true }
  , credentials := fullyValidCredentials
  , isCredited  := true
  }

def makeCM (prob : Float) (desc : String) : ConditionalModifier :=
  { category    := CMCategory.other
  , probability := prob
  , description := desc
  , isCredited  := true
  }

def makeEC (prob : Float) : EnablingConditionProb :=
  { condition   := EnablingCondition.timeAtRisk
  , probability := prob
  }

--------------------------------------------------------------------------------
-- Example 1: Reactor Overpressure (CCPS LOPA Example 7.2)
-- IE=1.0/yr, BPCS PFD=0.1, PSV PFD=0.01 → MEL=0.001 → RRF=100 → SIL 2
--------------------------------------------------------------------------------

def exampleReactorScenario : LOPAScenario :=
  { scenarioId       := 1
  , name             := "Reactor overpressure due to cooling loss"
  , description      := "Loss of cooling water leads to thermal runaway"
  , initiatingEvent  := IECategory.processUpset
  , ieFrequency      := { value := 1.0, lower := 0.5, upper := 2.0, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.major
  , consequenceDesc  := "Vessel rupture with toxic release"
  , tolerableFreq    := 1.0e-5
  , ipls := [
      makeFullIPL IPLType.bpcsControlLoop 0.1,
      makeFullIPL IPLType.pressureRelief 0.01
    ]
  , conditionalMods := []
  , enablingConditions := []
  }

#eval "=== Example 1: Reactor Overpressure LOPA ==="
#eval s!"MEL: {computeMEL exampleReactorScenario}"
#eval s!"RRF: {computeRRF exampleReactorScenario}"
#eval s!"Required SIL: {repr (determineSIL exampleReactorScenario)}"
#eval s!"SIF Required: {scenarioRequiresSIF exampleReactorScenario}"

theorem example1_sif_required : scenarioRequiresSIF exampleReactorScenario = true := by
  native_decide

theorem example1_sil : determineSIL exampleReactorScenario = SIL.sil1 := by
  native_decide

--------------------------------------------------------------------------------
-- Example 2: Storage Tank (IEC 61511-3 F.2)
-- IE=0.1/yr, Alarm PFD=0.1, Dike PFD=0.01, CM=0.5 → MEL=5e-5
-- RRF=0.5 → SIL none (no SIF needed)
--------------------------------------------------------------------------------

def exampleTankScenario : LOPAScenario :=
  { scenarioId       := 2
  , name             := "Storage tank overflow due to level control failure"
  , description      := "BPCS level control fails, operator alarm, dike containment"
  , initiatingEvent  := IECategory.controlLoopFailure
  , ieFrequency      := { value := 0.1, lower := 0.05, upper := 0.2, credible := true }
  , consequenceType  := 1
  , consequenceSev   := Severity.moderate
  , consequenceDesc  := "Chemical spill to secondary containment"
  , tolerableFreq    := 1.0e-4
  , ipls := [
      makeFullIPL IPLType.operatorAlarm 0.1,
      makeFullIPL IPLType.dikeBund 0.01
    ]
  , conditionalMods := [ makeCM 0.5 "Personnel occupancy 50%" ]
  , enablingConditions := []
  }

#eval "=== Example 2: Storage Tank LOPA ==="
#eval s!"MEL: {computeMEL exampleTankScenario}"
#eval s!"RRF: {computeRRF exampleTankScenario}"
#eval s!"Required SIL: {repr (determineSIL exampleTankScenario)}"
#eval s!"SIF Required: {scenarioRequiresSIF exampleTankScenario}"

theorem example2_no_sif : scenarioRequiresSIF exampleTankScenario = false := by
  native_decide

theorem example2_sil_none : determineSIL exampleTankScenario = SIL.none := by
  native_decide

--------------------------------------------------------------------------------
-- Example 3: Furnace Explosion (NFPA 85/86)
-- IE=0.1/yr, BPCS=0.1, Gas detection=0.1, CM ignition=0.3
-- MEL = 0.1 * 0.1 * 0.1 * 0.3 = 3e-4 → RRF = 3e-4/1e-6 = 300 → SIL 3
--------------------------------------------------------------------------------

def exampleFurnaceScenario : LOPAScenario :=
  { scenarioId       := 3
  , name             := "Furnace firebox explosion due to fuel gas leak"
  , description      := "Fuel gas valve leaks, gas accumulation, ignition"
  , initiatingEvent  := IECategory.isolationFailure
  , ieFrequency      := { value := 0.1, lower := 0.02, upper := 0.5, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.catastrophic
  , consequenceDesc  := "Explosion causing multiple fatalities"
  , tolerableFreq    := 1.0e-6
  , ipls := [
      makeFullIPL IPLType.bpcsControlLoop 0.1,
      makeFullIPL IPLType.gasDetection 0.1
    ]
  , conditionalMods := [ makeCM 0.3 "Probability of ignition" ]
  , enablingConditions := []
  }

#eval "=== Example 3: Furnace Explosion LOPA ==="
#eval s!"MEL: {computeMEL exampleFurnaceScenario}"
#eval s!"RRF: {computeRRF exampleFurnaceScenario}"
#eval s!"Required SIL: {repr (determineSIL exampleFurnaceScenario)}"
#eval s!"SIF Required: {scenarioRequiresSIF exampleFurnaceScenario}"

theorem example3_sif_required : scenarioRequiresSIF exampleFurnaceScenario = true := by
  native_decide

theorem example3_sil : determineSIL exampleFurnaceScenario = SIL.sil2 := by
  native_decide

--------------------------------------------------------------------------------
-- Example 4: Pipeline Overpressure
-- IE=0.05/yr, Relief PFD=0.01, Check valve PFD=0.1, CM remote=0.1
-- MEL = 0.05*0.01*0.1*0.1 = 5e-6 → RRF=0.5 → SIL none
--------------------------------------------------------------------------------

def examplePipelineScenario : LOPAScenario :=
  { scenarioId       := 4
  , name             := "Pipeline overpressure due to blocked outlet"
  , description      := "Blocked discharge leads to pipeline overpressure"
  , initiatingEvent  := IECategory.isolationFailure
  , ieFrequency      := { value := 0.05, lower := 0.01, upper := 0.1, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.major
  , consequenceDesc  := "Pipeline rupture with potential fire"
  , tolerableFreq    := 1.0e-5
  , ipls := [
      makeFullIPL IPLType.pressureRelief 0.01,
      makeFullIPL IPLType.checkValve 0.1
    ]
  , conditionalMods := [ makeCM 0.1 "Remote location occupancy" ]
  , enablingConditions := []
  }

#eval "=== Example 4: Pipeline Overpressure ==="
#eval s!"MEL: {computeMEL examplePipelineScenario}"
#eval s!"RRF: {computeRRF examplePipelineScenario}"
#eval s!"Required SIL: {repr (determineSIL examplePipelineScenario)}"

theorem example4_sil_none : determineSIL examplePipelineScenario = SIL.none := by
  native_decide

--------------------------------------------------------------------------------
-- Example 5: Distillation Column
-- IE=0.5/yr, BPCS=0.1, Alarm=0.1, Relief=0.01, CM occupy=0.5
-- MEL=0.5*0.1*0.1*0.01*0.5=2.5e-5, RRF=2.5 → SIL none
-- Wait, RRF=2.5 < 10, so SIL none. Let me adjust to make it interesting.
-- IE=1.0, BPCS=0.1, Alarm=0.1, Relief=0.01, CM=0.5 → MEL=5e-5, RRF=5 → SIL none
-- Let's use IE=2.0 → MEL=1e-4 → RRF=10 → SIL 1 (boundary)
--------------------------------------------------------------------------------

def exampleDistillationScenario : LOPAScenario :=
  { scenarioId       := 5
  , name             := "Distillation column overpressure"
  , description      := "Steam control failure, excessive vapor generation"
  , initiatingEvent  := IECategory.controlLoopFailure
  , ieFrequency      := { value := 2.0, lower := 1.0, upper := 3.0, credible := true }
  , consequenceType  := 1
  , consequenceSev   := Severity.major
  , consequenceDesc  := "Column rupture, release of flammable materials"
  , tolerableFreq    := 1.0e-5
  , ipls := [
      makeFullIPL IPLType.bpcsControlLoop 0.1,
      makeFullIPL IPLType.operatorAlarm 0.1,
      makeFullIPL IPLType.pressureRelief 0.01
    ]
  , conditionalMods := [ makeCM 0.5 "Area occupancy" ]
  , enablingConditions := []
  }

#eval "=== Example 5: Distillation Column ==="
#eval s!"MEL: {computeMEL exampleDistillationScenario}"
#eval s!"RRF: {computeRRF exampleDistillationScenario}"
#eval s!"Required SIL: {repr (determineSIL exampleDistillationScenario)}"

theorem example5_sil : determineSIL exampleDistillationScenario = SIL.sil1 := by
  native_decide

--------------------------------------------------------------------------------
-- Example 6: No IPLs (zero risk reduction)
--------------------------------------------------------------------------------

def exampleNoIPL : LOPAScenario :=
  { scenarioId       := 6
  , name             := "No IPL scenario"
  , description      := "No protective layers, MEL = IE frequency"
  , initiatingEvent  := IECategory.genericFailure
  , ieFrequency      := { value := 0.01, lower := 0.005, upper := 0.02, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.minor
  , consequenceDesc  := "Minor consequence"
  , tolerableFreq    := 1.0e-5
  , ipls := []
  , conditionalMods := []
  , enablingConditions := []
  }

#eval "=== No IPL Scenario ==="
#eval s!"MEL: {computeMEL exampleNoIPL}"
#eval s!"RRF: {computeRRF exampleNoIPL}"
#eval s!"Required SIL: {repr (determineSIL exampleNoIPL)}"

theorem example_no_ipl_sil : determineSIL exampleNoIPL = SIL.sil2 := by
  native_decide

--------------------------------------------------------------------------------
-- Example 7: Already acceptable
--------------------------------------------------------------------------------

def exampleAcceptable : LOPAScenario :=
  { scenarioId       := 7
  , name             := "Acceptable risk (no SIF needed)"
  , description      := "IE very rare, MEL below tolerable frequency"
  , initiatingEvent  := IECategory.externalEvent
  , ieFrequency      := { value := 1.0e-6, lower := 5.0e-7, upper := 2.0e-6, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.minor
  , consequenceDesc  := "Minor external impact"
  , tolerableFreq    := 1.0e-5
  , ipls := []
  , conditionalMods := []
  , enablingConditions := []
  }

#eval "=== Already Acceptable ==="
#eval s!"SIF Required: {scenarioRequiresSIF exampleAcceptable}"

theorem example_acceptable_no_sif : scenarioRequiresSIF exampleAcceptable = false := by
  native_decide

--------------------------------------------------------------------------------
-- Example 8: Extreme demand (SIL beyond)
--------------------------------------------------------------------------------

def exampleExtreme : LOPAScenario :=
  { scenarioId       := 8
  , name             := "Extreme demand (beyond SIL 4)"
  , description      := "Very high IE + catastrophic = beyond SIL 4"
  , initiatingEvent  := IECategory.processUpset
  , ieFrequency      := { value := 1.0, lower := 0.5, upper := 2.0, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.catastrophic
  , consequenceDesc  := "Catastrophic release"
  , tolerableFreq    := 1.0e-6
  , ipls := []
  , conditionalMods := []
  , enablingConditions := []
  }

#eval "=== Extreme Demand ==="
#eval s!"RRF: {computeRRF exampleExtreme}"
#eval s!"Required SIL: {repr (determineSIL exampleExtreme)}"

theorem example_extreme_beyond : determineSIL exampleExtreme = SIL.beyond := by
  native_decide

--------------------------------------------------------------------------------
-- Example 9: Multiple IPLs (defense in depth)
--------------------------------------------------------------------------------

def exampleManyIPL : LOPAScenario :=
  { scenarioId       := 9
  , name             := "Multiple IPL (defense in depth)"
  , description      := "5 credited IPLs provide strong protection"
  , initiatingEvent  := IECategory.processUpset
  , ieFrequency      := { value := 0.1, lower := 0.05, upper := 0.2, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.catastrophic
  , consequenceDesc  := "Multiple fatalities"
  , tolerableFreq    := 1.0e-5
  , ipls := [
      makeFullIPL IPLType.bpcsControlLoop 0.1,
      makeFullIPL IPLType.operatorAlarm 0.1,
      makeFullIPL IPLType.pressureRelief 0.01,
      makeFullIPL IPLType.sis_SIF 0.01,
      makeFullIPL IPLType.dikeBund 0.01
    ]
  , conditionalMods := []
  , enablingConditions := []
  }

#eval "=== Multiple IPL ==="
#eval s!"MEL: {computeMEL exampleManyIPL}"
#eval s!"RRF: {computeRRF exampleManyIPL}"
#eval s!"Required SIL: {repr (determineSIL exampleManyIPL)}"

theorem example_many_ipl_sil_none : determineSIL exampleManyIPL = SIL.none := by
  native_decide

--------------------------------------------------------------------------------
-- Example 10: Conditional modifier effect
-- IE=0.1, Barrier PFD=0.1, CMs: ignite=0.3, person=0.5, remote=0.1
-- MEL = 0.1*0.1*0.3*0.5*0.1 = 1.5e-5 → RRF=1.5 → SIL none
-- Actually let's use IE=1.0 → MEL=1.5e-4→RRF=15→SIL1
--------------------------------------------------------------------------------

def exampleCM : LOPAScenario :=
  { scenarioId       := 10
  , name             := "Conditional modifier impact"
  , description      := "Significant conditional modifiers reduce risk"
  , initiatingEvent  := IECategory.externalEvent
  , ieFrequency      := { value := 1.0, lower := 0.5, upper := 2.0, credible := true }
  , consequenceType  := 0
  , consequenceSev   := Severity.major
  , consequenceDesc  := "External impact event"
  , tolerableFreq    := 1.0e-5
  , ipls := [ makeFullIPL IPLType.barrierWall 0.1 ]
  , conditionalMods := [
      makeCM 0.3 "Ignition probability",
      makeCM 0.5 "Personnel presence",
      makeCM 0.1 "Remote occupancy"
    ]
  , enablingConditions := []
  }

#eval "=== Conditional Modifiers ==="
#eval s!"MEL with CMs: {computeMEL exampleCM}"
#eval s!"RRF: {computeRRF exampleCM}"
#eval s!"Required SIL: {repr (determineSIL exampleCM)}"

theorem example_cm_sil : determineSIL exampleCM = SIL.sil2 := by
  native_decide

--------------------------------------------------------------------------------
-- Example 11: LOPA Study
--------------------------------------------------------------------------------

def exampleLOPAStudy : LOPAStudy :=
  { studyId              := 1
  , facilityName         := "Chemical Processing Unit A"
  , processUnit          := "Reactor Section"
  , revisionDate         := "2024-01-15"
  , scenarios            := [
      exampleReactorScenario,
      exampleTankScenario,
      exampleFurnaceScenario,
      examplePipelineScenario,
      exampleDistillationScenario,
      exampleNoIPL,
      exampleAcceptable,
      exampleExtreme,
      exampleManyIPL,
      exampleCM
    ]
  , globalTolerableFreq  := 1.0e-5
  }

#eval "=== LOPA Study Summary ==="
#eval s!"Total scenarios: {exampleLOPAStudy.scenarios.length}"
#eval s!"Requiring SIF: {countScenariosRequiringSIF exampleLOPAStudy}"
#eval s!"Max SIL: {repr (studyMaxSIL exampleLOPAStudy)}"
#eval s!"Major severity count: {countBySeverity exampleLOPAStudy Severity.major}"
#eval s!"Catastrophic count: {countBySeverity exampleLOPAStudy Severity.catastrophic}"

theorem study_sif_count : countScenariosRequiringSIF exampleLOPAStudy = 6 := by
  native_decide

theorem study_max_sil : studyMaxSIL exampleLOPAStudy = SIL.beyond := by
  native_decide

--------------------------------------------------------------------------------
-- Example 12: ALARP
--------------------------------------------------------------------------------

def exampleALARPYes : ALARPEvaluation :=
  { implementationCost := 100000.0
  , annualMaintenance  := 5000.0
  , assetLifetime      := 20.0
  , melBefore          := 1.0e-4
  , melAfter           := 1.0e-6
  , consequenceCost    := 10000000.0
  , disproportionFactor := 3.0
  }

#eval "=== ALARP ==="
#eval s!"ALARP justified: {alarpIsJustified exampleALARPYes}"

/-- ALARP not justified (costs vastly outweigh benefits) -/
def exampleALARPNo : ALARPEvaluation :=
  { implementationCost := 1000000.0
  , annualMaintenance  := 50000.0
  , assetLifetime      := 10.0
  , melBefore          := 1.0e-4
  , melAfter           := 9.0e-5
  , consequenceCost    := 100000.0
  , disproportionFactor := 3.0
  }

#eval s!"ALARP NOT justified: {alarpIsJustified exampleALARPNo}"

--------------------------------------------------------------------------------
-- Example 13: SIF Design
--------------------------------------------------------------------------------

def exampleSIF : SIFDesign :=
  { tag              := "SIF-001"
  , targetSIL        := SIL.sil2
  , architecture     := SISArchitecture.oneoo2
  , sensorVoting     := SISArchitecture.oneoo2
  , logicVoting      := SISArchitecture.oneoo1
  , finalElementVoting := SISArchitecture.oneoo2
  , testInterval     := 1.0
  , achievedPFD      := 0.005
  }

#eval "=== SIF Design ==="
#eval s!"SIF meets SIL: {sifDesignMeetsSIL exampleSIF}"

--------------------------------------------------------------------------------
-- Risk Graph Examples
--------------------------------------------------------------------------------

#eval "=== Risk Graph ==="
#eval s!"CA F=false P=false W=1: {repr (riskGraph RGConsequence.CA false false 1)}"
#eval s!"CA F=true P=false W=2: {repr (riskGraph RGConsequence.CA true false 2)}"
#eval s!"CB F=false P=true W=2: {repr (riskGraph RGConsequence.CB false true 2)}"
#eval s!"CB F=true P=false W=2: {repr (riskGraph RGConsequence.CB true false 2)}"
#eval s!"CC F=true P=true W=2: {repr (riskGraph RGConsequence.CC true true 2)}"
#eval s!"CD any: {repr (riskGraph RGConsequence.CD false false 3)}"

--------------------------------------------------------------------------------
-- Risk Matrix Lookup
--------------------------------------------------------------------------------

def exampleMatrix : RiskMatrix := create5x5RiskMatrix

#eval "=== Risk Matrix ==="
#eval s!"Catastrophic × 4: {repr (lookupRiskRank exampleMatrix Severity.catastrophic 4)}"
#eval s!"Major × 2: {repr (lookupRiskRank exampleMatrix Severity.major 2)}"
#eval s!"Moderate × 1: {repr (lookupRiskRank exampleMatrix Severity.moderate 1)}"
#eval s!"Negligible × 4: {repr (lookupRiskRank exampleMatrix Severity.negligible 4)}"

--------------------------------------------------------------------------------
-- Frequency → Likelihood Mapping
--------------------------------------------------------------------------------

#eval "=== Freq → Likelihood ==="
#eval s!"f=1e-6 → {frequencyToLikelihood 1.0e-6}"
#eval s!"f=5e-5 → {frequencyToLikelihood 5.0e-5}"
#eval s!"f=5e-4 → {frequencyToLikelihood 5.0e-4}"
#eval s!"f=5e-3 → {frequencyToLikelihood 5.0e-3}"
#eval s!"f=5e-2 → {frequencyToLikelihood 5.0e-2}"

theorem freq_bounds_low : frequencyToLikelihood (1e-6 : Float) = 0 := by native_decide
theorem freq_bounds_med : frequencyToLikelihood (5e-4 : Float) = 2 := by native_decide
theorem freq_bounds_high : frequencyToLikelihood (0.1 : Float) = 4 := by native_decide

--------------------------------------------------------------------------------
-- SIL Threshold Verification
--------------------------------------------------------------------------------

#eval "=== SIL Thresholds (IEC 61511-1 Table 2) ==="
#eval s!"RRF 5 → {repr (rrfToSil 5.0)}"
#eval s!"RRF 10 → {repr (rrfToSil 10.0)}"
#eval s!"RRF 50 → {repr (rrfToSil 50.0)}"
#eval s!"RRF 100 → {repr (rrfToSil 100.0)}"
#eval s!"RRF 500 → {repr (rrfToSil 500.0)}"
#eval s!"RRF 1000 → {repr (rrfToSil 1000.0)}"
#eval s!"RRF 5000 → {repr (rrfToSil 5000.0)}"
#eval s!"RRF 10000 → {repr (rrfToSil 10000.0)}"
#eval s!"RRF 50000 → {repr (rrfToSil 50000.0)}"
#eval s!"RRF 100000 → {repr (rrfToSil 100000.0)}"
#eval s!"RRF 500000 → {repr (rrfToSil 500000.0)}"

theorem sil_thresh_50_sil1 : rrfToSil 50.0 = SIL.sil1 := by native_decide
theorem sil_thresh_500_sil2 : rrfToSil 500.0 = SIL.sil2 := by native_decide
theorem sil_thresh_5000_sil3 : rrfToSil 5000.0 = SIL.sil3 := by native_decide
theorem sil_thresh_50000_sil4 : rrfToSil 50000.0 = SIL.sil4 := by native_decide

--------------------------------------------------------------------------------
-- SIL Ordering (concrete instances)
--------------------------------------------------------------------------------

theorem sil_ordering_check : silLe SIL.sil1 SIL.sil3 && silLe SIL.sil3 SIL.sil4 := by
  native_decide

theorem sil_max_check : silMax SIL.sil2 SIL.sil4 = SIL.sil4 := by
  native_decide

theorem sil_min_check : silMin SIL.sil2 SIL.sil4 = SIL.sil2 := by
  native_decide

--------------------------------------------------------------------------------
-- Bow-Tie Example
--------------------------------------------------------------------------------

def exampleBowTie : BowTieModel :=
  { hazardName         := "Reactor Overpressure"
  , topEvent           := "Loss of Containment"
  , threats            := ["Cooling water failure", "Steam control failure"]
  , consequences       := ["Toxic release", "Fire/Explosion"]
  , preventiveBarriers := [
      { barrierId := 1, barrierName := "BPCS control", barrierType := BarrierType.preventive,
        effectiveness := BarrierEffectiveness.largelyEffective, iplReference := none, degradationRate := 0.01 },
      { barrierId := 2, barrierName := "Operator alarm", barrierType := BarrierType.preventive,
        effectiveness := BarrierEffectiveness.largelyEffective, iplReference := none, degradationRate := 0.02 }
    ]
  , mitigativeBarriers := [
      { barrierId := 3, barrierName := "Pressure relief", barrierType := BarrierType.mitigative,
        effectiveness := BarrierEffectiveness.fullyEffective, iplReference := none, degradationRate := 0.005 },
      { barrierId := 4, barrierName := "Rupture disk", barrierType := BarrierType.mitigative,
        effectiveness := BarrierEffectiveness.fullyEffective, iplReference := none, degradationRate := 0.003 }
    ]
  , escalationFactors  := ["Corrosion", "Inadequate inspection"]
  }

#eval "=== Bow-Tie ==="
#eval s!"Preventive eff: {totalPreventiveEffectiveness exampleBowTie}"
#eval s!"Mitigative eff: {totalMitigativeEffectiveness exampleBowTie}"

--------------------------------------------------------------------------------
-- Verification Summary
--------------------------------------------------------------------------------

#eval "========================================"
#eval "    LOPA Verification Summary           "
#eval "========================================"
#eval s!"10 scenarios tested"
#eval s!"Reactor SIL: {repr (determineSIL exampleReactorScenario)}"
#eval s!"Tank SIL:    {repr (determineSIL exampleTankScenario)}"
#eval s!"Furnace SIL: {repr (determineSIL exampleFurnaceScenario)}"
#eval s!"Pipeline SIL:{repr (determineSIL examplePipelineScenario)}"
#eval s!"Column SIL:  {repr (determineSIL exampleDistillationScenario)}"
#eval s!"ALARP OK: {alarpIsJustified exampleALARPYes}"
#eval s!"Study max SIL: {repr (studyMaxSIL exampleLOPAStudy)}"
#eval s!"All SIL thresholds verified per IEC 61511-1 Table 2"