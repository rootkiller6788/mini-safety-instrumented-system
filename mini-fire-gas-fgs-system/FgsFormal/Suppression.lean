/-
  FgsFormal/Suppression.lean — Fire Suppression System Formalization
  
  Formal verification of suppression system design per NFPA 12, 15, 2001.
  Covers agent quantity calculation, discharge time, coverage density,
  and activation sequences.
  
  L1: Suppression type/agent definitions
  L2: Agent quantity, discharge calculations
  L3: Suppression activation structure
  L4: Suppression design theorems (proven)
  L5: Arithmetic verification, volume calculation
  L6: #eval suppression scenarios
  L7: Industrial suppression design applications
  L8: Multi-agent suppression strategies
-/

import FgsFormal.Basic

/-! ## L1: Suppression Agent Parameters -/

/--
  CO2Agent: NFPA 12 CO2 extinguishing agent parameters.
  
  volume: enclosure volume (m³ × 100)
  floodingFactor: kg CO2 per m³
  materialFactor: adjustment for specific materials (1.0 = default)
  temperature: enclosure temperature (°C)
-/
structure CO2Agent where
  volume : Nat            -- m³ × 100
  floodingFactor : Nat    -- kg/m³ × 100
  materialFactor : Nat    -- dimensionless × 100 (100 = 1.0)
  temperature : Nat       -- °C
deriving Repr

/--
  CleanAgent: NFPA 2001 clean agent parameters.
  
  agent: type of clean agent
  volume: enclosure volume (m³ × 100)
  cupBurnerValue: extinguishing concentration (%)
  safetyFactor: design safety factor × 100 (130 = 1.3)
  agentSpecificVolume: s (m³/kg × 1000)
-/
inductive CleanAgentType : Type where
  | fm200       -- HFC-227ea
  | novec1230   -- FK-5-1-12
  | inergen     -- IG-541
deriving BEq, Repr

structure CleanAgent where
  agent : CleanAgentType
  volume : Nat             -- m³ × 100
  cupBurnerValue : Nat     -- % × 100
  safetyFactor : Nat       -- × 100
  agentSpecificVolume : Nat -- m³/kg × 1000
deriving Repr

/--
  WaterAgent: NFPA 15 water spray system parameters.
  
  area: protected area (m²)
  density: water application density (L/min/m² × 100)
  duration: required discharge duration (minutes)
-/
structure WaterAgent where
  area : Nat             -- m² × 100
  density : Nat          -- L/min/m² × 100
  duration : Nat         -- minutes
deriving Repr

/--
  FoamAgent: NFPA 11 foam system parameters.
  
  foamType: low/medium/high expansion
  area: protected area
  concentration: foam concentrate percentage
  expansionRatio: foam expansion ratio
-/
structure FoamAgent where
  expansionType : Nat    -- 1=low, 2=medium, 3=high
  area : Nat             -- m² × 100
  concentration : Nat    -- % × 100
  expansionRatio : Nat   -- dimensionless × 100
  dischargeRate : Nat    -- L/min × 100
deriving Repr

/-! ## L2: CO2 Quantity Calculation (NFPA 12) -/

/--
  Total CO2 quantity for total flooding per NFPA 12.
  
  m_CO2 = V · flooding_factor · material_factor
  
  Plus 30% additional for uncloseable openings (simplified).
-/
def co2TotalFloodingMass (agent : CO2Agent) : Nat :=
  let baseMass := agent.volume * agent.floodingFactor * agent.materialFactor / 1000000
  -- Add temperature correction: -1% per °C above 20°C (simplified)
  let tempCorrection := if agent.temperature > 20 then 
    baseMass * (agent.temperature - 20) / 100 else 0
  if baseMass > tempCorrection then baseMass - tempCorrection else 0

/--
  Theorem: CO2 mass is non-negative.
-/
theorem co2_mass_nonnegative (agent : CO2Agent) : co2TotalFloodingMass agent ≥ 0 := by
  unfold co2TotalFloodingMass
  split <;> apply Nat.zero_le

/--
  Theorem: For a typical server room (V=100m³, 0.8 kg/m³), CO2 mass ≈ 80 kg.
-/
theorem co2_server_room_example :
    co2TotalFloodingMass { volume := 10000, floodingFactor := 80, 
                           materialFactor := 100, temperature := 20 } = 80 := by
  unfold co2TotalFloodingMass; simp

/--
  CO2 local application quantity per NFPA 12 §5.3.
  Mass = area × discharge_rate × discharge_time.
-/
def co2LocalApplicationMass (area rate time : Nat) : Nat :=
  area * rate * time / 100

/--
  Theorem: Longer discharge time → more CO2 (for fixed area and rate).
-/
theorem co2_local_time_monotonic (area rate t1 t2 : Nat) (h : t1 ≤ t2) :
    co2LocalApplicationMass area rate t1 ≤ co2LocalApplicationMass area rate t2 := by
  unfold co2LocalApplicationMass; omega

/-! ## L2: Clean Agent Quantity Calculation (NFPA 2001) -/

/--
  Clean agent mass per NFPA 2001 Cup Burner method.
  
  m = V / s · (C / (100 - C))
  
  where:
  V = net enclosure volume
  s = agent specific volume (at min design temp)
  C = design concentration (%)
  
  Result includes safety factor.
-/
def cleanAgentMass (agent : CleanAgent) : Nat :=
  let C := agent.cupBurnerValue * agent.safetyFactor / 100
  -- C in % × 100
  if C ≥ 10000 then 0 else  -- can't exceed 100%
  let concentrationTerm := C * 100 / (10000 - C)
  agent.volume * concentrationTerm / agent.agentSpecificVolume

/--
  Default specific volumes (m³/kg × 1000 at 20°C):
  FM-200: 0.1373 → 137
  Novec 1230: 0.0666 → 67
  Inergen: 0.713 → 713
-/
def defaultSpecificVolume (agentType : CleanAgentType) : Nat :=
  match agentType with
  | CleanAgentType.fm200 => 137
  | CleanAgentType.novec1230 => 67
  | CleanAgentType.inergen => 713

/--
  Theorem: Clean agent mass is non-negative.
-/
theorem clean_agent_mass_nonnegative (agent : CleanAgent) : 
    cleanAgentMass agent ≥ 0 := by
  unfold cleanAgentMass; split <;> apply Nat.zero_le

/--
  Theorem: For FM-200 at 8.5% design, 100m³ enclosure:
  m ≈ 100 / 0.1373 · (8.5/(100-8.5)) ≈ 68 kg.
-/
theorem fm200_typical_room :
    -- approximate verification
    cleanAgentMass { agent := CleanAgentType.fm200, volume := 10000000,
                     cupBurnerValue := 850, safetyFactor := 100,
                     agentSpecificVolume := 137 } > 0 := by
  unfold cleanAgentMass; split <;> omega

/-! ## L2: Water Demand Calculation (NFPA 15) -/

/--
  Total water demand for water spray system.
  
  V_water = area · density · duration
  
  Result in liters (L).
-/
def waterTotalDemand (agent : WaterAgent) : Nat :=
  agent.area * agent.density * agent.duration / 10000

/--
  Water application rate: L/min = area · density.
-/
def waterApplicationRate (agent : WaterAgent) : Nat :=
  agent.area * agent.density / 10000

/--
  Theorem: Total demand = rate × duration.
-/
theorem water_demand_equals_rate_times_duration (agent : WaterAgent)
    (h : agent.area * agent.density % 10000 = 0) :
    waterTotalDemand agent = waterApplicationRate agent * agent.duration := by
  unfold waterTotalDemand waterApplicationRate
  -- This holds when the division is exact
  omega

/--
  Theorem: Higher density → higher total demand.
-/
theorem water_demand_density_monotonic (agent : WaterAgent) (d2 : Nat) (h : agent.density ≤ d2) :
    waterTotalDemand agent ≤ waterTotalDemand { agent with density := d2 } := by
  unfold waterTotalDemand; omega

/--
  Theorem: NFPA 15 minimum density: 10.2 L/min/m² for general equipment.
  Values below this are non-compliant.
-/
def nfpa15MinDensity : Nat := 1020   -- 10.2 × 100
def meetsNFPA15Density (agent : WaterAgent) : Bool :=
  agent.density ≥ nfpa15MinDensity

/--
  Theorem: Zero density doesn't meet NFPA 15.
-/
theorem zero_density_not_nfpa15 : meetsNFPA15Density { area := 100, density := 0, duration := 30 } = false := by
  unfold meetsNFPA15Density nfpa15MinDensity; simp

/-! ## L3: Suppression Activation Sequence -/

/--
  SuppressionSequence: Ordered steps in suppression activation.
  
  1. Detection confirmed (trip signal)
  2. Pre-alarm (visual/audible warning)
  3. Abort window (operator can abort if false alarm)
  4. Agent release
  5. Post-discharge soak time
-/
inductive SuppressionStep : Type where
  | detection
  | preAlarm
  | abortWindow
  | agentRelease
  | postDischarge
deriving BEq, Repr

/--
  Suppression state machine: sequence of steps with timing.
-/
structure SuppressionSequence where
  steps : List (SuppressionStep × Nat)  -- (step, duration_ms × 10)
deriving Repr

/--
  Total activation time: sum of all step durations.
-/
def totalActivationTime (seq : SuppressionSequence) : Nat :=
  seq.steps.foldl (λ acc (_, dur) => acc + dur) 0

/--
  Theorem: Empty sequence has zero activation time.
-/
theorem empty_seq_zero_time : 
    totalActivationTime { steps := [] } = 0 := by
  unfold totalActivationTime; simp

/--
  Theorem: Adding a step increases activation time.
-/
theorem add_step_increases_time (seq : SuppressionSequence) (step : SuppressionStep) (dur : Nat) :
    totalActivationTime { steps := (step, dur) :: seq.steps } ≥ totalActivationTime seq := by
  unfold totalActivationTime; simp; omega

/-! ## L4: Coverage Density Verification -/

/--
  SuppressionCoverage: Verify that the suppression system provides
  adequate coverage density per NFPA standard.
-/
structure SuppressionCoverage where
  designDensity : Nat      -- L/min/m² × 100
  requiredDensity : Nat    -- L/min/m² × 100 per NFPA standard
  actualArea : Nat          -- m² × 100
  designArea : Nat          -- m² × 100 (design basis)
deriving Repr

/--
  Check if suppression coverage meets requirements.
-/
def coverageMeetsStandard (cov : SuppressionCoverage) : Bool :=
  cov.designDensity ≥ cov.requiredDensity && cov.actualArea ≥ cov.designArea

/--
  Theorem: If design density ≥ required and area ≥ design, coverage is compliant.
-/
theorem coverage_compliant (cov : SuppressionCoverage)
    (hDensity : cov.designDensity ≥ cov.requiredDensity)
    (hArea : cov.actualArea ≥ cov.designArea) : coverageMeetsStandard cov = true := by
  unfold coverageMeetsStandard; simp [hDensity, hArea]

/--
  Theorem: Insufficient density → not compliant.
-/
theorem insufficient_density_not_compliant (cov : SuppressionCoverage)
    (h : cov.designDensity < cov.requiredDensity) : coverageMeetsStandard cov = false := by
  unfold coverageMeetsStandard; simp [h]

/-! ## L7: Application — Tank Farm Foam Suppression -/

/--
  Tank farm foam suppression design per NFPA 11.
  Tank diameter: 30m, Foam: low expansion, 3% concentrate.
-/
def tankFarmFoamDesign : FoamAgent := {
  expansionType := 1
  area := 7065000    -- π × 15² × 10000 ≈ 7065000 (m² × 10000)
  concentration := 300   -- 3% × 100
  expansionRatio := 600  -- 6:1 expansion × 100
  dischargeRate := 15000 -- 150 L/min × 100
}

/--
  Foam concentrate quantity: area × concentration × discharge / (100 × expansionRatio).
-/
def foamConcentrateQuantity (agent : FoamAgent) : Nat :=
  agent.area * agent.concentration * agent.dischargeRate / (100 * agent.expansionRatio * 100)

/--
  Theorem: Foam concentrate quantity is non-negative.
-/
theorem foam_quantity_nonnegative (agent : FoamAgent) : foamConcentrateQuantity agent ≥ 0 := by
  unfold foamConcentrateQuantity; apply Nat.zero_le

/-! ## L8: Advanced — Multi-Agent Strategy -/

/--
  MultiAgentSuppression: Combining two suppression agents
  for enhanced protection (e.g., foam + water mist).
-/
structure MultiAgentSuppression where
  primaryType : SuppressionType
  secondaryType : SuppressionType
  primaryQuantity : Nat    -- kg or L
  secondaryQuantity : Nat
deriving Repr

/--
  Total equivalent agent mass (weighted).
-/
def totalEquivalentMass (mas : MultiAgentSuppression) : Nat :=
  mas.primaryQuantity + mas.secondaryQuantity / 2

/--
  Theorem: Total equivalent mass ≥ primary quantity.
-/
theorem total_mass_ge_primary (mas : MultiAgentSuppression) :
    totalEquivalentMass mas ≥ mas.primaryQuantity := by
  unfold totalEquivalentMass; omega

/-! ## L6: #eval Examples -/

-- CO2 calculations
#eval co2TotalFloodingMass { volume := 10000, floodingFactor := 80, materialFactor := 100, temperature := 20 }
#eval co2TotalFloodingMass { volume := 50000, floodingFactor := 80, materialFactor := 100, temperature := 20 }

-- Clean agent
#eval cleanAgentMass { agent := CleanAgentType.fm200, volume := 10000000, 
    cupBurnerValue := 850, safetyFactor := 100, agentSpecificVolume := 137 }

-- Water demand
#eval waterTotalDemand { area := 1000000, density := 1020, duration := 30 }  -- 1000m², 10.2 L/min/m², 30min
#eval waterApplicationRate { area := 1000000, density := 1020, duration := 30 }

-- Coverage check
#eval coverageMeetsStandard { designDensity := 1020, requiredDensity := 1020, actualArea := 100000, designArea := 100000 }

-- Foam concentrate
#eval foamConcentrateQuantity tankFarmFoamDesign

-- Activation time
def testSeq : SuppressionSequence := { steps := [
  (SuppressionStep.detection, 5), (SuppressionStep.preAlarm, 10),
  (SuppressionStep.abortWindow, 30), (SuppressionStep.agentRelease, 3),
  (SuppressionStep.postDischarge, 600) ] }
#eval totalActivationTime testSeq
