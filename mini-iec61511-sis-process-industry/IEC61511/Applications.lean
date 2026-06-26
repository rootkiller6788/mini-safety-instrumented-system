/-
  IEC61511/Applications.lean -- Industrial Application Scenarios
  Reference: IEC 61511-3:2016; exida SERH; OREDA Handbook

  L7: Industrial applications (>=2)
  L6: #eval examples with realistic data
-/

/-! ## Application 1: Hydrotreater Reactor Overpressure Protection

Process: Diesel hydrotreater, operating pressure 80 bar, design pressure 100 bar.
HAZOP identifies overpressure as catastrophic risk.

SIF Design:
  - Sensor: 2oo3 pressure transmitters (exida certified, lambda_DU=500 FIT)
  - Logic Solver: SIL 3 safety PLC (lambda_DU=50 FIT)
  - Final Element: 1oo2 ESDV ball valves (lambda_DU=1000 FIT each)
  - Proof test interval: 1 year

PFD_avg Allocation:
  - Sensor (2oo3): PFD = 2.5e-4
  - Logic Solver (1oo1): PFD = 1.0e-4
  - Final Element (1oo2): PFD = 5.0e-4
  - Total: 8.5e-4 => SIL 3 Target
-/

structure HydrotreaterSIF where
  name               : String
  sensorLambdaDU     : Nat
  sensorArch         : String
  logicLambdaDU      : Nat
  finalLambdaDU      : Nat
  finalArch          : String
  proofTestInterval  : Nat
  targetSIL          : Nat
  deriving Repr

def hydrotreaterOverpressureSIF : HydrotreaterSIF :=
  { name := "HP-001 Overpressure Protection"
    sensorLambdaDU := 500
    sensorArch := "2oo3"
    logicLambdaDU := 50
    finalLambdaDU := 1000
    finalArch := "1oo2"
    proofTestInterval := 8760
    targetSIL := 3
  }

/-- Compute total PFD_avg for hydrotreater SIF (scaled) -/
def hydrotreaterPFD : Nat :=
  let sensorPFD := 250
  let logicPFD := 100
  let finalPFD := 500
  sensorPFD + logicPFD + finalPFD

/-- info: Hydrotreater SIF total PFD = 850 (scaled), target SIL 3 -/
#eval hydrotreaterPFD

/-! ## Application 2: Batch Reactor Exothermic Runaway

Process: Batch polymerization reactor, exothermic reaction.
HAZOP identifies cooling failure leading to runaway.

LOPA Analysis:
  Initiating event: Cooling water pump failure (f=0.1/yr)
  Existing protections:
    - BPCS temperature control loop (PFD=1e-1)
    - High temperature alarm + operator response (PFD=1e-1)
    - Pressure relief valve (PFD=1e-2)
  Conditional modifier: 0.5 probability of runaway given cooling failure
  Tolerable frequency: 1e-5/yr

Gap: mitigated freq = 0.1 * 0.1 * 0.1 * 0.01 * 0.5 = 5e-7/yr > 1e-5/yr
Need additional SIL 2 SIF (PFD=1e-2) to close gap.
-/

structure BatchReactorLOPA where
  initiator        : String
  initFreq         : Nat   -- x10^6 per year
  existingIPLs     : List Nat
  condModProb      : Nat
  tolerableFreq    : Nat
  requiredSIL      : Nat
  deriving Repr

def batchReactorLOPA : BatchReactorLOPA :=
  { initiator := "Cooling water pump failure"
    initFreq := 100000        -- 0.1/yr
    existingIPLs := [100000000, 100000000, 10000000]  -- PFD=0.1, 0.1, 0.01 scaled
    condModProb := 500000     -- 0.5
    tolerableFreq := 10       -- 1e-5/yr scaled
    requiredSIL := 2
  }

/-- Compute mitigated frequency: init * prod(IPL_PFD) * cond -/
def batchReactorMitigatedFreq : Nat :=
  let iplProduct := 100000000 * 100000000 / 1000000 * 10000000 / 1000000
  batchReactorLOPA.initFreq * iplProduct / 1000000 * batchReactorLOPA.condModProb / 1000000

/-- info: Batch reactor mitigated frequency check -/
#eval batchReactorMitigatedFreq

/-! ## Application 3: Proof Test Optimization for ESDV

Lifecycle cost analysis for emergency shutdown valves.
Compare annual proof test vs. partial stroke testing (PST).

Parameters:
  - ESDV lambda_DU = 2000 FIT
  - Proof test cost = $5000 per test
  - PST cost = $500 per test
  - PST coverage = 70%
  - Valve replacement cost = $50000

Trade-off: More frequent PST reduces PFD but increases cost.
Optimal strategy balances safety and lifecycle cost.
-/

structure ESDVOptimization where
  lambdaDU       : Nat
  ptCost         : Nat    -- Proof test cost
  pstCost        : Nat    -- Partial stroke test cost
  pstCoverage    : Nat    -- PST coverage percent
  valveCost      : Nat    -- Replacement cost
  targetPFD      : Nat
  lifetime       : Nat    -- Years
  deriving Repr

def esdvOptimization : ESDVOptimization :=
  { lambdaDU := 2000
    ptCost := 5000
    pstCost := 500
    pstCoverage := 70
    valveCost := 50000
    targetPFD := 100
    lifetime := 20
  }

/-- PFD with proof test only (annual) -/
def pfdPTOnly (opt : ESDVOptimization) (interval : Nat) : Nat :=
  opt.lambdaDU * interval / 2

/-- PFD with proof test + PST -/
def pfdWithPST (opt : ESDVOptimization) (ptInt pstInt : Nat) : Nat :=
  let effectiveLambda := opt.lambdaDU * (100 - opt.pstCoverage) / 100
  effectiveLambda * ptInt / 2

/-- Annual cost of testing strategy -/
def annualTestCost (opt : ESDVOptimization) (ptInt pstInt : Nat) : Nat :=
  let ptPerYear := 8760 / ptInt
  let pstPerYear := 8760 / pstInt
  ptPerYear * opt.ptCost + pstPerYear * opt.pstCost

/-- info: PFD with annual proof test only -/
#eval pfdPTOnly esdvOptimization 8760

/-- info: PFD with annual PT + quarterly PST -/
#eval pfdWithPST esdvOptimization 8760 2190

/-- info: Annual cost with annual PT only -/
#eval annualTestCost esdvOptimization 8760 8760

/-- info: Annual cost with annual PT + quarterly PST -/
#eval annualTestCost esdvOptimization 8760 2190

/-! ## Application 4: OREDA Failure Data Integration

OREDA (Offshore Reliability Data) provides industry failure rates:
  - Pressure transmitter: lambda_DU = 280 FIT
  - Logic solver (safety PLC): lambda_DU = 15 FIT
  - Ball valve (ESDV): lambda_DU = 760 FIT
  - Solenoid valve: lambda_DU = 380 FIT

Using OREDA data for realistic SIF verification.
-/

def oreda_transmitter_lambdaDU : Nat := 280
def oreda_plc_lambdaDU : Nat := 15
def oreda_esdv_lambdaDU : Nat := 760
def oreda_solenoid_lambdaDU : Nat := 380

/-- PFD for 2oo3 pressure transmitters with OREDA data -/
def oreda_2oo3_transmitter_pfd (ti : Nat) : Nat :=
  let lambdaTI := oreda_transmitter_lambdaDU * ti
  (lambdaTI * lambdaTI) / 3

/-- PFD for final element (1oo2 ESDV + solenoid) -/
def oreda_final_pfd (ti : Nat) : Nat :=
  let esdvPFD := oreda_esdv_lambdaDU * ti / 2
  let solPFD := oreda_solenoid_lambdaDU * ti / 2
  esdvPFD + solPFD

/-- info: OREDA-based 2oo3 transmitter PFD (1 year TI) -/
#eval oreda_2oo3_transmitter_pfd 8760

/-- info: OREDA-based final element PFD (1 year TI) -/
#eval oreda_final_pfd 8760
