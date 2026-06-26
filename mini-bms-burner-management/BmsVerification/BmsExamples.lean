
/-
  BmsExamples.lean — L6: Canonical Examples with #eval Verification

  Complete, runnable examples demonstrating every major BMS computation.
  Each example includes a #eval statement that can be executed in Lean 4
  to verify the computed result.

  Knowledge Level: L6 (Canonical Examples)
-/

/-! # Example 1: Complete Cold-Start Sequence -/

/-- Simulate the full BMS startup sequence from OFF to RUN.
    Returns the trace of states visited. -/
def simulateColdStart (cfg : BmsHardwareConfig) : List BmsState :=
  let initCtx : BmsContext := {
    state := BmsState.off
    phase := BmsPhase.shutdown
    permissives := { fuelPressureOK := true, airFlowOK := true,
      purgeComplete := true, waterLevelOK := true, flameDetectorOK := true,
      eStopNotActive := true, valvePositionConfirmed := true, powerSupplyOK := true }
    hardware := cfg
    burners := []
    emergencyStopActive := false
    lowWaterCutoff := false
    flameFailureTrip := false
    purgeTimerRemaining := cfg.purgeTimerSetting
    postpurgeTimerRemaining := cfg.postpurgeTimerSetting
    tfiTimerRemaining := cfg.tfiTimeout
    lockoutActive := false
  }
  -- Simulate transitions until RUN or lockout
  let ctx1 := { initCtx with }
  let t1 := bmsTransition ctx1
  match t1 with
  | none => [ctx1.state]
  | some s1 =>
      let ctx2 := { ctx1 with state := s1, purgeTimerRemaining := 0 }
      let t2 := bmsTransition ctx2
      match t2 with
      | none => [ctx1.state, s1]
      | some s2 =>
          let ctx3 := { ctx2 with state := s2 }
          let t3 := bmsTransition ctx3
          match t3 with
          | none => [ctx1.state, s1, s2]
          | some s3 =>
              let ctx4 := { ctx3 with state := s3, tfiTimerRemaining := 0,
                flameFailureTrip := false }
              let t4 := bmsTransition ctx4
              match t4 with
              | none => [ctx1.state, s1, s2, s3]
              | some s4 =>
                  let ctx5 := { ctx4 with state := s4 }
                  let t5 := bmsTransition ctx5
                  match t5 with
                  | none => [ctx1.state, s1, s2, s3, s4]
                  | some s5 => [ctx1.state, s1, s2, s3, s4, s5]

#eval simulateColdStart { numBurners := 1, numFlameScanners := 1,
  numPressureTransmitters := 1, numAirFlowTransmitters := 1,
  plcScanTime := 100, safetyPlcScanTime := 50,
  valveStrokeTimeMain := 5000, valveStrokeTimePilot := 2000,
  purgeTimerSetting := 60, postpurgeTimerSetting := 30, tfiTimeout := 10 }

/-! # Example 2: SIL Determination for Flame Safeguard SIF -/

/-- Compute SIL for a typical flame safeguard SIF.
    Parameters from a real gas-fired boiler installation. -/
def exampleFlameSafeguardSil : SilVerificationResult :=
  let rp : ReliabilityParams := {
    lambdaS := 500    -- 500 FIT safe failures
    lambdaDD := 300   -- 300 FIT dangerous detected
    lambdaDU := 100   -- 100 FIT dangerous undetected
    beta := 5         -- 5% common cause
    betaD := 3        -- 3% CCF detectable
    mtTr := 8         -- 8 hours MTTR
  }
  let arch := VotingArch.oneoo2
  let archType := ArchType.typeA
  let ti := 8760  -- 1 year proof test interval
  verifySil SilLevel.sil3 rp arch archType ti

#eval exampleFlameSafeguardSil

/-! # Example 3: PFDavg Calculation for All Architectures -/

/-- Compute PFDavg for all standard architectures with same parameters. -/
def compareAllArchitecturesPfdavg (lambdaDU beta ti : Nat) : List (VotingArch × Nat) :=
  [ (VotingArch.oneoo1, pfdavgOneoo1 lambdaDU ti),
    (VotingArch.oneoo2, pfdavgOneoo2 lambdaDU beta ti),
    (VotingArch.twooo2, pfdavgTwooo2 lambdaDU ti),
    (VotingArch.twooo3, pfdavgTwooo3 lambdaDU beta ti),
    (VotingArch.oneoo3, pfdavgOneoo3 lambdaDU beta ti),
    (VotingArch.twooo4, pfdavgTwooo4 lambdaDU beta ti) ]

#eval compareAllArchitecturesPfdavg 100 5 8760

/-! # Example 4: SFF Calculation -/

/-- Compute Safe Failure Fraction for typical field devices. -/
def exampleSffCalculation : Nat × SffBand :=
  let rp : ReliabilityParams := {
    lambdaS := 600
    lambdaDD := 200
    lambdaDU := 200
    beta := 5
    betaD := 3
    mtTr := 8
  }
  let sff := sffPercent rp
  (sff, classifySff sff)

#eval exampleSffCalculation

/-! # Example 5: Proof Test Effectiveness -/

/-- Show how proof test coverage affects effective DU rate. -/
def exampleProofTestEffectiveness : List (Nat × Nat) :=
  let lambdaDU := 100  -- 100 FIT
  [ (50, proofTestEffectiveness lambdaDU 50),
    (80, proofTestEffectiveness lambdaDU 80),
    (95, proofTestEffectiveness lambdaDU 95),
    (99, proofTestEffectiveness lambdaDU 99),
    (100, proofTestEffectiveness lambdaDU 100) ]

#eval exampleProofTestEffectiveness

/-! # Example 6: Voting Logic Verification -/

/-- Verify voting logic for 2oo3 with all possible input combinations. -/
def allVotingCombinations (m : Nat) : List (Bool × Bool × Bool × Bool) :=
  [ (false, false, false, votingResult false false false m),
    (false, false, true,  votingResult false false true m),
    (false, true,  false, votingResult false true false m),
    (false, true,  true,  votingResult false true true m),
    (true,  false, false, votingResult true false false m),
    (true,  false, true,  votingResult true false true m),
    (true,  true,  false, votingResult true true false m),
    (true,  true,  true,  votingResult true true true m) ]

#eval allVotingCombinations 2  -- 2oo3

/-! # Example 7: CUSUM Change Detection Simulation -/

/-- Simulate CUSUM detecting a step change in flame signal. -/
def simulateCusumDetection : List (Nat × CusumState × Bool) :=
  let init : CusumState := { sHigh := 0, sLow := 0, threshold := 50,
    mean := 100, k := 5 }
  let samples : List Nat := [100, 102, 98, 101, 99, 100, 110, 115, 120, 125, 130, 135]
  -- Fold over samples, accumulating CUSUM state and alarm flags
  let rec step (st : CusumState) (samples : List Nat) : List (Nat × CusumState × Bool) :=
    match samples with
    | [] => []
    | x :: xs =>
        let (st', alarm) := cusumUpdate st x
        (x, st', alarm) :: step st' xs
  step init samples

#eval simulateCusumDetection

/-! # Example 8: Bayesian Fault Probability -/

/-- Update fault probability as diagnostic evidence accumulates. -/
def simulateBayesianDiagnosis : List (Nat × Nat) :=
  let prior := 5  -- 5% prior fault probability
  let likelihood := 80  -- 80% likelihood of evidence given fault
  let evidenceRates := [50, 40, 30, 20, 10]  -- decreasing evidence rates
  evidenceRates.map (fun er => (er, bayesianUpdate prior likelihood er))

#eval simulateBayesianDiagnosis

/-! # Example 9: Markov Steady-State Reliability -/

/-- Compute steady-state failure probability for various repair rates. -/
def simulateMarkovReliability (lambda : Nat) : List (Nat × Nat) :=
  let repairRates := [0, 10, 50, 100, 500, 1000]
  repairRates.map (fun mu => (mu, markovSteadyState lambda mu))

#eval simulateMarkovReliability 100

/-! # Example 10: HFT Architectural Constraint Check -/

/-- Verify architectural constraints for different SIL/SFF combinations. -/
def exampleArchConstraintCheck : List (SilLevel × SffBand × Option Nat × Option Nat) :=
  [ (SilLevel.sil1, SffBand.ge99, minHftTypeA SilLevel.sil1 SffBand.ge99,
      minHftTypeB SilLevel.sil1 SffBand.ge99),
    (SilLevel.sil2, SffBand.ge90lt99, minHftTypeA SilLevel.sil2 SffBand.ge90lt99,
      minHftTypeB SilLevel.sil2 SffBand.ge90lt99),
    (SilLevel.sil3, SffBand.ge99, minHftTypeA SilLevel.sil3 SffBand.ge99,
      minHftTypeB SilLevel.sil3 SffBand.ge99),
    (SilLevel.sil4, SffBand.ge99, minHftTypeA SilLevel.sil4 SffBand.ge99,
      minHftTypeB SilLevel.sil4 SffBand.ge99),
    (SilLevel.sil4, SffBand.lt60, minHftTypeA SilLevel.sil4 SffBand.lt60,
      minHftTypeB SilLevel.sil4 SffBand.lt60) ]

#eval exampleArchConstraintCheck

/-! # Example 11: Complete SIL Verification Pipeline -/

/-- End-to-end SIL verification for a BMS flame safeguard SIF. -/
def exampleFullSilVerification : SilVerificationResult :=
  let rp : ReliabilityParams := {
    lambdaS := 400
    lambdaDD := 350
    lambdaDU := 250
    beta := 5
    betaD := 3
    mtTr := 8
  }
  silVerificationPipeline rp VotingArch.oneoo2 ArchType.typeA 8760

#eval exampleFullSilVerification

/-! # Example 12: Shutdown Severity Comparison -/

/-- Compare all shutdown types by severity. -/
def compareShutdownSeverities : List (ShutdownType × Nat) :=
  [ (ShutdownType.normalStop, shutdownTypeSeverity ShutdownType.normalStop),
    (ShutdownType.manualTrip, shutdownTypeSeverity ShutdownType.manualTrip),
    (ShutdownType.automaticTrip, shutdownTypeSeverity ShutdownType.automaticTrip),
    (ShutdownType.emergencyShutdown, shutdownTypeSeverity ShutdownType.emergencyShutdown) ]

#eval compareShutdownSeverities

/-! # Example 13: Flame Signal Classification -/

/-- Classify flame signals at various amplitudes. -/
def exampleFlameClassification : List (Nat × FlameStatus) :=
  let threshold := 1000
  let signals := [100, 250, 400, 600, 900, 1200]
  signals.map (fun amp =>
    (amp, flameSignalToStatus { amplitude := amp, flickerFrequency := 50,
      flickerEnergy := 200, noiseFloor := 10 } threshold))

#eval exampleFlameClassification

/-! # Example 14: Permissive Logic Verification -/

/-- Test all permissive combinations that allow startup. -/
def exampleAllPermissives : List (Bool × Bool) :=
  let perm : PermissiveStatus := { fuelPressureOK := true, airFlowOK := true,
    purgeComplete := true, waterLevelOK := true, flameDetectorOK := true,
    eStopNotActive := true, valvePositionConfirmed := true, powerSupplyOK := true }
  [ (allPermissivesSatisfied perm, true),
    (allPermissivesSatisfied { perm with fuelPressureOK := false }, false) ]

#eval exampleAllPermissives

/-! # Example 15: Fuel Pressure Range Check -/

/-- Verify fuel pressure permissive for natural gas. -/
def exampleFuelPressureCheck : List (Nat × Bool) :=
  let fp : FuelProperties := { fuelType := FuelType.naturalGas,
    lowerHeatingValue := 35000, wobbeIndex := 4800,
    stoichiometricAirFuel := 950, minPressure := 150, maxPressure := 350 }
  [100, 150, 250, 350, 400].map (fun p => (p, pressureInRange fp p))

#eval exampleFuelPressureCheck

/-! # Example 16: RRF and SIL Mapping -/

/-- Show the Risk Reduction Factor for each SIL level. -/
def exampleRrfMapping : List (SilLevel × Nat) :=
  [ (SilLevel.none, rrfFromSil SilLevel.none),
    (SilLevel.sil1, rrfFromSil SilLevel.sil1),
    (SilLevel.sil2, rrfFromSil SilLevel.sil2),
    (SilLevel.sil3, rrfFromSil SilLevel.sil3),
    (SilLevel.sil4, rrfFromSil SilLevel.sil4) ]

#eval exampleRrfMapping

/-! # Example 17: Hot Restart Decision -/

/-- Determine whether hot restart is allowed for various conditions. -/
def exampleHotRestartDecisions : List (Nat × Nat × Bool) :=
  let scenarios := [(800, 2), (750, 2), (800, 6), (700, 3), (761, 4)]
  scenarios.map (fun (temp, time) => (temp, time, canHotRestart temp time))

#eval exampleHotRestartDecisions

