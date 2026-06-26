# Course Tree — mini-sis-proof-test-sif-verification

## Prerequisites
This module depends on knowledge from:

1. **Control Engineering Fundamentals**
   - Basic probability and statistics (failure rates, distributions)
   - Differential calculus (optimization, rate of change)
   - Linear algebra (trend analysis, regression)

2. **Safety Instrumented Systems Basics** (mini-iec61508-functional-safety)
   - SIL levels and PFD/PFH metrics
   - Voting architectures (MooN)
   - IEC 61508 / IEC 61511 framework
   - Common cause failures (beta factor)

3. **Process Control Engineering**
   - Process safety time concepts
   - Final element types (valves, actuators)
   - Sensor technologies (pressure, level, flow)

## Knowledge Dependency Tree

```
Probability Theory
  └─ Failure Rate Concepts (lambda, MTTF, MTTR)
       ├─ PFD_avg / PFH Formulas
       │    ├─ Proof Test Interval Optimization  [THIS MODULE]
       │    ├─ Proof Test Coverage Modeling     [THIS MODULE]
       │    └─ PST Effectiveness Analysis        [THIS MODULE]
       ├─ Voting Architectures
       │    ├─ Staggered Testing Strategy        [THIS MODULE]
       │    └─ HFT and Architectural Constraints [THIS MODULE]
       └─ Cost-Benefit Analysis (NPV, ALARP)
            └─ Economic Optimization of TI       [THIS MODULE]

IEC 61508 Framework
  └─ IEC 61511 Process Sector
       ├─ SIF Verification Checklist             [THIS MODULE]
       ├─ Verification Report Requirements       [THIS MODULE]
       └─ Proof Test Documentation              [THIS MODULE]

ISA Standards
  └─ ISA-TR96.05.01 (Partial Stroke Testing)
       └─ PST DC Models and Trend Analysis       [THIS MODULE]
```

## Downstream Dependencies
Modules that depend on this one:
- mini-sis-architecture-1oo1-1oo2-2oo3 (architecture-specific analysis)
- mini-bms-burner-management (proof test scheduling for BMS)
- mini-emergency-shutdown-esd-system (ESD proof test procedures)
- mini-fire-gas-fgs-system (FGS detector proof testing)
