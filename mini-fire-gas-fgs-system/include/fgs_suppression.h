/*
 * fgs_suppression.h ? Fire Suppression System Design and Agent Calculation
 * Reference: NFPA 15:2022 Water Spray Fixed Systems for Fire Protection
 *            NFPA 11:2021 Low-, Medium-, High-Expansion Foam
 *            NFPA 12:2022 Carbon Dioxide Extinguishing Systems
 *            NFPA 2001:2022 Clean Agent Fire Extinguishing Systems
 *            NFPA 13:2022 Sprinkler Systems
 *
 * Suppression systems are the "action" in FGS cause-and-effect:
 *   - Deluge (water spray) ? for pool fires, equipment cooling
 *   - Foam ? for flammable liquid fires (airports, refineries)
 *   - CO? ? for enclosed electrical spaces
 *   - Clean agent (FM-200, Novec 1230) ? for occupied spaces
 *   - Dry chemical ? for outdoor process equipment
 */

#ifndef FGS_SUPPRESSION_H
#define FGS_SUPPRESSION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Suppression Agent Types ??????????????????????????????????????????????? */
typedef enum {
    SUPP_WATER_DELUGE         = 0,  /* Water spray (open nozzles) */
    SUPP_WATER_SPRINKLER      = 1,  /* Standard sprinkler system */
    SUPP_WATER_MIST           = 2,  /* Fine water mist (NFPA 750) */
    SUPP_FOAM_LOW_EXPANSION   = 3,  /* <20:1 expansion ratio */
    SUPP_FOAM_MED_EXPANSION   = 4,  /* 20:1 to 200:1 */
    SUPP_FOAM_HIGH_EXPANSION  = 5,  /* >200:1 */
    SUPP_CO2_TOTAL_FLOODING   = 6,  /* Full enclosure CO2 */
    SUPP_CO2_LOCAL_APPLICATION = 7,
    SUPP_CLEAN_AGENT_HFC227   = 8,  /* FM-200 / HFC-227ea */
    SUPP_CLEAN_AGENT_FK5112   = 9,  /* Novec 1230 */
    SUPP_CLEAN_AGENT_IG541    = 10, /* Inergen (N2+Ar+CO2) */
    SUPP_DRY_CHEMICAL         = 11,
    SUPP_WET_CHEMICAL         = 12  /* Kitchen hood systems */
} fgs_suppression_type_t;

/* ?? Suppression System State ?????????????????????????????????????????????? */
typedef enum {
    SUPP_STATE_READY          = 0,
    SUPP_STATE_PRE_ACTIVATION = 1,  /* Alarm confirmed, countdown started */
    SUPP_STATE_ACTIVATING     = 2,  /* Discharging agent */
    SUPP_STATE_DISCHARGING    = 3,  /* Full flow */
    SUPP_STATE_DEPLETED       = 4,  /* Agent exhausted */
    SUPP_STATE_ABORTED        = 5,  /* Manual abort before discharge */
    SUPP_STATE_FAULT          = 6,
    SUPP_STATE_INHIBITED      = 7
} fgs_suppression_state_t;

/* ?? Deluge System Parameters ?????????????????????????????????????????????? */
typedef struct {
    double design_density;      /* Water application density [L/min/m?] */
    double area_of_operation;   /* Design area to protect [m?] */
    double k_factor;            /* Nozzle discharge coefficient [L/min/bar^0.5] */
    int    n_nozzles;           /* Number of nozzles in zone */
    double nozzle_spacing;      /* Spacing between nozzles [m] */
    double supply_pressure;     /* Water supply pressure [bar] */
    double pipe_diameter;       /* Main pipe diameter [mm] */
    double activation_delay;    /* Time from signal to first water [s] */
    double full_flow_time;      /* Time to reach full design density [s] */
    double min_run_time;        /* Minimum discharge duration [min] (NFPA 15) */
    double water_supply_volume; /* Available water volume [m?] */
} fgs_deluge_params_t;

/* ?? Clean Agent System Parameters ????????????????????????????????????????? */
typedef struct {
    double design_concentration;  /* Agent concentration [% v/v] */
    double min_design_concentration; /* Min extinguishing concentration */
    double enclosure_volume;      /* Protected volume [m?] */
    double agent_mass;            /* Required agent mass [kg] */
    double discharge_time;        /* Required discharge time (<10s per NFPA 2001) */
    double max_concentration;     /* NOAEL/LOAEL limit for occupied spaces */
    double hold_time;            /* Minimum concentration hold time [min] */
    double leakage_rate;         /* Enclosure leakage [m?/min at ref pressure] */
} fgs_clean_agent_params_t;

/* ?? CO? System Parameters ???????????????????????????????????????????????? */
typedef struct {
    double flooding_factor;       /* CO? quantity per volume [kg/m?] (NFPA 12 Table) */
    double enclosure_volume;
    double surface_area;          /* Total bounding surface area [m?] */
    double opening_area;          /* Uncloseable openings [m?] */
    double compensation_addition; /* Extra CO? for openings [kg/m? opening] */
    double liquid_phase_time;     /* Discharge time for liquid phase [min] */
    double soak_time;             /* Concentration hold time [min] */
    int    deep_seated;           /* 1 = deep seated fire, 0 = surface fire */
} fgs_co2_params_t;

/* ?? Suppression System Core Structure ????????????????????????????????????? */
typedef struct {
    int                   sys_id;
    char                  tag[32];
    fgs_suppression_type_t type;
    fgs_suppression_state_t state;
    int                   zone_id;         /* Protection zone */
    int                   cause_effect_id; /* C&E matrix entry */

    /* Agent parameters (union-like access ? use type-appropriate field) */
    fgs_deluge_params_t     deluge;
    fgs_clean_agent_params_t clean_agent;
    fgs_co2_params_t        co2;

    /* Operational parameters */
    double                activation_countdown;  /* Seconds before discharge [s] */
    double                discharge_pressure;    /* Current pressure [bar] */
    double                agent_remaining_pct;   /* Remaining agent [%] */
    double                flow_rate;             /* Current flow rate [L/min] */
    double                last_test_time;        /* Last full discharge test */
    int                   manual_abort_armed;    /* Operator can abort */

    /* Reliability */
    double                pfd_avg;               /* PFD of suppression system */
    double                probability_of_success; /* Given activation, suppresses? */
    double                lambda_du_fail_danger;
    double                proof_test_interval;
} fgs_suppression_t;

/* ??? Suppression API ?????????????????????????????????????????????????????? */

/**
 * suppression_init ? Initialize a suppression system with defaults.
 * Complexity: O(1).
 *
 * @param sys   Suppression system (caller-allocated)
 * @param type  Suppression agent type
 * @param id    System identifier
 * @param tag   System tag name
 */
void suppression_init(fgs_suppression_t *sys, fgs_suppression_type_t type,
                       int id, const char *tag);

/**
 * suppression_calculate_water_demand ? Calculate water demand for deluge.
 * Demand = design_density ? area_of_operation [L/min]
 * Complexity: O(1). Source: NFPA 15 ?7.2.
 *
 * @param sys   Deluge system with params set
 * @return      Total water demand [L/min]
 */
double suppression_calculate_water_demand(const fgs_suppression_t *sys);

/**
 * suppression_calculate_run_time_volume ? Calculate total water volume needed.
 * Volume = demand ? min_run_time / 1000 [m?]
 * Complexity: O(1). Source: NFPA 15 ?7.4.
 *
 * @param sys   Deluge system
 * @return      Required water volume [m?]
 */
double suppression_calculate_run_time_volume(const fgs_suppression_t *sys);

/**
 * suppression_calculate_clean_agent_mass ? Calculate clean agent mass per
 * NFPA 2001 cup burner method.
 *   m = (V_enclosure / s) ? (C / (100 - C))
 * where s = specific volume of agent vapor [m?/kg]
 * and   C = design concentration [% v/v]
 * Complexity: O(1).
 *
 * @param sys           Clean agent system with enclosure volume set
 * @param specific_volume Specific volume of agent vapor at 1 atm [m?/kg]
 *                        FM-200: 0.1373, Novec 1230: 0.0733
 * @return              Required agent mass [kg]
 */
double suppression_calculate_clean_agent_mass(fgs_suppression_t *sys,
                                                double specific_volume);

/**
 * suppression_calculate_co2_quantity ? Calculate required CO? quantity
 * for total flooding per NFPA 12.
 * For surface fires: Q = flooding_factor ? V + compensation
 * For deep-seated: Q = flooding_factor ? V + 4 ? surface_area
 * Complexity: O(1).
 *
 * @param sys   CO2 system with params set
 * @return      Required CO? mass [kg]
 */
double suppression_calculate_co2_quantity(const fgs_suppression_t *sys);

/**
 * suppression_check_discharge_criteria ? Verify if discharge criteria are met.
 * Checks:
 *   (1) System is armed (not inhibited)
 *   (2) Agent quantity sufficient for design basis
 *   (3) Protection zone boundary intact (doors closed for gaseous)
 * Complexity: O(1).
 *
 * @param sys           Suppression system
 * @param doors_closed  1 if all enclosure openings are closed
 * @return              1 if discharge is permitted, 0 if not
 */
int suppression_check_discharge_criteria(const fgs_suppression_t *sys,
                                           int doors_closed);

/**
 * suppression_activate_sequence ? Execute the activation sequence:
 * Pre-alarm ? Countdown ? Discharge.
 * Returns elapsed time in sequence.
 * Complexity: O(1).
 *
 * @param sys           Suppression system
 * @param current_time   Current time
 * @param delta_time     Time step [s]
 * @return              New suppression state
 */
fgs_suppression_state_t suppression_activate_sequence(
    fgs_suppression_t *sys, double current_time, double delta_time);

/**
 * suppression_abort ? Manual abort of discharge sequence.
 * Only effective during PRE_ACTIVATION state.
 * Complexity: O(1).
 *
 * @param sys   Suppression system
 * @return      1 if abort was successful, 0 if too late (already discharging)
 */
int suppression_abort(fgs_suppression_t *sys);

/**
 * suppression_calculate_discharge_time ? Compute discharge duration.
 * For deluge: time based on water supply volume and flow rate.
 * For gaseous: agent mass / discharge rate.
 * Complexity: O(1).
 *
 * @param sys   Suppression system
 * @return      Estimated discharge duration [s]
 */
double suppression_calculate_discharge_time(const fgs_suppression_t *sys);

/**
 * suppression_calculate_pfd ? Estimate PFD for the suppression subsystem.
 * Uses simple 1oo1 formula with proof testing, plus a degradation
 * factor for mechanical systems (sticking valves, nozzle clogging).
 * Complexity: O(1).
 *
 * @param sys   Suppression system
 * @param ti    Proof test interval [h]
 * @return      PFD_avg estimate
 */
double suppression_calculate_pfd(const fgs_suppression_t *sys, double ti);

/**
 * suppression_validate ? Validate suppression system configuration.
 * Checks nozzle spacing meets NFPA 15 minimum, agent quantity sufficient,
 * supply pressure adequate, etc.
 * Complexity: O(1).
 */
int suppression_validate(const fgs_suppression_t *sys);

/**
 * suppression_get_type_string ? Human-readable agent type name.
 * Complexity: O(1).
 */
const char *suppression_get_type_string(fgs_suppression_type_t type);

#ifdef __cplusplus
}
#endif

#endif /* FGS_SUPPRESSION_H */
