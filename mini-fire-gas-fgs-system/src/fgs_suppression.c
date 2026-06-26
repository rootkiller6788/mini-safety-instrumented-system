/*
 * fgs_suppression.c ? Fire Suppression System Implementation
 * Reference: NFPA 15:2022, NFPA 12:2022, NFPA 2001:2022
 *
 * Implements suppression system design calculations, activation
 * sequences, discharge time, and PFD estimation.
 * Each function teaches an independent knowledge point:
 *   - Water demand calculation per NFPA 15
 *   - Clean agent mass per NFPA 2001 cup burner method
 *   - CO2 quantity per NFPA 12
 *   - Discharge criteria and sequence
 *   - Mechanical system PFD estimation
 */
#include "fgs_suppression.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ?? Initialization ????????????????????????????????????????????????????????? */

void suppression_init(fgs_suppression_t *sys, fgs_suppression_type_t type,
                       int id, const char *tag)
{
    if (!sys) return;
    memset(sys, 0, sizeof(fgs_suppression_t));
    sys->sys_id = id;
    sys->type = type;
    sys->state = SUPP_STATE_READY;
    sys->probability_of_success = 0.95;
    sys->pfd_avg = 0.0;
    if (tag) {
        strncpy(sys->tag, tag, sizeof(sys->tag) - 1);
    }

    /* NFPA defaults per type */
    switch (type) {
    case SUPP_WATER_DELUGE:
        sys->deluge.design_density = 10.2;  /* L/min/m? (0.25 gpm/ft?) */
        sys->deluge.k_factor = 80.0;
        sys->deluge.activation_delay = 2.0;
        sys->deluge.min_run_time = 30.0;     /* minutes */
        sys->deluge.supply_pressure = 7.0;   /* bar */
        break;
    case SUPP_CO2_TOTAL_FLOODING:
        sys->co2.flooding_factor = 0.8;      /* kg/m? for surface fires */
        sys->co2.soak_time = 20.0;           /* minutes */
        sys->co2.liquid_phase_time = 1.0;
        sys->co2.deep_seated = 0;
        break;
    case SUPP_CLEAN_AGENT_HFC227:
        sys->clean_agent.design_concentration = 7.0;  /* % v/v, typical */
        sys->clean_agent.discharge_time = 10.0;       /* seconds, NFPA 2001 */
        sys->clean_agent.hold_time = 10.0;            /* minutes */
        break;
    case SUPP_WATER_SPRINKLER:
        sys->deluge.design_density = 4.1;
        sys->deluge.min_run_time = 30.0;
        break;
    default:
        break;
    }
}

/* ?? Water Demand (NFPA 15) ????????????????????????????????????????????????? */

double suppression_calculate_water_demand(const fgs_suppression_t *sys)
{
    if (!sys) return 0.0;
    if (sys->type != SUPP_WATER_DELUGE && sys->type != SUPP_WATER_SPRINKLER
        && sys->type != SUPP_WATER_MIST)
        return 0.0;

    /* NFPA 15 ?7.2: Q = design_density ? area_of_operation */
    return sys->deluge.design_density * sys->deluge.area_of_operation;
}

double suppression_calculate_run_time_volume(const fgs_suppression_t *sys)
{
    if (!sys) return 0.0;
    double demand = suppression_calculate_water_demand(sys);
    if (demand <= 0.0) return 0.0;

    /* Volume = demand [L/min] ? run_time [min] / 1000 [m?/L] */
    return demand * sys->deluge.min_run_time / 1000.0;
}

/* ?? Clean Agent Mass (NFPA 2001 Cup Burner) ???????????????????????????????? */

double suppression_calculate_clean_agent_mass(fgs_suppression_t *sys,
                                                double specific_volume)
{
    if (!sys || specific_volume <= 0.0) return 0.0;

    /* NFPA 2001 cup burner / PBPK equation:
     * m = (V / s) ? (C / (100 - C))
     * where V = enclosure_volume [m?],
     *       s = specific volume [m?/kg],
     *       C = design concentration [%]
     *
     * FM-200 (HFC-227ea): s = 0.1373 m?/kg at 1 atm, 20?C
     * Novec 1230 (FK-5-1-12): s = 0.0733 m?/kg
     */
    double V = sys->clean_agent.enclosure_volume;
    double C = sys->clean_agent.design_concentration;

    if (C >= 100.0 || C <= 0.0) return 0.0;

    double mass = (V / specific_volume) * (C / (100.0 - C));

    /* Add safety factor (20% per NFPA 2001 for leakage compensation) */
    mass *= 1.20;

    return mass;
}

/* ?? CO2 Quantity (NFPA 12) ????????????????????????????????????????????????? */

double suppression_calculate_co2_quantity(const fgs_suppression_t *sys)
{
    if (!sys) return 0.0;

    /* NFPA 12 total flooding quantity:
     * For surface fires:
     *   Q_basic = flooding_factor ? enclosure_volume
     *   Q_opening = compensation_addition ? opening_area
     *   Q_total = Q_basic + Q_opening
     *
     * For deep-seated fires:
     *   Q = flooding_factor ? V + 4 ? surface_area (kg/m? compensation)
     */
    double V = sys->co2.enclosure_volume;
    double ff = sys->co2.flooding_factor;

    if (V <= 0.0 || ff <= 0.0) return 0.0;

    double q_basic = ff * V;

    if (sys->co2.deep_seated) {
        /* Deep-seated fire: compensate for surface heat absorption */
        double surface_compensation = 4.0 * sys->co2.surface_area;
        q_basic += surface_compensation;
    }

    /* Add compensation for openings */
    double q_opening = sys->co2.compensation_addition * sys->co2.opening_area;
    double q_total = q_basic + q_opening;

    /* Minimum 20% safety factor per NFPA 12 */
    return q_total * 1.20;
}

/* ?? Discharge Criteria & Sequence ??????????????????????????????????????????? */

int suppression_check_discharge_criteria(const fgs_suppression_t *sys,
                                           int doors_closed)
{
    if (!sys) return 0;
    if (sys->state == SUPP_STATE_FAULT || sys->state == SUPP_STATE_INHIBITED)
        return 0;
    if (sys->state == SUPP_STATE_DEPLETED) return 0;

    /* For gaseous systems, enclosure must be sealed */
    if (sys->type == SUPP_CO2_TOTAL_FLOODING ||
        sys->type == SUPP_CLEAN_AGENT_HFC227 ||
        sys->type == SUPP_CLEAN_AGENT_FK5112 ||
        sys->type == SUPP_CLEAN_AGENT_IG541) {
        if (!doors_closed) return 0;
    }

    /* Must have agent remaining */
    if (sys->agent_remaining_pct <= 0.0 && sys->state != SUPP_STATE_READY) {
        return 0;
    }

    return 1;
}

fgs_suppression_state_t suppression_activate_sequence(
    fgs_suppression_t *sys, double current_time, double delta_time)
{
    if (!sys) return SUPP_STATE_FAULT;
    (void)current_time;

    switch (sys->state) {
    case SUPP_STATE_READY:
        /* Begin activation countdown */
        sys->state = SUPP_STATE_PRE_ACTIVATION;
        /* Countdown based on system type */
        if (sys->type == SUPP_WATER_DELUGE) {
            sys->activation_countdown = sys->deluge.activation_delay;
        } else {
            sys->activation_countdown = 30.0; /* 30s evacuation delay */
        }
        break;

    case SUPP_STATE_PRE_ACTIVATION:
        sys->activation_countdown -= delta_time;
        if (sys->activation_countdown <= 0.0) {
            sys->state = SUPP_STATE_ACTIVATING;
        }
        break;

    case SUPP_STATE_ACTIVATING:
        /* Transition to discharging */
        sys->state = SUPP_STATE_DISCHARGING;
        sys->agent_remaining_pct = 100.0;
        if (sys->type == SUPP_WATER_DELUGE) {
            sys->flow_rate = suppression_calculate_water_demand(sys);
        }
        break;

    case SUPP_STATE_DISCHARGING:
        /* Deplete agent */
        if (sys->type == SUPP_WATER_DELUGE) {
            double total_vol = suppression_calculate_run_time_volume(sys);
            double elapsed_rate = sys->flow_rate * delta_time / 60000.0; /* m? */
            sys->agent_remaining_pct -= (elapsed_rate / total_vol) * 100.0;
        } else {
            double discharge_time = suppression_calculate_discharge_time(sys);
            if (discharge_time > 0.0) {
                sys->agent_remaining_pct -= (delta_time / discharge_time) * 100.0;
            }
        }
        if (sys->agent_remaining_pct <= 0.0) {
            sys->agent_remaining_pct = 0.0;
            sys->state = SUPP_STATE_DEPLETED;
        }
        break;

    default:
        break;
    }

    return sys->state;
}

int suppression_abort(fgs_suppression_t *sys)
{
    if (!sys) return 0;
    if (sys->state == SUPP_STATE_PRE_ACTIVATION) {
        sys->state = SUPP_STATE_ABORTED;
        return 1;
    }
    return 0; /* Too late ? already discharging */
}

/* ?? Discharge Time ?????????????????????????????????????????????????????????? */

double suppression_calculate_discharge_time(const fgs_suppression_t *sys)
{
    if (!sys) return 0.0;

    switch (sys->type) {
    case SUPP_WATER_DELUGE:
    case SUPP_WATER_SPRINKLER:
        /* Based on water supply volume and demand */
        {
            double demand = suppression_calculate_water_demand(sys);
            if (demand <= 0.0) return INFINITY;
            double vol = sys->deluge.water_supply_volume; /* m? */
            if (vol <= 0.0) return 0.0;
            return (vol * 1000.0 / demand) * 60.0; /* seconds */
        }

    case SUPP_CLEAN_AGENT_HFC227:
    case SUPP_CLEAN_AGENT_FK5112:
    case SUPP_CLEAN_AGENT_IG541:
        /* NFPA 2001: must discharge in ? 10 seconds */
        return sys->clean_agent.discharge_time;

    case SUPP_CO2_TOTAL_FLOODING:
        /* NFPA 12: liquid phase in 1 min, plus soak */
        return sys->co2.liquid_phase_time * 60.0;

    default:
        return 60.0; /* Default 1 minute */
    }
}

/* ?? PFD Estimation ????????????????????????????????????????????????????????? */

double suppression_calculate_pfd(const fgs_suppression_t *sys, double ti)
{
    if (!sys || ti <= 0.0) return 1.0;

    /* Mechanical systems have additional degradation:
     * - Sticking valves add 20% to PFD
     * - Nozzle clogging adds 5% per nozzle
     * - Water supply uncertainty adds 10%
     */
    double pfd_electronic = sys->lambda_du_fail_danger * ti / 2.0;

    /* Mechanical degradation factor */
    double mechanical_factor = 1.0;
    if (sys->type == SUPP_WATER_DELUGE || sys->type == SUPP_WATER_SPRINKLER) {
        mechanical_factor = 1.0 + 0.20;  /* sticking valve */
        if (sys->deluge.n_nozzles > 0) {
            mechanical_factor += 0.005 * sys->deluge.n_nozzles;
        }
        mechanical_factor += 0.10; /* water supply uncertainty */
    }

    double pfd = pfd_electronic * mechanical_factor;
    if (pfd > 1.0) pfd = 1.0;
    return pfd;
}

/* ?? Validation ?????????????????????????????????????????????????????????????? */

int suppression_validate(const fgs_suppression_t *sys)
{
    if (!sys) return 0;

    /* Check type-appropriate parameters */
    switch (sys->type) {
    case SUPP_WATER_DELUGE:
    case SUPP_WATER_SPRINKLER:
        if (sys->deluge.design_density <= 0.0) return 0;
        if (sys->deluge.area_of_operation <= 0.0) return 0;
        if (sys->deluge.nozzle_spacing <= 0.0) return 0;
        if (sys->deluge.supply_pressure <= 0.0) return 0;
        break;

    case SUPP_CO2_TOTAL_FLOODING:
        if (sys->co2.enclosure_volume <= 0.0) return 0;
        if (sys->co2.flooding_factor <= 0.0) return 0;
        break;

    case SUPP_CLEAN_AGENT_HFC227:
    case SUPP_CLEAN_AGENT_FK5112:
    case SUPP_CLEAN_AGENT_IG541:
        if (sys->clean_agent.enclosure_volume <= 0.0) return 0;
        if (sys->clean_agent.design_concentration <= 0.0) return 0;
        if (sys->clean_agent.design_concentration >= 100.0) return 0;
        break;

    default:
        return 1;
    }

    return 1;
}

/* ?? Type String ????????????????????????????????????????????????????????????? */

const char *suppression_get_type_string(fgs_suppression_type_t type)
{
    switch (type) {
    case SUPP_WATER_DELUGE:          return "Water Deluge (NFPA 15)";
    case SUPP_WATER_SPRINKLER:       return "Water Sprinkler (NFPA 13)";
    case SUPP_WATER_MIST:            return "Water Mist (NFPA 750)";
    case SUPP_FOAM_LOW_EXPANSION:    return "Low-Expansion Foam (NFPA 11)";
    case SUPP_FOAM_MED_EXPANSION:    return "Medium-Expansion Foam";
    case SUPP_FOAM_HIGH_EXPANSION:   return "High-Expansion Foam";
    case SUPP_CO2_TOTAL_FLOODING:    return "CO2 Total Flooding (NFPA 12)";
    case SUPP_CO2_LOCAL_APPLICATION: return "CO2 Local Application";
    case SUPP_CLEAN_AGENT_HFC227:    return "Clean Agent FM-200 (NFPA 2001)";
    case SUPP_CLEAN_AGENT_FK5112:    return "Clean Agent Novec 1230";
    case SUPP_CLEAN_AGENT_IG541:     return "Clean Agent Inergen";
    case SUPP_DRY_CHEMICAL:          return "Dry Chemical";
    case SUPP_WET_CHEMICAL:          return "Wet Chemical";
    default:                         return "Unknown Suppression Type";
    }
}
