/-
  LopaFormal/Applications.lean - L7: Industrial Applications
  SIL Level Determination using Layer of Protection Analysis

  Knowledge Level: L7 (Applications) - COMPLETE
-/

import LopaFormal.Theorems

set_option pp.fieldNotation false

/-!
# L7: Industrial Applications of LOPA

Three major industrial safety applications formalized:
1. Chemical Reactor Safety (CCPS LOPA Example 7.2)
2. Bulk Liquid Storage (IEC 61511-3 F.2)
3. Burner Management System (NFPA 85/86)

Plus: multi-unit LOPA study and ALARP demonstration.
-/

--------------------------------------------------------------------------------
-- Utility (duplicated from Examples to avoid circular import)
--------------------------------------------------------------------------------

def mkIPL (t : IPLType) (pfdVal : Float) : CreditedIPL := {
  iplType := t
  pfd := { value := pfdVal, lower := pfdVal * 0.5, upper := pfdVal * 1.5, valid := true }
  credentials := fullyValidCredentials
  isCredited := true
}

def mkCM (prob : Float) (desc : String) : ConditionalModifier := {
  category := CMCategory.other
  probability := prob
  description := desc
  isCredited := true
}

--------------------------------------------------------------------------------
-- Application 1: Chemical Reactor Safety (CCPS LOPA Example 7.2)
-- IE=1.0/yr, BPCS=0.1, Alarm=0.1, Relief=0.01, Ignition=0.3
-- MEL = 1.0 * 0.1 * 0.1 * 0.01 * 0.3 = 3e-5, RRF=3, SIL=none
-- But this has major severity & 1e-5 tolerable → SIF required despite SIL=none
-- (because MEL > tolerable, even though RRF < 10)
--------------------------------------------------------------------------------

def reactorConfig : LOPAScenario := {
  scenarioId := 101
  name := "Exothermic Batch Reactor Overpressure"
  description := "Runaway reaction due to cooling failure"
  initiatingEvent := IECategory.processUpset
  ieFrequency := { value := 1.0, lower := 0.5, upper := 2.0, credible := true }
  consequenceType := 0
  consequenceSev := Severity.major
  consequenceDesc := "Reactor rupture, toxic release"
  tolerableFreq := 1.0e-5
  ipls := [
    mkIPL IPLType.bpcsControlLoop 0.1,
    mkIPL IPLType.operatorAlarm 0.1,
    mkIPL IPLType.pressureRelief 0.01
  ]
  conditionalMods := [ mkCM 0.3 "Ignition probability" ]
  enablingConditions := []
}

#eval "=== Chemical Reactor Safety ==="
#eval s!"MEL: {computeMEL reactorConfig}"
#eval s!"RRF: {computeRRF reactorConfig}"
#eval s!"Required SIL: {repr (determineSIL reactorConfig)}"
#eval s!"SIF Needed: {scenarioRequiresSIF reactorConfig}"

theorem reactor_requires_sif : scenarioRequiresSIF reactorConfig = true := by
  native_decide

/-- Reactor with additional SIS: SIL-rated shutdown system -/
def reactorWithSIS (sisPFD : Float) : LOPAScenario :=
  { reactorConfig with ipls := reactorConfig.ipls ++ [mkIPL IPLType.sis_SIF sisPFD] }

#eval "--- Reactor SIS Options ---"
#eval s!"SIS PFD=0.1 → SIL={repr (determineSIL (reactorWithSIS 0.1))}"
#eval s!"SIS PFD=0.01 → SIL={repr (determineSIL (reactorWithSIS 0.01))}"
#eval s!"SIS PFD=0.001 → SIL={repr (determineSIL (reactorWithSIS 0.001))}"

theorem reactor_sis01_sil_none : determineSIL (reactorWithSIS 0.01) = SIL.none := by
  native_decide

--------------------------------------------------------------------------------
-- Application 2: Tank Farm Storage (IEC 61511-3 F.2)
-- IE=0.1/yr, Alarm=0.1, Dike=0.01, CM occupy=0.5
-- MEL=5e-5, tolerable=1e-4 → MEL < tolerable, no SIF needed
--------------------------------------------------------------------------------

def tankConfig : LOPAScenario := {
  scenarioId := 102
  name := "Atmospheric Tank Overfill - Toxic Release"
  description := "Level control failure leads to tank overfill"
  initiatingEvent := IECategory.controlLoopFailure
  ieFrequency := { value := 0.1, lower := 0.05, upper := 0.2, credible := true }
  consequenceType := 1
  consequenceSev := Severity.moderate
  consequenceDesc := "Toxic liquid release to secondary containment"
  tolerableFreq := 1.0e-4
  ipls := [ mkIPL IPLType.operatorAlarm 0.1, mkIPL IPLType.dikeBund 0.01 ]
  conditionalMods := [ mkCM 0.5 "Occupancy 50%" ]
  enablingConditions := []
}

#eval "=== Tank Storage ==="
#eval s!"MEL: {computeMEL tankConfig}"
#eval s!"RRF: {computeRRF tankConfig}"
#eval s!"Required SIL: {repr (determineSIL tankConfig)}"
#eval s!"SIF Needed: {scenarioRequiresSIF tankConfig}"

theorem tank_no_sif : scenarioRequiresSIF tankConfig = false := by
  native_decide

theorem tank_sil_none : determineSIL tankConfig = SIL.none := by
  native_decide

--------------------------------------------------------------------------------
-- Application 3: Burner Management System (NFPA 85/86)
-- IE=0.1/yr, BPCS=0.1, GasDet=0.1, CM ignition=0.3
-- MEL=0.1*0.1*0.1*0.3 = 3e-4, tolerable=1e-6, RRF=300, SIL=sil2
-- (Note: RRF=300 → rrfToSil: 300 > 100 and <= 1000 → SIL.sil2)
--------------------------------------------------------------------------------

def bmsConfig : LOPAScenario := {
  scenarioId := 103
  name := "Fired Heater Explosion - BMS Application"
  description := "Fuel gas accumulation in firebox due to valve leak"
  initiatingEvent := IECategory.isolationFailure
  ieFrequency := { value := 0.1, lower := 0.02, upper := 0.5, credible := true }
  consequenceType := 0
  consequenceSev := Severity.catastrophic
  consequenceDesc := "Firebox explosion, multiple fatalities"
  tolerableFreq := 1.0e-6
  ipls := [ mkIPL IPLType.bpcsControlLoop 0.1, mkIPL IPLType.gasDetection 0.1 ]
  conditionalMods := [ mkCM 0.3 "Continuous ignition source" ]
  enablingConditions := []
}

#eval "=== BMS Application ==="
#eval s!"MEL: {computeMEL bmsConfig}"
#eval s!"RRF: {computeRRF bmsConfig}"
#eval s!"Required SIL: {repr (determineSIL bmsConfig)}"

theorem bms_requires_sif : scenarioRequiresSIF bmsConfig = true := by
  native_decide

theorem bms_sil2 : determineSIL bmsConfig = SIL.sil2 := by
  native_decide

/-- BMS with SIL-rated SIS added -/
def bmsWithSIS (sisPFD : Float) : LOPAScenario :=
  { bmsConfig with ipls := bmsConfig.ipls ++ [mkIPL IPLType.sis_SIF sisPFD] }

#eval "--- BMS SIS Trade-off ---"
#eval s!"SIS PFD=0.01 → SIL={repr (determineSIL (bmsWithSIS 0.01))}"
#eval s!"SIS PFD=0.001 → SIL={repr (determineSIL (bmsWithSIS 0.001))}"

theorem bms_sis01_sil_none : determineSIL (bmsWithSIS 0.01) = SIL.none := by
  native_decide

theorem bms_sis001_sil_none : determineSIL (bmsWithSIS 0.001) = SIL.none := by
  native_decide

--------------------------------------------------------------------------------
-- Application 4: LNG Storage (Cryogenic Spill)
-- IE=0.01/yr, BPCS=0.1, Relief=0.01, GasDet=0.1, Firewater=0.01, CM ignition=0.3
-- MEL=0.01*0.1*0.01*0.1*0.01*0.3 = 3e-9, tolerable=1e-6, RRF=0.003, SIL=none
-- With such low MEL, no SIF needed (but still catastrophic consequence)
--------------------------------------------------------------------------------

def lngConfig : LOPAScenario := {
  scenarioId := 104
  name := "LNG Tank Overpressure - Cryogenic Spill"
  description := "Boil-off gas overpressure leading to LNG spill"
  initiatingEvent := IECategory.processUpset
  ieFrequency := { value := 0.01, lower := 0.005, upper := 0.02, credible := true }
  consequenceType := 0
  consequenceSev := Severity.catastrophic
  consequenceDesc := "LNG spill, vapor cloud explosion"
  tolerableFreq := 1.0e-6
  ipls := [
    mkIPL IPLType.bpcsControlLoop 0.1,
    mkIPL IPLType.pressureRelief 0.01,
    mkIPL IPLType.gasDetection 0.1,
    mkIPL IPLType.firewater 0.01
  ]
  conditionalMods := [ mkCM 0.3 "High congestion ignition" ]
  enablingConditions := []
}

#eval "=== LNG Storage ==="
#eval s!"MEL: {computeMEL lngConfig}"
#eval s!"RRF: {computeRRF lngConfig}"
#eval s!"Required SIL: {repr (determineSIL lngConfig)}"
#eval s!"SIF Needed: {scenarioRequiresSIF lngConfig}"

theorem lng_no_sif : scenarioRequiresSIF lngConfig = false := by
  native_decide

--------------------------------------------------------------------------------
-- Application 5: Distillation Column
-- IE=2.0/yr, BPCS=0.1, Alarm=0.1, Relief=0.01, Flare=0.01, CM ignite=0.3, person=0.5
-- MEL=2.0*0.1*0.1*0.01*0.01*0.3*0.5=3e-8, RRF=0.003 → SIL=none
--------------------------------------------------------------------------------

def distillationConfig : LOPAScenario := {
  scenarioId := 105
  name := "Distillation Column Overpressure"
  description := "Steam reboiler control failure causes column overpressure"
  initiatingEvent := IECategory.controlLoopFailure
  ieFrequency := { value := 2.0, lower := 1.0, upper := 4.0, credible := true }
  consequenceType := 0
  consequenceSev := Severity.major
  consequenceDesc := "Column rupture, flammable vapor release"
  tolerableFreq := 1.0e-5
  ipls := [
    mkIPL IPLType.bpcsControlLoop 0.1,
    mkIPL IPLType.operatorAlarm 0.1,
    mkIPL IPLType.pressureRelief 0.01,
    mkIPL IPLType.flareScrubber 0.01
  ]
  conditionalMods := [ mkCM 0.3 "Ignition sources", mkCM 0.5 "Personnel present" ]
  enablingConditions := []
}

#eval "=== Distillation Column ==="
#eval s!"MEL: {computeMEL distillationConfig}"
#eval s!"RRF: {computeRRF distillationConfig}"
#eval s!"Required SIL: {repr (determineSIL distillationConfig)}"

--------------------------------------------------------------------------------
-- Multi-Unit LOPA Study
--------------------------------------------------------------------------------

def multiUnitStudy : LOPAStudy := {
  studyId := 200
  facilityName := "Petrochemical Complex"
  processUnit := "Multiple Process Units"
  revisionDate := "2024-06-15"
  scenarios := [ reactorConfig, tankConfig, bmsConfig, bmsWithSIS 0.01, lngConfig, distillationConfig ]
  globalTolerableFreq := 1.0e-5
}

#eval "=== Multi-Unit LOPA Study ==="
#eval s!"Total scenarios: {multiUnitStudy.scenarios.length}"
#eval s!"Requiring SIF: {countScenariosRequiringSIF multiUnitStudy}"
#eval s!"Max SIL: {repr (studyMaxSIL multiUnitStudy)}"
#eval s!"Catastrophic count: {countBySeverity multiUnitStudy Severity.catastrophic}"
#eval s!"Major count: {countBySeverity multiUnitStudy Severity.major}"

theorem multi_sif_count : countScenariosRequiringSIF multiUnitStudy = 3 := by
  native_decide

theorem multi_max_sil : studyMaxSIL multiUnitStudy = SIL.sil2 := by
  native_decide

--------------------------------------------------------------------------------
-- ALARP Demonstration
--------------------------------------------------------------------------------

def reactorALARP : ALARPEvaluation := {
  implementationCost := 250000.0
  annualMaintenance := 10000.0
  assetLifetime := 20.0
  melBefore := 1.0e-3
  melAfter := 1.0e-5
  consequenceCost := 50000000.0
  disproportionFactor := 3.0
}

#eval "=== ALARP for Reactor SIS ==="
#eval s!"Total cost: {reactorALARP.implementationCost + reactorALARP.annualMaintenance * reactorALARP.assetLifetime}"
#eval s!"Benefit: {(reactorALARP.melBefore - reactorALARP.melAfter) * reactorALARP.consequenceCost * reactorALARP.assetLifetime}"
#eval s!"ALARP justified: {alarpIsJustified reactorALARP}"

--------------------------------------------------------------------------------
-- IE Frequency Sensitivity Analysis
--------------------------------------------------------------------------------

def silAtFreq (base : LOPAScenario) (factor : Float) : SIL :=
  determineSIL { base with ieFrequency := { base.ieFrequency with value := base.ieFrequency.value * factor } }

#eval "=== IE Frequency Sensitivity (BMS) ==="
#eval s!"0.5x IE → SIL={repr (silAtFreq bmsConfig 0.5)}"
#eval s!"1.0x IE → SIL={repr (silAtFreq bmsConfig 1.0)}"
#eval s!"2.0x IE → SIL={repr (silAtFreq bmsConfig 2.0)}"
#eval s!"5.0x IE → SIL={repr (silAtFreq bmsConfig 5.0)}"

theorem sensitivity_5x : silAtFreq bmsConfig 5.0 = SIL.sil3 := by
  native_decide

theorem sensitivity_half : silAtFreq bmsConfig 0.5 = SIL.sil2 := by
  native_decide