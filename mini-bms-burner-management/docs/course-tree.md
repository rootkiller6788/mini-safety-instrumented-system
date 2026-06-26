# BMS — Course Dependency Tree

## Prerequisites (What You Must Know Before This Module)

```
mini-bms-burner-management
├── 1. mini-pid-control-engineering         (combustion control fundamentals)
├── 4. mini-plc-iec61131-fundamentals       (PLC scan cycle, SFC, DETT wiring)
├── 9. mini-industrial-communication-protocol (Modbus/HART for field devices)
└── 10. mini-safety-instrumented-system      (SIL concepts, IEC 61508/61511 overview)
```

## Module Dependencies (Internal)

```
bms_core.h ─────────────────────────────────────────────
  │                                                      │
  ├─► bms_safety.h ─► bms_sequence.h                     │
  │       │               │                              │
  │       │               └─► src/bms_sequence.c         │
  │       │                                              │
  │       ├─► bms_sil.h ─► src/bms_sil.c                 │
  │       │                                              │
  │       └─► bms_diagnostics.h ─► src/bms_diagnostics.c │
  │                                                      │
  └─► src/bms_core.c (calls bms_execute_master_fuel_trip)│
                                                         │
src/bms_fuel_skid.c (standalone, uses bms_core types)    │
```

## Knowledge Dependency Graph

```
Level 1: Definitions
  ├── BMS, flame signal, purge, fuel pressure
  ├── SIL, SIF, PFDavg, RRF, SFF, HFT
  └── Lockout codes, DETT philosophy
      │
Level 2: Core Concepts  
  ├── Flame discrimination (hysteresis)
  ├── Permissive chains (start + run)
  ├── Pre/post purge, TFI
  ├── Hot restart criteria
  ├── Double-block-and-bleed
  └── Safe state determination
      │
Level 3: Engineering Structures
  ├── DES supervisor (10-state FSM)
  ├── Voting architectures (5 patterns)
  ├── Diagnostic record types
  ├── SIF reliability model
  └── Fuel skid configuration
      │
Level 4: Engineering Laws
  ├── NFPA 85 §4.6 (sequence + permissives)
  ├── NFPA 85 §5 (safeguards + MFT)
  ├── IEC 61508-6 Annex B (PFDavg equations)
  ├── IEC 61508-2 Table 3 (HFT constraints)
  └── ISA-TR84.00.02 (SIL verification)
      │
Level 5: Algorithms
  ├── Hysteresis discrimination
  ├── Flicker band energy (RMS + IIR)
  ├── PFDavg for 1oo1/1oo2/2oo2/2oo3/1oo3
  ├── CUSUM change detection
  ├── Bayesian fault update
  ├── Markov steady-state failure
  ├── Wobbe Index compensation
  └── Orifice flow estimation
      │
Level 6: Canonical Problems
  ├── Cold-start sequence (OFF → RUN)
  ├── Emergency shutdown (LWCO scenario)
  ├── SIL determination for BMS SIF
  ├── Controlled shutdown (RUN → OFF)
  ├── Hot restart after flame-out
  └── Fuel skid tightness testing
      │
Level 7: Applications
  ├── API RP 556 fuel gas skid
  ├── EPA GHG emissions tracking
  ├── AGA No. 3 orifice metering
  ├── Boiler LWCO protection
  └── Combustion efficiency optimisation
      │
Level 8: Advanced
  ├── Bayesian reliability (dynamic PFDavg)
  ├── Markov models (steady-state availability)
  ├── Fuzzy flame quality index
  └── CUSUM for predictive degradation detection
      │
Level 9: Frontiers (documented)
  ├── Digital twin for BMS
  ├── IT/OT convergence
  ├── RL-based autonomous optimisation
  ├── Industrial 5G telemetry
  └── Zero-trust cybersecurity
```

## What Depends on This Module

```
mini-bms-burner-management ──►
  ├── 18. mini-industrial-ai-control-fusion   (ML-based flame detection)
  ├── 19. mini-control-system-cybersecurity   (BMS as IEC 62443 target)
  └── 15. mini-batch-process-control-isa88    (batch recipe safety interlocks)
```
