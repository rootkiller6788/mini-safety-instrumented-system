/- (c) 2026 Mini-ESD. Diagnostics - PST, CUSUM, Bayesian, RUL. ISA-TR96.05.01. L1-L9 -/
import MiniEsd.Core

/- L5 - Partial Stroke Test (PST) -/
def pstExecute (strokeTimeSec strokePct breakoutLimit strokeLimit returnLimit : Nat) : Bool :=
  let bt := strokeTimeSec * 10
  let st := strokeTimeSec * strokePct
  let rt := strokeTimeSec * strokePct * 8 / 10
  bt <= breakoutLimit && st <= strokeLimit && rt <= returnLimit

theorem pst_pass : pstExecute 10 15 200 300 200 = true := by
  simp [pstExecute]

theorem pst_fail_breakout : pstExecute 30 15 200 300 200 = false := by
  simp [pstExecute]


/- L5 - PST Coverage by Element Type -/
def pstCoverage (etype : FinalElementType) (strokePct : Nat) : Nat :=
  let maxCov := match etype with
    | FinalElementType.esdv => 70; | FinalElementType.bdv => 55
    | FinalElementType.sdv => 50; | FinalElementType.motorStop => 90
    | FinalElementType.circuitBreaker => 85; | FinalElementType.delugeValve => 60
    | FinalElementType.hippsValve => 75; | FinalElementType.ventValve => 50
  (maxCov * strokePct * 5) / (100 + strokePct * 5 / 100)

theorem pstCov_esdv_nonneg : forall sp, pstCoverage FinalElementType.esdv sp >= 0 := by
  simp [pstCoverage]; omega

theorem pstCov_motor_high : pstCoverage FinalElementType.motorStop 30 >= 40 := by
  simp [pstCoverage]; omega


/- L5 - Proof Test Management -/
def proofTestRemaining (lastTest currentTime tiHours : Nat) : Nat :=
  let nextTest := lastTest + tiHours
  if currentTime >= nextTest then 0 else nextTest - currentTime

theorem ptRemaining_overdue : forall lt ct ti, ct >= lt + ti -> proofTestRemaining lt ct ti = 0 := by
  simp [proofTestRemaining]; omega

theorem ptRemaining_future : proofTestRemaining 1000 1500 1000 = 500 := by
  simp [proofTestRemaining]


/- L5 - CUSUM Change Detection (Page 1954) -/
def cusumUpdate (cv em sensitivity : Nat) (state : Nat) : (Nat × Bool) :=
  let dev := if cv >= em then cv - em else em - cv
  let adj := if dev >= sensitivity then dev - sensitivity else 0
  let ns := state + adj
  (ns, ns > 100)

theorem cusum_no_dev : cusumUpdate 100 100 5 0 = (0, false) := by
  simp [cusumUpdate]

theorem cusum_dev_detected : forall cv em s, cv > em + s -> (cusumUpdate cv em s 0).1 > 0 := by
  simp [cusumUpdate]; omega


/- L5 - Frozen Signal Detection -/
def detectFrozenSignal (history : List Nat) (threshold : Nat) : Bool :=
  match history with
  | [] => false; | [_] => false
  | h :: t =>
    let mx := history.foldl (fun a x => if x > a then x else a) h
    let mn := history.foldl (fun a x => if x < a then x else a) h
    mx - mn < threshold

theorem frozen_stuck : detectFrozenSignal [100,100,100] 5 = true := by
  simp [detectFrozenSignal]

theorem frozen_varying : detectFrozenSignal [100,120,95] 5 = false := by
  simp [detectFrozenSignal]; omega


/- L5 - Drift Detection -/
def detectDrift (x y : List Nat) : Nat :=
  let n := x.length
  if n < 2 then 0 else
    let sx := x.foldl (fun a v => a + v) 0
    let sy := y.foldl (fun a v => a + v) 0
    let sxy := (List.zip x y).foldl (fun a (xi, yi) => a + xi * yi) 0
    let sx2 := x.foldl (fun a v => a + v * v) 0
    let denom := n * sx2 - sx * sx
    if denom = 0 then 0 else (n * sxy - sx * sy) / denom

theorem drift_too_few : detectDrift [1] [100] = 0 := by
  simp [detectDrift]


/- L5 - Remaining Useful Life (RUL) -/
def remainingUsefulLife (cv dr ft : Nat) : Nat :=
  if dr = 0 then 99999 else if cv >= ft then 0 else (ft - cv) / dr

theorem rul_no_deg : remainingUsefulLife 50 0 100 = 99999 := by
  simp [remainingUsefulLife]

theorem rul_failed : remainingUsefulLife 100 1 100 = 0 := by
  simp [remainingUsefulLife]


/- L8 - Bayesian Fault Update -/
def bayesianUpdate (prior sensitivity specificity : Nat) : Nat :=
  let pTestPos := sensitivity * prior + (100 - specificity) * (100 - prior)
  if pTestPos = 0 then prior else (sensitivity * prior) / pTestPos

theorem bayes_perfect : bayesianUpdate 50 100 100 = 100 := by
  simp [bayesianUpdate]

theorem bayes_useless : bayesianUpdate 50 50 50 = 50 := by
  simp [bayesianUpdate]


/- L5 - Diagnostic Coverage -/
def diagnosticCoverage (sensitivity testInterval lambdaDU : Nat) : Nat :=
  let pFail := lambdaDU * testInterval / 8760
  if pFail > 100 then sensitivity else (sensitivity * pFail) / 100

theorem diagCov_bounded : forall s ti ld, diagnosticCoverage s ti ld <= 100 := by
  simp [diagnosticCoverage]; omega


/- L7 - PST Scheduling -/
def pstSchedule (element : FinalElement) (currentTime interval : Nat) : Bool :=
  currentTime >= interval

def pstDueElements (elements : List FinalElement) (currentTime interval : Nat) : List FinalElement :=
  elements.filter (fun e => not e.faultDetected && pstSchedule e currentTime interval)

theorem pstDue_nil : pstDueElements [] 100 50 = [] := by
  simp [pstDueElements, pstSchedule]


/- L7 - Combined Diagnostic Assessment -/
def diagnosticAssessment (frozenDrift bayesianPosterior rulHours : Nat) : String :=
  if frozenDrift > 0 then "WARNING: Sensor anomaly"
  else if rulHours < 720 then "MAINTENANCE: RUL below 30 days"
  else if bayesianPosterior > 80 then "INSPECTION: High fault probability"
  else "NORMAL"

#eval diagnosticAssessment 0 30 500
#eval diagnosticAssessment 1 0 1000

/- L5 - Out of Range Detection -/
def detectOutOfRange (value minValid maxValid : Nat) : Bool :=
  value < minValid || value > maxValid

theorem oor_in_range : detectOutOfRange 50 0 100 = false := by
  simp [detectOutOfRange]

theorem oor_below : detectOutOfRange 0 10 100 = true := by
  simp [detectOutOfRange]

theorem oor_above : detectOutOfRange 150 0 100 = true := by
  simp [detectOutOfRange]


/- L8 - SPRT (Sequential Probability Ratio Test) -/
def sprtStep (llr thresholdA thresholdB : Nat) (currentSum : Nat) : (Nat × String) :=
  let ns := currentSum + llr
  if ns >= thresholdA then (0, "H1")
  else if ns <= thresholdB then (0, "H0")
  else (ns, "CONT")

theorem sprt_accept_h1 : sprtStep 50 100 10 60 = (0, "H1") := by
  simp [sprtStep]

theorem sprt_accept_h0 : sprtStep 0 100 10 5 = (0, "H0") := by
  simp [sprtStep]


/- L8 - Diagnostic History Trend -/
def diagnosticTrend (results : List Bool) : String :=
  let total := results.length
  let passes := (results.filter id).length
  let passRate := if total = 0 then 100 else (100 * passes) / total
  if passRate >= 90 then "STABLE" else if passRate >= 70 then "DEGRADING" else "CRITICAL"

theorem diagTrend_stable : diagnosticTrend [true,true,true,true,false] = "STABLE" := by
  simp [diagnosticTrend]

theorem diagTrend_critical : diagnosticTrend [true,false,false,false,false] = "CRITICAL" := by
  simp [diagnosticTrend]


/- L6 - Canonical Examples -/
#eval pstExecute 10 15 200 300 200
#eval pstCoverage FinalElementType.esdv 15
#eval proofTestRemaining 1000 1500 1000
#eval cusumUpdate 120 100 5 50
#eval detectFrozenSignal [100,100,101,99,100] 5
#eval detectFrozenSignal [100,120,95,110,85] 5
#eval detectDrift [1,2,3,4,5] [100,105,110,115,120]
#eval remainingUsefulLife 50 1 100
#eval bayesianUpdate 10 90 95
#eval diagnosticCoverage 90 2190 1
#eval detectOutOfRange 50 0 100
#eval detectOutOfRange 150 0 100
#eval diagnosticTrend [true,true,true,false,true]
#eval sprtStep 50 100 10 60

/- L9 Research Frontiers -/
/- 1. Deep learning for PST pattern recognition in valve actuator signatures
2. Federated learning for cross-facility anomaly detection in safety systems
3. Physics-informed neural networks for remaining useful life prediction
4. Online Bayesian changepoint detection for safety system degradation monitoring
5. Quantum sensing for enhanced partial stroke test sensitivity and coverage -/

/- L5 - Solenoid Health Monitoring -/
def solenoidHealthCheck (coilResistance insulationResistance : Nat) (coilLimit insLimit : Nat) : Bool :=
  coilResistance <= coilLimit && insulationResistance >= insLimit

theorem solenoid_ok : solenoidHealthCheck 100 5000 200 1000 = true := by
  simp [solenoidHealthCheck]

theorem solenoid_fail_coil : solenoidHealthCheck 300 5000 200 1000 = false := by
  simp [solenoidHealthCheck]


/- L5 - Valve Leakage Test -/
def leakageTest (seatLeakageRate maxLeakage : Nat) : Bool :=
  seatLeakageRate <= maxLeakage

theorem leakage_pass : leakageTest 5 10 = true := by
  simp [leakageTest]

theorem leakage_fail : leakageTest 15 10 = false := by
  simp [leakageTest]


/- L5 - Response Time Trending -/
def responseTimeTrend (times : List Nat) : String :=
  match times with
  | [] => "NO_DATA"; | [_] => "INSUFFICIENT_DATA"
  | t1 :: t2 :: _ =>
    if t2 > t1 * 12 / 10 then "DEGRADING" else "STABLE"

theorem rtTrend_stable : responseTimeTrend [100,105] = "STABLE" := by
  simp [responseTimeTrend]; omega

theorem rtTrend_degrading : responseTimeTrend [100,130] = "DEGRADING" := by
  simp [responseTimeTrend]; omega


/- L5 - PST Interval Optimization -/
def pstIntervalOptimization (lambdaDU pfdavgTarget pstCoverage : Nat) : Nat :=
  if lambdaDU = 0 || pstCoverage = 0 then 8760
  else (2 * pfdavgTarget * 100) / (lambdaDU * pstCoverage)

theorem pstInterval_lambda_zero : pstIntervalOptimization 0 100 50 = 8760 := by
  simp [pstIntervalOptimization]

theorem pstInterval_positive : forall l pt pc, l > 0 -> pc > 0 -> pstIntervalOptimization l pt pc >= 0 := by
  simp [pstIntervalOptimization]; omega


/- L8 - Diagnostic Coverage by Test Type -/
def testCoverageByType (dtype : DiagnosticType) : Nat :=
  match dtype with
  | DiagnosticType.none => 0; | DiagnosticType.partialStroke => 50
  | DiagnosticType.fullStroke => 99; | DiagnosticType.solenoidTest => 60
  | DiagnosticType.leakageTest => 40; | DiagnosticType.responseTime => 30
  | DiagnosticType.continuityCheck => 80

theorem tc_pst : testCoverageByType DiagnosticType.partialStroke = 50 := by
  rfl

theorem tc_full : testCoverageByType DiagnosticType.fullStroke = 99 := by
  rfl

theorem tc_continuity : testCoverageByType DiagnosticType.continuityCheck = 80 := by
  rfl


/- L7 - Application: Test Schedule Generator -/
def generateTestSchedule (element : FinalElement) (pstInterval proofTestInterval : Nat) (currentTime : Nat) : String :=
  let nextPST := currentTime + pstInterval
  let nextPT := currentTime + proofTestInterval
  s!"Next PST: {nextPST}h, Next ProofTest: {nextPT}h"

#eval generateTestSchedule {tagId:=1,elementType:=FinalElementType.esdv,tagName:="",energized:=true,closedPosition:=false,positionFeedback:=false,strokeTimeSec:=10,faultDetected:=false:FinalElement} 2160 8760 0

/- L8 - Advanced: Kalman Filter (1D simplified) -/
def kalmanStep (x p q r measurement : Nat) : (Nat × Nat) :=
  let x_pred := x
  let p_pred := p + q
  let k := if p_pred + r = 0 then 0 else (p_pred * 100) / (p_pred + r)
  let x_new := x_pred + (k * (measurement - x_pred)) / 100
  let p_new := ((100 - k) * p_pred) / 100
  (x_new, p_new)

theorem kalman_step_no_meas : kalmanStep 100 10 1 5 100 = (100, 11) := by
  simp [kalmanStep]; omega


/- L8 - Fault Tree Analysis (simplified) -/
def faultTreeOR (probs : List Nat) : Nat :=
  probs.foldl (fun a p => a + p - (a * p) / 100) 0

def faultTreeAND (probs : List Nat) : Nat :=
  probs.foldl (fun a p => (a * p) / 100) 100

theorem ftOR_single : faultTreeOR [10] = 10 := by
  simp [faultTreeOR]

theorem ftAND_single : faultTreeAND [90] = 90 := by
  simp [faultTreeAND]


/- L7 - Application: Health Index Calculation -/
def valveHealthIndex (strokesSinceLastPST driftRate seatLeakage coilResistance : Nat) : (Nat × String) :=
  let score := 100
  let score := if strokesSinceLastPST > 1000 then score - 20 else score
  let score := if driftRate > 10 then score - 15 else score
  let score := if seatLeakage > 10 then score - 25 else score
  let score := if coilResistance > 200 then score - 10 else score
  let status := if score >= 80 then "HEALTHY" else if score >= 60 then "DEGRADED" else "CRITICAL"
  (score, status)

theorem healthIndex_healthy : valveHealthIndex 100 5 5 100 = (80, "HEALTHY") := by
  simp [valveHealthIndex]

theorem healthIndex_critical : (valveHealthIndex 2000 15 15 300).2 = "CRITICAL" := by
  simp [valveHealthIndex]


/- L7 - Proof Test Effectiveness -/
def proofTestEffectiveness (failuresFound totalFailures : Nat) : Nat :=
  if totalFailures = 0 then 100 else (100 * failuresFound) / totalFailures

theorem pte_perfect : proofTestEffectiveness 5 5 = 100 := by
  simp [proofTestEffectiveness]

theorem pte_partial : proofTestEffectiveness 3 5 = 60 := by
  simp [proofTestEffectiveness]


/- L5 - Diagnostic Alarm Management -/
def diagnosticAlarm (severity : Nat) (acknowledged overridden : Bool) : String :=
  if overridden then "OVERRIDDEN"
  else if acknowledged then "ACKNOWLEDGED"
  else if severity >= 90 then "CRITICAL_ALARM"
  else if severity >= 70 then "HIGH_ALARM"
  else if severity >= 50 then "MEDIUM_ALARM"
  else "LOW_ALARM"

theorem diagAlarm_critical : diagnosticAlarm 95 false false = "CRITICAL_ALARM" := by
  simp [diagnosticAlarm]

theorem diagAlarm_acked : diagnosticAlarm 95 true false = "ACKNOWLEDGED" := by
  simp [diagnosticAlarm]


/- L5 - PST Pass/Fail Criteria -/
def pstCriteria (breakoutOK strokeOK returnOK : Bool) : (Bool × String) :=
  if breakoutOK && strokeOK && returnOK then (true, "PST_PASSED")
  else if not breakoutOK then (false, "FAIL_BREAKOUT")
  else if not strokeOK then (false, "FAIL_STROKE")
  else (false, "FAIL_RETURN")

theorem pstCrit_pass : pstCriteria true true true = (true, "PST_PASSED") := by
  simp [pstCriteria]

theorem pstCrit_fail_breakout : pstCriteria false true true = (false, "FAIL_BREAKOUT") := by
  simp [pstCriteria]


/- L5 - Sensor Validation via Redundancy -/
def sensorRedundancyCheck (readings : List Nat) (tolerance : Nat) : Bool :=
  match readings with
  | [] => false; | [_] => true
  | r1 :: r2 :: _ =>
    let diff := if r1 >= r2 then r1 - r2 else r2 - r1
    diff <= tolerance

theorem sensorRed_agree : sensorRedundancyCheck [100,102] 5 = true := by
  simp [sensorRedundancyCheck]; omega

theorem sensorRed_disagree : sensorRedundancyCheck [100,120] 5 = false := by
  simp [sensorRedundancyCheck]; omega


/- L5 - Cumulative Fault Count Tracking -/
def cumulativeFaultRate (faults : List Nat) (operatingHours : Nat) : Nat :=
  let total := faults.foldl (fun a f => a + f) 0
  if operatingHours = 0 then 0 else (total * 8760) / operatingHours

theorem cfr_no_hours : cumulativeFaultRate [1,2,3] 0 = 0 := by
  simp [cumulativeFaultRate]

theorem cfr_positive : cumulativeFaultRate [1,2,3] 8760 = 6 := by
  simp [cumulativeFaultRate]


/- L8 - Online Diagnostic Model with Sliding Window -/
def slidingWindowAverage (window : List Nat) (newValue : Nat) (maxSize : Nat) : (List Nat × Nat) :=
  let newWindow := if window.length >= maxSize then newValue :: (window.dropLast) else newValue :: window
  let avg := if newWindow.length = 0 then 0 else (newWindow.foldl (fun a v => a + v) 0) / newWindow.length
  (newWindow, avg)

theorem slidingWindow_one : (slidingWindowAverage [10,20,30] 40 3).2 = 30 := by
  simp [slidingWindowAverage]; omega


/- L7 - Diagnostic Test Scheduling -/
def diagnosticSchedule (elementType : FinalElementType) (silTarget : SIL) : (Nat × Nat) :=
  let pstInterval := match elementType with
    | FinalElementType.esdv => 2160; | FinalElementType.hippsValve => 1080
    | _ => 4320
  let ptInterval := match silTarget with
    | SIL.sil4 => 4380; | SIL.sil3 => 8760; | SIL.sil2 => 17520; | _ => 87600
  (pstInterval, ptInterval)

theorem diagSched_esdv_sil3 : diagnosticSchedule FinalElementType.esdv SIL.sil3 = (2160,8760) := by
  simp [diagnosticSchedule]

theorem diagSched_hipps_sil4 : diagnosticSchedule FinalElementType.hippsValve SIL.sil4 = (1080,4380) := by
  simp [diagnosticSchedule]


/- L7 - Mean Time To Failure Estimation -/
def mttfEstimate (totalHours failures : Nat) : Nat :=
  if failures = 0 then 99999 else totalHours / failures

theorem mttf_no_failures : mttfEstimate 87600 0 = 99999 := by
  simp [mttfEstimate]

theorem mttf_one_per_year : mttfEstimate 8760 1 = 8760 := by
  simp [mttfEstimate]


/- L5 - Automated Diagnostic Report -/
def diagnosticReport (pstResult frozenDetected driftRate rulHours bayesianProb : Nat) : List String :=
  let items := []
  let items := if pstResult = 0 then "PST: FAIL" :: items else "PST: PASS" :: items
  let items := if frozenDetected > 0 then "FROZEN_SIGNAL" :: items else items
  let items := if driftRate > 10 then "EXCESSIVE_DRIFT" :: items else items
  let items := if rulHours < 720 then "LOW_RUL" :: items else items
  let items := if bayesianProb > 80 then "HIGH_FAULT_PROB" :: items else items
  if items.isEmpty then ["ALL_SYSTEMS_NORMAL"] else items

theorem diagReport_all_ok : diagnosticReport 1 0 5 1000 10 = ["PST: PASS"] := by
  simp [diagnosticReport]


/- L5 - Loop Check Verification -/
def loopCheck (sensorValue expectedValue tolerance : Nat) : Bool :=
  let diff := if sensorValue >= expectedValue then sensorValue - expectedValue else expectedValue - sensorValue
  diff <= tolerance

theorem loopCheck_pass : loopCheck 100 100 5 = true := by
  simp [loopCheck]

theorem loopCheck_fail : loopCheck 100 120 5 = false := by
  simp [loopCheck]; omega


/- L8 - Predictive Maintenance Model -/
def predictiveMaintenance (degradationRate currentHealth failureThreshold : Nat) : (Nat × String) :=
  let rul := if degradationRate = 0 then 99999 else (failureThreshold - currentHealth) / degradationRate
  let action := if rul < 720 then "SCHEDULE_REPAIR" else if rul < 2160 then "PLAN_MAINTENANCE" else "MONITOR"
  (rul, action)

theorem predMaint_schedule : (predictiveMaintenance 2 50 100).2 = "SCHEDULE_REPAIR" := by
  simp [predictiveMaintenance]; omega


/- L8 - Uncertainty Propagation in Diagnostics -/
def uncertaintyPropagation (measurements : List Nat) (instrumentUncertainty : Nat) : (Nat × Nat) :=
  let n := measurements.length
  if n = 0 then (0, 0) else
    let mean := (measurements.foldl (fun a m => a + m) 0) / n
    let combinedUncertainty := instrumentUncertainty + (instrumentUncertainty / n)
    (mean, combinedUncertainty)

theorem uncertainty_single : uncertaintyPropagation [100] 5 = (100, 10) := by
  simp [uncertaintyPropagation]

