# Course Tree — mini-fire-gas-fgs-system

## Prerequisite Knowledge Dependencies

```
mini-fire-gas-fgs-system
├── mini-iec61508-functional-safety (SIL, PFD, voting, lifecycle)
├── mini-sis-architecture-1oo1-1oo2-2oo3 (voting architectures)
├── mini-sil-level-determination-lopa (LOPA risk assessment)
├── mini-industrial-measurement-actuator (sensors and actuators)
├── mini-industrial-communication-protocol (FGS communication)
└── fundamentals:
    ├── Probability theory (binomial, Markov)
    ├── Fluid dynamics (dispersion, ceiling jet)
    ├── Thermodynamics (fire growth, heat transfer)
    ├── Analytic geometry (FOV, coverage cones)
    └── Control theory (feedback loop: detect-decision-action)
```

## Internal Dependency Graph

```
fgs_detector.h/c ───────────── (foundation: all types and basic operations)
   ├── fgs_voting.h/c ─────── (depends on detector types/states)
   ├── fgs_alarm.h/c ──────── (depends on detector types/states)
   ├── fgs_suppression.h/c ── (independent + detector types)
   ├── fgs_cause_effect.h/c ─ (depends on all above)
   ├── fgs_coverage.h/c ───── (depends on detector geometry)
   ├── fgs_dispersion.h/c ─── (independent gas physics)
   ├── fgs_response.h/c ───── (depends on detector, fire, dispersion)
   ├── fgs_system.h/c ─────── (integrates all subsystems)
   └── fgs_risk.h/c ───────── (depends on system + LOPA concepts)
```

## Key Reference Textbooks

| Topic | Reference |
|-------|-----------|
| FGS Engineering | ISA TR 84.00.07:2018 — Fire and Gas System Effectiveness |
| Fire Detection | NFPA 72:2022 — National Fire Alarm and Signaling Code |
| Fire Suppression | NFPA 15 (Water), NFPA 12 (CO2), NFPA 2001 (Clean Agent) |
| Gas Dispersion | Turner (1970), Britter & McQuaid (1988) |
| Fire Dynamics | SFPE Handbook of Fire Protection Engineering, 5th Ed. |
| Alarm Management | ISA 18.2:2016, EEMUA 191 |
| Functional Safety | IEC 61508:2010, IEC 61511:2016 |
| Risk Assessment | CCPS LOPA (AIChE, 2001), UK HSE ALARP |
