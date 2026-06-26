/*
 * iec61511_lopa.h ? Layer of Protection Analysis (LOPA)
 * Reference: IEC 61511-1:2016, Clause 8; IEC 61511-3:2016 Annex A
 *
 * LOPA is a semi-quantitative risk analysis method used in the process
 * industry to determine the required SIL for each SIF. LOPA evaluates
 * individual hazard scenarios and identifies Independent Protection
 * Layers (IPLs) that reduce risk.
 *
 * Core LOPA equation:
 *   f_C = f_I ? PFD_1 ? PFD_2 ? ... ? PFD_n ? P_C
 *
 * Where:
 *   f_C = mitigated event frequency (must be ? tolerable frequency f_T)
 *   f_I = initiating event frequency
 *   PFD_i = Probability of Failure on Demand of each IPL (including SIF)
 *   P_C = conditional modifier (probability of fatality, etc.)
 *
 * Required SIL is determined from the required PFD of the SIF:
 *   PFD_SIF_required = f_T / (f_I ? P_C ? ? PFD_other_IPLs)
 */

#ifndef IEC61511_LOPA_H
#define IEC61511_LOPA_H

#include "iec61511_sil.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Independent Protection Layer (IPL) Types ?????????????????????????????? */
typedef enum {
    IEC61511_IPL_BPCS,          /* Basic Process Control System */
    IEC61511_IPL_ALARM,         /* Operator response to alarm */
    IEC61511_IPL_SIS,           /* Safety Instrumented System (SIF) */
    IEC61511_IPL_PRV,           /* Pressure Relief Valve */
    IEC61511_IPL_RUPTURE_DISK,  /* Rupture disk / bursting disk */
    IEC61511_IPL_DIKE,          /* Dike / bund */
    IEC61511_IPL_FLARE,         /* Flare system */
    IEC61511_IPL_FIREWALL,      /* Fire wall / blast wall */
    IEC61511_IPL_GAS_DETECTOR,  /* Gas detection with manual response */
    IEC61511_IPL_OTHER          /* Other IPL */
} iec61511_ipl_type_t;

/* ?? Initiating Event Category ????????????????????????????????????????????? */
typedef enum {
    IEC61511_INIT_EVENT_BPCS_FAILURE,      /* BPCS loop failure */
    IEC61511_INIT_EVENT_HUMAN_ERROR,       /* Operator error */
    IEC61511_INIT_EVENT_EQUIPMENT_FAIL,     /* Mechanical equipment failure */
    IEC61511_INIT_EVENT_UTILITY_FAILURE,    /* Power/air/cooling loss */
    IEC61511_INIT_EVENT_EXTERNAL_EVENT,     /* Fire, earthquake, flood */
    IEC61511_INIT_EVENT_PROCESS_UPSET,      /* Process deviation */
    IEC61511_INIT_EVENT_OTHER
} iec61511_init_event_category_t;

/* ?? Hazard Consequence Severity ???????????????????????????????????????????? */
typedef enum {
    IEC61511_SEVERITY_NEGLIGIBLE = 0,  /* No injury, minor equipment damage */
    IEC61511_SEVERITY_MINOR      = 1,  /* First aid, minor equipment damage */
    IEC61511_SEVERITY_SERIOUS    = 2,  /* Recordable injury, significant damage */
    IEC61511_SEVERITY_SEVERE     = 3,  /* Life-threatening, major asset loss */
    IEC61511_SEVERITY_CATASTROPHIC = 4 /* Multiple fatalities, total loss */
} iec61511_severity_t;

/* ?? IPL Definition ???????????????????????????????????????????????????????? */
typedef struct {
    iec61511_ipl_type_t type;
    char                description[128];
    double              pfd;            /* PFD of this IPL */
    int                 is_independent; /* 1 = independent of other IPLs */
    int                 is_auditable;   /* 1 = effectiveness is verifiable */
    double              proof_test_interval; /* Years */
} iec61511_ipl_t;

/* ?? Hazard Scenario for LOPA ?????????????????????????????????????????????? */
typedef struct {
    char        scenario_id[64];
    char        description[256];
    iec61511_severity_t severity;
    /* Frequency inputs */
    double      init_event_frequency;   /* f_I [per year] */
    iec61511_init_event_category_t init_category;
    /* Conditional modifiers */
    double      prob_person_present;    /* P_person [0, 1] */
    double      prob_ignition;          /* P_ignition [0, 1] */
    double      prob_fatality;          /* P_fatality [0, 1] */
    /* Tolerable risk */
    double      tolerable_frequency;    /* f_T [per year] */
    /* IPLs (array) */
    iec61511_ipl_t *ipls;
    int         num_ipls;
    /* Results */
    double      unmitigated_risk;       /* Risk without any protection */
    double      mitigated_risk;         /* Risk with all IPLs */
    double      required_sif_pfd;       /* Required PFD of the SIF IPL */
    iec61511_sil_level_t required_sil;
    double      risk_reduction_gap;     /* f_T - mitigated_risk */
} iec61511_lopa_scenario_t;

/* ?? LOPA Analysis Record ?????????????????????????????????????????????????? */
typedef struct {
    char        hazop_id[128];          /* Reference to HAZOP study */
    char        node[64];               /* HAZOP node identifier */
    iec61511_lopa_scenario_t *scenarios;
    int         num_scenarios;
    int         capacity_scenarios;     /* Allocated capacity */
} iec61511_lopa_t;

/* ?? LOPA Functions ???????????????????????????????????????????????????????? */

/**
 * iec61511_lopa_init ? Initialize a LOPA analysis record.
 * Complexity: O(1).
 * @param lopa    LOPA record
 * @param hazop   HAZOP study reference
 * @param node    Process node identifier
 */
void iec61511_lopa_init(iec61511_lopa_t *lopa,
                        const char *hazop, const char *node);

/**
 * iec61511_lopa_add_scenario ? Add a hazard scenario to the LOPA.
 * Complexity: O(1) amortized (may realloc).
 * @param lopa    LOPA record
 * @param desc    Scenario description
 * @param sev     Consequence severity
 * @return        Index of new scenario, -1 on error
 */
int iec61511_lopa_add_scenario(iec61511_lopa_t *lopa,
                               const char *desc,
                               iec61511_severity_t sev);

/**
 * iec61511_lopa_add_ipl ? Add an IPL to a specific LOPA scenario.
 * Complexity: O(1) amortized.
 * @param scenario  Scenario to add IPL to
 * @param type      IPL type
 * @param pfd       IPL PFD (failure probability)
 * @param desc      IPL description
 * @return          1 on success, 0 on error
 */
int iec61511_lopa_add_ipl(iec61511_lopa_scenario_t *scenario,
                          iec61511_ipl_type_t type,
                          double pfd, const char *desc);

/**
 * iec61511_lopa_compute ? Compute LOPA scenario: calculate mitigated
 * risk and required SIL for the SIF.
 * Complexity: O(n_ipls).
 * @param scenario  Scenario with inputs ? results filled in
 */
void iec61511_lopa_compute(iec61511_lopa_scenario_t *scenario);

/**
 * iec61511_lopa_tolerable_freq ? Get tolerable frequency for a severity
 * level per typical process industry risk matrices.
 * Complexity: O(1).
 * @param severity  Hazard consequence severity
 * @return          Tolerable frequency [per year]
 */
double iec61511_lopa_tolerable_freq(iec61511_severity_t severity);

/**
 * iec61511_lopa_risk_is_tolerable ? Check if mitigated risk level is tolerable.
 * Complexity: O(1).
 * @param scenario  Computed LOPA scenario
 * @return          1 if tolerable, 0 if gap exists
 */
int iec61511_lopa_risk_is_tolerable(const iec61511_lopa_scenario_t *scenario);

/**
 * iec61511_lopa_free ? Free dynamically allocated resources.
 * Complexity: O(n_scenarios * n_ipls).
 * @param lopa  LOPA record
 */
void iec61511_lopa_free(iec61511_lopa_t *lopa);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_LOPA_H */
