# Course Alignment — mini-fire-gas-fgs-system

## Nine-School Curriculum Mapping

| School | Course | FGS Coverage |
|--------|--------|-------------|
| **MIT** | 6.302 Feedback Systems | FGS as feedback: detect → decide → act loop |
| **Stanford** | ENGR205 Process Control | Safety instrumented functions in process design |
| **Berkeley** | ME233 Advanced Control | Detection–suppression as a safety control system |
| **CMU** | 24-677 Adv Ctrl Systems | Systematic FGS design and verification |
| **Georgia Tech** | ECE 6550 Nonlinear Control | Fire growth nonlinear dynamics (t² model) |
| **Purdue** | ME 575 Industrial Control | Industrial FGS design per ISA/NFPA standards |
| **RWTH Aachen** | Industrial Control Systems | German/EU FGS engineering per EN 54 / VdS |
| **Tsinghua** | Process Control Engineering | FGS design for petrochemical industry |
| **ISA/IEC** | ISA TR 84.00.07 / NFPA 72 | Complete FGS standard implementation |

## Standards Coverage

| Standard | Topics Covered | Implementation |
|----------|---------------|---------------|
| **NFPA 72:2022** | Detector spacing, coverage, alarm, C&E | fgs_detector, fgs_alarm, fgs_coverage |
| **NFPA 15:2022** | Water spray/deluge design | fgs_suppression (deluge) |
| **NFPA 12:2022** | CO2 extinguishing | fgs_suppression (CO2) |
| **NFPA 2001:2022** | Clean agent systems | fgs_suppression (clean agent) |
| **ISA 18.2:2016** | Alarm management | fgs_alarm (rationalization, flood) |
| **ISA TR 84.00.07:2018** | FGS system design | fgs_system (performance, SIL) |
| **IEC 61508:2010** | Functional safety | fgs_risk (SIL, RRF) |
| **IEC 61511:2016** | SIS for process industry | fgs_risk (LOPA) |
| **EN 54** | EU fire detection | fgs_detector (type classification) |
