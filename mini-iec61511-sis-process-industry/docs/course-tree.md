# Course Tree — mini-iec61511-sis-process-industry

## Prerequisites

```
mini-iec61508-functional-safety
    └── IEC 61508 core concepts (SIL, SFF, HFT, architectural constraints)
    └── This module (mini-iec61511) builds on 61508 for process industry
```

## Dependency Graph (Internal)

```
iec61511_sil.h          ← No internal dependencies
iec61511_sif.h          ← depends on iec61511_sil.h
iec61511_pfdavg.h       ← depends on iec61511_sif.h
iec61511_lifecycle.h    ← depends on iec61511_sil.h
iec61511_lopa.h         ← depends on iec61511_sil.h
iec61511_voting.h       ← depends on iec61511_sil.h
iec61511_hazard.h       ← depends on iec61511_sil.h
iec61511_markov.h       ← standalone (no internal deps)
```

## Knowledge Dependency Tree

```
Probability Theory
    └── Failure Rate Concepts (lambda, MTBF, MTTF)
        └── SIL Level Determination (L1)
            └── SIF Definition (L2)
                ├── Voting Architectures (L3)
                │   └── PFD_avg Calculations (L5)
                │       └── SIF Verification (L6)
                ├── Architectural Constraints (L4)
                │   └── HFT/SFF Tables (L4)
                └── Markov Reliability Models (L8)
                    └── Transient PFD (L8)
            └── LOPA (L2/L5)
                └── Hazard Analysis (L6)
                    └── SIS Lifecycle (L2)
```

## Subsequent Modules

```
mini-iec61511-sis-process-industry
    ├── mini-sil-level-determination-lopa (SIL determination methods)
    ├── mini-sis-architecture-1oo1-1oo2-2oo3 (architecture-specific analysis)
    ├── mini-sis-proof-test-sif-verification (proof testing strategies)
    ├── mini-emergency-shutdown-esd-system (ESD application)
    ├── mini-fire-gas-fgs-system (F&G application)
    └── mini-bms-burner-management (BMS application)
```
