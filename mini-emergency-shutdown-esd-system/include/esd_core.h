/**
 * @file include/esd_core.h
 * @brief Emergency Shutdown System — Core Data Structures, State Machine, ESD Zones
 *
 * Reference Standards:
 *   - IEC 61511-1:2016 — Functional Safety for Process Industry SIS
 *   - ISO 13849-1:2015 — Safety of Machinery — Safety-Related Parts
 *   - ISA-84.00.01 — Application of Safety Instrumented Systems
 *   - API RP 14C — Analysis, Design, Installation, Testing of Safety Systems
 *   - NORSOK S-001 — Technical Safety (Norwegian offshore standard)
 *
 * Knowledge Coverage: L1 (Definitions), L3 (Engineering Structures)
 * Course Mapping:
 *   MIT 6.302 — State-machine safety logic with deterministic transition tables
 *   Stanford ENGR205 — Safety lifecycle applied to emergency shutdown
 *   CMU 24-677 — Discrete-event supervisor for ESD/interlock chains
 *   Georgia Tech ECE 6550 — Fault-triggered discrete transition systems
 *   RWTH Aachen — ESD zone-based architecture (German industrial practice)
 */

#ifndef ESD_CORE_H
#define ESD_CORE_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* ===========================================================================
 * L1 — Core Definitions: ESD Shutdown Levels
 *
 * IEC 61511 distinguishes shutdown levels by severity and response time.
 * This hierarchy ensures that the most critical actions take precedence.
 *
 * Level 0 -> Emergency Shutdown (ESD): Total platform/plant isolation.
 *            All process equipment to safe state. Fire & gas triggers.
 *            Typical response: < 2 seconds.
 *
 * Level 1 -> Process Shutdown (PSD): Process section isolation.
 *            Stops flow to/from a unit while utilities may remain.
 *            Typical response: 5-30 seconds.
 *
 * Level 2 -> Unit Shutdown (USD): Single equipment train shutdown.
 *            Localised, may allow graceful coast-down.
 *            Typical response: 30-300 seconds.
 *
 * Level 3 -> Operational Alert: Operator warning, no automatic trip.
 *            Allows operator intervention before escalation.
 * =========================================================================== */

typedef enum {
    ESD_LEVEL_0_EMERGENCY   = 0,
    ESD_LEVEL_1_PROCESS     = 1,
    ESD_LEVEL_2_UNIT        = 2,
    ESD_LEVEL_3_ALERT       = 3,
    ESD_LEVEL_COUNT         = 4
} esd_shutdown_level_t;

/** Human-readable level names for logging and HMIs */
extern const char* esd_level_names[ESD_LEVEL_COUNT];

/* ===========================================================================
 * L1 — ESD Zone Definition
 *
 * An ESD zone is a definable process area with a common shutdown boundary.
 * Zones are determined by:
 *   - Process isolation capability (ESDV locations)
 *   - Hazard type (hydrocarbon, toxic, thermal, pressure)
 *   - Consequence severity (personnel, environmental, asset)
 *   - Independent protection layers (IPL) per zone
 *
 * Reference: API RP 14C section 3.3, NORSOK S-001 section 5
 * =========================================================================== */

#define ESD_MAX_SENSORS_PER_ZONE     32
#define ESD_MAX_FINAL_ELEMENTS       16
#define ESD_MAX_ZONES                8
#define ESD_MAX_CAUSE_EFFECT_PAIRS   64
#define ESD_MAX_BYPASS_ENTRIES       16
#define ESD_MAX_VOTING_GROUPS        8

/** Sensor type contributing to ESD trip decision */
typedef enum {
    ESD_SENSOR_PRESSURE_TRANSMITTER  = 0,
    ESD_SENSOR_TEMPERATURE_ELEMENT   = 1,
    ESD_SENSOR_LEVEL_TRANSMITTER     = 2,
    ESD_SENSOR_GAS_DETECTOR          = 3,
    ESD_SENSOR_FLAME_DETECTOR        = 4,
    ESD_SENSOR_SMOKE_DETECTOR        = 5,
    ESD_SENSOR_FLOW_TRANSMITTER      = 6,
    ESD_SENSOR_VIBRATION_PROBE       = 7,
    ESD_SENSOR_MANUAL_CALL_POINT     = 8,
    ESD_SENSOR_EMERGENCY_STOP        = 9,
    ESD_SENSOR_OTHER                 = 10,
    ESD_SENSOR_TYPE_COUNT            = 11
} esd_sensor_type_t;

/** Final element types in ESD system (de-energize to trip) */
typedef enum {
    ESD_ELEMENT_ESDV           = 0,
    ESD_ELEMENT_BDV            = 1,
    ESD_ELEMENT_SDV            = 2,
    ESD_ELEMENT_MOTOR_STOP     = 3,
    ESD_ELEMENT_CIRCUIT_BREAKER = 4,
    ESD_ELEMENT_DELUGE_VALVE   = 5,
    ESD_ELEMENT_HIPPS_VALVE    = 6,
    ESD_ELEMENT_VENT_VALVE     = 7,
    ESD_ELEMENT_TYPE_COUNT     = 8
} esd_final_element_type_t;

/** Single sensor (initiator) in an ESD zone */
typedef struct {
    uint32_t           tag_id;
    esd_sensor_type_t  type;
    char               tag_name[32];
    double             process_value;
    double             trip_setpoint;
    bool               trip_on_high;
    bool               trip_on_low;
    double             hysteresis;
    bool               in_trip;
    bool               fault_detected;
    bool               bypassed;
    uint32_t           voting_group;
    double             proof_test_interval_hours;
    double             last_proof_test_time;
} esd_sensor_t;

/** Single final element (actuator) in an ESD zone */
typedef struct {
    uint32_t                 tag_id;
    esd_final_element_type_t type;
    char                     tag_name[32];
    bool                     energized;
    bool                     closed_position;
    bool                     position_feedback;
    double                   stroke_time_s;
    double                   partial_stroke_pct;
    double                   last_pst_time;
    double                   pst_interval_hours;
    bool                     pst_in_progress;
    bool                     fault_detected;
    double                   lambda_du;
    double                   lambda_dd;
    double                   lambda_s;
    double                   beta_factor;
} esd_final_element_t;

/* ===========================================================================
 * L1 — Cause & Effect Pair (fundamental ESD design artefact)
 *
 * The C&E matrix is the primary engineering deliverable for ESD systems.
 * It documents every trip initiator and its consequences.
 * =========================================================================== */

typedef enum {
    ESD_CAUSE_TRIP_SINGLE   = 0,
    ESD_CAUSE_TRIP_1oo2     = 1,
    ESD_CAUSE_TRIP_2oo3     = 2,
    ESD_CAUSE_TRIP_2oo4     = 3,
    ESD_CAUSE_TRIP_MANUAL   = 4,
    ESD_CAUSE_TRIP_FIRE_GAS = 5,
    ESD_CAUSE_TRIP_COUNT    = 6
} esd_cause_type_t;

/** Action type on final element when cause triggers */
typedef enum {
    ESD_ACTION_DE_ENERGIZE      = 0,
    ESD_ACTION_CLOSE_VALVE      = 1,
    ESD_ACTION_OPEN_VALVE       = 2,
    ESD_ACTION_STOP_MOTOR       = 3,
    ESD_ACTION_TRIP_BREAKER     = 4,
    ESD_ACTION_ACTIVATE_DELUGE  = 5,
    ESD_ACTION_COUNT            = 6
} esd_action_type_t;

/** A cause-effect pair: IF cause THEN effect on specific elements */
typedef struct {
    uint32_t             pair_id;
    char                 description[80];
    esd_cause_type_t     cause_type;
    uint32_t             sensor_ids[4];
    uint32_t             num_sensors;
    esd_shutdown_level_t level;
    double               trip_delay_ms;
    esd_action_type_t    action_type;
    uint32_t             element_ids[ESD_MAX_FINAL_ELEMENTS];
    uint32_t             num_elements;
    bool                 requires_reset;
    bool                 active;
    time_t               last_triggered;
    uint32_t             trip_count;
} esd_cause_effect_pair_t;

/* ===========================================================================
 * L3 — Engineering Structure: ESD Zone
 *
 * Each zone is an independent shutdown region.
 * Zone shutdowns cascade: L0 triggers all zones; L1 triggers designated zones;
 * L2 triggers only the local zone.
 * =========================================================================== */

typedef enum {
    ESD_RESET_MANUAL    = 0,
    ESD_RESET_AUTOMATIC = 1,
    ESD_RESET_TIMED     = 2,
    ESD_RESET_COUNT     = 3
} esd_reset_mode_t;

/** Bypass entry for maintenance/testing */
typedef struct {
    uint32_t tag_id;
    bool     is_sensor_bypass;
    time_t   bypass_start;
    time_t   bypass_expiry;
    char     reason[80];
    char     authorized_by[32];
    bool     active;
} esd_bypass_entry_t;

/** Complete ESD Zone descriptor */
typedef struct {
    uint32_t             zone_id;
    char                 zone_name[32];
    esd_shutdown_level_t current_level;
    bool                 shutdown_active;
    bool                 shutdown_complete;
    time_t               shutdown_initiated;
    esd_sensor_t         sensors[ESD_MAX_SENSORS_PER_ZONE];
    uint32_t             num_sensors;
    esd_final_element_t  elements[ESD_MAX_FINAL_ELEMENTS];
    uint32_t             num_elements;
    esd_cause_effect_pair_t ce_pairs[ESD_MAX_CAUSE_EFFECT_PAIRS];
    uint32_t             num_ce_pairs;
    esd_bypass_entry_t   bypasses[ESD_MAX_BYPASS_ENTRIES];
    uint32_t             num_bypasses;
    esd_reset_mode_t     reset_mode;
    uint32_t             voting_group_ids[ESD_MAX_SENSORS_PER_ZONE];
    uint8_t              sil_target;
    double               pfdavg_target;
    double               rrf_target;
    double               max_response_time_s;
} esd_zone_t;

/* ===========================================================================
 * L3 — ESD System (Top-Level)
 * =========================================================================== */

typedef enum {
    ESD_SYS_NORMAL            = 0,
    ESD_SYS_ALERT             = 1,
    ESD_SYS_UNIT_SHUTDOWN     = 2,
    ESD_SYS_PROCESS_SHUTDOWN  = 3,
    ESD_SYS_EMERGENCY         = 4,
    ESD_SYS_MAINTENANCE       = 5,
    ESD_SYS_STATE_COUNT       = 6
} esd_system_state_t;

typedef struct {
    esd_system_state_t  state;
    uint32_t            num_zones;
    esd_zone_t          zones[ESD_MAX_ZONES];
    bool                global_esd_pb_1;
    bool                global_esd_pb_2;
    bool                fgs_gas_confirmed;
    bool                fgs_flame_confirmed;
    bool                fgs_smoke_confirmed;
    bool                logic_solver_healthy;
    bool                power_supply_healthy;
    uint32_t            total_trip_events;
    time_t              last_trip_time;
    time_t              system_start_time;
    uint32_t            spurious_trip_count;
    uint32_t            failed_dangerous_count;
    uint32_t            bypass_active_count;
} esd_system_t;

/* ===========================================================================
 * ESD API: Lifecycle Operations
 * =========================================================================== */

void esd_init(esd_system_t *esd, uint32_t num_zones);
void esd_zone_init(esd_zone_t *zone, uint32_t zone_id,
                   const char *name, uint8_t sil_target,
                   double max_response_s);
int  esd_register_sensor(esd_zone_t *zone, esd_sensor_type_t type,
                          const char *tag, double trip_sp, bool trip_high,
                          bool trip_low, double hysteresis, uint32_t voting_group);
int  esd_register_element(esd_zone_t *zone, esd_final_element_type_t type,
                           const char *tag, double stroke_time_s,
                           double lambda_du, double lambda_dd, double lambda_s);
int  esd_register_cause_effect(esd_zone_t *zone, esd_cause_type_t cause_type,
                                const uint32_t *sensor_ids, uint32_t num_sensors,
                                esd_shutdown_level_t level, double delay_ms,
                                esd_action_type_t action,
                                const uint32_t *element_ids, uint32_t num_elements,
                                bool requires_reset, const char *description);
bool esd_sensor_update(esd_sensor_t *sensor, double new_value);
uint32_t esd_evaluate_zone(esd_zone_t *zone);
uint32_t esd_execute_zone_shutdown(esd_zone_t *zone, esd_shutdown_level_t level);
esd_system_state_t esd_system_scan(esd_system_t *esd);
const char* esd_system_state_name(esd_system_state_t s);
const char* esd_level_name_str(esd_shutdown_level_t level);
void esd_global_emergency_shutdown(esd_system_t *esd);
bool esd_zone_reset(esd_zone_t *zone);
bool esd_zone_safe_to_reset(const esd_zone_t *zone);
uint32_t esd_zone_active_causes(const esd_zone_t *zone,
                                uint32_t *cause_ids, uint32_t max_causes);
int  esd_bypass_register(esd_zone_t *zone, uint32_t tag_id, bool is_sensor,
                          time_t expiry, const char *reason, const char *authorizer);
bool esd_bypass_remove(esd_zone_t *zone, uint32_t tag_id);
bool esd_bypass_expired(const esd_bypass_entry_t *bypass);

#endif /* ESD_CORE_H */
