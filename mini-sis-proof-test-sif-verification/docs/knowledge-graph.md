# Knowledge Graph — mini-sis-proof-test-sif-verification

## L1: Definitions
| Term | Definition | Source | Code Location |
|------|-----------|--------|--------------|
| Proof Test (PT) | Periodic test revealing dangerous undetected failures | IEC 61508-4:2010, 3.8.5 | sis_prooftest_core.h |
| Proof Test Interval (TI) | Time between consecutive proof tests [hours] | IEC 61508-6:2010, B.2 | sis_prooftest_core.h |
| Proof Test Coverage (PTC) | Fraction of DU failures detected by a proof test | IEC 61508-6:2010, B.3.3 | sis_prooftest_core.h |
| Partial Stroke Testing (PST) | Partial exercise of final element to detect failures | ISA-TR96.05.01:2012 | sis_pst_partial_stroke.h |
| SIF Verification | Confirmation that SIF meets SRS requirements | IEC 61511-1:2016, 11.9 | sis_sif_verify.h |
| Spurious Trip Rate (STR) | Frequency of false safety actions [h-1] | ISA-TR84.00.02-2015 | sis_prooftest_core.h |
| Risk Reduction Factor (RRF) | RRF = 1 / PFD_avg | IEC 61508-4:2010, 3.5.13 | sis_prooftest_core.h |
| Hardware Fault Tolerance (HFT) | N - M for MooN voting | IEC 61508-2:2010, 3.6.10 | sis_sif_verify.h |
| Systematic Capability (SC) | Max SIL a device can support | IEC 61508-2:2010, 7.4.3 | sis_sif_verify.h |
| Staggered Testing | Offset proof tests across redundant channels | IEC 61508-6:2010, B.3.2.6 | sis_prooftest_optimize.h |
| Proof Test Record | Documented evidence of completed proof test | IEC 61511-1:2016, 11.8.6 | sis_prooftest_core.h |
| PFD_avg | Average Probability of Failure on Demand | IEC 61508-4:2010, 3.5.12 | sis_prooftest_core.h |
| PFH | Probability of Failure per Hour | IEC 61508-4:2010, 3.5.15 | sis_prooftest_core.h |
| SIL | Safety Integrity Level (1-4) | IEC 61508-1:2010, 7.6 | sis_prooftest_core.h |
| SIF | Safety Instrumented Function | IEC 61511-1:2016, 3.2.67 | sis_sif_verify.h |

## L2: Core Concepts
| Concept | Description | Implementation |
|---------|-------------|----------------|
| Proof Test Lifecycle | Plan, Execute, Record, Review, Optimize | sis_prooftest.c, sis_sif_verify.c |
| Verification vs Validation | Verification: meets spec; Validation: meets need | sis_sif_verify.c |
| Staggered Testing Strategy | Test one channel while others protect | sis_prooftest_optimize.c |
| Online vs Offline Testing | Online: partial functionality; Offline: full test | sis_pst_partial_stroke.c |
| Proof Test Documentation | Mandatory records per IEC 61511 | sis_verification_report.c |
| Economic Trade-off | More frequent tests = safer but costlier | sis_prooftest_optimize.c |
| Coverage Effectiveness | Imperfect PTC accumulates unrevealed failures | sis_prooftest_coverage.c |
| PST as Intermediate Layer | PST between full proof tests for earlier detection | sis_pst_partial_stroke.c |

## L3: Engineering Structures
| Structure | Type/Model | Location |
|-----------|-----------|----------|
| Proof Test Schedule | sis_prooftest_schedule_t | sis_prooftest_core.h |
| Proof Test Record | sis_prooftest_record_t | sis_prooftest_core.h |
| Voting Architecture Types | 1oo1, 1oo2, 2oo2, 2oo3, 1oo3, 2oo4 | sis_prooftest_core.h |
| SIF Verification Config | sis_verify_config_t | sis_sif_verify.h |
| Subsystem Failure Data | sis_verify_subsystem_t | sis_sif_verify.h |
| PST Configuration | sis_pst_config_t | sis_pst_partial_stroke.h |
| Cost Model | sis_pt_cost_model_t | sis_prooftest_optimize.h |
| Coverage Model | sis_ptc_subsystem_t, sis_ptc_component_t | sis_prooftest_coverage.h |
| Verification Report | sis_verification_report_t | sis_verification_report.h |
| PST Trend Data | sis_pst_trend_point_t, sis_pst_trend_t | sis_pst_partial_stroke.h |

## L4: Engineering Laws/Standards
| Standard | Clause | Implementation |
|----------|--------|----------------|
| IEC 61508-6:2010 | B.2.1: PFD_avg 1oo1 | prooftest_calc_pfd_1oo1() |
| IEC 61508-6:2010 | B.2.2.2: PFD_avg 1oo2 | prooftest_calc_pfd_1oo2() |
| IEC 61508-6:2010 | B.2.3: PFD_avg 2oo2 | prooftest_calc_pfd_2oo2() |
| IEC 61508-6:2010 | B.2.4: PFD_avg 2oo3 | prooftest_calc_pfd_2oo3() |
| IEC 61508-6:2010 | B.3.3: Imperfect PTC | prooftest_calc_coverage_effective() |
| IEC 61508-2:2010 | Table 2/3: Architectural Constraints | verify_arch_constraint() |
| IEC 61511-1:2016 | 11.8: Proof Test Requirements | sis_prooftest.c |
| IEC 61511-1:2016 | 11.9: SIF Verification | sis_sif_verify.c |
| ISA-TR96.05.01:2012 | Partial Stroke Testing | sis_pst_partial_stroke.c |
| ISA-TR84.00.02-2015 | PFD/PFH Calculation Methods | sis_prooftest.c |
| OLF 070:2004 | Norwegian Oil and Gas PT Guidelines | sis_prooftest_optimize.c |

## L5: Algorithms/Methods
| Algorithm | Complexity | Implementation |
|-----------|-----------|----------------|
| PFD_avg for all voting architectures | O(1) each | 6 prooftest_calc_pfd_*() functions |
| Proof Test Interval Inversion | O(1) / O(iter) | prooftest_interval_from_pfd() |
| Economic Optimization (Golden Section) | O(log n) | pt_optimize_economic() |
| Risk-Based Optimization | O(1) | pt_optimize_risk_based() |
| ALARP Cost-Benefit Analysis | O(1) | pt_optimize_alarp() |
| Staggered Offset Calculation | O(1) | prooftest_calc_stagger_offset() |
| PST Effective PFD Model | O(1) | pst_calc_effective_pfd() |
| PST Interval Optimization (Binary Search) | O(log n) | pst_optimize_interval() |
| PST Diagnostic Coverage Model | O(1) | pst_calc_diagnostic_coverage() |
| Coverage Sensitivity Analysis | O(1) | ptc_sensitivity_analyze() |
| PST Trend Analysis (Linear Regression) | O(n) | pst_trend_analyze() |
| Coverage Uncertainty Estimation | O(n) | ptc_subsystem_uncertainty() |
| NPV Safety Benefit (Annuity) | O(1) | pt_npv_safety_benefit() |
| SIF Verification Checklist | O(1) | verify_sif_execute() |
| Voting Architecture Recommendation | O(1) | verify_recommend_voting() |
| Report Auto-Generation | O(1) | verif_report_generate_automatic() |

## L6: Canonical Problems
| Problem | Example File | Description |
|---------|-------------|-------------|
| Proof Test Interval Determination | example_proof_test_interval.c | Find optimal TI for refinery HIPPS |
| SIF Verification for Tank Overfill | example_sif_verification.c | Complete SIF verification report |
| PST Analysis for ESD Valve | example_pst_analysis.c | PST optimization for offshore platform |

## L7: Industrial Applications (Partial+)
| Application | Domain | Reference |
|-------------|--------|-----------|
| Refinery HIPPS Proof Test | Oil and Gas | example_proof_test_interval.c |
| Tank Farm Overfill Protection | Chemical/Petrochemical | example_sif_verification.c |
| Offshore Platform ESD PST | Offshore Oil and Gas | example_pst_analysis.c |

## L8: Advanced Topics (Partial+)
| Topic | Implementation |
|-------|----------------|
| PST Condition Monitoring and Predictive Maintenance | pst_trend_analyze(), pst_trend_predict_failure() |
| Proof Test Coverage Uncertainty Analysis | ptc_subsystem_uncertainty(), ptc_sensitivity_analyze() |
| Multi-SIF Coordinated Scheduling | pt_coordinated_init(), pt_coordinated_add_sif() |
| ALARP Cost-Benefit Demonstration | pt_optimize_alarp() |
| PST Automated Diagnostics | pst_trend_analyze() |

## L9: Research Frontiers (Partial — documented)
| Topic | Status |
|-------|--------|
| Bayesian Proof Test Optimization | Documented in gap-report.md |
| Condition-Based Proof Testing (Digital Twin) | Documented in gap-report.md |
| Autonomous Safety Verification (AI-assisted) | Documented in gap-report.md |
| Online Proof Test Automation | Documented in gap-report.md |
