# Course Alignment ¡ª mini-emergency-shutdown-esd-system

| School | Course | ESD Coverage |
|--------|--------|-------------|
| MIT | 6.302, 2.171 | DES supervisor, deterministic transition tables, probabilistic reliability |
| Stanford | ENGR205, EE392 | Safety lifecycle, Bayesian diagnosis, SIL verification |
| Berkeley | ME233, EE C128 | Markov reliability, sensor fusion, actuator diagnostics |
| CMU | 24-677 | DES for ESD/interlock chains, safety requirements engineering |
| Georgia Tech | ECE 6550 | Fault detection, CUSUM, conditional failure probability |
| Purdue | ECE 602, ME 575 | Industrial safety system design, sensor validation, NFPA implementation |
| RWTH Aachen | Industrial Control | IEC 61131-3 safety PLC, IEC 61511 lifecycle, PST per ISA-TR96 |
| Tsinghua | Process Control Eng | Boiler safety systems, process safety lifecycle management, emergency shutdown |
| ISA/IEC | 61508/61511/84 | Full standards compliance throughout |

## Mapped Course Topics

- MIT 6.302: State-machine safety logic (esd_shutdown_sequence_step DES pattern)
- Stanford ENGR205: Process hazard to C&E matrix (esd_evaluate_ce_pair)
- CMU 24-677: DES supervisor for shutdown sequencing (esd_reset_sequence_step)
- Georgia Tech ECE 6550: FDI for safety systems (esd_cusum_detect, esd_bayesian_fault_update)
- RWTH Aachen: IEC 61131-3 safety PLC patterns (per-cycle execution model)
- Purdue ME 575: Industrial SIL verification (esd_sil_verify, esd_lopa_analyse)
