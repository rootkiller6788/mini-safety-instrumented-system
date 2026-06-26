/*
 * fgs_response.h ? FGS End-to-End Response Time Analysis
 * Reference: ISA TR 84.00.07:2018 Section 9 (Response Time)
 *            NFPA 72:2022 Chapter 10 (Performance-Based Design)
 *            SFPE Handbook, 5th Ed. (Detection & Activation Time)
 *
 * The total FGS response time is the sum of:
 *   T_total = T_detection + T_processing + T_actuation + T_effectiveness
 *
 * where:
 *   T_detection ? time from event start to first detector alarm
 *     depends on detector type, fire/gas growth, and distance
 *   T_processing ? logic solver scan + voting logic + output activation
 *     typically 0.1-1.0 seconds for safety PLC
 *   T_actuation ? suppression system activation delay
 *     mechanical: valve stroke time + water travel time
 *   T_effectiveness ? time for suppression to control the hazard
 *     fire: water reaching flame; gas: dispersion below LEL
 *
 * FGS response time must be less than the process safety time (PST)
 * for the SIF to be effective.
 */

#ifndef FGS_RESPONSE_H
#define FGS_RESPONSE_H

#include "fgs_detector.h"
#include "fgs_dispersion.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Fire Growth Model Types ???????????????????????????????????????????????? */
typedef enum {
    FIRE_GROWTH_ULTRA_FAST = 0,  /* t? fire, tg = 75s  (pool fire accelerants) */
    FIRE_GROWTH_FAST       = 1,  /* t? fire, tg = 150s (combustible liquids) */
    FIRE_GROWTH_MEDIUM     = 2,  /* t? fire, tg = 300s (solid fuels) */
    FIRE_GROWTH_SLOW       = 3,  /* t? fire, tg = 600s (dense wood) */
    FIRE_GROWTH_USER       = 4   /* User-defined HRR curve */
} fgs_fire_growth_t;

/* ?? Fire Scenario ????????????????????????????????????????????????????????? */
typedef struct {
    fgs_fire_growth_t growth_type;
    double      growth_time;           /* tg for t? fire [s] */
    double      peak_hrr;              /* Peak heat release rate [kW] */
    double      fire_x, fire_y, fire_z;  /* Fire location [m] */
    double      fire_diameter;         /* Fire base diameter [m] */
    double      flame_height;          /* Estimated flame height [m] */
    double      ceiling_height;        /* Ceiling height at this location [m] */
    double      radial_distance;       /* Distance from fire to ceiling [m] */
} fgs_fire_scenario_t;

/* ?? Response Time Breakdown ???????????????????????????????????????????????? */
typedef struct {
    double      t_detection;           /* Time from fire/gas start to detector alarm [s] */
    double      t_processing;          /* FGS logic solver processing time [s] */
    double      t_actuation;           /* Suppression system actuation delay [s] */
    double      t_effectiveness;       /* Time from discharge to hazard control [s] */
    double      t_total;               /* Total FGS response time [s] */
    double      process_safety_time;   /* PST: max allowable time before consequence [s] */
    int         is_effective;          /* 1 if T_total < PST */
    double      safety_margin;         /* PST - T_total [s] */
} fgs_response_time_t;

/* ?? Ceiling Jet Parameters ????????????????????????????????????????????????? */
typedef struct {
    double      ceiling_jet_temperature; /* Temperature rise in ceiling jet [K] */
    double      ceiling_jet_velocity;    /* Gas velocity in ceiling jet [m/s] */
    double      ceiling_jet_depth;       /* Depth of hot gas layer [m] */
    double      smoke_layer_height;      /* Height of smoke layer interface [m] */
} fgs_ceiling_jet_t;

/* ??? Response Time API ????????????????????????????????????????????????????? */

/**
 * response_fire_hrr ? Calculate fire heat release rate at time t.
 * Uses t? fire growth model:
 *   Q(t) = min(alpha * t?, Q_peak)
 *   alpha = 1000 / tg? [kW/s?]
 * Complexity: O(1). Source: NFPA 72 B.2.3, NFPA 92.
 *
 * @param scenario  Fire scenario definition
 * @param time      Time since ignition [s]
 * @return          Heat release rate [kW]
 */
double response_fire_hrr(const fgs_fire_scenario_t *scenario, double time);

/**
 * response_ceiling_jet ? Calculate ceiling jet properties above a fire.
 * Uses Alpert (1972) correlations for unconfined ceiling jets:
 *   T_max(r) = 5.38 * (Q/r)^(2/3) / H  for r/H ? 0.18
 *   T_max(r) = 16.9 * Q^(2/3) / H^(5/3)  for r/H > 0.18
 *   u_max(r) = 0.96 * (Q/H)^(1/3)  for r/H ? 0.15
 *
 * Complexity: O(1).
 *
 * @param scenario      Fire scenario
 * @param detector_pos  Detector position (used to compute radial distance)
 * @param jet_out       Ceiling jet parameters output
 */
void response_ceiling_jet(const fgs_fire_scenario_t *scenario,
                           double detector_x, double detector_y,
                           double detector_z,
                           fgs_ceiling_jet_t *jet_out);

/**
 * response_heat_detector_time ? Calculate heat detector activation time.
 * Combines:
 *   1. Fire growth to produce heat
 *   2. Ceiling jet transport (Alpert model)
 *   3. Detector thermal response (RTI model)
 * Iteratively solves for the time when T_detector = T_activation.
 * Complexity: O(iterations) where iterations depends on fire speed.
 *
 * @param scenario  Fire scenario
 * @param det       Heat detector with response params set
 * @return          Estimated activation time [s], or -1 if never activates
 */
double response_heat_detector_time(const fgs_fire_scenario_t *scenario,
                                    const fgs_detector_t *det);

/**
 * response_smoke_detector_time ? Calculate smoke detector activation time.
 * Combines: fire growth ? smoke production ? smoke transport (2-zone model)
 * ? detector optical response.
 * Complexity: O(1) simplified analytical solution.
 *
 * @param scenario      Fire scenario (used for HRR)
 * @param det           Smoke detector
 * @param smoke_yield   Smoke yield [g/g fuel] (0.01-0.15 typical)
 * @return              Estimated activation time [s]
 */
double response_smoke_detector_time(const fgs_fire_scenario_t *scenario,
                                     const fgs_detector_t *det,
                                     double smoke_yield);

/**
 * response_flame_detector_time ? Calculate flame detector response time.
 * Based on flame modulation frequency and optical path:
 *   T = T_electronics + T_algorithm (typically 1-10 seconds)
 * Mainly determined by fire size and distance ? if fire is within
 * detection range, response is fast (electronic, not thermal).
 * Complexity: O(1).
 *
 * @param det           Flame detector
 * @param fire_hrr      Fire heat release rate [kW]
 * @param distance      Distance from fire to detector [m]
 * @return              Estimated response time [s]
 */
double response_flame_detector_time(const fgs_detector_t *det,
                                      double fire_hrr, double distance);

/**
 * response_gas_detector_time ? Calculate gas detector response time.
 * Combines dispersion model (time for cloud to reach detector location)
 * with detector T90 sensor response.
 * Complexity: O(1).
 *
 * @param source        Gas release source parameters
 * @param atmo          Atmospheric conditions
 * @param det           Gas detector
 * @return              Estimated time to alarm [s]
 */
double response_gas_detector_time(const fgs_release_source_t *source,
                                    const fgs_atmosphere_t *atmo,
                                    const fgs_detector_t *det);

/**
 * response_total_fgs_time ? Calculate end-to-end FGS response time.
 * Sums detection, processing, actuation, and effectiveness components.
 * Complexity: O(N_detectors) for voting detection.
 *
 * @param detectors         Array of all detectors
 * @param n_detectors       Number of detectors
 * @param scenario          Fire scenario (or NULL for gas scenario)
 * @param source            Gas release (or NULL for fire scenario)
 * @param atmo              Atmospheric conditions (or NULL for fire)
 * @param voting_m_req      M required votes
 * @param proc_time         Logic solver processing time [s]
 * @param act_time          Actuation delay [s]
 * @param eff_time          Effectiveness time [s]
 * @param pst               Process safety time [s]
 * @param resp_out          Response time breakdown output
 */
void response_total_fgs_time(const fgs_detector_t *detectors, int n_detectors,
                              const fgs_fire_scenario_t *scenario,
                              const fgs_release_source_t *source,
                              const fgs_atmosphere_t *atmo,
                              int voting_m_req,
                              double proc_time, double act_time,
                              double eff_time, double pst,
                              fgs_response_time_t *resp_out);

/**
 * response_process_safety_time ? Calculate process safety time (PST).
 * PST is the time from the initiating event until the hazardous
 * consequence occurs WITHOUT any protective action.
 *
 * For gas: PST ? distance_to_ignition_source / wind_speed ? safety_factor
 * For fire: PST ? time for pool fire to reach critical equipment
 * Complexity: O(1).
 *
 * @param hazard_type       Type of hazard
 * @param distance_to_target Distance to nearest vulnerable target [m]
 * @param propagation_speed  Flame spread or gas transport speed [m/s]
 * @param safety_factor      Typically 0.5 (50% of worst-case time)
 * @return                  Process safety time [s]
 */
double response_process_safety_time(fgs_hazard_type_t hazard_type,
                                      double distance_to_target,
                                      double propagation_speed,
                                      double safety_factor);

/**
 * response_verify_sil_response_time ? Verify SIL response time requirement.
 * Checks that total FGS response time meets SIL target.
 * IEC 61508 requires T_SIF < PST / safety_margin.
 * Complexity: O(1).
 *
 * @param resp_time     FGS response time breakdown
 * @param sil           Target SIL (SIL 3 requires larger margin)
 * @return              1 if response time meets SIL requirement
 */
int response_verify_sil_response_time(const fgs_response_time_t *resp_time,
                                        int sil);

#ifdef __cplusplus
}
#endif

#endif /* FGS_RESPONSE_H */
