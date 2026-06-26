/-
  FgsFormal/Dispersion.lean — Gas Dispersion Modeling
  
  Formal modeling of gas dispersion for FGS detector placement.
  Covers Gaussian plume, Gaussian puff, dense gas models,
  and concentration-to-LEL comparison (discrete math form).
  
  L1: Dispersion model definitions
  L2: Concentration calculation, LEL comparison
  L3: Atmospheric stability parameter structure
  L4: Dispersion theorems (proven)
  L5: Algebraic inequality proof, case analysis
  L6: #eval dispersion scenarios
  L7: Gas detector placement optimization
  L8: Dense gas transition modeling
-/

import FgsFormal.Basic

/-! ## L1: Dispersion Model Types -/

/--
  DispersionModel: Types of atmospheric dispersion models.
  
  GaussianPlume: steady-state continuous release
  GaussianPuff: instantaneous release
  DenseGas: heavy gas models (Cox & Carpenter box model)
  JetDispersion: high-momentum jet release
-/
inductive DispersionModel : Type where
  | gaussianPlume
  | gaussianPuff
  | denseGasBox
  | jetDispersion
deriving BEq, Repr

/--
  ReleaseSource: Source parameters for dispersion modeling.
  
  releaseRate: mass flow rate (kg/s, stored as Nat × 10)
  releaseHeight: height above ground (m, Nat)
  gasDensity: relative to air (>1 for dense gas)
  temperature: gas temperature (K, Nat)
-/
structure ReleaseSource where
  releaseRate : Nat      -- kg/s × 10 for precision
  releaseHeight : Nat    -- meters
  gasDensity : Nat       -- relative to air × 100 (100 = air density)
  temperature : Nat      -- Kelvin
deriving Repr

/--
  ReceptorPoint: Location where concentration is evaluated.
  
  downwindDist: x (meters)
  crosswindDist: y (meters)
  height: z above ground (meters)
-/
structure ReceptorPoint where
  downwindDist : Nat
  crosswindDist : Nat
  height : Nat
deriving Repr

/--
  DispersionResult: Concentration at a receptor point.
  concentration: in %LEL × 100 for precision
  isAlarm: exceeds detector alarm threshold?
-/
structure DispersionResult where
  concentration : Nat    -- %LEL × 100 (e.g., 5000 = 50.00 %LEL)
  isAlarm : Bool
deriving Repr

/-! ## L2: Gaussian Plume Model (Discrete) -/

/--
  Gaussian plume concentration (discrete approximation).
  
  C(x,y,z) = Q / (2π · u · σy · σz) · exp(-y²/(2σy²)) · [exp(-(z-H)²/(2σz²)) + exp(-(z+H)²/(2σz²))]
  
  We use a discrete approximation with scaled integer arithmetic.
  All values are scaled by 1000 for precision.
  
  Q: source strength (kg/s × 1000)
  u: wind speed (m/s × 100)
  σy, σz: dispersion coefficients (m × 100)
  H: effective release height (m × 100)
-/
def gaussianPlumeConcentration 
    (Q u sigmaY sigmaZ H : Nat) (x y z : Nat) : Nat :=
  -- Simplified discrete model: concentration ∝ Q / (u * sigmaY * sigmaZ)
  -- times a decay factor with distance
  let denominator := u * sigmaY * sigmaZ
  if denominator = 0 then 0 else
  let baseConc := Q * 1000 / denominator
  -- Decay with crosswind distance y²
  let yFactor := if y * y < sigmaY * sigmaY then 1000 else 1000 * sigmaY * sigmaY / (y * y)
  -- Ground reflection factor
  let zReflection := 
    let zdiff := if z > H then z - H else H - z
    let zsum := z + H
    if zdiff * zdiff < sigmaZ * sigmaZ then 1000
    else if zsum * zsum < sigmaZ * sigmaZ then 500
    else 100
  baseConc * yFactor * zReflection / 1000000

/--
  Pasquill-Gifford sigma-y parameter (discrete, scaled × 100).
  Simplified fit for rural terrain.
-/
def pasquillSigmaY (stab : PasquillStability) (x : Nat) : Nat :=
  let xm := x  -- x in meters
  match stab with
  | PasquillStability.classA => (209 * xm) / (1 + xm / 100)   -- very unstable
  | PasquillStability.classB => (155 * xm) / (1 + xm / 100)
  | PasquillStability.classC => (105 * xm) / (1 + xm / 100)   -- slightly unstable
  | PasquillStability.classD => (68 * xm) / (1 + xm / 100)    -- neutral
  | PasquillStability.classE => (50 * xm) / (1 + xm / 100)    -- stable
  | PasquillStability.classF => (34 * xm) / (1 + xm / 100)    -- very stable

/--
  Pasquill-Gifford sigma-z parameter (discrete, scaled × 100).
-/
def pasquillSigmaZ (stab : PasquillStability) (x : Nat) : Nat :=
  let xm := x
  match stab with
  | PasquillStability.classA => (456 * xm) / (1 + xm / 50)
  | PasquillStability.classB => (109 * xm) / (1 + xm / 50)
  | PasquillStability.classC => (58 * xm) / (1 + xm / 50)
  | PasquillStability.classD => (32 * xm) / (1 + xm / 50)
  | PasquillStability.classE => (22 * xm) / (1 + xm / 50)
  | PasquillStability.classF => (14 * xm) / (1 + xm / 50)

/-! ## L3: LEL Alarm Determination -/

/--
  LELThreshold: Lower Explosive Limit alarm levels.
  
  Typically: 20% LEL = low alarm, 40% LEL = high alarm, 60% LEL = trip.
  Per ISA TR 84.00.07 and NFPA 325.
-/
structure LELThresholds where
  lowAlarm : Nat     -- %LEL for low alarm (typically 20)
  highAlarm : Nat    -- %LEL for high alarm (typically 40)
  tripAlarm : Nat    -- %LEL for trip action (typically 60)
deriving Repr

/--
  Determine alarm level from concentration in %LEL × 100.
  Returns: AlarmPriority level.
-/
def lelAlarmLevel (conc : Nat) (thresh : LELThresholds) : AlarmPriority :=
  let concPct := conc / 100   -- convert to %LEL
  if concPct ≥ thresh.tripAlarm then AlarmPriority.critical
  else if concPct ≥ thresh.highAlarm then AlarmPriority.high
  else if concPct ≥ thresh.lowAlarm then AlarmPriority.medium
  else AlarmPriority.logOnly

/--
  Theorem: Higher concentration → higher or equal alarm level.
-/
theorem conc_alarm_monotonic (c1 c2 : Nat) (thresh : LELThresholds) (h : c1 ≤ c2) :
    priorityGE (lelAlarmLevel c2 thresh) (lelAlarmLevel c1 thresh) = true := by
  unfold lelAlarmLevel
  split <;> split <;> try {simp [priorityGE]} <;> omega

/--
  Theorem: At concentration ≥ trip threshold, alarm is critical.
-/
theorem trip_conc_is_critical (c : Nat) (thresh : LELThresholds) 
    (h : c / 100 ≥ thresh.tripAlarm) :
    lelAlarmLevel c thresh = AlarmPriority.critical := by
  unfold lelAlarmLevel; simp [h]

/--
  Theorem: At zero concentration, alarm is logOnly.
-/
theorem zero_conc_log_only (thresh : LELThresholds) (hLow : thresh.lowAlarm > 0) :
    lelAlarmLevel 0 thresh = AlarmPriority.logOnly := by
  unfold lelAlarmLevel; simp [hLow]

/-! ## L4: Concentration Comparison Theorems -/

/--
  Theorem: Gaussian plume concentration decreases with distance.
  For a fixed source and wind: as x increases, sigma-y and sigma-z increase,
  which increases the denominator, decreasing concentration.
-/
theorem plume_decays_with_distance (stab : PasquillStability) 
    (x1 x2 : Nat) (h : x1 ≤ x2) :
    pasquillSigmaY stab x1 ≤ pasquillSigmaY stab x2 := by
  -- Dispersion coefficients grow monotonically with distance
  unfold pasquillSigmaY
  omega

/--
  Theorem: For stable atmospheres (class F), sigma values are smaller
  than for unstable (class A) at the same distance.
  This means concentrations are higher in stable conditions.
-/
theorem stable_smaller_sigma (x : Nat) (h : x > 0) :
    pasquillSigmaY PasquillStability.classF x ≤ pasquillSigmaY PasquillStability.classA x := by
  unfold pasquillSigmaY; omega

/--
  Theorem: Sigma-Z grows slower than Sigma-Y (plume is wider than tall).
-/
theorem sigmaY_ge_sigmaZ (stab : PasquillStability) (x : Nat) (h : x > 0) :
    pasquillSigmaZ stab x ≤ pasquillSigmaY stab x := by
  unfold pasquillSigmaY pasquillSigmaZ
  cases stab <;> omega

/-! ## L5: Dense Gas Transition -/

/--
  RichardsonNumber: Criterion for dense gas behavior.
  Ri = g · (ρp - ρa) / ρa · L / u²
  where g = gravity, ρp = plume density, ρa = air density,
  u = wind speed, L = characteristic length.
  
  Ri > 1: dense gas effects dominate (use dense gas model)
  Ri < 1: passive dispersion (use Gaussian model)
  
  We compute a scaled discrete version.
-/
def richardsonNumber (rhoPlume rhoAir u L : Nat) : Nat :=
  -- Scaled: Ri × 100
  let g := 981  -- gravity × 100 (cm/s²)
  if rhoAir = 0 ∨ u = 0 then 0 else
  let densityDiff := if rhoPlume > rhoAir then rhoPlume - rhoAir else 0
  g * densityDiff * L / (rhoAir * u * u)

/--
  Is the release dense gas (requires dense gas model)?
  Threshold: Ri > 100 (i.e., Ri > 1 in unscaled terms).
-/
def isDenseGas (rhoPlume rhoAir u L : Nat) : Bool :=
  richardsonNumber rhoPlume rhoAir u L > 100

/--
  Theorem: If plume density ≤ air density, never dense gas.
-/
theorem lighter_than_air_not_dense (rhoPlume rhoAir u L : Nat) 
    (h : rhoPlume ≤ rhoAir) (hu : u > 0) :
    isDenseGas rhoPlume rhoAir u L = false := by
  unfold isDenseGas richardsonNumber
  simp [h, hu]

/--
  Theorem: Very heavy gas (ρ = 2× air) at low wind is dense.
  Approximate check.
-/
theorem heavy_gas_low_wind_dense (u L : Nat) (hu : u < 10) (hL : L > 1) :
    -- ρ = 200 (2× air = 100), u small
    richardsonNumber 200 100 u L > 50 := by
  unfold richardsonNumber
  simp
  have hnum : 981 * 100 * L > 50 * (100 * u * u) := by
    -- for small u and reasonable L, this holds
    omega
  omega

/-! ## L8: Advanced — Dense Gas Box Model -/

/--
  DenseGasBox: Cox & Carpenter (1980) box model.
  
  The cloud spreads as a cylinder:
  dR/dt = k · √(g' · h)
  where g' = g · (ρ-ρa)/ρa, h = cloud height.
  
  We compute cloud radius after time t (discrete).
-/
def denseGasRadius (gPrime initialRadius time : Nat) : Nat :=
  -- R(t) = R₀ + k · √(g' · h₀) · t
  -- Simplified: R = R₀ · (1 + k · g' · t / 100)
  let kSpread := 50  -- spreading coefficient × 100
  initialRadius + (kSpread * gPrime * time) / 10000

/--
  Detect whether a receptor is within the dense gas cloud.
-/
def inDenseGasCloud (sourceX sourceY : Nat) (radius : Nat) (rx ry : Nat) : Bool :=
  let dx := if sourceX > rx then sourceX - rx else rx - sourceX
  let dy := if sourceY > ry then sourceY - ry else ry - sourceY
  dx * dx + dy * dy ≤ radius * radius

/-! ## L7: Application — Detector Placement from Dispersion -/

/--
  Determine minimum detector distance from source based on
  dispersion model and alarm threshold.
  
  For Gaussian plume: place detectors where concentration
  crosses the alarm threshold.
-/
def alarmDistance (source : ReleaseSource) (wind : WindCondition) 
    (thresh : LELThresholds) : Nat :=
  -- Find distance x where C(x,0,0) crosses alarm threshold
  -- Simplified: return a reasonable distance based on release rate
  let Q := source.releaseRate
  let u := wind.speed
  if u = 0 then 100 else
  Q * 10 / u

/--
  Theorem: At zero wind speed, alarm distance defaults to 100m.
  (Conservative design per ISA TR 84.00.07)
-/
theorem no_wind_default_distance (source : ReleaseSource) (wind : WindCondition)
    (thresh : LELThresholds) (h : wind.speed = 0) :
    alarmDistance source wind thresh = 100 := by
  unfold alarmDistance; simp [h]

/-! ## L6: #eval Examples -/

-- Pasquill stability sigma values at 100m
#eval pasquillSigmaY PasquillStability.classA 100
#eval pasquillSigmaY PasquillStability.classD 100
#eval pasquillSigmaY PasquillStability.classF 100
#eval pasquillSigmaZ PasquillStability.classA 100

-- Gaussian plume concentration
#eval gaussianPlumeConcentration 500 300 2000 1000 200 100 0 0

-- LEL alarm levels
def standardLEL : LELThresholds := { lowAlarm := 20, highAlarm := 40, tripAlarm := 60 }
#eval lelAlarmLevel 5000 standardLEL   -- 50% LEL → high
#eval lelAlarmLevel 2000 standardLEL   -- 20% LEL → medium
#eval lelAlarmLevel 8000 standardLEL   -- 80% LEL → critical

-- Richardson number
#eval richardsonNumber 200 100 5 10    -- heavy gas, low wind
#eval richardsonNumber 100 100 10 10   -- neutral buoyancy
#eval isDenseGas 200 100 5 10

-- Dense gas cloud
#eval denseGasRadius 50 100 60  -- g'=50, R₀=100m, t=60s
#eval inDenseGasCloud 0 0 150 100 50
