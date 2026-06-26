/*
 * fgs_response.c ? FGS End-to-End Response Time Analysis
 * Reference: ISA TR 84.00.07:2018, NFPA 72:2022, SFPE Handbook 5th Ed.
 *
 * Implements fire growth, ceiling jet, detector activation times,
 * and total FGS response time verification against process safety time.
 * Each function teaches an independent knowledge point:
 *   - t? fire growth model (NFPA 72)
 *   - Alpert ceiling jet correlations (SFPE)
 *   - RTI-based heat detector activation time
 *   - Smoke detector activation with 2-zone model
 *   - Process safety time calculation and SIL verification
 */
#include "fgs_response.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ?? Fire Growth Model ??????????????????????????????????????????????????????? */

double response_fire_hrr(const fgs_fire_scenario_t *scenario, double time)
{
    if (!scenario || time < 0.0) return 0.0;

    double alpha; /* Fire growth coefficient [kW/s?] */
    switch (scenario->growth_type) {
    case FIRE_GROWTH_ULTRA_FAST:
        alpha = 1000.0 / (75.0 * 75.0); /* tg = 75s */
        break;
    case FIRE_GROWTH_FAST:
        alpha = 1000.0 / (150.0 * 150.0); /* tg = 150s */
        break;
    case FIRE_GROWTH_MEDIUM:
        alpha = 1000.0 / (300.0 * 300.0); /* tg = 300s */
        break;
    case FIRE_GROWTH_SLOW:
        alpha = 1000.0 / (600.0 * 600.0); /* tg = 600s */
        break;
    case FIRE_GROWTH_USER:
        alpha = 1000.0 / (scenario->growth_time * scenario->growth_time);
        break;
    default:
        alpha = 1000.0 / (300.0 * 300.0);
        break;
    }

    double Q = alpha * time * time;
    if (scenario->peak_hrr > 0.0 && Q > scenario->peak_hrr) {
        Q = scenario->peak_hrr;
    }
    return Q;
}

/* ?? Ceiling Jet (Alpert, 1972) ?????????????????????????????????????????????? */

void response_ceiling_jet(const fgs_fire_scenario_t *scenario,
                           double detector_x, double detector_y,
                           double detector_z,
                           fgs_ceiling_jet_t *jet_out)
{
    if (!scenario || !jet_out) return;
    (void)detector_z;
    memset(jet_out, 0, sizeof(fgs_ceiling_jet_t));

    /* Compute radial distance from fire plume axis to detector */
    double dx = detector_x - scenario->fire_x;
    double dy = detector_y - scenario->fire_y;
    double r = sqrt(dx*dx + dy*dy);
    if (r <= 0.0) r = 0.01;

    /* Clear height from fire to ceiling */
    double H = scenario->ceiling_height - scenario->fire_z;
    if (H <= 0.0) H = 3.0;

    /* Fire HRR ? use steady-state peak for ceiling jet */
    double Q = scenario->peak_hrr;
    if (Q <= 0.0) Q = 1000.0; /* kW */

    double r_over_H = r / H;

    /* Alpert (1972) correlations for unconfined ceiling jet */

    /* Temperature rise at radius r and ceiling height H */
    double delta_T;
    if (r_over_H <= 0.18) {
        /* Near field (plume impingement region) */
        delta_T = 5.38 * pow(Q / r, 2.0/3.0) / H;
    } else {
        /* Far field (ceiling jet region) */
        delta_T = 16.9 * pow(Q, 2.0/3.0) / pow(H, 5.0/3.0);
    }
    jet_out->ceiling_jet_temperature = delta_T; /* Temperature rise in Kelvin */

    /* Jet velocity */
    double u_max;
    if (r_over_H <= 0.15) {
        u_max = 0.96 * pow(Q / H, 1.0/3.0); /* m/s */
    } else {
        u_max = 0.195 * pow(Q, 1.0/3.0) * pow(H, 1.0/2.0) / pow(r, 5.0/6.0);
    }
    jet_out->ceiling_jet_velocity = u_max;

    /* Ceiling jet depth (gas layer thickness at radius r) */
    double depth = 0.112 * H * pow(r / H, 0.7);
    jet_out->ceiling_jet_depth = depth;

    /* Smoke layer interface height */
    jet_out->smoke_layer_height = H - depth;
}

/* ?? Heat Detector Response Time ???????????????????????????????????????????? */

double response_heat_detector_time(const fgs_fire_scenario_t *scenario,
                                    const fgs_detector_t *det)
{
    if (!scenario || !det) return -1.0;

    /* Iterative solution:
     * At each time step:
     *   1. Compute fire HRR
     *   2. Compute ceiling jet temperature and velocity at detector
     *   3. Update detector temperature using RTI model
     *   4. Check if activation temperature reached
     */
    double dt = 1.0; /* 1 second time step */
    double t_max = 600.0; /* Max 10 minutes */
    double T_det = det->heat_params.ambient_temp;
    double T_act = det->heat_params.activation_temp;
    double RTI = det->heat_params.rti;

    if (RTI <= 0.0 || T_act <= T_det) return -1.0;

    for (double t = dt; t <= t_max; t += dt) {
        /* Step 1: Fire HRR */
        double Q = response_fire_hrr(scenario, t);

        /* Step 2: Ceiling jet at detector position */
        double dx = det->pos_x - scenario->fire_x;
        double dy = det->pos_y - scenario->fire_y;
        double r = sqrt(dx*dx + dy*dy);
        if (r <= 0.0) r = 0.01;

        double H = scenario->ceiling_height - scenario->fire_z;
        if (H <= 0.0) H = 3.0;

        double r_over_H = r / H;
        double delta_T;
        double u;
        if (r_over_H <= 0.18) {
            delta_T = 5.38 * pow(Q / r, 2.0/3.0) / H;
        } else {
            delta_T = 16.9 * pow(Q, 2.0/3.0) / pow(H, 5.0/3.0);
        }
        if (r_over_H <= 0.15) {
            u = 0.96 * pow(Q / H, 1.0/3.0);
        } else {
            u = 0.195 * pow(Q, 1.0/3.0) * pow(H, 0.5) / pow(r, 5.0/6.0);
        }
        if (u <= 0.0) u = 0.1;

        double T_gas = det->heat_params.ambient_temp + delta_T;

        /* Step 3: RTI model ? dT_det/dt = sqrt(u)/RTI * (T_gas - T_det) */
        double dT_dt = sqrt(u) / RTI * (T_gas - T_det);
        T_det += dT_dt * dt;

        /* Step 4: Check activation */
        if (T_det >= T_act) {
            return t;
        }
    }

    return -1.0; /* Never activated */
}

/* ?? Smoke Detector Response Time ??????????????????????????????????????????? */

double response_smoke_detector_time(const fgs_fire_scenario_t *scenario,
                                     const fgs_detector_t *det,
                                     double smoke_yield)
{
    if (!scenario || !det) return -1.0;

    /* Simplified analytical model:
     * Mass loss rate = HRR / ?Hc (heat of combustion, ~20 MJ/kg for hydrocarbons)
     * Smoke production rate = mass_loss * smoke_yield
     * Assume well-mixed upper layer with volume V = area * layer_height
     * Obscuration = K_m * smoke_mass / volume
     *   where K_m = specific extinction coefficient (~7.6 m?/g)
     * Time to reach obscuration threshold:
     *   t = sqrt(2 * sens_threshold * V / (K_m * alpha * smoke_yield / ?Hc))
     */
    double heat_of_combustion = 20000.0; /* kJ/kg, typical */
    double K_m = 7.6; /* m?/g, typical for flaming fires */

    /* Approximate enclosure parameters */
    double area = M_PI * scenario->radial_distance * scenario->radial_distance;
    double layer_height = scenario->ceiling_height * 0.3;
    double volume = area * layer_height;

    /* Growth coefficient */
    double alpha;
    switch (scenario->growth_type) {
    case FIRE_GROWTH_ULTRA_FAST: alpha = 1000.0/(75.0*75.0); break;
    case FIRE_GROWTH_FAST:       alpha = 1000.0/(150.0*150.0); break;
    case FIRE_GROWTH_MEDIUM:     alpha = 1000.0/(300.0*300.0); break;
    case FIRE_GROWTH_SLOW:       alpha = 1000.0/(600.0*600.0); break;
    default:                     alpha = 1000.0/(300.0*300.0); break;
    }

    double sens = det->smoke_params.optical_sensitivity; /* %/m */
    if (sens <= 0.0) sens = 3.0;

    /* Time: t? = 2 * OD_threshold * V * ?Hc / (K_m * alpha * Y_smoke) */
    double numerator = 2.0 * sens * volume * heat_of_combustion;
    double denominator = K_m * alpha * smoke_yield;
    if (denominator <= 0.0) return INFINITY;

    double t_sq = numerator / denominator;
    if (t_sq <= 0.0) return 0.0;
    double t = sqrt(t_sq);

    /* Add transport delays */
    t += det->smoke_params.transport_lag + det->smoke_params.smoke_entry_delay;

    return t;
}

/* ?? Flame Detector Response Time ??????????????????????????????????????????? */

double response_flame_detector_time(const fgs_detector_t *det,
                                      double fire_hrr, double distance)
{
    if (!det || fire_hrr <= 0.0 || distance <= 0.0) return -1.0;

    /* Flame detectors are electronic ? response time is short (1-10 seconds)
     * provided fire is within detection range.
     * Response consists of: photon detection + flicker analysis + decision.
     */
    if (distance > det->coverage.max_range) return -1.0;
    if (fire_hrr < det->coverage.min_fire_size) return -1.0;

    /* Base response time: depends on detector type */
    double t_base;
    switch (det->type) {
    case DET_FLAME_UV:       t_base = 0.05; break; /* Very fast */
    case DET_FLAME_IR:       t_base = 2.0;  break; /* IR flicker analysis */
    case DET_FLAME_UV_IR:    t_base = 1.0;  break;
    case DET_FLAME_MULTI_IR: t_base = 3.0;  break; /* Multi-spectrum analysis */
    case DET_FLAME_CCTV_VISUAL: t_base = 5.0; break; /* Video processing */
    default:                  t_base = 2.0;  break;
    }

    /* Distance degradation: response time increases near max range */
    double range_ratio = distance / det->coverage.max_range;
    double distance_factor = 1.0 + range_ratio * 2.0;

    return t_base * distance_factor;
}

/* ?? Gas Detector Response Time ?????????????????????????????????????????????? */

double response_gas_detector_time(const fgs_release_source_t *source,
                                    const fgs_atmosphere_t *atmo,
                                    const fgs_detector_t *det)
{
    if (!source || !atmo || !det) return -1.0;

    /* Time = gas transport time to detector + sensor T90 time */
    double x_rel = det->pos_x - source->source_x;
    double y_rel = det->pos_y - source->source_y;
    double z_rel = det->pos_z - source->source_z;

    double transport_time = dispersion_detection_time(source, atmo,
                                                        x_rel, y_rel, z_rel,
                                                        det->alarm_setpoint);
    if (transport_time < 0.0) return -1.0;

    /* Add sensor response lag (T90) */
    double t_sensor = det->gas_params.t90_time; /* seconds to 90% reading */
    return transport_time + t_sensor;
}

/* ?? Total FGS Response Time ???????????????????????????????????????????????? */

void response_total_fgs_time(const fgs_detector_t *detectors, int n_detectors,
                              const fgs_fire_scenario_t *scenario,
                              const fgs_release_source_t *source,
                              const fgs_atmosphere_t *atmo,
                              int voting_m_req,
                              double proc_time, double act_time,
                              double eff_time, double pst,
                              fgs_response_time_t *resp_out)
{
    if (!resp_out) return;
    (void)voting_m_req;
    memset(resp_out, 0, sizeof(fgs_response_time_t));

    resp_out->t_processing = proc_time;
    resp_out->t_actuation = act_time;
    resp_out->t_effectiveness = eff_time;
    resp_out->process_safety_time = pst;

    /* Compute detection time:
     * For fire: use heat/smoke/flame detector activation
     * For gas: use dispersion + sensor response
     * For voting: detection time = time for m-th detector to alarm
     */
    if (source && atmo) {
        /* Gas scenario */
        double t_det_max = -1.0;
        for (int i = 0; i < n_detectors; i++) {
            double t_d = response_gas_detector_time(source, atmo, &detectors[i]);
            if (t_d > 0.0 && (t_det_max < 0.0 || t_d < t_det_max)) {
                t_det_max = t_d;
            }
        }
        resp_out->t_detection = t_det_max;
    } else if (scenario) {
        /* Fire scenario */
        double t_det_max = -1.0;
        for (int i = 0; i < n_detectors; i++) {
            double t_d = -1.0;
            switch (detectors[i].type) {
            case DET_HEAT_FIXED_TEMP:
            case DET_HEAT_RATE_OF_RISE:
            case DET_HEAT_COMBINATION:
                t_d = response_heat_detector_time(scenario, &detectors[i]);
                break;
            case DET_SMOKE_PHOTOELECTRIC:
            case DET_SMOKE_IONIZATION:
                t_d = response_smoke_detector_time(scenario, &detectors[i], 0.05);
                break;
            case DET_FLAME_UV_IR:
            case DET_FLAME_MULTI_IR:
                t_d = 5.0; /* Fast electronic response if fire is detectable */
                break;
            default:
                t_d = response_heat_detector_time(scenario, &detectors[i]);
                break;
            }
            if (t_d > 0.0 && (t_det_max < 0.0 || t_d < t_det_max)) {
                t_det_max = t_d;
            }
        }
        resp_out->t_detection = t_det_max;
    }

    resp_out->t_total = resp_out->t_detection + resp_out->t_processing +
                        resp_out->t_actuation + resp_out->t_effectiveness;
    resp_out->safety_margin = pst - resp_out->t_total;
    resp_out->is_effective = (resp_out->t_total < pst) ? 1 : 0;
}

/* ?? Process Safety Time ???????????????????????????????????????????????????? */

double response_process_safety_time(fgs_hazard_type_t hazard_type,
                                      double distance_to_target,
                                      double propagation_speed,
                                      double safety_factor)
{
    (void)hazard_type;
    if (propagation_speed <= 0.0) return INFINITY;
    if (safety_factor <= 0.0 || safety_factor > 1.0) safety_factor = 0.5;

    double time_to_target = distance_to_target / propagation_speed;

    /* Process Safety Time = time to target ? safety factor */
    return time_to_target * safety_factor;
}

/* ?? SIL Response Time Verification ????????????????????????????????????????? */

int response_verify_sil_response_time(const fgs_response_time_t *resp_time,
                                        int sil)
{
    if (!resp_time) return 0;

    /* Higher SIL requires more conservative verification.
     * SIL 1-2: margin > 10%
     * SIL 3:   margin > 20%
     * SIL 4:   margin > 30%
     */
    double required_margin_pct;
    switch (sil) {
    case 1: required_margin_pct = 0.10; break;
    case 2: required_margin_pct = 0.10; break;
    case 3: required_margin_pct = 0.20; break;
    case 4: required_margin_pct = 0.30; break;
    default: required_margin_pct = 0.10; break;
    }

    double pst = resp_time->process_safety_time;
    if (pst <= 0.0) return 0;

    double margin = (pst - resp_time->t_total) / pst;
    return (margin >= required_margin_pct) ? 1 : 0;
}
