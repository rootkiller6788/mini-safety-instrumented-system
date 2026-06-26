/*
 * fgs_detector.c ? Fire & Gas Detector Implementation
 * Reference: NFPA 72:2022, EN 54, ISA TR 84.00.07:2018
 *
 * Implements detector initialization, field-of-view geometry,
 * response time models, and LEL calculations.
 * Each function implements an independent knowledge point from
 * fire/gas detection engineering.
 */

#include "fgs_detector.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ?? Detector Initialization ???????????????????????????????????????????????? */

void detector_init(fgs_detector_t *det, fgs_detector_type_t type, int id)
{
    if (!det) return;
    memset(det, 0, sizeof(fgs_detector_t));
    det->detector_id = id;
    det->type = type;
    det->state = DET_STATE_HEALTHY;
    det->primary_hazard = HAZARD_FLAMMABLE_GAS;

    /* Default to reasonable values per NFPA 72 */
    det->coverage_factor = 0.95;
    det->availability = 1.0;
    det->votes_to_trigger = 1;
    det->test_interval = 8760.0; /* 1 year */

    /* Type-specific defaults */
    switch (type) {
    case DET_HEAT_FIXED_TEMP:
        det->heat_params.rti = 100.0;          /* (m?s)^0.5 */
        det->heat_params.activation_temp = 68.0; /* ?C */
        det->heat_params.ambient_temp = 20.0;
        det->heat_params.tau_lag = 30.0;
        det->alarm_setpoint = 68.0;
        det->primary_hazard = HAZARD_POOL_FIRE;
        break;
    case DET_HEAT_RATE_OF_RISE:
        det->heat_params.rti = 50.0;
        det->heat_params.activation_temp = 57.0;
        det->heat_params.tau_lag = 15.0;
        det->primary_hazard = HAZARD_POOL_FIRE;
        break;
    case DET_SMOKE_PHOTOELECTRIC:
        det->smoke_params.optical_sensitivity = 3.0;    /* %/m */
        det->smoke_params.smoke_entry_delay = 10.0;
        det->smoke_params.transport_lag = 15.0;
        det->alarm_setpoint = 3.0;
        det->primary_hazard = HAZARD_SMOKE;
        break;
    case DET_SMOKE_BEAM:
        det->smoke_params.optical_sensitivity = 4.0;
        det->smoke_params.transport_lag = 10.0;
        det->alarm_setpoint = 4.0;
        det->primary_hazard = HAZARD_SMOKE;
        break;
    case DET_FLAME_UV_IR:
    case DET_FLAME_MULTI_IR:
        det->alarm_setpoint = 1.0; /* Binary: detects or not */
        det->coverage.azimuth_deg = 90.0;
        det->coverage.elevation_deg = 80.0;
        det->coverage.max_range = 50.0;
        det->primary_hazard = HAZARD_POOL_FIRE;
        break;
    case DET_GAS_CATALYTIC_BEAD:
        det->gas_params.t90_time = 10.0;
        det->gas_params.lower_detectable_limit = 1.0; /* %LEL */
        det->alarm_setpoint = 20.0; /* 20% LEL typical low alarm */
        det->pre_alarm_setpoint = 10.0;
        det->primary_hazard = HAZARD_FLAMMABLE_GAS;
        break;
    case DET_GAS_IR_POINT:
        det->gas_params.t90_time = 4.0;
        det->gas_params.lower_detectable_limit = 0.5;
        det->alarm_setpoint = 20.0;
        det->primary_hazard = HAZARD_FLAMMABLE_GAS;
        break;
    default:
        break;
    }
}

/* ?? Detector Geometry ?????????????????????????????????????????????????????? */

void detector_set_position(fgs_detector_t *det, double x, double y, double z,
                           double azimuth, double tilt)
{
    if (!det) return;
    det->pos_x = x;
    det->pos_y = y;
    det->pos_z = z;
    det->orientation_azimuth = azimuth;
    det->orientation_tilt = tilt;
    det->mounting_height = z;
}

void detector_set_coverage(fgs_detector_t *det, double azimuth_fov,
                           double elevation_fov, double max_range,
                           double min_fire)
{
    if (!det) return;
    det->coverage.azimuth_deg = azimuth_fov;
    det->coverage.elevation_deg = elevation_fov;
    det->coverage.max_range = max_range;
    det->coverage.optimal_range = max_range * 0.7;
    det->coverage.min_fire_size = min_fire;
}

void detector_set_alarm_thresholds(fgs_detector_t *det, double pre_alarm,
                                    double alarm)
{
    if (!det) return;
    det->pre_alarm_setpoint = pre_alarm;
    det->alarm_setpoint = alarm;
}

/* ?? Detector Evaluation ???????????????????????????????????????????????????? */

fgs_detector_state_t detector_evaluate(fgs_detector_t *det)
{
    if (!det) return DET_STATE_FAULT;
    if (det->state == DET_STATE_FAULT || det->state == DET_STATE_COMM_FAIL) {
        return det->state;
    }
    if (det->state == DET_STATE_INHIBIT || det->state == DET_STATE_TEST) {
        return det->state;
    }

    /* Evaluate reading against setpoints */
    if (det->alarm_setpoint > 0.0 && det->current_reading >= det->alarm_setpoint) {
        return DET_STATE_ALARM;
    }
    if (det->pre_alarm_setpoint > 0.0 &&
        det->current_reading >= det->pre_alarm_setpoint) {
        return DET_STATE_PRE_ALARM;
    }
    return DET_STATE_HEALTHY;
}

double detector_distance_to_point(const fgs_detector_t *det,
                                   double px, double py, double pz)
{
    if (!det) return INFINITY;
    double dx = px - det->pos_x;
    double dy = py - det->pos_y;
    double dz = pz - det->pos_z;
    return sqrt(dx * dx + dy * dy + dz * dz);
}

int detector_is_in_field_of_view(const fgs_detector_t *det,
                                  double px, double py, double pz)
{
    if (!det) return 0;

    /* Compute distance */
    double dx = px - det->pos_x;
    double dy = py - det->pos_y;
    double dz = pz - det->pos_z;
    double dist = sqrt(dx * dx + dy * dy + dz * dz);

    /* Check range */
    if (dist > det->coverage.max_range || dist <= 0.0) return 0;

    /* Compute viewing direction vector */
    double az_rad = det->orientation_azimuth * M_PI / 180.0;
    double tilt_rad = det->orientation_tilt * M_PI / 180.0;
    double vx = cos(tilt_rad) * sin(az_rad);
    double vy = cos(tilt_rad) * cos(az_rad);
    double vz = sin(tilt_rad);

    /* Normalize target vector */
    double mag = sqrt(dx*dx + dy*dy + dz*dz);
    double tx = dx / mag;
    double ty = dy / mag;
    double tz = dz / mag;

    /* Dot product ? cosine of angle between vectors */
    double dot = vx * tx + vy * ty + vz * tz;
    if (dot <= 0.0) return 0; /* Point is behind the detector */

    double angle_to_target = acos(dot) * 180.0 / M_PI;

    /* Check within the tighter FOV cone constraint.
     * For cone-shaped FOV, the max angular offset from centerline
     * is limited by the smaller half-angle. */
    double half_az_fov = det->coverage.azimuth_deg / 2.0;
    double half_el_fov = det->coverage.elevation_deg / 2.0;
    double max_angular_offset = (half_az_fov < half_el_fov)
                                 ? half_az_fov : half_el_fov;

    if (angle_to_target > max_angular_offset) return 0;

    return 1;
}

double detector_calculate_coverage_area(const fgs_detector_t *det)
{
    if (!det) return 0.0;

    /* Coverage area based on FOV cone projection onto floor at z=0.
     * Approximate as elliptical footprint.
     * Major axis = 2 * max_range * tan(azimuth/2)
     * Minor axis = 2 * max_range * tan(elevation/2)
     * Area = ? * a * b (ellipse area)
     * Adjusted by mounting height and tilt angle.
     */
    double half_az = (det->coverage.azimuth_deg / 2.0) * M_PI / 180.0;
    double half_el = (det->coverage.elevation_deg / 2.0) * M_PI / 180.0;

    double range = det->coverage.max_range;
    double a = range * tan(half_az);  /* semi-major */
    double b = range * tan(half_el);  /* semi-minor */

    /* Tilt correction: as detector tilts down, floor footprint shrinks */
    double tilt_rad = det->orientation_tilt * M_PI / 180.0;
    double tilt_correction;
    if (tilt_rad <= 0.0) {
        tilt_correction = 1.0 / cos(fabs(tilt_rad) + 0.01);
    } else {
        tilt_correction = cos(tilt_rad);
    }

    double area = M_PI * a * b * tilt_correction;
    return area > 0.0 ? area : 0.0;
}

/* ?? Detector Response Times ???????????????????????????????????????????????? */

double detector_response_time_heat(const fgs_detector_t *det,
                                    double gas_temp, double gas_velocity)
{
    if (!det || gas_velocity <= 0.0) return -1.0;

    /* Heskestad & Smith RTI model:
     * t_resp = (RTI / sqrt(u)) * ln((Tg - Ta) / (Tg - Tact))
     * where Tg = gas temperature at ceiling jet,
     *       Ta = ambient temperature,
     *       Tact = detector activation temperature
     */
    double tg = gas_temp;
    double ta = det->heat_params.ambient_temp;
    double tact = det->heat_params.activation_temp;

    /* Guard: if gas temperature is below activation, will never trigger */
    if (tg <= tact) return INFINITY;

    double numerator = tg - ta;
    double denominator = tg - tact;
    if (denominator <= 0.0) return 0.0; /* Already above activation */

    double rti = det->heat_params.rti;
    double u = gas_velocity;

    double t_resp = (rti / sqrt(u)) * log(numerator / denominator);
    return t_resp > 0.0 ? t_resp : 0.0;
}

double detector_response_time_smoke(const fgs_detector_t *det,
                                     double obscuration)
{
    if (!det) return -1.0;

    /* Smoke detector response = transport delay + entry delay +
     * time for obscuration to exceed threshold.
     * For a linearly increasing smoke concentration (t? fire):
     *   obsc(t) = k * t?
     *   t_alarm = sqrt(sensitivity_threshold / k)
     * Then add transport and entry delays.
     */
    double sens = det->smoke_params.optical_sensitivity;
    double transport = det->smoke_params.transport_lag;
    double entry = det->smoke_params.smoke_entry_delay;

    /* If obscuration is constant and above threshold */
    if (obscuration >= sens && obscuration > 0.0) {
        return transport + entry;
    }

    /* For transient: estimate from growth rate */
    if (obscuration <= 0.0) return INFINITY;

    /* Linear growth approximation: t_reach = sens / (obscuration / t_ref) */
    double growth_rate = 0.01; /* %/m per second, typical */
    double t_optical = sens / growth_rate;

    return transport + entry + t_optical;
}

double detector_gas_concentration_lel(double ppm_concentration, double lel_ppm)
{
    if (lel_ppm <= 0.0) return INFINITY;
    return (ppm_concentration / lel_ppm) * 100.0;
}

/* ?? Detection Compatibility ???????????????????????????????????????????????? */

int detector_is_detecting(const fgs_detector_t *det, fgs_hazard_type_t hazard)
{
    if (!det) return 0;

    switch (det->type) {
    /* Flame detectors detect fires */
    case DET_FLAME_UV:
    case DET_FLAME_IR:
    case DET_FLAME_UV_IR:
    case DET_FLAME_MULTI_IR:
    case DET_FLAME_CCTV_VISUAL:
        return (hazard == HAZARD_POOL_FIRE || hazard == HAZARD_JET_FIRE ||
                hazard == HAZARD_FLASH_FIRE);

    /* Heat detectors detect fires */
    case DET_HEAT_FIXED_TEMP:
    case DET_HEAT_RATE_OF_RISE:
    case DET_HEAT_COMBINATION:
    case DET_HEAT_LINEAR:
        return (hazard == HAZARD_POOL_FIRE || hazard == HAZARD_JET_FIRE ||
                hazard == HAZARD_FLASH_FIRE || hazard == HAZARD_BLEVE);

    /* Smoke detectors detect smoke from any fire */
    case DET_SMOKE_IONIZATION:
    case DET_SMOKE_PHOTOELECTRIC:
    case DET_SMOKE_BEAM:
    case DET_SMOKE_ASPIRATING:
    case DET_SMOKE_DUCT:
        return (hazard == HAZARD_SMOKE || hazard == HAZARD_POOL_FIRE ||
                hazard == HAZARD_FLASH_FIRE);

    /* Gas detectors detect gas releases */
    case DET_GAS_CATALYTIC_BEAD:
    case DET_GAS_IR_POINT:
    case DET_GAS_IR_OPEN_PATH:
    case DET_GAS_ELECTROCHEMICAL:
    case DET_GAS_SEMICONDUCTOR:
    case DET_GAS_LASER_TDLAS:
        return (hazard == HAZARD_FLAMMABLE_GAS ||
                hazard == HAZARD_TOXIC_GAS);

    /* Toxic gas detectors */
    case DET_TOXIC_ELECTROCHEMICAL:
    case DET_TOXIC_COLORIMETRIC:
    case DET_TOXIC_PID:
        return (hazard == HAZARD_TOXIC_GAS);

    /* Acoustic detectors detect pressurized gas leaks */
    case DET_ACOUSTIC_ULTRASONIC:
        return (hazard == HAZARD_FLAMMABLE_GAS);

    /* Multi-criteria and manual */
    case DET_MULTI_CRITERIA:
        return 1; /* Can detect any hazard */
    case DET_MANUAL_CALL_POINT:
        return 1; /* Human detects anything */

    default:
        return 0;
    }
}

/* ?? Detector Availability & Validation ????????????????????????????????????? */

double detector_calculate_availability(const fgs_detector_t *det,
                                        double proof_test_interval)
{
    if (!det || proof_test_interval <= 0.0) return 0.0;
    if (det->lambda_du <= 0.0) return 1.0;

    /* Simplified 1oo1 PFD = ?_du * TI / 2 */
    double pfd = det->lambda_du * proof_test_interval / 2.0;
    if (pfd > 1.0) pfd = 1.0;
    return 1.0 - pfd;
}

int detector_validate(const fgs_detector_t *det)
{
    if (!det) return 0;
    if (det->detector_id < 0) return 0;

    /* Check coverage geometry */
    if (det->coverage.azimuth_deg <= 0.0 || det->coverage.azimuth_deg > 360.0)
        return 0;
    if (det->coverage.elevation_deg <= 0.0 || det->coverage.elevation_deg > 180.0)
        return 0;
    if (det->coverage.max_range <= 0.0) return 0;

    /* Check alarm setpoint sanity */
    if (det->alarm_setpoint < 0.0) return 0;

    /* Check heat params if heat detector */
    if (det->type >= DET_HEAT_FIXED_TEMP && det->type <= DET_HEAT_LINEAR) {
        if (det->heat_params.rti <= 0.0) return 0;
        if (det->heat_params.activation_temp <= det->heat_params.ambient_temp)
            return 0;
    }

    /* Check T90 for gas detectors */
    if (det->type >= DET_GAS_CATALYTIC_BEAD && det->type <= DET_GAS_LASER_TDLAS) {
        if (det->gas_params.t90_time <= 0.0) return 0;
        if (det->gas_params.lower_detectable_limit < 0.0) return 0;
    }

    /* Check reliability data */
    if (det->lambda_du < 0.0 || det->lambda_dd < 0.0 || det->lambda_s < 0.0)
        return 0;
    if (det->coverage_factor < 0.0 || det->coverage_factor > 1.0) return 0;

    return 1;
}

/* ?? String Lookups ????????????????????????????????????????????????????????? */

const char *detector_get_type_string(fgs_detector_type_t type)
{
    switch (type) {
    case DET_FLAME_UV:              return "Flame UV";
    case DET_FLAME_IR:              return "Flame IR";
    case DET_FLAME_UV_IR:           return "Flame UV/IR";
    case DET_FLAME_MULTI_IR:        return "Flame Multi-IR";
    case DET_FLAME_CCTV_VISUAL:     return "Flame CCTV Visual";
    case DET_HEAT_FIXED_TEMP:       return "Heat Fixed-Temp";
    case DET_HEAT_RATE_OF_RISE:     return "Heat Rate-of-Rise";
    case DET_HEAT_COMBINATION:      return "Heat Combination";
    case DET_HEAT_LINEAR:           return "Heat Linear Cable";
    case DET_SMOKE_IONIZATION:      return "Smoke Ionization";
    case DET_SMOKE_PHOTOELECTRIC:   return "Smoke Photoelectric";
    case DET_SMOKE_BEAM:            return "Smoke Beam";
    case DET_SMOKE_ASPIRATING:      return "Smoke Aspirating (VESDA)";
    case DET_SMOKE_DUCT:            return "Smoke Duct";
    case DET_GAS_CATALYTIC_BEAD:    return "Gas Catalytic Bead";
    case DET_GAS_IR_POINT:          return "Gas IR Point";
    case DET_GAS_IR_OPEN_PATH:      return "Gas IR Open-Path";
    case DET_GAS_ELECTROCHEMICAL:   return "Gas Electrochemical";
    case DET_GAS_SEMICONDUCTOR:     return "Gas Semiconductor (MOS)";
    case DET_GAS_LASER_TDLAS:       return "Gas Laser TDLAS";
    case DET_TOXIC_ELECTROCHEMICAL: return "Toxic Electrochemical";
    case DET_TOXIC_COLORIMETRIC:    return "Toxic Colorimetric";
    case DET_TOXIC_PID:             return "Toxic PID";
    case DET_ACOUSTIC_ULTRASONIC:   return "Acoustic Ultrasonic";
    case DET_MULTI_CRITERIA:        return "Multi-Criteria";
    case DET_MANUAL_CALL_POINT:     return "Manual Call Point";
    default:                        return "Unknown Detector Type";
    }
}

const char *detector_get_hazard_string(fgs_hazard_type_t hazard)
{
    switch (hazard) {
    case HAZARD_FLAMMABLE_GAS:  return "Flammable Gas";
    case HAZARD_TOXIC_GAS:      return "Toxic Gas";
    case HAZARD_POOL_FIRE:      return "Pool Fire";
    case HAZARD_JET_FIRE:       return "Jet Fire";
    case HAZARD_FLASH_FIRE:     return "Flash Fire";
    case HAZARD_BLEVE:          return "BLEVE";
    case HAZARD_DUST_EXPLOSION: return "Dust Explosion";
    case HAZARD_SMOKE:          return "Smoke";
    default:                    return "Unknown Hazard";
    }
}
