# Mini Safety Instrumented System

A collection of **from-scratch, zero-dependency C implementations** of safety instrumented system (SIS) engineering theory for the process industry. Each module maps to real-world standards (IEC 61508 / IEC 61511 / NFPA 72 / ISA TR 84.00.07) and top-tier university safety-engineering curricula, translating safety lifecycle equations, PFDavg formulas, Markov models, voting architectures, and LOPA methodologies into runnable C code.

## Sub-Modules

| Sub-Module | Topics | Key Courses |
|------------|--------|-------------|
| [mini-bms-burner-management](mini-bms-burner-management/) | NFPA 85/86 burner sequences, flame detection (flicker/hysteresis), master fuel trip, purge timers, valve proving, SIL/PFDavg computation | MIT 2.57 (Energy Safety), NFPA 85/86 |
| [mini-emergency-shutdown-esd-system](mini-emergency-shutdown-esd-system/) | ESD state machine & zones, cause-effect matrices, partial stroke testing, trip logic, shutdown sequences, MooN voting architectures | MIT 16.863 (System Safety), IEC 61511-1 |
| [mini-fire-gas-fgs-system](mini-fire-gas-fgs-system/) | Fire/gas detector placement, gas dispersion modeling, cause-effect mapping, alarm/suppression logic, coverage/voting analysis, risk integration | NTNU TPK 4120, ISA TR 84.00.07 |
| [mini-iec61508-functional-safety](mini-iec61508-functional-safety/) | SIL definitions (1–4), safety lifecycle phases, CCF beta-factor, Markov models, diagnostic coverage, SIF/PFDavg formulas, HFT constraints | MIT 16.863, IEC 61508-1/2/6 |
| [mini-iec61511-sis-process-industry](mini-iec61511-sis-process-industry/) | HAZOP analysis, SIS safety lifecycle, SIF design & verification, LOPA integration, process-hazard PFDavg, Markov reliability | IEC 61511-1:2016, ABB/Emerson SIS guides |
| [mini-sil-level-determination-lopa](mini-sil-level-determination-lopa/) | Layer of Protection Analysis (LOPA), bowtie models, risk graphs, IPL enumeration, initiating-event frequency, consequence severity calibration, scenario analysis | CCPS LOPA (AIChemE), IEC 61511-3 Annex F |
| [mini-sis-architecture-1oo1-1oo2-2oo3](mini-sis-architecture-1oo1-1oo2-2oo3/) | 1oo1/1oo2/2oo2/2oo3 voting topologies, common-cause failure (CCF), Markov reliability models, spurious trip rate (STR), RBD comparison | IEC 61508-6 Annex B, Reliability Engineering |
| [mini-sis-proof-test-sif-verification](mini-sis-proof-test-sif-verification/) | Proof test core definitions, test coverage optimization, partial stroke testing (PST), SIF verification reports, PFDavg tracking over test intervals | IEC 61508-6 B.3, IEC 61511-1 §11.8 |

## Design Philosophy

- **Zero external dependencies** — pure C (C99/C11), only `libc` and `libm`
- **Self-contained modules** — each directory has its own `Makefile`, `include/`, `src/`, `examples/`, `demos/`, `tests/`
- **Standard-to-code mapping** — every module maps directly to IEC 61508 / IEC 61511 / NFPA / ISA clauses with explicit formula citations
- **Industrial relevance** — covers the full SIS safety lifecycle from hazard identification (HAZOP) through SIL determination (LOPA), architecture selection (voting), to proof testing and SIF verification

## Building

Each module is standalone. Navigate to a module directory and run:

```bash
cd mini-bms-burner-management
make all    # build everything
make test   # run tests
```

Requires **GCC** and **GNU Make**.

## Project Structure

```
mini-safety-instrumented-system/
├── mini-bms-burner-management/          # NFPA 85/86 BMS, flame logic, master fuel trip, SIL
├── mini-emergency-shutdown-esd-system/  # ESD zones, cause-effect matrix, partial stroke, MooN
├── mini-fire-gas-fgs-system/            # F&G detectors, dispersion, alarm/suppression, ISA TR 84
├── mini-iec61508-functional-safety/     # IEC 61508 SIL, Markov, CCF, diagnostic coverage
├── mini-iec61511-sis-process-industry/  # IEC 61511 HAZOP, SIF, process-sector LOPA
├── mini-sil-level-determination-lopa/   # LOPA, bowtie, risk graph, IPL, scenario analysis
├── mini-sis-architecture-1oo1-1oo2-2oo3/ # 1oo1/1oo2/2oo3 voting, CCF, spurious trip, RBD
└── mini-sis-proof-test-sif-verification/ # Proof test, PST, coverage, SIF verification report
```

## License

MIT
