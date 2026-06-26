/**
 * @file include/bms_core.h
 * @brief Burner Management System — Core Data Structures & State Machine
 *
 * Reference Standards:
 *   - NFPA 85: Boiler and Combustion Systems Hazards Code
 *   - NFPA 86: Standard for Ovens and Furnaces
 *   - IEC 61511-1:2016 — Functional Safety for Process Industry SIS
 *   - ISA-84.00.01 — Application of Safety Instrumented Systems
 *   - API RP 556 — Instrumentation, Control and Protective Systems for Gas Fired Heaters
 *
 * Knowledge Coverage: L1 (Definitions), L3 (Engineering Structures)
 *
 * MIT 6.302 — State-machine formalisation of safety interlock logic
 * Stanford EE392 — Industrial safety architecture patterns (1oo2, 2oo3)
 * CMU 24-677 — Discrete-event supervisor for burner sequencing
 */

#ifndef BMS_CORE_H
#define BMS_CORE_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* ---------------------------------------------------------------------------
 * L1 — Core Definitions (NFPA 85 §4.2)
 * ------------------------------------------------------------------------- */

/** Flame signal strength in microamperes (µA) — typical UV scanner output range */
typedef double bms_flame_signal_ua;

/** Purge air flow as fraction of combustion air requirement (NFPA 85: min 70%) */
typedef double bms_purge_flow_ratio;

/** Fuel pressure range for natural gas — inches water column (inWC) */
typedef struct {
    double min_inwc;   /**< Low-pressure trip setpoint */
    double max_inwc;   /**< High-pressure trip setpoint */
    double current_inwc;
} bms_fuel_pressure_t;

/** Combustion air parameters (forced-draft burner) */
typedef struct {
    double damper_position;       /**< 0.0 = closed, 1.0 = full open */
    double airflow_scfm;          /**< Standard cubic feet per minute */
    double min_airflow_scfm;      /**< Minimum for safe combustion */
    bool   fd_fan_running;        /**< Forced Draft fan confirmation */
} bms_combustion_air_t;

/** Individual burner descriptor */
typedef struct {
    uint32_t burner_id;           /**< Unique identifier per NFPA 85 tagging */
    bool     in_service;          /**< Operator-selected service state */
    bool     flame_proven;        /**< Flame detector confirms flame present */
    bool     igniter_energized;   /**< High-energy spark or pilot gas valve open */
    bool     main_fuel_valve_open;
    bool     pilot_valve_open;
    double   flame_signal_ua;     /**< Raw UV/IR detector reading */
    double   flame_low_threshold_ua;
    double   fuel_flow_rate;      /**< Actual fuel flow (Nm³/h or lb/h) */
    time_t   trial_for_ignition_start;  /**< Clock time when TFI began */
} bms_burner_t;

/* ---------------------------------------------------------------------------
 * L3 — Engineering Structure: Burner State Machine (NFPA 85 Fig.B.2 sequence)
 * ------------------------------------------------------------------------- */

/** Enumerated burner operational states */
typedef enum {
    BMS_STATE_OFF = 0,            /**< Burner de-energised, all valves closed */
    BMS_STATE_PREPURGE,          /**< Forced-draft fan at max, air sweep of furnace */
    BMS_STATE_PREPURGE_COMPLETE, /**< Purge timer expired, damper to light-off position */
    BMS_STATE_PILOT_IGNITION,    /**< Ignition transformer energised + pilot gas open */
    BMS_STATE_PILOT_PROVING,     /**< Flame detector must confirm pilot within TFI */
    BMS_STATE_MAIN_FLAME,        /**< Main fuel valve(s) opening to establish main flame */
    BMS_STATE_RUN,               /**< Normal operation — modulating control active */
    BMS_STATE_POSTPURGE,         /**< Controlled shutdown: air purge after flame out */
    BMS_STATE_LOCKOUT,           /**< Safety trip — requires manual reset */
    BMS_STATE_SAFETY_SHUTDOWN,   /**< Emergency stop or loss of critical permissive */
    BMS_STATE_COUNT
} bms_state_t;

/** State-string mapping for HMI displays */
extern const char* bms_state_names[BMS_STATE_COUNT];

/** Master BMS context aggregating all burner & safety data */
typedef struct {
    bms_burner_t        burners[16];        /**< Maximum 16 burners in one BMS */
    uint32_t            num_burners;
    bms_combustion_air_t combustion_air;
    bms_fuel_pressure_t  fuel_gas_main;     /**< Main gas header pressure */
    bms_fuel_pressure_t  fuel_oil_supply;   /**< Oil supply (if dual-fuel) */
    bms_state_t         state;              /**< Current master state */
    bool                emergency_stop_active;
    bool                low_water_cutoff;   /**< Boiler LWCO interlock */
    bool                high_steam_pressure;
    bool                flame_failure_trip;
    bool                purge_complete;
    uint32_t            purge_timer_seconds;
    uint32_t            tfi_timer_seconds;  /**< Trial For Ignition duration */
    time_t              state_entry_time;
    time_t              purge_start_time;
} bms_context_t;

/* ---------------------------------------------------------------------------
 * L4 — Engineering Laws: Flame safeguard timing (NFPA 85 Table 5.4.3.1)
 * ------------------------------------------------------------------------- */

#define BMS_MAX_TFI_GAS_SECONDS    10    /**< Max TFI for gas ≤ 10s (NFPA 85) */
#define BMS_MAX_TFI_OIL_SECONDS    15    /**< Max TFI for oil ≤ 15s */
#define BMS_MIN_PREPURGE_VOLUMES   4     /**< 4 furnace air volume changes */
#define BMS_PURGE_FLOW_MIN_RATIO   0.70  /**< ≥70% of full-load combustion air */
#define BMS_FLAME_FAILURE_RESPONSE_MS  100 /**< ≤100ms to de-energise main fuel valves */

/* ---------------------------------------------------------------------------
 * L2 — Core Concepts: Flame detection methods
 * ------------------------------------------------------------------------- */

/** Flame detector type enumeration */
typedef enum {
    FLAME_DET_UV_SCANNER = 0,     /**< Hamamatsu-type UV tube (Honeywell C7027) */
    FLAME_DET_IR_SCANNER,         /**< Infrared flicker detector */
    FLAME_DET_FLAME_ROD,          /**< Flame rectification (Fireye, Kromschroder) */
    FLAME_DET_IONISATION_PROBE,   /**< Conductivity in flame ionisation zone */
    FLAME_DET_DUAL_UV_IR,         /**< Dual-spectrum for discrimination */
    FLAME_DET_COUNT
} flame_detector_type_t;

/** Flame detector configuration and live data */
typedef struct {
    flame_detector_type_t type;
    double                signal_ua;       /**< Current raw signal */
    double                threshold_ua;    /**< Flame-on discrimination level */
    double                background_ua;   /**< Dark reading (no flame) */
    bool                  self_checking;   /**< Has built-in shutter/check */
    bool                  fault_detected;  /**< Self-diagnostics alarm */
    uint32_t              flicker_hz_low;  /**< Low-end flicker frequency band */
    uint32_t              flicker_hz_high; /**< High-end flicker frequency band */
} bms_flame_detector_t;

/* ---------------------------------------------------------------------------
 * L5 — Algorithms: Flame signal verification & flicker analysis
 * ------------------------------------------------------------------------- */

/**
 * @brief  Flame On discrimination using hysteresis with time-confirmation.
 *         Implements the two-threshold method from Fireye / Honeywell burner controls.
 *         Complexity: O(1) per call.
 *
 * @param signal       Raw detector reading (µA)
 * @param on_thresh    Signal level above which flame is considered present
 * @param off_thresh   Signal level below which flame absence is confirmed
 * @param prev_state   Previous flame state (for hysteresis)
 * @return true if flame is present, false otherwise
 */
bool bms_flame_discriminate(double signal, double on_thresh, double off_thresh, bool prev_state);

/**
 * @brief  Compute RMS flame flicker energy in a specified frequency band.
 *         Flame flicker signature is used to discriminate between burner flame
 *         and refractory glow (false signal).
 *         Complexity: O(n) for n samples.
 *
 * @param samples      Array of digitized flame signal samples
 * @param n            Number of samples
 * @param sample_rate  Sampling rate in Hz
 * @param f_low        Lower bound of flicker band (Hz)
 * @param f_high       Upper bound of flicker band (Hz)
 * @return RMS energy in the band, or -1.0 on error
 */
double bms_flicker_band_energy(const double samples[], uint32_t n,
                                double sample_rate, double f_low, double f_high);

/**
 * @brief  Flame failure response timer. Must de-energise main fuel valves
 *         within BMS_FLAME_FAILURE_RESPONSE_MS of confirmed flame loss.
 *
 * @param bms          Master BMS context
 * @param now          Current wall-clock time
 * @return true if shutdown action was initiated
 */
bool bms_check_flame_failure(bms_context_t *bms, time_t now);

/* ---------------------------------------------------------------------------
 * L2 — Core Concepts: Permissive interlock chain
 * ------------------------------------------------------------------------- */

/**
 * @brief  Evaluate all burner start permissives.
 *         All conditions must be TRUE before ignition sequence can begin.
 *         (NFPA 85 §4.6.1 — Pre-ignition interlocks)
 *
 * Permissive checklist:
 *   [ ] Forced-draft fan running
 *   [ ] Combustion air flow ≥ minimum
 *   [ ] Purge complete (≥4 volume changes)
 *   [ ] Fuel gas pressure within range
 *   [ ] No flame detected (prevents fuel-rich light-off)
 *   [ ] Low-water cutoff healthy (boiler)
 *   [ ] All fuel valves confirmed closed before purge
 *   [ ] No active trip condition
 *
 * @param bms  Master BMS context
 * @return true iff all start permissives are met
 */
bool bms_check_start_permissives(const bms_context_t *bms);

/**
 * @brief  Evaluate continuous run permissives.
 *         Any failure = immediate safety shutdown.
 *
 * Run permissive checklist:
 *   [ ] Flame proven on all in-service burners
 *   [ ] Combustion airflow ≥ minimum
 *   [ ] Fuel pressure within limits
 *   [ ] No emergency stop active
 *   [ ] No high-pressure trip
 *   [ ] Water level safe (boiler application)
 *
 * @param bms  Master BMS context
 * @return true iff all run permissives are met
 */
bool bms_check_run_permissives(const bms_context_t *bms);

/* ---------------------------------------------------------------------------
 * L1 — Core Definitions: Device health & trip thresholds
 * ------------------------------------------------------------------------- */

/**
 * @brief  BMS lockout reason codes (for HMI annunciation & historian logging).
 *         Each corresponds to a specific NFPA 85 requirement.
 */
typedef enum {
    LOCKOUT_NONE = 0,
    LOCKOUT_FLAME_FAILURE,        /**< §5.4 — loss of flame during run */
    LOCKOUT_IGNITION_FAILURE,     /**< §5.4.2 — no flame at end of TFI */
    LOCKOUT_FUEL_PRESSURE_LOW,    /**< §4.6.2 — low gas pressure trip */
    LOCKOUT_FUEL_PRESSURE_HIGH,   /**< §4.6.2 — high gas pressure trip */
    LOCKOUT_AIR_FLOW_LOW,         /**< §4.6.3 — loss of combustion air */
    LOCKOUT_PURGE_FAILURE,        /**< §4.6.1 — insufficient purge */
    LOCKOUT_EMERGENCY_STOP,       /**< Operator E-Stop or fire system */
    LOCKOUT_LOW_WATER,            /**< §5.3 — boiler low-water cutoff */
    LOCKOUT_VALVE_PROVING_FAIL,   /**< §4.6.4 — leaking fuel valve */
    LOCKOUT_FLAME_DETECTOR_FAULT, /**< Self-check failure on scanner */
    LOCKOUT_COUNT
} bms_lockout_code_t;

extern const char* bms_lockout_names[LOCKOUT_COUNT];

/**
 * @brief  Translate a state enum to display string for HMI.
 */
const char* bms_state_name(bms_state_t s);

/**
 * @brief  Translate a lockout code to human-readable description.
 */
const char* bms_lockout_description(bms_lockout_code_t code);

/**
 * @brief  Initialise a BMS context to safe default state (all valves closed, OFF).
 *         @complexity O(n_burners)
 */
void bms_init(bms_context_t *bms, uint32_t num_burners);

/**
 * @brief  Validate sensor readings sanity (range checks, not-invariant checks).
 *         @return true if all sensors report plausible values
 */
bool bms_validate_sensors(const bms_context_t *bms);

#endif /* BMS_CORE_H */
