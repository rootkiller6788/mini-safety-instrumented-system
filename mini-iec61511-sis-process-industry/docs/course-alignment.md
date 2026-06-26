# Course Alignment — mini-iec61511-sis-process-industry

## Nine-School Curriculum Mapping

### MIT
- **6.302 Feedback Systems**: SIF as feedback safety loop; stability margins for SIS
- **2.171 Digital Control**: Voting architectures as digital redundancy schemes

### Stanford
- **ENGR205 Process Control**: Process hazard analysis → SIF design flow
- **EE392 Industrial AI**: Markov models for predictive reliability

### Berkeley
- **ME233 Advanced Control**: State-space reliability models (Markov chains)
- **EE C128 Mechatronics**: Sensor redundancy and voting logic

### CMU
- **24-677 Advanced Control Systems**: Architectural constraints verification
- **18-771 Linear Systems**: Transition rate matrix analysis

### Georgia Tech
- **ECE 6550 Nonlinear Control**: Common cause failure modeling (beta factor)
- **AE 6530 Optimal Estimation**: RK4 integration for transient reliability

### Purdue
- **ECE 602 Lumped Systems**: Lumped-parameter Markov models
- **ME 575 Industrial Control**: Process industry SIS design lifecycle

### RWTH Aachen
- **Industrial Control Systems**: IEC 61511 practical application
- **PLC/SCADA Engineering**: Safety PLC configuration and SIL verification

### Tsinghua
- **Process Control Engineering**: Process hazard analysis (HAZOP)
- **Industrial Internet**: Digital twin for SIS monitoring

### ISA/IEC Standards
- **IEC 61511-1:2016**: Primary reference — all clauses
- **IEC 61511-2:2016**: Hardware requirements (partial implementation)
- **IEC 61511-3:2016**: Guidance (LOPA examples)
- **IEC 61508-2:2010**: Architectural constraints (Tables 2 & 3)
- **IEC 61508-6:2010**: PFD_avg formulas (Annex B)

## Key Textbook Alignment

| Textbook | Module Coverage |
|----------|----------------|
| Gruhn & Cheddie — Safety Instrumented Systems (2006) | Full SIS design lifecycle, PFD calculations |
| IEC 61511-1:2016 | All clauses implemented in code |
| IEC 61508-6:2010 Annex B | All simplified PFD equations implemented |
| exida SERH | Default failure rate data used throughout |
