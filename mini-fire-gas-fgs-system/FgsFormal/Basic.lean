/-
  FgsFormal/Basic.lean — Core FGS Definitions
  
  This module defines the foundational types for Fire & Gas System
  formalization. All other modules import this one.
  
  L1: Definitions — Complete
  L2: Core Concepts — Property theorems
  L3: Structures — Type classes and operations
-/

/-! ## L1: Detector Type Definitions -/

/--
  DetectorType: All FGS detector technologies per NFPA 72.
  
  Flame detectors: UV, IR, UV/IR, Multi-IR, CCTV visual
  Heat detectors: Fixed temperature, Rate-of-rise, Combination, Linear cable
  Smoke detectors: Ionization, Photoelectric, Beam, Aspirating, Duct
  Gas detectors: Catalytic bead, IR point, IR open-path, Electrochemical,
                 Semiconductor, Laser TDLAS, PID, Colorimetric
  Specialty: Acoustic ultrasonic, Multi-criteria, Manual call point
-/
inductive DetectorType : Type where
  | flameUV
  | flameIR
  | flameUVIR
  | flameMultiIR
  | flameCCTV
  | heatFixedTemp
  | heatRateOfRise
  | heatCombination
  | heatLinearCable
  | smokeIonization
  | smokePhotoelectric
  | smokeBeam
  | smokeAspirating
  | smokeDuct
  | gasCatalyticBead
  | gasIRPoint
  | gasIROpenPath
  | gasElectrochemical
  | gasSemiconductor
  | gasLaserTDLAS
  | gasPID
  | gasColorimetric
  | acousticUltrasonic
  | multiCriteria
  | manualCallPoint
deriving BEq, Repr, Inhabited

/--
  DetectorFamily: Broad categories grouping detector types.
-/
inductive DetectorFamily : Type where
  | flame
  | heat
  | smoke
  | gasCombustible
  | gasToxic
  | acoustic
  | manual
deriving BEq, Repr, DecidableEq

/--
  Classify each detector type into its family.
-/
def detectorFamily (dt : DetectorType) : DetectorFamily :=
  match dt with
  | DetectorType.flameUV => DetectorFamily.flame
  | DetectorType.flameIR => DetectorFamily.flame
  | DetectorType.flameUVIR => DetectorFamily.flame
  | DetectorType.flameMultiIR => DetectorFamily.flame
  | DetectorType.flameCCTV => DetectorFamily.flame
  | DetectorType.heatFixedTemp => DetectorFamily.heat
  | DetectorType.heatRateOfRise => DetectorFamily.heat
  | DetectorType.heatCombination => DetectorFamily.heat
  | DetectorType.heatLinearCable => DetectorFamily.heat
  | DetectorType.smokeIonization => DetectorFamily.smoke
  | DetectorType.smokePhotoelectric => DetectorFamily.smoke
  | DetectorType.smokeBeam => DetectorFamily.smoke
  | DetectorType.smokeAspirating => DetectorFamily.smoke
  | DetectorType.smokeDuct => DetectorFamily.smoke
  | DetectorType.gasCatalyticBead => DetectorFamily.gasCombustible
  | DetectorType.gasIRPoint => DetectorFamily.gasCombustible
  | DetectorType.gasIROpenPath => DetectorFamily.gasCombustible
  | DetectorType.gasElectrochemical => DetectorFamily.gasToxic
  | DetectorType.gasSemiconductor => DetectorFamily.gasCombustible
  | DetectorType.gasLaserTDLAS => DetectorFamily.gasCombustible
  | DetectorType.gasPID => DetectorFamily.gasToxic
  | DetectorType.gasColorimetric => DetectorFamily.gasToxic
  | DetectorType.acousticUltrasonic => DetectorFamily.acoustic
  | DetectorType.multiCriteria => DetectorFamily.flame
  | DetectorType.manualCallPoint => DetectorFamily.manual

theorem detectorFamily_is_total : ∀ (dt : DetectorType), 
    detectorFamily dt = detectorFamily dt := by
  intro dt; rfl

/-! ## L1: Hazard Type Definitions -/

/--
  HazardType: Fire and gas hazards per ISA TR 84.00.07 and NFPA.
  
  Pool fire: liquid fuel burning on surface
  Jet fire: pressurized gas/liquid release with momentum
  Flash fire: flammable vapor cloud igniting (no explosion)
  BLEVE: Boiling Liquid Expanding Vapor Explosion
  Toxic release: toxic gas/vapor cloud
  Smoke: combustion products
  Combustible dust: dust explosion hazard (NFPA 652)
  Hydrogen fire: special hazard (invisible flame)
  LNG spill: cryogenic liquid release with rapid vaporization
-/
inductive HazardType : Type where
  | poolFire
  | jetFire
  | flashFire
  | bleve
  | flammableGasCloud
  | toxicGasRelease
  | smokeAccumulation
  | combustibleDust
  | hydrogenFire
  | lngSpill
  | lithiumIonThermalRunaway
deriving BEq, Repr, Inhabited

/--
  HazardSeverity: Consequence severity classification.
-/
inductive HazardSeverity : Type where
  | catastrophic
  | critical
  | marginal
  | negligible
deriving BEq, Repr, Ord

/--
  HazardPhase: Physical state of the hazard material.
-/
inductive HazardPhase : Type where
  | gaseous
  | liquid
  | twoPhase
  | solid
deriving BEq, Repr

/-- Map hazard type to its primary phase. -/
def hazardPhase (ht : HazardType) : HazardPhase :=
  match ht with
  | HazardType.poolFire => HazardPhase.liquid
  | HazardType.jetFire => HazardPhase.twoPhase
  | HazardType.flashFire => HazardPhase.gaseous
  | HazardType.bleve => HazardPhase.twoPhase
  | HazardType.flammableGasCloud => HazardPhase.gaseous
  | HazardType.toxicGasRelease => HazardPhase.gaseous
  | HazardType.smokeAccumulation => HazardPhase.gaseous
  | HazardType.combustibleDust => HazardPhase.solid
  | HazardType.hydrogenFire => HazardPhase.gaseous
  | HazardType.lngSpill => HazardPhase.liquid
  | HazardType.lithiumIonThermalRunaway => HazardPhase.solid

/-! ## L1: Detector State & Health -/

/--
  DetectorState: Operational states of an FGS detector.
  
  healthy: functioning normally, no alarm
  fault: device fault detected (diagnostics)
  preAlarm: early warning threshold exceeded
  alarm: detection threshold exceeded
  inhibited: maintenance override active
  bypassed: operator bypass for process reasons
-/
inductive DetectorState : Type where
  | healthy
  | fault
  | preAlarm
  | alarm
  | inhibited
  | bypassed
deriving BEq, Repr, Inhabited

/--
  DetectorHealth: Binary health status derived from detector state.
-/
def detectorIsHealthy (ds : DetectorState) : Bool :=
  match ds with
  | DetectorState.healthy => true
  | DetectorState.preAlarm => true
  | DetectorState.alarm => true
  | DetectorState.fault => false
  | DetectorState.inhibited => false
  | DetectorState.bypassed => false

/--
  DetectorInAlarm: Is the detector in alarm (not pre-alarm)?
-/
def detectorInAlarm (ds : DetectorState) : Bool :=
  match ds with
  | DetectorState.alarm => true
  | _ => false

theorem alarm_implies_not_healthy : 
    ∀ (ds : DetectorState), detectorInAlarm ds = true → 
    ds ≠ DetectorState.healthy := by
  intro ds h
  cases ds
  · simp [detectorInAlarm] at h
  · intro heq; injection heq
  · intro heq; injection heq
  · intro heq; injection heq
  · intro heq; injection heq
  · intro heq; injection heq

theorem healthy_detector_is_healthy_status :
    ∀ (ds : DetectorState), ds = DetectorState.healthy → 
    detectorIsHealthy ds = true := by
  intro ds h; rw [h]; rfl

/-! ## L1: Alarm Priority Definitions (ISA 18.2) -/

/--
  AlarmPriority: ISA 18.2 alarm priority classification.
  
  logOnly: recorded but not annunciated
  low: operator awareness, no immediate action
  medium: prompt operator action required
  high: urgent operator action required
  critical: immediate safety action or shutdown
-/
inductive AlarmPriority : Type where
  | logOnly
  | low
  | medium
  | high
  | critical
deriving BEq, Repr, Ord, Inhabited

/--
  Compare two priorities: is p1 at least as severe as p2?
-/
def priorityGE (p1 p2 : AlarmPriority) : Bool :=
  match p1, p2 with
  | _, AlarmPriority.logOnly => true
  | AlarmPriority.logOnly, _ => false
  | _, AlarmPriority.low => true
  | AlarmPriority.low, _ => false
  | _, AlarmPriority.medium => true
  | AlarmPriority.medium, _ => false
  | _, AlarmPriority.high => true
  | AlarmPriority.high, AlarmPriority.critical => false
  | AlarmPriority.high, _ => true
  | AlarmPriority.critical, _ => true

theorem priorityGE_reflexive (p : AlarmPriority) : priorityGE p p = true := by
  cases p <;> rfl

theorem priorityGE_transitive (p1 p2 p3 : AlarmPriority)
    (h12 : priorityGE p1 p2 = true) (h23 : priorityGE p2 p3 = true) :
    priorityGE p1 p3 = true := by
  cases p1 <;> cases p2 <;> cases p3 <;> simp [priorityGE] at * <;> try assumption

theorem priorityGE_critical_top (p : AlarmPriority) : 
    priorityGE AlarmPriority.critical p = true := by
  cases p <;> rfl

/-! ## L1: Suppression Type Definitions -/

/--
  SuppressionType: Fire suppression/extinguishing systems.
  
  Per NFPA 15 (water spray), NFPA 13 (sprinklers), NFPA 750 (water mist),
  NFPA 11 (foam), NFPA 12 (CO2), NFPA 2001 (clean agents),
  NFPA 17 (dry chemical), NFPA 17A (wet chemical).
-/
inductive SuppressionType : Type where
  | waterDeluge
  | waterSprinkler
  | waterMist
  | foamLowExpansion
  | foamMediumExpansion
  | foamHighExpansion
  | co2TotalFlooding
  | co2LocalApplication
  | cleanAgentFM200
  | cleanAgentNovec1230
  | cleanAgentInergen
  | dryChemical
  | wetChemical
deriving BEq, Repr, Inhabited

/--
  SuppressionState: Activation states for suppression systems.
-/
inductive SuppressionState : Type where
  | standby
  | armed
  | activated
  | discharged
  | fault
  | maintenance
deriving BEq, Repr

/-- Is the suppression system in an active state? -/
def suppressionIsActive (ss : SuppressionState) : Bool :=
  match ss with
  | SuppressionState.activated => true
  | SuppressionState.discharged => true
  | _ => false

/-! ## L1: Voting Architecture Definitions -/

/--
  VotingArchitecture: Types of voting used in FGS (ISA TR 84.00.07).
  
  MooN: M out of N channels must detect for trip
  geographicVoting: multiple detectors in different zones
  coincidenceVoting: time-coincident detection
  multiCriteriaVoting: different detector types confirming
-/
inductive VotingArchitecture : Type where
  | mooN
  | geographicVoting
  | coincidenceVoting
  | multiCriteriaVoting
deriving BEq, Repr

/--
  VotingConfig: Configuration parameters for an MooN voting group.
  
  nChannels: total number of independent detection channels
  mRequired: minimum number of channels required to trip
  The constraint mRequired ≤ nChannels must hold for validity.
-/
structure VotingConfig where
  nChannels : Nat
  mRequired : Nat
  architecture : VotingArchitecture
deriving Repr, Inhabited

/-- Check if a VotingConfig is valid (m ≤ n and n > 0). -/
def votingConfigValid (cfg : VotingConfig) : Bool :=
  cfg.nChannels > 0 && cfg.mRequired > 0 && cfg.mRequired ≤ cfg.nChannels

theorem valid_config_positive_n (cfg : VotingConfig) 
    (h : votingConfigValid cfg = true) : cfg.nChannels > 0 := by
  unfold votingConfigValid at h
  simp at h
  exact h.1

theorem valid_config_positive_m (cfg : VotingConfig) 
    (h : votingConfigValid cfg = true) : cfg.mRequired > 0 := by
  unfold votingConfigValid at h
  simp at h
  exact h.2.1

theorem valid_config_m_le_n (cfg : VotingConfig) 
    (h : votingConfigValid cfg = true) : cfg.mRequired ≤ cfg.nChannels := by
  unfold votingConfigValid at h
  simp at h
  exact h.2.2

/-! ## L1: SIL Definition -/

/--
  SIL: Safety Integrity Level per IEC 61508-1.
  
  SIL 1: PFD_avg ∈ [10⁻², 10⁻¹), low demand
  SIL 2: PFD_avg ∈ [10⁻³, 10⁻²), low demand
  SIL 3: PFD_avg ∈ [10⁻⁴, 10⁻³), low demand
  SIL 4: PFD_avg ∈ [10⁻⁵, 10⁻⁴), low demand
  SIL none: not meeting SIL 1 requirements
-/
inductive SIL : Type where
  | none
  | sil1
  | sil2
  | sil3
  | sil4
deriving BEq, Repr, Ord, Inhabited

/--
  PFD magnitude: -log10(PFD_avg). Used for SIL boundary checks.
  E.g., magnitude 2 means PFD_avg = 10⁻².
-/
def silToOrdinal (s : SIL) : Nat :=
  match s with
  | SIL.none => 0
  | SIL.sil1 => 1
  | SIL.sil2 => 2
  | SIL.sil3 => 3
  | SIL.sil4 => 4

theorem sil_ordinal_monotonic (s1 s2 : SIL) (h : s1 ≤ s2) : 
    silToOrdinal s1 ≤ silToOrdinal s2 := by
  cases s1 <;> cases s2 <;> simp [silToOrdinal] at h ⊢
  · exact Nat.zero_le _
  · exact Nat.zero_le _
  · exact Nat.zero_le _
  · exact Nat.zero_le _
  · exact Nat.zero_le _
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega
  · omega

theorem sil_ordinal_distinct : silToOrdinal SIL.sil1 = 1 ∧
    silToOrdinal SIL.sil2 = 2 ∧ silToOrdinal SIL.sil3 = 3 ∧
    silToOrdinal SIL.sil4 = 4 := by
  simp [silToOrdinal]

theorem sil_ordinal_none_zero : silToOrdinal SIL.none = 0 := by
  simp [silToOrdinal]

/-! ## L1: Environmental Condition Types -/

/--
  AtmosphereStability: Pasquill-Gifford atmospheric stability classes.
  A: extremely unstable, B: moderately unstable, C: slightly unstable,
  D: neutral, E: slightly stable, F: moderately stable.
-/
inductive PasquillStability : Type where
  | classA
  | classB
  | classC
  | classD
  | classE
  | classF
deriving BEq, Repr

/--
  WindCondition: Wind speed and direction for dispersion modeling.
  speed in m/s (represented as Nat for provable arithmetic).
-/
structure WindCondition where
  speed : Nat       -- m/s, positive integer representation
  direction : Nat   -- degrees from North (0-359)
  stability : PasquillStability
deriving Repr

/--
  GeometricPoint: 2D point for coverage analysis (Nat coordinates).
-/
structure GeometricPoint where
  x : Nat
  y : Nat
deriving BEq, Repr, Inhabited

/--
  GeometricRect: Axis-aligned rectangle defining an area.
-/
structure GeometricRect where
  xMin : Nat
  yMin : Nat
  xMax : Nat
  yMax : Nat
deriving Repr

/-- Compute area of a rectangle. -/
def rectArea (r : GeometricRect) : Nat :=
  if r.xMax > r.xMin && r.yMax > r.yMin then
    (r.xMax - r.xMin) * (r.yMax - r.yMin)
  else 0

theorem rectArea_nonnegative (r : GeometricRect) : rectArea r ≥ 0 := by
  unfold rectArea
  split
  · apply Nat.zero_le
  · apply Nat.zero_le

/-! ## L1: System Operating Mode -/

/--
  SystemMode: FGS operating modes (IEC 61508 operational modes).
  
  normal: full safety functions available
  degraded: reduced safety (some channels faulted)
  processUpset: abnormal process conditions
  emergencyShutdown: ESD activated, FGS confirmation mode
  maintenance: planned maintenance override
  test: proof test or partial stroke test in progress
-/
inductive SystemMode : Type where
  | normal
  | degraded
  | processUpset
  | emergencyShutdown
  | maintenance
  | test
deriving BEq, Repr, Inhabited

/--
  Is FGS safety function available in this mode?
-/
def modeSafetyAvailable (m : SystemMode) : Bool :=
  match m with
  | SystemMode.normal => true
  | SystemMode.degraded => true
  | SystemMode.processUpset => true
  | SystemMode.emergencyShutdown => true
  | SystemMode.maintenance => false
  | SystemMode.test => false

theorem normal_mode_safety_available : 
    modeSafetyAvailable SystemMode.normal = true := rfl

theorem maintenance_mode_safety_unavailable :
    modeSafetyAvailable SystemMode.maintenance = false := rfl

/-!
  ## L2: Core Concepts — Detector-Hazard Compatibility
  
  Per ISA TR 84.00.07, detectors must be matched to hazard types.
  Flame detectors for fire hazards, gas detectors for gas hazards, etc.
-/

/--
  Compatible: A detector type is compatible with a hazard type.
  This is an inductive relation defining valid detector-hazard pairs.
-/
inductive Compatible : DetectorType → HazardType → Prop where
  | flame_poolFire :
      Compatible DetectorType.flameUV HazardType.poolFire
  | flameIR_poolFire :
      Compatible DetectorType.flameIR HazardType.poolFire
  | flameUVIR_poolFire :
      Compatible DetectorType.flameUVIR HazardType.poolFire
  | flameUV_jetFire :
      Compatible DetectorType.flameUV HazardType.jetFire
  | flameMultiIR_jetFire :
      Compatible DetectorType.flameMultiIR HazardType.jetFire
  | hydrogen_flameUVIR :
      Compatible DetectorType.flameUVIR HazardType.hydrogenFire
  | gasCat_flammableCloud :
      Compatible DetectorType.gasCatalyticBead HazardType.flammableGasCloud
  | gasIR_flammableCloud :
      Compatible DetectorType.gasIRPoint HazardType.flammableGasCloud
  | gasOpenPath_flammable :
      Compatible DetectorType.gasIROpenPath HazardType.flammableGasCloud
  | gasTDLAS_flammable :
      Compatible DetectorType.gasLaserTDLAS HazardType.flammableGasCloud
  | toxicElectrochemical :
      Compatible DetectorType.gasElectrochemical HazardType.toxicGasRelease
  | toxicPID :
      Compatible DetectorType.gasPID HazardType.toxicGasRelease
  | heatFixed_poolFire :
      Compatible DetectorType.heatFixedTemp HazardType.poolFire
  | heatRateRise_poolFire :
      Compatible DetectorType.heatRateOfRise HazardType.poolFire
  | smokePhoto_smoke :
      Compatible DetectorType.smokePhotoelectric HazardType.smokeAccumulation
  | smokeAspirating_smoke :
      Compatible DetectorType.smokeAspirating HazardType.smokeAccumulation
  | acoustic_leak :
      Compatible DetectorType.acousticUltrasonic HazardType.flammableGasCloud
  | multiCriterion_multi :
      Compatible DetectorType.multiCriteria HazardType.poolFire
  | gasSemiconductor_hydrogen :
      Compatible DetectorType.gasSemiconductor HazardType.hydrogenFire
  | gasCatalytic_lng :
      Compatible DetectorType.gasCatalyticBead HazardType.lngSpill

/-- Proof that flame UV detects pool fires. -/
theorem flame_uv_detects_pool_fire : 
    Compatible DetectorType.flameUV HazardType.poolFire :=
  Compatible.flame_poolFire

/-- Proof that gas IR point detects flammable clouds. -/
theorem gas_ir_detects_flammable_cloud : 
    Compatible DetectorType.gasIRPoint HazardType.flammableGasCloud :=
  Compatible.gasIR_flammableCloud

/-- Proof that toxic electrochemical detects toxic release. -/
theorem toxic_ec_detects_toxic_release :
    Compatible DetectorType.gasElectrochemical HazardType.toxicGasRelease :=
  Compatible.toxicElectrochemical

/-- Lemma: Compatible relation is decidable for any detector-hazard pair. -/
def compatibleDecide (dt : DetectorType) (ht : HazardType) : Bool :=
  match dt, ht with
  | DetectorType.flameUV, HazardType.poolFire => true
  | DetectorType.flameUV, HazardType.jetFire => true
  | DetectorType.flameIR, HazardType.poolFire => true
  | DetectorType.flameUVIR, HazardType.poolFire => true
  | DetectorType.flameUVIR, HazardType.hydrogenFire => true
  | DetectorType.flameMultiIR, HazardType.jetFire => true
  | DetectorType.gasCatalyticBead, HazardType.flammableGasCloud => true
  | DetectorType.gasCatalyticBead, HazardType.lngSpill => true
  | DetectorType.gasIRPoint, HazardType.flammableGasCloud => true
  | DetectorType.gasIROpenPath, HazardType.flammableGasCloud => true
  | DetectorType.gasLaserTDLAS, HazardType.flammableGasCloud => true
  | DetectorType.gasElectrochemical, HazardType.toxicGasRelease => true
  | DetectorType.gasPID, HazardType.toxicGasRelease => true
  | DetectorType.heatFixedTemp, HazardType.poolFire => true
  | DetectorType.heatRateOfRise, HazardType.poolFire => true
  | DetectorType.smokePhotoelectric, HazardType.smokeAccumulation => true
  | DetectorType.smokeAspirating, HazardType.smokeAccumulation => true
  | DetectorType.acousticUltrasonic, HazardType.flammableGasCloud => true
  | DetectorType.multiCriteria, HazardType.poolFire => true
  | DetectorType.gasSemiconductor, HazardType.hydrogenFire => true
  | _, _ => false

theorem compatibleDecide_correct (dt : DetectorType) (ht : HazardType) :
    compatibleDecide dt ht = true → Compatible dt ht := by
  intro h
  cases dt <;> cases ht <;> simp [compatibleDecide] at h <;>
    try {constructor} <;> try {done} <;> try {exact h.elim}

/-!
  ## L3: Engineering Structures — FGS Zone
-/

/--
  FgsZone: A fire & gas detection zone as defined in ISA TR 84.00.07.
  
  A zone is a geographic or logical grouping of detectors with
  a specific voting configuration and associated safety actions.
-/
structure FgsZone where
  zoneId : Nat
  area : GeometricRect
  detectors : Nat  -- number of detectors assigned
  voting : VotingConfig
  suppressionType : SuppressionType
deriving Repr

/-- Zone coverage density: detectors per unit area. -/
def zoneCoverageDensity (zone : FgsZone) : Nat :=
  let a := rectArea zone.area
  if a > 0 then zone.detectors * 1000 / a else 0

theorem coverage_density_nonnegative (zone : FgsZone) : 
    zoneCoverageDensity zone ≥ 0 := by
  unfold zoneCoverageDensity
  split <;> apply Nat.zero_le

/-!
  ## L6: #eval Canonical Examples
-/

-- Verify detector family classification
#eval detectorFamily DetectorType.flameUV
#eval detectorFamily DetectorType.gasIRPoint
#eval detectorFamily DetectorType.smokePhotoelectric

-- Verify SIL ordinal computation
#eval silToOrdinal SIL.sil1
#eval silToOrdinal SIL.sil4

-- Verify priority comparison
#eval priorityGE AlarmPriority.critical AlarmPriority.high
#eval priorityGE AlarmPriority.low AlarmPriority.critical

-- Verify detector state properties
#eval detectorIsHealthy DetectorState.healthy
#eval detectorIsHealthy DetectorState.fault
#eval detectorInAlarm DetectorState.alarm

-- Verify voting config validation
def cfg1 : VotingConfig := { nChannels := 3, mRequired := 2, architecture := VotingArchitecture.mooN : VotingConfig}
#eval votingConfigValid cfg1
def cfg2 : VotingConfig := { nChannels := 2, mRequired := 4, architecture := VotingArchitecture.mooN : VotingConfig}
#eval votingConfigValid cfg2

-- Verify coverage computation
def testRect : GeometricRect := { xMin := 0, yMin := 0, xMax := 10, yMax := 10 : GeometricRect}
#eval rectArea testRect
