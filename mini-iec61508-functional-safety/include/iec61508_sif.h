/*
 * iec61508_sif.h — Safety Instrumented Function (SIF) Definitions
 * Reference: IEC 61508-4:2010, Clause 3.5
 *
 * A Safety Instrumented Function (SIF) is a function to be implemented by a
 * Safety Instrumented System (SIS) to achieve or maintain a safe state for
 * the Equipment Under Control (EUC) with respect to a specific hazardous event.
 *
 * SIF = Sensor Subsystem + Logic Solver Subsystem + Final Element Subsystem
 *
 * Key definitions per IEC 61508-4:
 * - SIS: Safety Instrumented System
 * - SIF: Safety Instrumented Function (a single safety loop)
 * - EUC: Equipment Under Control
 * - SRS: Safety Requirements Specification
 */

#ifndef IEC61508_SIF_H
#define IEC61508_SIF_H

#include "iec61508_sil.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Subsystem Types ─────────────────────────────────────────────────────── */
typedef enum {
    SUBSYS_SENSOR        = 1,  /* Input: sensors, transmitters */
    SUBSYS_LOGIC_SOLVER  = 2,  /* Logic: safety PLC, relay logic */
    SUBSYS_FINAL_ELEMENT = 3   /* Output: valves, contactors, motor starters */
} iec61508_subsystem_type_t;

/* ── Architectural Constraint Type ────────────────────────────────────────── */
typedef enum {
    ARCH_TYPE_A = 0,  /* Type A: failure modes well-defined, behavior predictable */
    ARCH_TYPE_B = 1   /* Type B: failure modes not fully known, complex devices */
} iec61508_arch_type_t;

/* ── SIF Subsystem ───────────────────────────────────────────────────────── */
typedef struct {
    iec61508_subsystem_type_t type;
    iec61508_arch_type_t      arch_type;
    double                     lambda_du;    /* Dangerous undetected failure rate [h⁻¹] */
    double                     lambda_dd;    /* Dangerous detected failure rate [h⁻¹] */
    double                     lambda_su;    /* Safe undetected failure rate [h⁻¹] */
    double                     lambda_sd;    /* Safe detected failure rate [h⁻¹] */
    double                     dc;           /* Diagnostic Coverage (0-1) */
    double                     sff;          /* Safe Failure Fraction (0-1) */
    double                     beta;         /* Common cause beta factor (0-1) */
    double                     mttr;         /* Mean Time To Repair [h] */
    double                     proof_test_interval; /* Proof test interval [h] */
    double                     pfd_avg;      /* Average PFD for this subsystem */
} iec61508_subsystem_t;

/* ── SIF Definition ──────────────────────────────────────────────────────── */
typedef struct {
    char                     tag[64];        /* SIF tag name (e.g., "SIF-101") */
    char                     description[256]; /* SIF functional description */
    iec61508_sil_level_t     target_sil;     /* Required SIL level */
    iec61508_demand_mode_t   demand_mode;    /* Low / High / Continuous demand */
    double                   demand_rate;    /* Demand rate [year⁻¹] */
    iec61508_subsystem_t     sensor;         /* Sensor subsystem */
    iec61508_subsystem_t     logic_solver;   /* Logic solver subsystem */
    iec61508_subsystem_t     final_element;  /* Final element subsystem */
    double                   total_pfd_avg;  /* Total SIF PFD_avg */
    double                   total_pfh;      /* Total SIF PFH [h⁻¹] */
    int                      spurious_trip_rate; /* Spurious trip rate [year⁻¹] */
} iec61508_sif_t;

/* ── Safety Requirements Specification ────────────────────────────────────── */
typedef struct {
    char    sif_tag[64];
    double  safe_state_value;       /* Engineering units for safe state */
    double  trip_setpoint;          /* Trip threshold */
    double  hysteresis;             /* Reset differential (防止颤振) */
    double  response_time_max_s;    /* Max response time [seconds] */
    double  process_safety_time_s;  /* Process safety time [seconds] */
    int     requires_manual_reset;  /* 1 if manual reset required */
    int     bypass_inhibit_enabled; /* 1 if bypass allowed with inhibit */
} iec61508_srs_t;

/* ── SIF API ──────────────────────────────────────────────────────────────── */

/**
 * sif_init — Initialize a SIF structure with default (safe) values.
 * Complexity: O(1).
 */
void sif_init(iec61508_sif_t *sif);

/**
 * sif_init_subsystem — Initialize a subsystem with zero failure rates.
 * Complexity: O(1).
 */
void sif_init_subsystem(iec61508_subsystem_t *sub, iec61508_subsystem_type_t type);

/**
 * sif_calculate_lambda_total — Compute total failure rate for a subsystem.
 *   λ_total = λ_du + λ_dd + λ_su + λ_sd
 * Complexity: O(1).
 */
double sif_calculate_lambda_total(const iec61508_subsystem_t *sub);

/**
 * sif_calculate_sff — Compute Safe Failure Fraction.
 *   SFF = (λ_sd + λ_su + λ_dd) / (λ_sd + λ_su + λ_dd + λ_du)
 *   = 1 - λ_du / λ_total
 * Reference: IEC 61508-2:2010, Annex C.
 * Complexity: O(1).
 */
double sif_calculate_sff(const iec61508_subsystem_t *sub);

/**
 * sif_calculate_dc — Compute Diagnostic Coverage.
 *   DC = λ_dd / (λ_dd + λ_du)
 * Reference: IEC 61508-2:2010, Annex C.
 * Complexity: O(1).
 */
double sif_calculate_dc(const iec61508_subsystem_t *sub);

/**
 * sif_hft_required — Minimum HFT required for given SIL and subsystem type.
 * Based on IEC 61508-2 Table 2 (Type A) and Table 3 (Type B).
 * Complexity: O(1).
 */
int sif_hft_required(iec61508_sil_level_t sil, iec61508_arch_type_t arch_type, double sff);

/**
 * sif_validate_arch_constraints — Verify all subsystems meet IEC 61508-2
 * architectural constraints (HFT vs SFF vs SIL).
 * Complexity: O(1).
 *
 * @return 1 if all constraints satisfied, 0 otherwise
 */
int sif_validate_arch_constraints(const iec61508_sif_t *sif);

/**
 * sif_demand_rate_to_mode — Determine demand mode from rate.
 * Per IEC 61508-4, low demand is ≤ 1/year.
 * Complexity: O(1).
 */
iec61508_demand_mode_t sif_demand_rate_to_mode(double demand_rate_per_year);

/**
 * sif_set_subsystem_failure_rates — Configure λ for a subsystem from
 * vendor data (MTBF, DC, SFF).
 * Complexity: O(1).
 */
void sif_set_subsystem_failure_rates(iec61508_subsystem_t *sub,
                                     double lambda_total,
                                     double dc,
                                     double sff);

/**
 * sif_verify_compliance — Full SIF compliance check against target SIL.
 * Checks PFD/PFH, architectural constraints, and systematic capability.
 *
 * @param  sif  Pointer to SIF structure
 * @return      1 if fully compliant, 0 otherwise
 */
int sif_verify_compliance(const iec61508_sif_t *sif);

/**
 * sif_init_srs — Initialize Safety Requirements Specification.
 * Complexity: O(1).
 */
void sif_init_srs(iec61508_srs_t *srs, const char *tag);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_SIF_H */
