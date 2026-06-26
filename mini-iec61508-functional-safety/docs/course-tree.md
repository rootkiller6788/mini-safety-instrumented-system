# Course Tree — mini-iec61508-functional-safety

## Prerequisite Dependencies

```
Probability & Statistics
    ├── Failure rate models (λ)
    ├── Exponential distribution F(t) = 1 - exp(-λt)
    └── Lognormal distribution (λ uncertainty)
            │
Reliability Engineering          Control Engineering
    ├── Reliability block diagrams    ├── Feedback loops
    ├── FTA (Fault Tree Analysis)     └── PID control (trip vs. modulate)
    └── Markov models                         │
            │                                 │
            └─────────┬───────────────────────┘
                      │
              ┌───────▼────────┐
              │ IEC 61508      │
              │ Functional     │
              │ Safety         │
              └───────┬────────┘
                      │
        ┌─────────────┼─────────────┐
        │             │             │
   IEC 61511      IEC 62061    ISO 13849
   (Process)      (Machinery)  (Safety parts)
```

## Module Dependencies Within This Project

This module (10. mini-safety-instrumented-system) depends on:
- **0. mini-industrial-measurement-actuator**: Sensor/actuator failure models
- **1. mini-pid-control-engineering**: Control vs. safety distinction
- **4. mini-plc-iec61131-fundamentals**: Safety PLC architecture
- **9. mini-industrial-communication-protocol**: Safety communication (PROFIsafe)

## Forward Dependencies

This module is a prerequisite for:
- **19. mini-control-system-cybersecurity**: Safety-security integration
- Advanced process safety modules
