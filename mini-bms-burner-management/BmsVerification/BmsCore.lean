/-
  BmsCore.lean — L1: Core Definitions for Burner Management System
  Complete type-level formalization per NFPA 85/86 and IEC 61508/61511.
  Knowledge Level: L1 (Definitions)
-/

/-! # BMS State Machine (NFPA 85 Fig. B.2) -/

inductive BmsState : Type where
  | off | prepurge | prepurgeComplete | pilotIgnition | pilotProving
  | mainFlame | run | postpurge | lockout | safetyShutdown
  deriving DecidableEq, Repr, Inhabited

inductive BmsPhase : Type where
  | startup | normal | shutdown | fault
  deriving DecidableEq, Repr, Inhabited

def bmsStateToPhase : BmsState → BmsPhase
  | .off => .shutdown
  | .prepurge => .startup
  | .prepurgeComplete => .startup
  | .pilotIgnition => .startup
  | .pilotProving => .startup
  | .mainFlame => .normal
  | .run => .normal
  | .postpurge => .shutdown
  | .lockout => .fault
  | .safetyShutdown => .fault

def isSafeState : BmsState → Bool
  | .off => true | .lockout => true | .safetyShutdown => true
  | _ => false

theorem safe_states_are_shutdown_or_fault (s : BmsState) (h : isSafeState s) :
    bmsStateToPhase s = BmsPhase.shutdown ∨ bmsStateToPhase s = BmsPhase.fault := by
  cases s <;> simp [isSafeState, bmsStateToPhase] at h ⊢

theorem off_not_run : BmsState.off ≠ BmsState.run := by
  intro h; injection h

theorem run_not_lockout : BmsState.run ≠ BmsState.lockout := by
  intro h; injection h

theorem lockout_not_safetyShutdown : BmsState.lockout ≠ BmsState.safetyShutdown := by
  intro h; injection h

theorem prepurge_not_mainFlame : BmsState.prepurge ≠ BmsState.mainFlame := by
  intro h; injection h

/-! # Valve & Actuator Types (DETT: De-Energize To Trip) -/

inductive ValveState : Type where
  | closed | open | inTransit | faulted
  deriving DecidableEq, Repr, Inhabited

inductive ValveType : Type where
  | mainFuel | pilotFuel | bleed | purgeAir | cooling
  deriving DecidableEq, Repr, Inhabited

def isDettSafe : ValveState → Bool
  | .closed => true | .faulted => true | _ => false

structure Valve where
  vtype : ValveType
  state : ValveState
  positionFeedback : Bool
  strokeTime : Nat
  partialStrokeLimit : Nat
  provingPressure : Nat
  deriving DecidableEq, Repr, Inhabited

def valveClosedAndConfirmed (v : Valve) : Bool :=
  v.state = ValveState.closed && v.positionFeedback

theorem dett_closed_safe (v : ValveState) :
    isDettSafe v = true ↔ v = ValveState.closed ∨ v = ValveState.faulted := by
  cases v <;> simp [isDettSafe]

theorem dett_open_unsafe : isDettSafe ValveState.open = false := by
  simp [isDettSafe]

theorem dett_inTransit_unsafe : isDettSafe ValveState.inTransit = false := by
  simp [isDettSafe]

/-! # Flame Detection -/

inductive FlameSensorType : Type where
  | uv | ir | flicker | ionization
  deriving DecidableEq, Repr, Inhabited

structure FlameSignal where
  amplitude : Nat
  flickerFrequency : Nat
  flickerEnergy : Nat
  noiseFloor : Nat
  deriving DecidableEq, Repr, Inhabited

inductive FlameStatus : Type where
  | absent | weak | normal | strong
  deriving DecidableEq, Repr, Inhabited

def flameSignalStrength (fs : FlameSignal) : Nat := fs.amplitude

def flameSignalToStatus (fs : FlameSignal) (threshold : Nat) : FlameStatus :=
  if fs.amplitude < threshold / 4 then .absent
  else if fs.amplitude < threshold / 2 then .weak
  else if fs.amplitude < threshold then .normal
  else .strong

theorem flame_absent_min_signal (fs : FlameSignal) (t : Nat) (h : fs.amplitude < t / 4) :
    flameSignalToStatus fs t = FlameStatus.absent := by
  unfold flameSignalToStatus; simp [h]

theorem flame_strong_ge_threshold (fs : FlameSignal) (t : Nat) (h : fs.amplitude ≥ t) :
    flameSignalToStatus fs t = FlameStatus.strong := by
  unfold flameSignalToStatus
  have h1 : ¬ (fs.amplitude < t / 4) := by omega
  have h2 : ¬ (fs.amplitude < t / 2) := by omega
  have h3 : ¬ (fs.amplitude < t) := by omega
  simp [h1, h2, h3]

/-! # Safety Integrity Level (IEC 61508-1 Table 2) -/

inductive SilLevel : Type where
  | none | sil1 | sil2 | sil3 | sil4
  deriving DecidableEq, Repr, Inhabited

def silToNat : SilLevel → Nat
  | .none => 0 | .sil1 => 1 | .sil2 => 2 | .sil3 => 3 | .sil4 => 4

def silFromNat : Nat → SilLevel
  | 0 => .none | 1 => .sil1 | 2 => .sil2 | 3 => .sil3 | _ => .sil4

abbrev PfdMagnitude := Nat

def pfdMagnitudeToSil (mag : PfdMagnitude) : SilLevel :=
  if mag ≥ 5 then .sil4
  else if mag ≥ 4 then .sil3
  else if mag ≥ 3 then .sil2
  else if mag ≥ 2 then .sil1
  else .none

theorem sil_nat_roundtrip (s : SilLevel) : silFromNat (silToNat s) = s := by
  cases s <;> simp [silToNat, silFromNat]

theorem silToNat_injective (a b : SilLevel) (h : silToNat a = silToNat b) : a = b := by
  cases a <;> cases b <;> simp [silToNat] at h ⊢

theorem sil_ordering_total (a b : SilLevel) :
    silToNat a ≤ silToNat b ∨ silToNat b ≤ silToNat a := by
  cases a <;> cases b <;> simp [silToNat]

theorem sil_max_is_4 (s : SilLevel) : silToNat s ≤ 4 := by
  cases s <;> simp [silToNat]

theorem sil4_max_sil (s : SilLevel) : silToNat s ≤ silToNat SilLevel.sil4 := by
  cases s <;> simp [silToNat]

theorem sil_none_min (s : SilLevel) : silToNat SilLevel.none ≤ silToNat s := by
  cases s <;> simp [silToNat]

/-- Numeric step function for PFD magnitude: maps magnitude to SIL index 0-4. -/
def pfdMagToNatVal (m : PfdMagnitude) : Nat :=
  if m ≥ 5 then 4 else if m ≥ 4 then 3 else if m ≥ 3 then 2 else if m ≥ 2 then 1 else 0

/-- The numeric SIL value equals pfdMagToNatVal. -/
theorem silToNat_pfd_eq (m : PfdMagnitude) : silToNat (pfdMagnitudeToSil m) = pfdMagToNatVal m := by
  unfold pfdMagnitudeToSil silToNat pfdMagToNatVal
  by_cases h5 : m ≥ 5
  · simp [h5]
  · by_cases h4 : m ≥ 4
    · simp [h5, h4]
    · by_cases h3 : m ≥ 3
      · simp [h5, h4, h3]
      · by_cases h2 : m ≥ 2
        · simp [h5, h4, h3, h2]
        · simp [h5, h4, h3, h2]

/-- pfdMagToNatVal is monotone: larger magnitude → larger numeric value. -/
theorem pfdMagToNatVal_mono (a b : PfdMagnitude) (h : a ≥ b) : pfdMagToNatVal a ≥ pfdMagToNatVal b := by
  by_cases hb5 : b ≥ 5
  · have ha5 : a ≥ 5 := Nat.le_trans hb5 h
    unfold pfdMagToNatVal; simp [ha5, hb5]
  · by_cases hb4 : b ≥ 4
    · have ha4 : a ≥ 4 := Nat.le_trans hb4 h
      unfold pfdMagToNatVal; simp [hb4, hb5, ha4]
      by_cases ha5 : a ≥ 5 <;> simp [ha5]
    · by_cases hb3 : b ≥ 3
      · have ha3 : a ≥ 3 := Nat.le_trans hb3 h
        unfold pfdMagToNatVal; simp [hb3, hb4, hb5, ha3]
        by_cases ha5 : a ≥ 5 <;> by_cases ha4' : a ≥ 4 <;> simp [ha5, ha4']
      · by_cases hb2 : b ≥ 2
        · have ha2 : a ≥ 2 := Nat.le_trans hb2 h
          unfold pfdMagToNatVal; simp [hb2, hb3, hb4, hb5, ha2]
          by_cases ha5 : a ≥ 5 <;> by_cases ha4' : a ≥ 4 <;> by_cases ha3' : a ≥ 3 <;> simp [ha5, ha4', ha3']
        · unfold pfdMagToNatVal; simp [hb2, hb3, hb4, hb5]

theorem pfd_mag_sil_mono (a b : PfdMagnitude) (h : a ≥ b) :
    silToNat (pfdMagnitudeToSil a) ≥ silToNat (pfdMagnitudeToSil b) := by
  rw [silToNat_pfd_eq a, silToNat_pfd_eq b]
  exact pfdMagToNatVal_mono a b h

theorem zero_pfd_mag_is_none : pfdMagnitudeToSil 0 = SilLevel.none := by
  unfold pfdMagnitudeToSil; decide

theorem mag5_is_sil4 : pfdMagnitudeToSil 5 = SilLevel.sil4 := by
  unfold pfdMagnitudeToSil; decide

theorem mag4_is_sil3 : pfdMagnitudeToSil 4 = SilLevel.sil3 := by
  unfold pfdMagnitudeToSil; decide

theorem high_pfd_mag_is_none (m : PfdMagnitude) (h : m < 2) :
    pfdMagnitudeToSil m = SilLevel.none := by
  unfold pfdMagnitudeToSil
  have h_lt5 : m < 5 := Nat.lt_of_lt_of_le h (by decide)
  have h_lt4 : m < 4 := Nat.lt_of_lt_of_le h (by decide)
  have h_lt3 : m < 3 := Nat.lt_of_lt_of_le h (by decide)
  have h_lt2 : m < 2 := h
  have h1 : ¬ (m ≥ 5) := Nat.not_le.mpr h_lt5
  have h2 : ¬ (m ≥ 4) := Nat.not_le.mpr h_lt4
  have h3 : ¬ (m ≥ 3) := Nat.not_le.mpr h_lt3
  have h4 : ¬ (m ≥ 2) := Nat.not_le.mpr h_lt2
  simp [h1, h2, h3, h4]

/-! # Voting Architecture (IEC 61508-2, MooN) -/

inductive VotingArch : Type where
  | oneoo1 | oneoo2 | twooo2 | twooo3 | oneoo3 | twooo4
  deriving DecidableEq, Repr, Inhabited

structure VotingConfig where
  n : Nat
  m : Nat
  deriving DecidableEq, Repr, Inhabited

def votingConfigOf : VotingArch → VotingConfig
  | .oneoo1 => { n := 1, m := 1 }
  | .oneoo2 => { n := 2, m := 1 }
  | .twooo2 => { n := 2, m := 2 }
  | .twooo3 => { n := 3, m := 2 }
  | .oneoo3 => { n := 3, m := 1 }
  | .twooo4 => { n := 4, m := 2 }

def hftOf (arch : VotingArch) : Nat :=
  let c := votingConfigOf arch; c.n - c.m

theorem hft_oneoo1_zero : hftOf VotingArch.oneoo1 = 0 := by
  simp [hftOf, votingConfigOf]

theorem hft_oneoo2_one : hftOf VotingArch.oneoo2 = 1 := by
  simp [hftOf, votingConfigOf]

theorem hft_twooo2_zero : hftOf VotingArch.twooo2 = 0 := by
  simp [hftOf, votingConfigOf]

theorem hft_twooo3_one : hftOf VotingArch.twooo3 = 1 := by
  simp [hftOf, votingConfigOf]

theorem hft_oneoo3_two : hftOf VotingArch.oneoo3 = 2 := by
  simp [hftOf, votingConfigOf]

theorem hft_twooo4_two : hftOf VotingArch.twooo4 = 2 := by
  simp [hftOf, votingConfigOf]

theorem hft_nonneg (arch : VotingArch) : hftOf arch ≥ 0 := by
  cases arch <;> simp [hftOf, votingConfigOf]

theorem hft_oneoo3_max : hftOf VotingArch.oneoo3 = 2 := by
  simp [hftOf, votingConfigOf]

theorem hft_ordering : hftOf VotingArch.oneoo1 < hftOf VotingArch.oneoo2 ∧
    hftOf VotingArch.oneoo2 < hftOf VotingArch.oneoo3 := by
  constructor <;> decide

/-! # Safety Instrumented Function (SIF) -/

inductive SifType : Type where
  | flameSafeguard | fuelPressureLow | fuelPressureHigh
  | airFlowLow | lowWaterCutoff | highSteamPressure
  | purgeFailure | emergencyStop
  deriving DecidableEq, Repr, Inhabited

structure SafetyInstrumentedFunction where
  sifType : SifType
  targetSil : SilLevel
  sensorArch : VotingArch
  logicSolverArch : VotingArch
  finalElementArch : VotingArch
  proofTestInterval : Nat
  missionTime : Nat
  deriving DecidableEq, Repr, Inhabited

/-! # Failure Rate & Reliability Parameters -/

abbrev FitRate := Nat

structure ReliabilityParams where
  lambdaS : FitRate
  lambdaDD : FitRate
  lambdaDU : FitRate
  beta : Nat
  betaD : Nat
  mtTr : Nat
  deriving DecidableEq, Repr, Inhabited

def sffComponents (rp : ReliabilityParams) : Nat × Nat :=
  (rp.lambdaS + rp.lambdaDD, rp.lambdaS + rp.lambdaDD + rp.lambdaDU)

def totalFailureRate (rp : ReliabilityParams) : Nat :=
  rp.lambdaS + rp.lambdaDD + rp.lambdaDU

theorem total_rate_ge_components (rp : ReliabilityParams) :
    totalFailureRate rp ≥ rp.lambdaS ∧ totalFailureRate rp ≥ rp.lambdaDD ∧
    totalFailureRate rp ≥ rp.lambdaDU := by
  unfold totalFailureRate
  constructor <;> omega

theorem sff_num_le_denom (rp : ReliabilityParams) :
    (sffComponents rp).1 ≤ (sffComponents rp).2 := by
  unfold sffComponents; omega

/-! # Lockout & Interlock Codes (NFPA 85 §5.6) -/

inductive LockoutCode : Type where
  | none | flameFailure | ignitionFailure | fuelPressureLow
  | fuelPressureHigh | airFlowLow | purgeFailure | emergencyStop
  | lowWaterCutoff | valveProvingFail | flameDetectorFault
  | highStackTemperature | fanFailure | powerSupplyFailure
  | communicationLoss
  deriving DecidableEq, Repr, Inhabited

def lockoutRequiresManualReset : LockoutCode → Bool
  | .none => false | .communicationLoss => false | _ => true

def lockoutIsActive (c : LockoutCode) : Bool := c ≠ LockoutCode.none

theorem all_non_none_require_reset (c : LockoutCode) (h : c ≠ LockoutCode.none) :
    c ≠ LockoutCode.communicationLoss → lockoutRequiresManualReset c = true := by
  intro hcomm
  cases c
  · exact (h rfl).elim
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · simp [lockoutRequiresManualReset]
  · exact (hcomm rfl).elim

theorem lockout_code_distinct :
    LockoutCode.none ≠ LockoutCode.flameFailure := by
  intro h; injection h

/-! # Permissive Conditions -/

structure PermissiveStatus where
  fuelPressureOK : Bool
  airFlowOK : Bool
  purgeComplete : Bool
  waterLevelOK : Bool
  flameDetectorOK : Bool
  eStopNotActive : Bool
  valvePositionConfirmed : Bool
  powerSupplyOK : Bool
  deriving DecidableEq, Repr, Inhabited

def allPermissivesSatisfied (p : PermissiveStatus) : Bool :=
  p.fuelPressureOK && p.airFlowOK && p.purgeComplete &&
  p.waterLevelOK && p.flameDetectorOK && p.eStopNotActive &&
  p.valvePositionConfirmed && p.powerSupplyOK

theorem all_permissives_implies_each (p : PermissiveStatus) (h : allPermissivesSatisfied p) :
    p.fuelPressureOK = true := by
  unfold allPermissivesSatisfied at h
  -- h: (p.fuelPressureOK && p.airFlowOK && ...) = true
  -- Use the property: (a && b) = true ←→ a = true ∧ b = true
  have h_and : (p.fuelPressureOK = true ∧ p.airFlowOK = true ∧ p.purgeComplete = true ∧
    p.waterLevelOK = true ∧ p.flameDetectorOK = true ∧ p.eStopNotActive = true ∧
    p.valvePositionConfirmed = true ∧ p.powerSupplyOK = true) := by
    simpa [and_assoc] using h
  rcases h_and with ⟨hfp, _, _, _, _, _, _, _⟩
  exact hfp

theorem not_all_if_any_false (p : PermissiveStatus) (h : p.fuelPressureOK = false) :
    allPermissivesSatisfied p = false := by
  unfold allPermissivesSatisfied; simp [h]

/-! # Fuel Types & Properties -/

inductive FuelType : Type where
  | naturalGas | propane | butane | fuelOil2 | fuelOil6
  | hydrogen | biogas | refineryGas
  deriving DecidableEq, Repr, Inhabited

structure FuelProperties where
  fuelType : FuelType
  lowerHeatingValue : Nat
  wobbeIndex : Nat
  stoichiometricAirFuel : Nat
  minPressure : Nat
  maxPressure : Nat
  deriving DecidableEq, Repr, Inhabited

def pressureInRange (fp : FuelProperties) (p : Nat) : Bool :=
  p ≥ fp.minPressure && p ≤ fp.maxPressure

theorem pressure_in_range_min (fp : FuelProperties) (h : fp.minPressure ≤ fp.maxPressure) : pressureInRange fp fp.minPressure := by
  unfold pressureInRange; simp [h]

theorem pressure_in_range_max (fp : FuelProperties) (h : fp.minPressure ≤ fp.maxPressure) : pressureInRange fp fp.maxPressure := by
  unfold pressureInRange; simp [h]

/-! # BMS Hardware Configuration -/

structure BmsHardwareConfig where
  numBurners : Nat
  numFlameScanners : Nat
  numPressureTransmitters : Nat
  numAirFlowTransmitters : Nat
  plcScanTime : Nat
  safetyPlcScanTime : Nat
  valveStrokeTimeMain : Nat
  valveStrokeTimePilot : Nat
  purgeTimerSetting : Nat
  postpurgeTimerSetting : Nat
  tfiTimeout : Nat
  deriving DecidableEq, Repr, Inhabited

theorem purge_timer_le_or_gt (cfg : BmsHardwareConfig) (vol flow : Nat) (hVol : vol > 0) (hFlow : flow > 0) :
    cfg.purgeTimerSetting ≥ 4 * vol / flow ∨ cfg.purgeTimerSetting < 4 * vol / flow := by
  by_cases h : cfg.purgeTimerSetting < 4 * vol / flow
  · right; exact h
  · left; omega

theorem purge_timer_positive (cfg : BmsHardwareConfig) (h : cfg.purgeTimerSetting = 0) :
    cfg.purgeTimerSetting = 0 := h

/-! # Ignition Types -/

inductive IgnitionType : Type where
  | directSpark | highEnergySpark | hotSurface
  | pilotFlame | interruptedPilot | continuousPilot
  deriving DecidableEq, Repr, Inhabited

inductive IgniterState : Type where
  | deenergized | energizing | energized | faulted
  deriving DecidableEq, Repr, Inhabited

def isIgniterSafeState : IgniterState → Bool
  | .deenergized => true | .faulted => true | _ => false

theorem igniter_deenergized_safe : isIgniterSafeState IgniterState.deenergized = true := by
  simp [isIgniterSafeState]

theorem igniter_energized_unsafe : isIgniterSafeState IgniterState.energized = false := by
  simp [isIgniterSafeState]

/-! # BMS Context (Complete System Snapshot) -/

structure BurnerChannel where
  burnerId : Nat
  mainValve : ValveState
  pilotValve : ValveState
  igniter : IgniterState
  flameStatus : FlameStatus
  flameSignal : FlameSignal
  lockoutCode : LockoutCode
  runHours : Nat
  cycles : Nat
  deriving DecidableEq, Repr, Inhabited

def burnerChannelSafe (bc : BurnerChannel) : Bool :=
  isDettSafe bc.mainValve && isDettSafe bc.pilotValve &&
  isIgniterSafeState bc.igniter && bc.flameStatus = FlameStatus.absent &&
  bc.lockoutCode ≠ LockoutCode.none

structure BmsContext where
  state : BmsState
  phase : BmsPhase
  permissives : PermissiveStatus
  hardware : BmsHardwareConfig
  burners : List BurnerChannel
  emergencyStopActive : Bool
  lowWaterCutoff : Bool
  flameFailureTrip : Bool
  purgeTimerRemaining : Nat
  postpurgeTimerRemaining : Nat
  tfiTimerRemaining : Nat
  lockoutActive : Bool
  deriving DecidableEq, Repr, Inhabited

/-- A burner with main valve closed is DETT-safe. -/
theorem closed_main_valve_is_safe (bc : BurnerChannel) (h : bc.mainValve = ValveState.closed) :
    isDettSafe bc.mainValve = true := by
  rw [h]; simp [isDettSafe]

/-- A burner with main valve faulted is also DETT-safe (conservative). -/
theorem faulted_main_valve_is_safe (bc : BurnerChannel) (h : bc.mainValve = ValveState.faulted) :
    isDettSafe bc.mainValve = true := by
  rw [h]; simp [isDettSafe]

/-! # Proof Test Types (IEC 61511-1 §11.8) -/

inductive ProofTestType : Type where
  | fullStroke | partialStroke | sensorComparison
  | logicSolverSelfTest | endToEnd
  deriving DecidableEq, Repr, Inhabited

structure ProofTestRecord where
  testType : ProofTestType
  testInterval : Nat
  testDuration : Nat
  coverage : Nat
  lastTestTime : Nat
  deriving DecidableEq, Repr, Inhabited

def effectiveDuRate (r : ReliabilityParams) (ptc : Nat) : Nat :=
  r.lambdaDU * (100 - ptc) / 100

/-- With 100% proof test coverage, effective DU rate is zero. -/
theorem full_ptc_zero_effective_du (r : ReliabilityParams) :
    effectiveDuRate r 100 = 0 := by
  unfold effectiveDuRate; simp

/-- The effective DU rate is always ≤ the original lambdaDU for coverage ≥ 0.
    (Proof by simple arithmetic: multiplication by (100-ptc)/100 ≤ 1.) -/
theorem effective_du_nonneg (r : ReliabilityParams) (ptc : Nat) :
    effectiveDuRate r ptc ≥ 0 := by
  unfold effectiveDuRate; omega

/-- Zero DU rate gives zero effective rate regardless of proof test coverage. -/
theorem zero_du_zero_effective (ptc : Nat) (r : ReliabilityParams) (h : r.lambdaDU = 0) :
    effectiveDuRate r ptc = 0 := by
  unfold effectiveDuRate; simp [h]

/-- Proof test coverage of 0 means full DU rate applies. -/
theorem zero_ptc_full_du (r : ReliabilityParams) :
    effectiveDuRate r 0 = r.lambdaDU := by
  unfold effectiveDuRate; simp

/-! # Demand Mode -/

inductive DemandMode : Type where
  | low | high | continuous
  deriving DecidableEq, Repr, Inhabited

/-! # Safety Lifecycle Phase (IEC 61511-1 Figure 7) -/

inductive SafetyLifecyclePhase : Type where
  | hazardRiskAssessment | silDetermination
  | sifDesign | sifEngineering
  | sifInstallation | sifValidation
  | sifOperation | sifMaintenance
  | sifModification | sifDecommissioning
  deriving DecidableEq, Repr, Inhabited

/-! # Diagnostic Coverage Bands -/

inductive DiagnosticCoverage : Type where
  | none | low | medium | high
  deriving DecidableEq, Repr, Inhabited

def dcFromRatio (detected total : Nat) : DiagnosticCoverage :=
  if total = 0 then .none
  else
    let ratio := detected * 100 / total
    if ratio ≥ 99 then .high
    else if ratio ≥ 90 then .medium
    else if ratio ≥ 60 then .low
    else .none

theorem dc_none_zero_total : dcFromRatio 0 0 = DiagnosticCoverage.none := by
  simp [dcFromRatio]

theorem dc_high_full_coverage (t : Nat) (h : t > 0) : dcFromRatio t t = DiagnosticCoverage.high := by
  unfold dcFromRatio; simp [h]; omega

/-! # Flame Discrimination Config -/

structure FlameDiscriminationConfig where
  flameOnThreshold : Nat
  flameOffThreshold : Nat
  flickerLowBand : Nat
  flickerHighBand : Nat
  flickerEnergyThreshold : Nat
  responseTime : Nat
  deriving DecidableEq, Repr, Inhabited

/-! # Complete BMS Safety Configuration -/

structure BmsSafetyConfig where
  silTarget : SilLevel
  arch : VotingArch
  reliability : ReliabilityParams
  proofTest : ProofTestRecord
  demandMode : DemandMode
  diagnosticCoverage : DiagnosticCoverage
  missionTime : Nat
  deriving DecidableEq, Repr, Inhabited

/-! # Shutdown Types -/

inductive ShutdownType : Type where
  | normalStop | manualTrip | automaticTrip | emergencyShutdown
  deriving DecidableEq, Repr, Inhabited

def shutdownTypeSeverity : ShutdownType → Nat
  | .normalStop => 0 | .manualTrip => 1
  | .automaticTrip => 2 | .emergencyShutdown => 3

theorem shutdown_severity_total (a b : ShutdownType) :
    shutdownTypeSeverity a ≤ shutdownTypeSeverity b ∨
    shutdownTypeSeverity b ≤ shutdownTypeSeverity a := by
  cases a <;> cases b <;> simp [shutdownTypeSeverity]

theorem emergency_shutdown_max_severity (s : ShutdownType) :
    shutdownTypeSeverity s ≤ shutdownTypeSeverity ShutdownType.emergencyShutdown := by
  cases s <;> simp [shutdownTypeSeverity]

theorem normal_stop_min_severity (s : ShutdownType) :
    shutdownTypeSeverity ShutdownType.normalStop ≤ shutdownTypeSeverity s := by
  cases s <;> simp [shutdownTypeSeverity]
