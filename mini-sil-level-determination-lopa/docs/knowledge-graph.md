# Knowledge Graph — mini-sil-level-determination-lopa

## L1: Definitions (Complete)
| # | Concept | C Implementation | Lean Definition |
|---|---------|-----------------|-----------------|
| 1 | SIL Level (1-4 + Beyond) | `lopa_sil_level_t` enum | `inductive SIL` |
| 2 | PFD (Probability of Failure on Demand) | `lopa_ipl_t.pfd` | `structure PFD` |
| 3 | RRF (Risk Reduction Factor) | `lopa_scenario_t.required_rrf` | `computeRRF` |
| 4 | IPL (Independent Protection Layer) | `lopa_ipl_t` struct | `inductive IPLType` |
| 5 | Initiating Event (IE) | `lopa_ie_t` struct | `inductive IECategory` |
| 6 | Conditional Modifier (CM) | `lopa_cm_t` struct | `structure ConditionalModifier` |
| 7 | MEL (Mitigated Event Likelihood) | `lopa_scenario_calculate_mel()` | `computeMEL` |
| 8 | Consequence Severity | `lopa_severity_t` enum | `inductive Severity` |
| 9 | LOPA Scenario | `lopa_scenario_t` struct | `structure LOPAScenario` |
| 10 | Tolerable Frequency | `lopa_consequence_t.tolerable_frequency` | `tolerableFreq` |
| 11 | Risk Rank | `lopa_risk_rank_t` enum | `inductive RiskRank` |
| 12 | ALARP | `lopa_alarp_eval_t` struct | `alarpIsJustified` |
| 13 | Risk Graph | `rg_traverse()` | `riskGraph` |
| 14 | Bow-Tie Model | `bowtie_model_t` struct | — |
| 15 | LOPA Study | `lopa_study_t` struct | — |

## L2: Core Concepts (Complete)
| # | Concept | Implementation |
|---|---------|---------------|
| 1 | Layer of Protection (onion model) | IPL types and LOPA scenario construction |
| 2 | IPL Independence (7 attributes) | `ipl_validate_independence()`, `ipl_validate_all_attributes()` |
| 3 | Risk Reduction Allocation | `lopa_scenario_determine_sil()` |
| 4 | ALARP Demonstration | `alarp_evaluate()`, `alarp_is_justified()` |
| 5 | Credible vs Non-credible Events | `ie_is_credible()` |
| 6 | Diversity of Protection | `ipl_check_diversity()` |
| 7 | Common Cause Consideration | `ipl_is_redundant()`, `is_common_cause_excluded` |
| 8 | Enabling Conditions | `ie_set_enabling_condition()` |
| 9 | Preventive vs Mitigative Barriers | Bow-tie model (`bowtie_barrier_side_t`) |
| 10 | Cumulative Risk | `bowtie_compute_cumulative_risk()` |

## L3: Engineering Structures (Complete)
| # | Structure | C Struct |
|---|-----------|----------|
| 1 | LOPA Scenario Pipeline | IE → IPLs → CMs → MEL → RRF → SIL |
| 2 | IPL Type Hierarchy (16 types) | `lopa_ipl_type_t` |
| 3 | IE Category System (8 types) | `lopa_ie_category_t` |
| 4 | Consequence Type Framework | `lopa_consequence_type_t` (5 types) |
| 5 | Risk Matrix (5×5, 6×6, 7×5) | `lopa_risk_matrix_t` |
| 6 | Bow-Tie Barrier Architecture | `bowtie_model_t` + `bowtie_barrier_t` |
| 7 | Conditional Modifier Framework | `lopa_cm_t` (6 categories) |
| 8 | LOPA Study Aggregation | `lopa_study_t` (up to 50 scenarios) |
| 9 | Sensitivity Study Pipeline | `lopa_sensitivity_study_t` |
| 10 | LOPA-QRA Calibration | `lopa_qra_calibration_t` |

## L4: Engineering Laws/Standards (Complete)
| # | Law/Standard | Code Reference |
|---|-------------|---------------|
| 1 | IEC 61511-3 Annex F (LOPA Methodology) | `lopa_scenario_determine_sil()` |
| 2 | IEC 61511-1 Table 2 (SIL-RRF mapping) | `lopa_rrf_to_sil()` |
| 3 | CCPS LOPA Book Ch.5-6 (IPL Attributes) | `ipl_validate_all_attributes()` |
| 4 | CCPS LOPA Table 5.1 (Default PFD values) | `ipl_get_default_pfd()` |
| 5 | CCPS LOPA Table 6.1 (Conditional Modifiers) | `cm_get_default_probability()` |
| 6 | IEC 61511-3 Annex D (Risk Graph) | `rg_traverse()` |
| 7 | IEC 61511-3 F.3.2 (Non-IPL exclusions) | `ipl_validate_independence()` |
| 8 | API RP 752/753 (Risk Matrix) | `risk_matrix_init()` |
| 9 | HSE ALARP Guidance | `alarp_evaluate()` |
| 10 | ISA-TR84.00.02 (MC Uncertainty) | `mc_run_scenario()` |
| 11 | CCPS Bow Ties in Risk Management | `bowtie_model_t` |
| 12 | IEC 61511-3 F.6 (Sensitivity) | `sens_run_all()` |

## L5: Algorithms/Methods (Complete)
| # | Algorithm | Implementation |
|---|-----------|---------------|
| 1 | LOPA Gap Calculation (MEL → RRF → SIL) | `lopa_scenario_determine_sil()` |
| 2 | IPL Aggregate PFD (product) | `ipl_compute_aggregate_pfd()` |
| 3 | IPL Independence Matrix | `ipl_validate_independence()` |
| 4 | Risk Matrix Lookup (severity × likelihood) | `risk_matrix_get_rank()` |
| 5 | Frequency → Likelihood Mapping | `risk_likelihood_from_frequency()` |
| 6 | Risk Graph Decision Tree Traversal | `rg_traverse()` |
| 7 | Calibrated Risk Graph | `rg_traverse_calibrated()` |
| 8 | ALARP Cost-Benefit Analysis | `alarp_evaluate()` |
| 9 | One-at-a-Time Sensitivity Analysis | `sens_analyze_*()` |
| 10 | Monte Carlo MEL Uncertainty (log-normal) | `mc_run_scenario()` |
| 11 | Box-Muller Normal Sampling | `box_muller()` |
| 12 | LOPA-QRA Linear Regression (OLS) | `qra_calibration_fit()` |
| 13 | Bow-Tie Cumulative Risk | `bowtie_compute_cumulative_risk()` |
| 14 | Barrier Degradation Model | `bowtie_barrier_degrade()` |
| 15 | MEL Uncertainty Propagation (interval arithmetic) | `lopa_scenario_calculate_mel_uncertainty()` |

## L6: Canonical Problems (Complete)
| # | Problem | Example |
|---|---------|---------|
| 1 | Reactor Overpressure LOPA | `example_lopa_reactor.c` |
| 2 | Storage Tank Overflow LOPA | `example_lopa_tank.c` |
| 3 | Furnace Explosion LOPA + Bow-Tie | `example_lopa_furnace.c` |

## L7: Industrial Applications (Partial+)
| # | Application | Reference |
|---|------------|-----------|
| 1 | Chemical Reactor Safety (overpressure) | `example_lopa_reactor.c` — CCPS Example 7.2 |
| 2 | Bulk Liquid Storage (toxic release) | `example_lopa_tank.c` — IEC 61511-3 F.2 |
| 3 | Burner Management / Fired Heater | `example_lopa_furnace.c` — NFPA 85/86, API RP 556 |

## L8: Advanced Topics (Partial+)
| # | Topic | Implementation |
|---|-------|---------------|
| 1 | Monte Carlo Uncertainty in LOPA | `mc_run_scenario()` — ISA-TR84.00.02 |
| 2 | LOPA-QRA Statistical Calibration (OLS) | `qra_calibration_fit()` |
| 3 | Bow-Tie Barrier Degradation/Management | `bowtie_barrier_degrade()` |
| 4 | Sensitivity Analysis for SIL Robustness | `sens_run_all()` |
| 5 | Calibrated Risk Graph | `rg_calibration_init_default()` |

## L9: Research Frontiers (Partial)
| # | Topic | Status |
|---|-------|--------|
| 1 | Dynamic LOPA (real-time updating) | Documented |
| 2 | AI-assisted IPL selection | Documented |
| 3 | Digital twin for barrier health monitoring | Documented |
| 4 | Autonomous safety reconfiguration | Documented |
