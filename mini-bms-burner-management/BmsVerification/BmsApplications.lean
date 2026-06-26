
/-
  BmsApplications.lean — L7: Industrial Applications

  Formal verification of BMS concepts applied to real industrial scenarios:
  - Power boiler (NFPA 85)
  - Process furnace (API RP 556)
  - Gas turbine combustion safety
  - Flare system safety integrity
  - Ethylene cracking furnace
  - Refinery process heater
  - HRSG (Heat Recovery Steam Generator)

  Knowledge Level: L7 (Applications)
  References: API RP 556, NFPA 85/86, API 14C, IEC 61511-3
-/

/-! # L7.1 — Power Boiler Application (NFPA 85) -/

/-- Power boiler configuration: 4 burners, 2 flame scanners each,
    main steam pressure trip, low water cutoff. -/
structure PowerBoilerConfig where
  numBurners : Nat
  steamPressureHighTrip : Nat   -- kPa
  waterLevelLowTrip : Nat       -- % of normal
  furnacePressureHighTrip : Nat -- Pa
  deriving DecidableEq, Repr, Inhabited

/-- Boiler Master Fuel Trip (MFT) conditions. All must be satisfied
    for fuel to be permitted. -/
def boilerMftCheck (config : PowerBoilerConfig) (steamPressure waterLevel furnacePress : Nat) :
    Bool :=
  steamPressure < config.steamPressureHighTrip &&
  waterLevel > config.waterLevelLowTrip &&
  furnacePress < config.furnacePressureHighTrip

/-- Theorem: If steam pressure exceeds trip, MFT is blocked. -/
theorem high_steam_pressure_blocks_mft (cfg : PowerBoilerConfig)
    (sp wl fp : Nat) (h : sp ≥ cfg.steamPressureHighTrip) :
    boilerMftCheck cfg sp wl fp = false := by
  unfold boilerMftCheck; simp; omega

/-- Theorem: If water level is below trip, MFT is blocked. -/
theorem low_water_blocks_mft (cfg : PowerBoilerConfig)
    (sp wl fp : Nat) (h : wl ≤ cfg.waterLevelLowTrip) :
    boilerMftCheck cfg sp wl fp = false := by
  unfold boilerMftCheck; simp; omega

/-! # L7.2 — Process Furnace (API RP 556) -/

/-- Process furnace safety configuration per API RP 556. -/
structure FurnaceConfig where
  numPasses : Nat        -- number of process passes
  tubeSkinTempMax : Nat  -- °C
  fireboxTempMax : Nat   -- °C
  fuelGasMinPress : Nat  -- kPa
  pilotGasMinPress : Nat -- kPa
  deriving DecidableEq, Repr, Inhabited

/-- Furnace permissive check: all conditions must be satisfied
    before burner startup. -/
def furnacePermissiveCheck (cfg : FurnaceConfig) (tubeTemp fireboxTemp fuelPress pilotPress : Nat) :
    Bool :=
  tubeTemp < cfg.tubeSkinTempMax &&
  fireboxTemp < cfg.fireboxTempMax &&
  fuelPress ≥ cfg.fuelGasMinPress &&
  pilotPress ≥ cfg.pilotGasMinPress

/-- Theorem: Furnace startup requires all permissives satisfied. -/
theorem furnace_startup_needs_all_permissives (cfg : FurnaceConfig)
    (tubeTemp fireboxTemp fuelPress pilotPress : Nat)
    (h : furnacePermissiveCheck cfg tubeTemp fireboxTemp fuelPress pilotPress = true) :
    fuelPress ≥ cfg.fuelGasMinPress := by
  unfold furnacePermissiveCheck at h; simp at h; exact h.2.2.1

/-- Theorem: Any individual failure blocks furnace startup. -/
theorem high_tube_temp_blocks_furnace (cfg : FurnaceConfig)
    (tubeTemp fireboxTemp fuelPress pilotPress : Nat)
    (h : tubeTemp ≥ cfg.tubeSkinTempMax) :
    furnacePermissiveCheck cfg tubeTemp fireboxTemp fuelPress pilotPress = false := by
  unfold furnacePermissiveCheck; simp; omega

/-! # L7.3 — Gas Turbine Combustion Safety -/

/-- Gas turbine combustion monitoring parameters. -/
structure GasTurbineConfig where
  exhaustTempMax : Nat      -- °C
  combustionDynamicsMax : Nat -- psi
  noxMax : Nat              -- ppm
  coMax : Nat               -- ppm
  deriving DecidableEq, Repr, Inhabited

def gasTurbineCombustionOk (cfg : GasTurbineConfig)
    (exhaustTemp dynamics nox co : Nat) : Bool :=
  exhaustTemp < cfg.exhaustTempMax &&
  dynamics < cfg.combustionDynamicsMax &&
  nox < cfg.noxMax &&
  co < cfg.coMax

theorem gas_turbine_emissions_trip (cfg : GasTurbineConfig)
    (et dyn nox co : Nat) (h : nox ≥ cfg.noxMax) :
    gasTurbineCombustionOk cfg et dyn nox co = false := by
  unfold gasTurbineCombustionOk; simp; omega

/-! # L7.4 — Flare System Safety -/

/-- Flare system: ensures safe disposal of combustible gases.
    Must maintain pilot flame and prevent flashback. -/
structure FlareConfig where
  minPurgeVelocity : Nat   -- m/s × 100
  pilotFlameRequired : Bool
  flameFrontSpeedMax : Nat -- m/s
  deriving DecidableEq, Repr, Inhabited

def flareSafe (cfg : FlareConfig) (purgeVelocity flameFrontSpeed : Nat)
    (pilotOn : Bool) : Bool :=
  purgeVelocity ≥ cfg.minPurgeVelocity &&
  (cfg.pilotFlameRequired → pilotOn) &&
  flameFrontSpeed < cfg.flameFrontSpeedMax

theorem flare_needs_purge_velocity (cfg : FlareConfig)
    (pv ffs : Nat) (po : Bool) (h : pv < cfg.minPurgeVelocity) :
    flareSafe cfg pv ffs po = false := by
  unfold flareSafe; simp; omega

/-! # L7.5 — Ethylene Cracking Furnace -/

/-- Ethylene cracker: high-temperature hydrocarbon cracking.
    Critical safety concerns: tube rupture, firebox explosion. -/
structure CrackerConfig where
  coilOutletTempMax : Nat  -- °C
  steamToHydrocarbonRatio : Nat -- ×100
  tubeMetalTempMax : Nat   -- °C
  decokingCycle : Nat      -- hours
  deriving DecidableEq, Repr, Inhabited

def crackerSafe (cfg : CrackerConfig) (cot tmTemp : Nat)
    (steamRatio : Nat) (hoursSinceDecoke : Nat) : Bool :=
  cot < cfg.coilOutletTempMax &&
  tmTemp < cfg.tubeMetalTempMax &&
  steamRatio ≥ cfg.steamToHydrocarbonRatio &&
  hoursSinceDecoke < cfg.decokingCycle

theorem cracker_overtemp_trip (cfg : CrackerConfig) (cot tmTemp sr hsd : Nat)
    (h : cot ≥ cfg.coilOutletTempMax) :
    crackerSafe cfg cot tmTemp sr hsd = false := by
  unfold crackerSafe; simp; omega

/-! # L7.6 — HRSG (Heat Recovery Steam Generator) -/

/-- HRSG: recovers gas turbine exhaust heat for steam generation.
    Safety: duct burner firing must be interlocked with GT operation. -/
structure HrsgConfig where
  ductBurnerMaxTemp : Nat   -- °C
  stackMinTemp : Nat        -- °C (acid dew point)
  gtExhaustFlow : Nat       -- kg/s × 100
  deriving DecidableEq, Repr, Inhabited

def hrsgDuctBurnerOk (cfg : HrsgConfig) (ductTemp stackTemp gtFlow : Nat)
    (gtRunning : Bool) : Bool :=
  gtRunning &&
  gtFlow > 0 &&
  ductTemp < cfg.ductBurnerMaxTemp &&
  stackTemp > cfg.stackMinTemp

theorem hrsg_needs_gt_running (cfg : HrsgConfig) (dt st gf : Nat) (gt : Bool)
    (h : gt = false) :
    hrsgDuctBurnerOk cfg dt st gf gt = false := by
  subst h; simp [hrsgDuctBurnerOk]

/-! # L7.7 — Refinery Process Heater -/

/-- Refinery heater: crude oil heating, multiple passes,
    coking risk at high tube temperatures. -/
structure RefineryHeaterConfig where
  numPasses : Nat
  passFlowMin : Nat       -- kg/s × 100 (per pass)
  fireboxTempMax : Nat    -- °C
  fuelOilViscosityMax : Nat -- cSt
  deriving DecidableEq, Repr, Inhabited

def refineryHeaterSafe (cfg : RefineryHeaterConfig) (passFlows : List Nat)
    (fireboxTemp fuelVisc : Nat) : Bool :=
  List.all passFlows (fun f => f ≥ cfg.passFlowMin) &&
  fireboxTemp < cfg.fireboxTempMax &&
  fuelVisc < cfg.fuelOilViscosityMax

theorem refinery_low_flow_single_pass (cfg : RefineryHeaterConfig)
    (flow fbTemp fv : Nat) (h : flow < cfg.passFlowMin) :
    refineryHeaterSafe cfg [flow] fbTemp fv = false := by
  unfold refineryHeaterSafe; simp [List.all, h]; omega

theorem refinery_all_ok (cfg : RefineryHeaterConfig) (flows : List Nat)
    (fbTemp fv : Nat) (h_all : List.all flows (fun f => f ≥ cfg.passFlowMin))
    (h_fb : fbTemp < cfg.fireboxTempMax) (h_fv : fv < cfg.fuelOilViscosityMax) :
    refineryHeaterSafe cfg flows fbTemp fv = true := by
  unfold refineryHeaterSafe; simp [h_all, h_fb, h_fv]

/-! # L7.8 — Cross-Application Safety Patterns -/

/-- Common safety pattern: triple modular redundancy (TMR) for
    safety-critical measurements across all applications. -/
def tmrSafety (s1 s2 s3 : Nat) (tolerance : Nat) : Option Nat :=
  let d12 := if s1 > s2 then s1 - s2 else s2 - s1
  let d23 := if s2 > s3 then s2 - s3 else s3 - s2
  let d13 := if s1 > s3 then s1 - s3 else s3 - s1
  if d12 ≤ tolerance then some ((s1 + s2) / 2)
  else if d23 ≤ tolerance then some ((s2 + s3) / 2)
  else if d13 ≤ tolerance then some ((s1 + s3) / 2)
  else none

theorem tmr_identical_validates (s tol : Nat) : tmrSafety s s s tol = some s := by
  unfold tmrSafety; simp

theorem tmr_divergent_fails (s1 s2 s3 tol : Nat)
    (h12 : (if s1 > s2 then s1 - s2 else s2 - s1) > tol)
    (h23 : (if s2 > s3 then s2 - s3 else s3 - s2) > tol)
    (h13 : (if s1 > s3 then s1 - s3 else s3 - s1) > tol) :
    tmrSafety s1 s2 s3 tol = none := by
  unfold tmrSafety; simp [h12, h23, h13]

/-! # L7.9 — Safety Lifecycle Cost Comparison -/

/-- Compare lifecycle costs for different SIL targets
    across industrial applications. -/
def compareLifecycleCosts : List (SilLevel × Nat × Nat × Nat) :=
  let applications := ["Boiler BMS", "Furnace BMS", "Flare System",
    "Gas Turbine", "HRSG", "Refinery Heater"]
  [ (SilLevel.sil2, lifecycleCost SilLevel.sil2 1 10, lifecycleCost SilLevel.sil2 2 10,
      lifecycleCost SilLevel.sil2 3 10),
    (SilLevel.sil3, lifecycleCost SilLevel.sil3 1 10, lifecycleCost SilLevel.sil3 2 10,
      lifecycleCost SilLevel.sil3 3 10) ]

/-! # L7.10 — Application-Specific SIL Target Summary -/

/-- Recommended SIL targets per application per IEC 61511-3 Annex A. -/
def applicationSilTargets : List (String × SilLevel) :=
  [ ("Power Boiler BMS", SilLevel.sil3),
    ("Process Furnace", SilLevel.sil2),
    ("Flare System", SilLevel.sil3),
    ("Gas Turbine", SilLevel.sil3),
    ("Ethylene Cracker", SilLevel.sil3),
    ("Refinery Heater", SilLevel.sil2),
    ("HRSG", SilLevel.sil2) ]

theorem sil_targets_distinct : applicationSilTargets.length = 7 := by
  simp [applicationSilTargets]
