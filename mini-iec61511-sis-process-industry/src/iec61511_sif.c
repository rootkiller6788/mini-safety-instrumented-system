/*
 * iec61511_sif.c ? Safety Instrumented Function Implementation
 * Reference: IEC 61511-1:2016, Clause 10
 *
 * Provides SIF definition, initialization, validation, and default
 * parameter population based on process industry best practices.
 */

#include "iec61511_sif.h"
#include <string.h>
#include <stdlib.h>

void iec61511_sif_init(iec61511_sif_t *sif, const char *tag,
                       iec61511_sil_level_t sil,
                       iec61511_demand_mode_t mode)
{
    if (!sif) return;

    memset(sif, 0, sizeof(*sif));

    if (tag) {
        strncpy(sif->tag, tag, sizeof(sif->tag) - 1);
        sif->tag[sizeof(sif->tag) - 1] = '\0';
    }
    sif->target_sil   = sil;
    sif->demand_mode  = mode;

    /* Sensible defaults for demand rate */
    sif->demand_rate    = 0.1;    /* Once per 10 years (typical) */
    sif->tolerable_freq = 1.0e-4; /* 1 in 10,000 years */
    sif->init_event_freq = 0.1;
    sif->ipl_credits    = 0.0;
}

int iec61511_sif_set_sensor_defaults(iec61511_sensor_subsystem_t *sensor,
                                     const char *voting)
{
    if (!sensor || !voting) return 0;

    memset(sensor, 0, sizeof(*sensor));

    /* Parse voting configuration */
    if (strcmp(voting, "1oo1") == 0) {
        sensor->num_sensors = 1;
        sensor->voting_m    = 1;
        sensor->voting_n    = 1;
    } else if (strcmp(voting, "1oo2") == 0) {
        sensor->num_sensors = 2;
        sensor->voting_m    = 1;
        sensor->voting_n    = 2;
    } else if (strcmp(voting, "2oo3") == 0) {
        sensor->num_sensors = 3;
        sensor->voting_m    = 2;
        sensor->voting_n    = 3;
    } else if (strcmp(voting, "2oo2") == 0) {
        sensor->num_sensors = 2;
        sensor->voting_m    = 2;
        sensor->voting_n    = 2;
    } else if (strcmp(voting, "2oo4") == 0) {
        sensor->num_sensors = 4;
        sensor->voting_m    = 2;
        sensor->voting_n    = 4;
    } else {
        return 0;  /* Invalid voting string */
    }

    /* Typical process industry sensor failure rates
     * Based on exida Safety Equipment Reliability Handbook (SERH)
     * Pressure transmitter: ?_DU ? 5e-7 h?? (~ 4.4 FIT)
     * Level transmitter:    ?_DU ? 1e-6 h?? (~ 8.8 FIT)
     * Temperature sensor:   ?_DU ? 3e-7 h?? (~ 2.6 FIT)
     *
     * Use conservative value: ?_DU = 8.0e-7 h?? */
    sensor->lambda_du_per_sensor = 8.0e-7;
    sensor->lambda_dd_per_sensor = 4.0e-7;  /* DD rate (typical 50% DC) */
    sensor->lambda_s_per_sensor  = 2.0e-7;  /* Safe failure rate */

    /* Default beta factors per IEC 61508-6 Annex D */
    sensor->beta              = 0.05;       /* 5% CCF (moderate) */
    sensor->beta_d            = 0.02;       /* Diagnostic CCF */

    /* Proof test defaults */
    sensor->proof_test_coverage = 0.90;     /* 90% coverage (typical) */
    sensor->proof_test_interval = 8760;     /* 1 year = 8760 h */
    sensor->mttr                = 8.0;      /* 8 hours repair time */
    sensor->mt                  = 87600;    /* 10 years mission time */

    return 1;
}

int iec61511_sif_set_fe_defaults(iec61511_final_element_subsystem_t *fe,
                                 const char *voting)
{
    if (!fe || !voting) return 0;

    memset(fe, 0, sizeof(*fe));

    if (strcmp(voting, "1oo1") == 0) {
        fe->num_elements = 1;
        fe->voting_m     = 1;
        fe->voting_n     = 1;
    } else if (strcmp(voting, "1oo2") == 0) {
        fe->num_elements = 2;
        fe->voting_m     = 1;
        fe->voting_n     = 2;
    } else if (strcmp(voting, "2oo2") == 0) {
        fe->num_elements = 2;
        fe->voting_m     = 2;
        fe->voting_n     = 2;
    } else if (strcmp(voting, "2oo3") == 0) {
        fe->num_elements = 3;
        fe->voting_m     = 2;
        fe->voting_n     = 3;
    } else {
        return 0;
    }

    /* Typical final element failure rates
     * Ball valve + actuator + solenoid:
     *   ?_DU ? 2.0e-6 h?? (~ 17.5 FIT) per exida data
     * Control valve (larger):
     *   ?_DU ? 3.0e-6 h?? (~ 26 FIT)
     * Use conservative value for process isolation valve */
    fe->lambda_du_per_element = 2.5e-6;
    fe->lambda_dd_per_element = 1.0e-6;
    fe->lambda_s_per_element  = 5.0e-7;

    /* Final elements have higher CCF beta (shared environment, more
     * mechanical dependency) per IEC 61508-6 Table D.1 */
    fe->beta   = 0.10;       /* 10% CCF */
    fe->beta_d = 0.04;

    fe->proof_test_coverage  = 0.95;
    fe->proof_test_interval  = 8760;   /* 1 year */
    fe->mttr                 = 12.0;   /* 12 h repair (mechanical) */
    fe->mt                   = 87600;  /* 10 years */

    /* Partial Stroke Testing (PST) defaults
     * PST is common for ESD/ESDV valves in process industry.
     * It partially tests the valve without fully closing it,
     * improving effective proof test coverage between full tests.
     * Typical PST coverage: 50-70% of full proof test */
    fe->partial_stroke_testing = 1;
    fe->pst_coverage           = 0.60;  /* 60% of failure modes detected */
    fe->pst_interval           = 720;    /* Every month (720 h) */

    return 1;
}

void iec61511_sif_set_ls_defaults(iec61511_logic_solver_subsystem_t *ls,
                                  int sc)
{
    if (!ls) return;

    memset(ls, 0, sizeof(*ls));

    /* Safety PLC defaults:
     * Certified IEC 61508 SIL 3 logic solvers have extremely low
     * failure rates. Typical ?_DU for safety PLC: < 1e-8 h??.
     *
     * Using conservative value for a generic safety PLC:
     * ?_DU = 1.0e-8 h?? (? 0.09 FIT) */
    ls->num_channels = 1;  /* Single safety PLC (can be redundant) */
    ls->voting_m     = 1;
    ls->voting_n     = 1;
    ls->lambda_du    = 1.0e-8;
    ls->lambda_dd    = 2.5e-7;  /* High diagnostic coverage */
    ls->lambda_s     = 1.0e-7;
    ls->beta         = 0.01;    /* Very low CCF for logic solvers */
    ls->beta_d       = 0.01;

    ls->proof_test_coverage = 0.99;  /* Near-complete testing */
    ls->proof_test_interval = 8760;  /* 1 year */
    ls->mttr                = 4.0;   /* 4 hours (module replacement) */
    ls->mt                  = 87600; /* 10 years */

    ls->is_safety_plc        = 1;
    ls->systematic_capability = (sc >= 1 && sc <= 4) ? sc : 3;
}

int iec61511_sif_validate(const iec61511_sif_t *sif)
{
    if (!sif) return 0;

    /* Validate tag */
    if (sif->tag[0] == '\0') return 0;

    /* Validate SIL target */
    if (sif->target_sil > IEC61511_SIL_4) return 0;

    /* Validate demand mode */
    if (sif->demand_mode != IEC61511_DEMAND_LOW &&
        sif->demand_mode != IEC61511_DEMAND_HIGH &&
        sif->demand_mode != IEC61511_DEMAND_CONTINUOUS) {
        return 0;
    }

    /* Validate sensor subsystem */
    if (sif->sensor.num_sensors > 0) {
        if (sif->sensor.voting_m > sif->sensor.voting_n ||
            sif->sensor.voting_m < 1 ||
            sif->sensor.voting_n < 1) {
            return 0;
        }
        if (sif->sensor.beta < 0.0 || sif->sensor.beta > 1.0) return 0;
        if (sif->sensor.proof_test_coverage < 0.0 ||
            sif->sensor.proof_test_coverage > 1.0) return 0;
    }

    /* Validate logic solver */
    if (sif->logic_solver.num_channels > 0) {
        if (sif->logic_solver.beta < 0.0 ||
            sif->logic_solver.beta > 1.0) return 0;
    }

    /* Validate final elements */
    if (sif->final_element.num_elements > 0) {
        if (sif->final_element.voting_m > sif->final_element.voting_n ||
            sif->final_element.voting_m < 1 ||
            sif->final_element.voting_n < 1) {
            return 0;
        }
        if (sif->final_element.beta < 0.0 ||
            sif->final_element.beta > 1.0) return 0;
        if (sif->final_element.pst_coverage < 0.0 ||
            sif->final_element.pst_coverage > 1.0) return 0;
    }

    /* Validate demand rate for low demand mode */
    if (sif->demand_mode == IEC61511_DEMAND_LOW) {
        if (sif->demand_rate <= 0.0 || sif->demand_rate > 1.0) {
            /* Demands ? 1/year for low demand mode */
            return 0;
        }
    }

    return 1;
}
