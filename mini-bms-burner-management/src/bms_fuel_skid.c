/**
 * @file src/bms_fuel_skid.c
 * @brief Fuel Gas Skid Control & Safety — API RP 556 / NFPA 85
 *
 * The fuel gas skid is the mechanical subsystem that conditions, filters,
 * pressure-regulates, and safety-isolates the fuel supply to the burners.
 *
 * Key components (NFPA 85 §4.6, API RP 556 §4):
 *   1. Isolation valve (manual + automatic)
 *   2. Strainer / filter
 *   3. Pressure regulator (PCV — pressure control valve)
 *   4. Low-pressure switch (PSL)
 *   5. High-pressure switch (PSH)
 *   6. Safety shutoff valves (SSOV) — double-block-and-bleed
 *   7. Vent valve
 *   8. Pressure gauges / transmitters
 *
 * Knowledge Coverage: L6 (Canonical — fuel skid protection)
 *                     L7 (Industrial applications — API RP 556)
 *                     L4 (NFPA 85)
 *
 * API RP 556 — Instrumentation, Control, and Protective Systems for
 *              Gas Fired Heaters (industry standard for fuel skid design)
 */

#include "bms_core.h"
#include "bms_safety.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* ---------------------------------------------------------------------------
 * L6 — Fuel gas skid component definitions
 * ------------------------------------------------------------------------- */

/** Pressure safety switch types */
typedef enum {
    PRESSURE_SWITCH_LOW = 0,   /**< PSL — trips on pressure below setpoint */
    PRESSURE_SWITCH_HIGH,      /**< PSH — trips on pressure above setpoint */
    PRESSURE_SWITCH_LOW_LOW,   /**< PSLL — secondary low trip */
    PRESSURE_SWITCH_HIGH_HIGH, /**< PSHH — secondary high trip */
} pressure_switch_type_t;

/** Fuel skid configuration */
typedef struct {
    double regulator_setpoint_inwc;        /**< Desired downstream pressure */
    double psl_setpoint_inwc;              /**< Low-pressure trip setpoint */
    double psh_setpoint_inwc;              /**< High-pressure trip setpoint */
    double psll_setpoint_inwc;             /**< Low-low trip (secondary) */
    double pshh_setpoint_inwc;             /**< High-high trip (secondary) */
    double filter_dp_max_inwc;             /**< Max filter differential pressure */
    double strainer_dp_max_psid;           /**< Max strainer ΔP before cleaning */
    bool   upstream_isolation_open;        /**< Manual isolation valve status */
    bool   automatic_isolation_open;       /**< ESD-actuated isolation valve */
    bool   vent_valve_open;               /**< Inter-valve vent position */
} bms_fuel_skid_config_t;

/** Fuel skid live data */
typedef struct {
    double upstream_pressure_inwc;     /**< Supply header pressure */
    double downstream_pressure_inwc;   /**< After regulator, before SSOVs */
    double burner_header_pressure_inwc;/**< After SSOVs, to burners */
    double filter_dp_inwc;            /**< Filter pressure drop */
    double strainer_dp_psid;          /**< Strainer pressure drop */
    double fuel_flow_scfh;            /**< Fuel flow rate (standard cubic ft/hr) */
    double fuel_temperature_f;        /**< Fuel temperature */
    bool   low_pressure_tripped;      /**< PSL has tripped */
    bool   high_pressure_tripped;     /**< PSH has tripped */
    bool   low_low_pressure_tripped;  /**< PSLL has tripped */
    bool   high_high_pressure_tripped;/**< PSHH has tripped */
    bool   ssov1_closed;              /**< Primary SSOV limit switch */
    bool   ssov2_closed;              /**< Secondary SSOV limit switch */
    time_t last_filter_change;        /**< Last filter replacement timestamp */
} bms_fuel_skid_data_t;

/* ---------------------------------------------------------------------------
 * L4 — Fuel gas pressure within safe range check (NFPA 85 §4.6.2)
 *
 * Gas pressure must stay within the PSL-PSH window.
 * Outside this window = unsafe combustion = trip.
 *
 * Low gas pressure risks:
 *   - Flame instability / flameout
 *   - Flashback into burner internals
 *   - Incomplete combustion (CO formation)
 *
 * High gas pressure risks:
 *   - Flame lift-off from burner
 *   - Over-firing (excess heat release)
 *   - Fuel-rich combustion (soot, explosion risk)
 * ------------------------------------------------------------------------- */

bool bms_fuel_pressure_in_range(double current_pressure_inwc,
                                 double psl_setpoint,
                                 double psh_setpoint) {
    if (psl_setpoint >= psh_setpoint) return false; /* Invalid configuration */
    return (current_pressure_inwc >= psl_setpoint &&
            current_pressure_inwc <= psh_setpoint);
}

/* ---------------------------------------------------------------------------
 * L7 — Fuel gas flow estimation (orifice plate method)
 *
 * For natural gas through an orifice plate:
 *   Q = C × √(ΔP / ρ)
 *
 * where:
 *   Q = volumetric flow (SCFH)
 *   C = flow coefficient (orifice geometry + discharge)
 *   ΔP = differential pressure across orifice (inWC)
 *   ρ = gas density at flowing conditions (lb/ft³)
 *
 * Simplified for standard natural gas (SG ≈ 0.60):
 *   Q ≈ C_flow × √(ΔP × P_abs / T_abs)
 *
 * Reference: AGA Report No. 3 (orifice metering of natural gas)
 * ------------------------------------------------------------------------- */

double bms_fuel_flow_estimate_orifice(double dp_inwc, double upstream_psig,
                                       double temperature_f,
                                       double orifice_coefficient) {
    if (dp_inwc < 0.0 || orifice_coefficient <= 0.0) return -1.0;

    /* Absolute pressure (psia) = gauge + atmospheric (14.7 psi) */
    double p_abs_psia = upstream_psig + 14.7;

    /* Absolute temperature (°R = °F + 459.67) */
    double t_abs_rankine = temperature_f + 459.67;

    if (t_abs_rankine <= 0.0) return -1.0;

    /* Flow ∝ √(ΔP × P_abs / T_abs) */
    double driving_head = dp_inwc * p_abs_psia / t_abs_rankine;

    if (driving_head < 0.0) return 0.0;

    return orifice_coefficient * sqrt(driving_head);
}

/* ---------------------------------------------------------------------------
 * L6 — Filter differential pressure monitoring
 *
 * As the filter loads with particulates, ΔP increases.
 * When ΔP exceeds max_dp, the filter must be changed.
 *
 * Consequences of excessive filter ΔP:
 *   - Reduced gas flow to burners (fuel starvation)
 *   - Possible filter rupture (particulates to burners)
 *   - Burner flame instability
 *
 * This function determines if filter change is needed.
 * ------------------------------------------------------------------------- */

bool bms_filter_change_needed(double current_dp_inwc, double max_dp_inwc,
                               double alarm_margin_pct) {
    if (max_dp_inwc <= 0.0) return false;

    double alarm_threshold = max_dp_inwc * (1.0 - alarm_margin_pct / 100.0);
    return (current_dp_inwc >= alarm_threshold);
}

/* ---------------------------------------------------------------------------
 * L7 — Fuel gas heating value compensation
 *
 * Burner firing rate control requires compensating for variations
 * in fuel gas composition (Wobbe Index changes).
 *
 * Wobbe Index = HHV / √SG
 *
 * where:
 *   HHV = higher heating value (BTU/SCF)
 *   SG = specific gravity relative to air
 *
 * When WI changes, flow must be adjusted to maintain constant
 * heat input to the process.
 *
 * Reference: API RP 556 §5.3 (fuel gas analysis for combustion control)
 * ------------------------------------------------------------------------- */

double bms_wobbe_index(double hhv_btu_per_scf, double specific_gravity) {
    if (hhv_btu_per_scf <= 0.0 || specific_gravity <= 0.0) return -1.0;
    return hhv_btu_per_scf / sqrt(specific_gravity);
}

/**
 * @brief  Calculate fuel flow compensation factor for Wobbe Index change.
 *         If WI drops (lower energy content), flow must increase to
 *         maintain constant heat release.
 *
 *         Flow_multiplier = WI_design / WI_current
 *         Then: compensated_flow = base_flow × flow_multiplier
 *
 * @param wobbe_design    Wobbe Index at design conditions
 * @param wobbe_current   Current measured/calculated Wobbe Index
 * @return Compensation multiplier (≥ 1.0 when WI is lower than design)
 */
double bms_wobbe_compensation(double wobbe_design, double wobbe_current) {
    if (wobbe_design <= 0.0 || wobbe_current <= 0.0) return -1.0;
    return wobbe_design / wobbe_current;
}

/* ---------------------------------------------------------------------------
 * L6 — Double-block-and-bleed valve sequence
 *
 * NFPA 85 §4.6.4 requires two safety shutoff valves in series with
 * a vent between them. This arrangement ensures that a single valve
 * failure cannot leak fuel into the furnace.
 *
 * Normal sequence:
 *   - Pre-purge:  Both SSOVs CLOSED, vent OPEN (prevents leakage accumulation)
 *   - Ignition:   Vent CLOSED, SSOV1 OPEN, SSOV2 OPEN (fuel flows to burner)
 *   - Run:        Both OPEN, vent CLOSED
 *   - Shutdown:   Both SSOVs CLOSE, vent OPEN (depressurise inter-valve space)
 *
 * This function verifies the sequence state is valid.
 * ------------------------------------------------------------------------- */

typedef enum {
    DBV_STATE_SAFE = 0,       /**< Both SSOVs closed, vent open — safe */
    DBV_STATE_OPERATING,      /**< Both SSOVs open, vent closed — running */
    DBV_STATE_TESTING,        /**< Valve proving test in progress */
    DBV_STATE_FAULT_LEAKING,  /**< Pressure rise in inter-valve space (leaking upstream SSOV) */
    DBV_STATE_FAULT_VENT,     /**< Vent stuck closed */
} dbv_state_t;

/**
 * @brief  Determine the state of the double-block-and-bleed arrangement.
 *
 * @param ssov1_open   Primary SSOV position
 * @param ssov2_open   Secondary SSOV position
 * @param vent_open    Inter-valve vent position
 * @param inter_pressure_inwc  Pressure in the inter-valve space
 * @return Current DBV state
 */
dbv_state_t bms_dbv_state_check(bool ssov1_open, bool ssov2_open,
                                 bool vent_open, double inter_pressure_inwc) {
    const double PRESSURE_FAULT_THRESHOLD_INWC = 0.5;

    if (!ssov1_open && !ssov2_open) {
        if (vent_open) {
            /* Safe state: both closed, vent open */
            if (inter_pressure_inwc > PRESSURE_FAULT_THRESHOLD_INWC) {
                return DBV_STATE_FAULT_LEAKING; /* Upstream valve leaking */
            }
            return DBV_STATE_SAFE;
        } else {
            return DBV_STATE_FAULT_VENT; /* Vent stuck closed */
        }
    } else if (ssov1_open && ssov2_open) {
        if (!vent_open) {
            return DBV_STATE_OPERATING; /* Normal operation */
        } else {
            return DBV_STATE_FAULT_VENT; /* Vent should be closed during operation */
        }
    }

    /* Any other state is a fault (partial open/close) */
    return DBV_STATE_FAULT_LEAKING;
}

/* ---------------------------------------------------------------------------
 * L7 — Fuel gas header pressure control (regulator performance)
 *
 * The pressure regulator maintains downstream pressure within
 * acceptable limits despite upstream pressure variations.
 *
 * Regulator droop (offset):
 *   The regulator outlet pressure drops as flow increases.
 *   Droop% = (P_noflow − P_fullflow) / P_setpoint × 100%
 *
 * Excessive droop indicates:
 *   - Undersized regulator
 *   - Worn regulator internals
 *   - Upstream pressure too low (inadequate supply)
 * ------------------------------------------------------------------------- */

double bms_regulator_droop(double noflow_pressure, double fullflow_pressure,
                            double setpoint_pressure) {
    if (setpoint_pressure <= 0.0) return -1.0;
    return 100.0 * (noflow_pressure - fullflow_pressure) / setpoint_pressure;
}

/* ---------------------------------------------------------------------------
 * L6 — Fuel gas temperature effect on flow measurement
 *
 * Gas density is temperature-dependent:
 *   ρ₂ = ρ₁ × (P₂/P₁) × (T₁/T₂)   (ideal gas law)
 *
 * For flow compensation:
 *   Q_compensated = Q_measured × √(T_design / T_actual)  (for mass-flow equivalence)
 *
 * This is important for custody transfer and combustion control accuracy.
 * ------------------------------------------------------------------------- */

double bms_temperature_compensated_flow(double measured_flow,
                                         double design_temp_f,
                                         double actual_temp_f) {
    /* Convert to absolute (Rankine) */
    double t_design_r = design_temp_f + 459.67;
    double t_actual_r = actual_temp_f + 459.67;

    if (t_design_r <= 0.0 || t_actual_r <= 0.0) return -1.0;

    return measured_flow * sqrt(t_design_r / t_actual_r);
}

/* ---------------------------------------------------------------------------
 * L6 — Fuel skid leak test (tightness test)
 *
 * Before startup, the fuel skid must pass a tightness test.
 * This verifies no gas is leaking into the furnace during
 * the pre-purge period.
 *
 * Test: pressurise the skid to operating pressure, then isolate.
 * Monitor pressure for a set period. The pressure must not
 * decrease more than a small amount.
 *
 * NFPA 85 §4.6.4 — Valve seal tightness verification.
 * ------------------------------------------------------------------------- */

bool bms_fuel_skid_tightness_test(double pressure_start, double pressure_end,
                                   uint32_t test_duration_min,
                                   double max_pressure_drop_per_min) {
    if (test_duration_min == 0) return false;
    if (pressure_start < pressure_end) {
        /* Pressure increased — impossible in a sealed system */
        return false;
    }

    double pressure_drop = pressure_start - pressure_end;
    double drop_rate = pressure_drop / (double)test_duration_min;

    return (drop_rate <= max_pressure_drop_per_min);
}

/* ---------------------------------------------------------------------------
 * L7 — Burner turndown ratio calculation
 *
 * Turndown ratio = max firing rate / min stable firing rate
 *
 * Higher turndown = more operating flexibility.
 * Typical natural gas burners: 5:1 to 10:1
 * High-turndown burners: 15:1 to 20:1
 *
 * Turndown affects:
 *   - How low the burner can modulate before cycling on/off
 *   - Process temperature control stability
 *   - Fuel efficiency (less cycling = less purge loss)
 * ------------------------------------------------------------------------- */

double bms_burner_turndown_ratio(double max_firing_rate_btuhr,
                                  double min_stable_firing_rate_btuhr) {
    if (min_stable_firing_rate_btuhr <= 0.0) return -1.0;
    if (max_firing_rate_btuhr < min_stable_firing_rate_btuhr) return -1.0;
    return max_firing_rate_btuhr / min_stable_firing_rate_btuhr;
}

/* ---------------------------------------------------------------------------
 * L7 — Excess air calculation for combustion efficiency
 *
 * % Excess Air = (actual air − stoichiometric air) / stoichiometric air × 100%
 *
 * For natural gas, stoichiometric air ≈ 9.5 ft³ air / ft³ gas
 * (approximately, depending on gas composition).
 *
 * Typical excess air:
 *   - Natural gas burners: 10-15%
 *   - Oil burners: 15-25%
 *   - Too low → incomplete combustion (CO, soot)
 *   - Too high → wasted heat up the stack (low efficiency)
 *
 * O₂ in flue gas is used to infer excess air:
 *   % Excess Air ≈ %O₂ × 100 / 21   (approximation for natural gas)
 * ------------------------------------------------------------------------- */

double bms_excess_air_percent(double actual_airflow_scfh,
                               double fuel_flow_scfh,
                               double stoichiometric_air_ratio) {
    if (fuel_flow_scfh <= 0.0 || stoichiometric_air_ratio <= 0.0) return -1.0;

    double stoich_air = fuel_flow_scfh * stoichiometric_air_ratio;
    if (stoich_air <= 0.0) return -1.0;

    return 100.0 * (actual_airflow_scfh - stoich_air) / stoich_air;
}

/**
 * @brief  Estimate excess air from flue gas O₂ percentage.
 *         Approximation: %EA ≈ %O₂ × 100 / (21 − %O₂)
 *
 *         More precisely, for natural gas: %EA ≈ %O₂ × K
 *         where K ≈ 4.76 for natural gas (varies with fuel composition).
 *
 * @param o2_pct       Oxygen percentage in dry flue gas
 * @param fuel_factor  Fuel-specific factor (natural gas ≈ 4.76)
 * @return Estimated excess air percentage, or -1 on error
 */
double bms_excess_air_from_o2(double o2_pct, double fuel_factor) {
    if (o2_pct < 0.0 || o2_pct > 21.0 || fuel_factor <= 0.0) return -1.0;

    /* Orsat analysis: %EA ≈ %O₂ × 100 / (21 − %O₂) */
    double denominator = 21.0 - o2_pct;
    if (denominator <= 0.0) return -1.0; /* Infinitely diluted */

    return o2_pct * 100.0 / denominator;
}

/* ---------------------------------------------------------------------------
 * L7 — Fuel gas lower flammability limit (LFL) check
 *
 * Methane (CH₄) LFL = 5% by volume in air (50,000 ppm)
 * Below LFL: too lean to burn → no explosion hazard
 * Above UFL (15% for CH₄): too rich to burn → but dilution creates
 *                            a flammable mixture somewhere
 *
 * For furnace explosion protection (NFPA 85 §5.8):
 *   - Furnace must be purged to < 25% LFL before ignition
 *   - Continuous combustible gas monitoring required on large units
 * ------------------------------------------------------------------------- */

bool bms_combustible_gas_safe(double gas_concentration_pct,
                               double lfl_pct,
                               double safety_factor) {
    if (lfl_pct <= 0.0 || safety_factor <= 0.0 || safety_factor > 1.0) {
        return false;
    }

    double safe_threshold = lfl_pct * safety_factor;
    return (gas_concentration_pct < safe_threshold);
}

/* ---------------------------------------------------------------------------
 * L6 — Flame arrestor pressure drop monitoring
 *
 * Detonation/flame arrestors in the fuel gas line prevent flashback.
 * As they foul, ΔP increases. Excessive ΔP restricts fuel flow.
 * ------------------------------------------------------------------------- */

double bms_flame_arrestor_health(double current_dp_inwc,
                                  double clean_dp_inwc,
                                  double max_allowable_dp_inwc) {
    if (clean_dp_inwc <= 0.0 || max_allowable_dp_inwc <= clean_dp_inwc) {
        return -1.0;
    }

    /* Health = 100% when clean, 0% when at max allowable */
    double range = max_allowable_dp_inwc - clean_dp_inwc;
    double margin = max_allowable_dp_inwc - current_dp_inwc;

    if (margin < 0.0) return 0.0; /* Exceeded — must replace */
    return 100.0 * margin / range;
}

/* ---------------------------------------------------------------------------
 * L7 — Fuel gas consumption tracking
 *
 * For environmental reporting (EPA GHG Mandatory Reporting Rule)
 * and combustion efficiency monitoring.
 *
 * CO₂ emissions = fuel_usage × emission_factor
 * For natural gas: ≈ 117 lb CO₂ / MMBTU  (EPA default)
 * ------------------------------------------------------------------------- */

double bms_co2_emissions_estimate(double fuel_flow_scfh,
                                   double hhv_btu_per_scf,
                                   double co2_factor_lb_per_mmbtu,
                                   double operating_hours) {
    if (hhv_btu_per_scf <= 0.0 || co2_factor_lb_per_mmbtu < 0.0) return -1.0;

    /* Heat input rate: BTU/hr = SCFH × BTU/SCF */
    double heat_input_btu_per_hr = fuel_flow_scfh * hhv_btu_per_scf;

    /* MMBTU/hr = BTU/hr / 1e6 */
    double mmbtu_per_hr = heat_input_btu_per_hr / 1e6;

    /* Total MMBTU over operating period */
    double total_mmbtu = mmbtu_per_hr * operating_hours;

    /* CO₂ = MMBTU × emission_factor (lb/MMBTU) */
    return total_mmbtu * co2_factor_lb_per_mmbtu;
}
