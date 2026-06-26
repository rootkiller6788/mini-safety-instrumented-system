/*
 * iec61511_sif.h ? Safety Instrumented Function (SIF) per IEC 61511-1:2016
 * Reference: IEC 61511-1:2016, Clause 10
 *
 * A SIF is a safety function assigned to a Safety Instrumented System (SIS)
 * to achieve or maintain a safe state of the process with respect to a
 * specific hazardous event. Each SIF has:
 *   - An initiating cause (demand)
 *   - A sensor subsystem
 *   - A logic solver subsystem
 *   - A final element subsystem
 *   - A required SIL target
 *
 * Key IEC 61511 concepts:
 *   SIF Lifecycle: HAZOP ? LOPA ? SIF Design ? SIF Verification ? O&M
 *   Independent Protection Layer (IPL): SIF is one type of IPL
 */

#ifndef IEC61511_SIF_H
#define IEC61511_SIF_H

#include "iec61511_sil.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? SIF Operating Mode ???????????????????????????????????????????????????? */
typedef enum {
    IEC61511_SIF_MODE_DEENERGIZE_TO_TRIP,  /* Fail-safe: de-energize on trip */
    IEC61511_SIF_MODE_ENERGIZE_TO_TRIP     /* Energize on trip (rare) */
} iec61511_sif_operating_mode_t;

/* ?? SIF Trip Action ??????????????????????????????????????????????????????? */
typedef enum {
    IEC61511_SIF_TRIP_CLOSE_VALVE,       /* Close valve */
    IEC61511_SIF_TRIP_OPEN_VALVE,        /* Open valve (e.g., vent) */
    IEC61511_SIF_TRIP_STOP_PUMP,         /* Stop pump/motor */
    IEC61511_SIF_TRIP_START_PUMP,        /* Start pump (e.g., fire water) */
    IEC61511_SIF_TRIP_DEENERGIZE,        /* Remove electrical supply */
    IEC61511_SIF_TRIP_OTHER              /* Custom trip action */
} iec61511_sif_trip_action_t;

/* ?? Sensor Subsystem Definition ??????????????????????????????????????????? */
typedef struct {
    int     num_sensors;           /* Number of sensing elements */
    int     voting_m;              /* M-out-of-N voting (M) */
    int     voting_n;              /* M-out-of-N voting (N) */
    double  lambda_du_per_sensor;  /* DU failure rate per sensor [h??] */
    double  lambda_dd_per_sensor;  /* DD failure rate per sensor [h??] */
    double  lambda_s_per_sensor;   /* Safe failure rate per sensor [h??] */
    double  beta;                  /* Common cause beta factor [0, 1] */
    double  beta_d;                /* Diagnostic CCF beta factor [0, 1] */
    double  proof_test_coverage;   /* Proof test coverage [0, 1] */
    int     proof_test_interval;   /* Proof test interval [h] */
    double  mttr;                  /* Mean Time To Repair [h] */
    double  mt;                    /* Mission time [h] */
} iec61511_sensor_subsystem_t;

/* ?? Logic Solver Subsystem Definition ????????????????????????????????????? */
typedef struct {
    int     num_channels;          /* Number of logic solver channels */
    int     voting_m;              /* Voting configuration (M) */
    int     voting_n;              /* Voting configuration (N) */
    double  lambda_du;             /* DU failure rate per channel [h??] */
    double  lambda_dd;             /* DD failure rate per channel [h??] */
    double  lambda_s;              /* Safe failure rate per channel [h??] */
    double  beta;                  /* Common cause beta factor [0, 1] */
    double  beta_d;                /* Diagnostic CCF beta factor */
    double  proof_test_coverage;
    int     proof_test_interval;   /* [h] */
    double  mttr;
    double  mt;
    int     is_safety_plc;         /* 1 if IEC 61508 certified safety PLC */
    int     systematic_capability; /* SC 1-4 per IEC 61511-1 */
} iec61511_logic_solver_subsystem_t;

/* ?? Final Element Subsystem Definition ???????????????????????????????????? */
typedef struct {
    int     num_elements;          /* Number of final elements */
    int     voting_m;
    int     voting_n;
    double  lambda_du_per_element; /* DU failure rate per element [h??] */
    double  lambda_dd_per_element; /* DD failure rate per element [h??] */
    double  lambda_s_per_element;  /* Safe failure rate per element [h??] */
    double  beta;
    double  beta_d;
    double  proof_test_coverage;
    int     proof_test_interval;   /* [h] */
    double  mttr;
    double  mt;
    int     partial_stroke_testing; /* 1 if PST capability exists */
    double  pst_coverage;           /* Partial stroke test coverage [0, 1] */
    int     pst_interval;           /* PST interval [h] */
} iec61511_final_element_subsystem_t;

/* ?? Complete SIF Definition ???????????????????????????????????????????????? */
typedef struct {
    /* Identification */
    char                    tag[64];         /* SIF tag / identifier */
    char                    description[256]; /* SIF description */
    iec61511_sil_level_t    target_sil;
    iec61511_demand_mode_t  demand_mode;

    /* Process context */
    double                  demand_rate;      /* Expected demand rate [1/year] */
    double                  tolerable_freq;   /* Tolerable frequency of hazard [1/year] */
    double                  init_event_freq;  /* Initiating event frequency [1/year] */
    double                  ipl_credits;      /* Sum of PFDs of other IPLs */

    /* Subsystems */
    iec61511_sensor_subsystem_t       sensor;
    iec61511_logic_solver_subsystem_t logic_solver;
    iec61511_final_element_subsystem_t final_element;

    /* Results */
    double                  pfd_sensor;       /* Calculated sensor PFD_avg */
    double                  pfd_ls;           /* Calculated logic solver PFD_avg */
    double                  pfd_fe;           /* Calculated final element PFD_avg */
    double                  pfd_total;        /* Total SIF PFD_avg */
    double                  rrf_achieved;     /* Achieved Risk Reduction Factor */
    double                  pfh;              /* PFH for high demand mode [h??] */
    int                     sil_verified;     /* 1 if SIL target met */
    int                     arch_ok;          /* 1 if architectural constraints met */
} iec61511_sif_t;

/* ?? SIF Design Functions ?????????????????????????????????????????????????? */

/**
 * iec61511_sif_init ? Initialize a SIF with default parameters.
 * Caller must then set field-specific values.
 * Complexity: O(1).
 * @param sif     SIF structure to initialize
 * @param tag     SIF tag string
 * @param sil     Target SIL level
 * @param mode    Demand mode
 */
void iec61511_sif_init(iec61511_sif_t *sif, const char *tag,
                       iec61511_sil_level_t sil,
                       iec61511_demand_mode_t mode);

/**
 * iec61511_sif_set_sensor_defaults ? Populate sensor subsystem with
 * typical initial values for process industry applications.
 * Based on exida/OREDA data for typical field devices.
 * Complexity: O(1).
 * @param sensor  Sensor subsystem (modified in-place)
 * @param voting  Voting configuration string: "1oo1", "1oo2", "2oo3"
 * @return        1 on success, 0 if invalid voting string
 */
int iec61511_sif_set_sensor_defaults(iec61511_sensor_subsystem_t *sensor,
                                     const char *voting);

/**
 * iec61511_sif_set_fe_defaults ? Populate final element defaults
 * for typical process industry actuators (valves with solenoids).
 * Complexity: O(1).
 * @param fe      Final element subsystem (modified in-place)
 * @param voting  Voting configuration string
 * @return        1 on success, 0 if invalid
 */
int iec61511_sif_set_fe_defaults(iec61511_final_element_subsystem_t *fe,
                                 const char *voting);

/**
 * iec61511_sif_set_ls_defaults ? Populate logic solver defaults,
 * assuming a safety-certified PLC.
 * Complexity: O(1).
 * @param ls      Logic solver subsystem (modified in-place)
 * @param sc      Systematic Capability (1-4)
 */
void iec61511_sif_set_ls_defaults(iec61511_logic_solver_subsystem_t *ls,
                                  int sc);

/**
 * iec61511_sif_validate ? Validate SIF parameters are within reasonable
 * bounds for IEC 61511 process industry applications.
 * Complexity: O(1).
 * @param sif     SIF to validate
 * @return        1 if valid, 0 with description of why
 */
int iec61511_sif_validate(const iec61511_sif_t *sif);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_SIF_H */
