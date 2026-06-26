/*
 * fgs_detector.h ? Fire & Gas Detector Definitions and Core Types
 * Reference: NFPA 72:2022 National Fire Alarm and Signaling Code
 *            EN 54: Fire detection and fire alarm systems
 *            ISA TR 84.00.07:2018 Guidance on FGS System Design
 *
 * Defines all FGS detector types, their operational characteristics,
 * and detection geometry. Covers flame, heat, smoke, combustible gas,
 * toxic gas, and acoustic leak detectors.
 *
 * Key detector physics:
 *   - Flame: UV (185-260 nm), IR (4.3 um CO2 emission), UV/IR, Multi-IR
 *   - Heat: Fixed-temperature (RTI model), Rate-of-rise (15?F/min threshold)
 *   - Smoke: Ionization (Americium-241), Photoelectric (Tyndall effect)
 *   - Gas (Point): Catalytic bead (Wheatstone bridge), IR absorption,
 *                   Electrochemical cell, Semiconductor (MOS)
 *   - Gas (Open-path): IR line-of-sight, Laser (TDLAS)
 *   - Acoustic: Ultrasonic gas leak detection (25-100 kHz)
 */

#ifndef FGS_DETECTOR_H
#define FGS_DETECTOR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Detector Type Enumeration ??????????????????????????????????????????? */
typedef enum {
    /* Flame Detectors */
    DET_FLAME_UV              = 0x01,
    DET_FLAME_IR              = 0x02,
    DET_FLAME_UV_IR           = 0x03,
    DET_FLAME_MULTI_IR        = 0x04,
    DET_FLAME_CCTV_VISUAL     = 0x05,
    /* Heat Detectors */
    DET_HEAT_FIXED_TEMP       = 0x10,
    DET_HEAT_RATE_OF_RISE     = 0x11,
    DET_HEAT_COMBINATION      = 0x12,
    DET_HEAT_LINEAR           = 0x13,
    /* Smoke Detectors */
    DET_SMOKE_IONIZATION      = 0x20,
    DET_SMOKE_PHOTOELECTRIC   = 0x21,
    DET_SMOKE_BEAM            = 0x22,
    DET_SMOKE_ASPIRATING      = 0x23,
    DET_SMOKE_DUCT            = 0x24,
    /* Combustible Gas Detectors */
    DET_GAS_CATALYTIC_BEAD    = 0x30,
    DET_GAS_IR_POINT          = 0x31,
    DET_GAS_IR_OPEN_PATH      = 0x32,
    DET_GAS_ELECTROCHEMICAL   = 0x33,
    DET_GAS_SEMICONDUCTOR     = 0x34,
    DET_GAS_LASER_TDLAS       = 0x35,
    /* Toxic Gas Detectors */
    DET_TOXIC_ELECTROCHEMICAL = 0x40,
    DET_TOXIC_COLORIMETRIC    = 0x41,
    DET_TOXIC_PID             = 0x42,
    /* Specialty */
    DET_ACOUSTIC_ULTRASONIC   = 0x50,
    DET_MULTI_CRITERIA        = 0x60,
    DET_MANUAL_CALL_POINT     = 0x70
} fgs_detector_type_t;

/* ?? Detector Operational State ??????????????????????????????????????????? */
typedef enum {
    DET_STATE_HEALTHY           = 0,
    DET_STATE_FAULT             = 1,
    DET_STATE_INHIBIT           = 2,
    DET_STATE_PRE_ALARM         = 3,
    DET_STATE_ALARM             = 4,
    DET_STATE_TEST              = 5,
    DET_STATE_DIRTY             = 6,
    DET_STATE_COMM_FAIL         = 7
} fgs_detector_state_t;

/* ?? Hazard Type ?????????????????????????????????????????????????????????? */
typedef enum {
    HAZARD_FLAMMABLE_GAS        = 0,
    HAZARD_TOXIC_GAS            = 1,
    HAZARD_POOL_FIRE            = 2,
    HAZARD_JET_FIRE             = 3,
    HAZARD_FLASH_FIRE           = 4,
    HAZARD_BLEVE                = 5,
    HAZARD_DUST_EXPLOSION       = 6,
    HAZARD_SMOKE                = 7
} fgs_hazard_type_t;

/* ?? Detection Coverage Cone ?????????????????????????????????????????????? */
typedef struct {
    double azimuth_deg;
    double elevation_deg;
    double max_range;
    double optimal_range;
    double min_fire_size;
} fgs_coverage_cone_t;

/* ?? Detector Response Models ????????????????????????????????????????????? */
typedef struct {
    double rti;
    double activation_temp;
    double ambient_temp;
    double tau_lag;
} fgs_heat_response_t;

typedef struct {
    double optical_sensitivity;
    double smoke_entry_delay;
    double transport_lag;
} fgs_smoke_response_t;

typedef struct {
    double t90_time;
    double lower_detectable_limit;
    double saturation_level;
    double cross_sensitivity[8];
    int    n_cross_sensitivities;
} fgs_gas_response_t;

/* ?? Detector Core Structure ?????????????????????????????????????????????? */
typedef struct {
    int                 detector_id;
    fgs_detector_type_t type;
    fgs_detector_state_t state;
    fgs_hazard_type_t   primary_hazard;
    double              pos_x, pos_y, pos_z;
    double              orientation_azimuth;
    double              orientation_tilt;
    double              mounting_height;
    fgs_coverage_cone_t coverage;
    fgs_heat_response_t  heat_params;
    fgs_smoke_response_t smoke_params;
    fgs_gas_response_t   gas_params;
    double              alarm_setpoint;
    double              pre_alarm_setpoint;
    double              current_reading;
    double              current_reading_eng;
    double              last_test_time;
    double              test_interval;
    int                 votes_to_trigger;
    int                 zone_id;
    double              lambda_du;
    double              lambda_dd;
    double              lambda_s;
    double              coverage_factor;
    double              availability;
} fgs_detector_t;

/* ?? Detector API ????????????????????????????????????????????????????????? */

void detector_init(fgs_detector_t *det, fgs_detector_type_t type, int id);

void detector_set_position(fgs_detector_t *det, double x, double y, double z,
                           double azimuth, double tilt);

void detector_set_coverage(fgs_detector_t *det, double azimuth_fov,
                           double elevation_fov, double max_range,
                           double min_fire);

void detector_set_alarm_thresholds(fgs_detector_t *det, double pre_alarm,
                                    double alarm);

fgs_detector_state_t detector_evaluate(fgs_detector_t *det);

double detector_distance_to_point(const fgs_detector_t *det,
                                   double px, double py, double pz);

int detector_is_in_field_of_view(const fgs_detector_t *det,
                                  double px, double py, double pz);

double detector_calculate_coverage_area(const fgs_detector_t *det);

double detector_response_time_heat(const fgs_detector_t *det,
                                    double gas_temp, double gas_velocity);

double detector_response_time_smoke(const fgs_detector_t *det,
                                     double obscuration);

double detector_gas_concentration_lel(double ppm_concentration, double lel_ppm);

int detector_is_detecting(const fgs_detector_t *det, fgs_hazard_type_t hazard);

double detector_calculate_availability(const fgs_detector_t *det,
                                        double proof_test_interval);

int detector_validate(const fgs_detector_t *det);

const char *detector_get_type_string(fgs_detector_type_t type);

const char *detector_get_hazard_string(fgs_hazard_type_t hazard);

#ifdef __cplusplus
}
#endif

#endif /* FGS_DETECTOR_H */
