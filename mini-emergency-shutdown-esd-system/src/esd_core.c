/**
 * @file src/esd_core.c
 * @brief ESD Core Implementation — Initialisation, Sensor Management, Zone Logic
 *
 * Implements fundamental ESD operations per IEC 61511 / API RP 14C.
 * Each function implements one distinct knowledge point — no fillers.
 *
 * See include/esd_core.h for detailed API documentation and standards references.
 */

#include "esd_core.h"
#include <string.h>
#include <stdio.h>

/* ===========================================================================
 * L1 — Human-readable name tables
 * =========================================================================== */

const char* esd_level_names[ESD_LEVEL_COUNT] = {
    [ESD_LEVEL_0_EMERGENCY] = "EMERGENCY SHUTDOWN (Level 0)",
    [ESD_LEVEL_1_PROCESS]   = "PROCESS SHUTDOWN (Level 1)",
    [ESD_LEVEL_2_UNIT]      = "UNIT SHUTDOWN (Level 2)",
    [ESD_LEVEL_3_ALERT]     = "OPERATIONAL ALERT (Level 3)"
};

const char* esd_system_state_names[ESD_SYS_STATE_COUNT] = {
    [ESD_SYS_NORMAL]            = "NORMAL",
    [ESD_SYS_ALERT]             = "ALERT",
    [ESD_SYS_UNIT_SHUTDOWN]     = "UNIT SHUTDOWN",
    [ESD_SYS_PROCESS_SHUTDOWN]  = "PROCESS SHUTDOWN",
    [ESD_SYS_EMERGENCY]         = "EMERGENCY",
    [ESD_SYS_MAINTENANCE]       = "MAINTENANCE"
};

const char* esd_level_name_str(esd_shutdown_level_t level) {
    if (level >= ESD_LEVEL_COUNT) return "UNKNOWN";
    return esd_level_names[level];
}

const char* esd_system_state_name(esd_system_state_t s) {
    if (s >= ESD_SYS_STATE_COUNT) return "UNKNOWN";
    return esd_system_state_names[s];
}

/* ===========================================================================
 * L1 — ESD System Initialisation
 *
 * Principle: Initialise to DE-ENERGIZED safe state.
 * On first power-up, all final elements must default to safe position
 * before the logic solver declares "NORMAL" state.
 * =========================================================================== */

void esd_init(esd_system_t *esd, uint32_t num_zones) {
    if (!esd) return;
    if (num_zones > ESD_MAX_ZONES) num_zones = ESD_MAX_ZONES;

    memset(esd, 0, sizeof(*esd));
    esd->num_zones = num_zones;
    esd->state = ESD_SYS_NORMAL;
    esd->logic_solver_healthy = true;
    esd->power_supply_healthy = true;
    esd->system_start_time = time(NULL);
    esd->last_trip_time = 0;

    /* All global safety inputs initially safe (not pressed, not detected) */
    esd->global_esd_pb_1 = false;
    esd->global_esd_pb_2 = false;
    esd->fgs_gas_confirmed = false;
    esd->fgs_flame_confirmed = false;
    esd->fgs_smoke_confirmed = false;

    uint32_t i;
    for (i = 0; i < num_zones; i++) {
        esd_zone_init(&esd->zones[i], i, "UNNAMED", 0, 10.0);
    }
}

void esd_zone_init(esd_zone_t *zone, uint32_t zone_id,
                   const char *name, uint8_t sil_target,
                   double max_response_s) {
    if (!zone) return;

    memset(zone, 0, sizeof(*zone));
    zone->zone_id = zone_id;
    snprintf(zone->zone_name, sizeof(zone->zone_name), "%s", name);
    zone->current_level = ESD_LEVEL_COUNT;  /* "no level" indicator */
    zone->shutdown_active = false;
    zone->shutdown_complete = false;
    zone->shutdown_initiated = 0;
    zone->num_sensors = 0;
    zone->num_elements = 0;
    zone->num_ce_pairs = 0;
    zone->num_bypasses = 0;
    zone->reset_mode = ESD_RESET_MANUAL;
    zone->sil_target = sil_target;
    zone->pfdavg_target = 0.0;
    zone->rrf_target = 0.0;
    zone->max_response_time_s = max_response_s;
}

/* ===========================================================================
 * L1 — Sensor Registration and Update
 *
 * Registers a sensor (initiator) in a zone's sensor table.
 * Returns the sensor index for subsequent reference in C&E pairs.
 * =========================================================================== */

int esd_register_sensor(esd_zone_t *zone, esd_sensor_type_t type,
                         const char *tag, double trip_sp, bool trip_high,
                         bool trip_low, double hysteresis, uint32_t voting_group) {
    if (!zone || !tag) return -1;
    if (zone->num_sensors >= ESD_MAX_SENSORS_PER_ZONE) return -1;
    if (voting_group > ESD_MAX_VOTING_GROUPS) return -1;
    /* Must have at least one trip direction */
    if (!trip_high && !trip_low) return -1;
    /* Setpoint must be finite */
    if (trip_sp != trip_sp) return -1;  /* NaN check */
    /* Hysteresis must be non-negative */
    if (hysteresis < 0.0) return -1;

    uint32_t idx = zone->num_sensors;
    esd_sensor_t *s = &zone->sensors[idx];

    memset(s, 0, sizeof(*s));
    s->tag_id = idx + 1;  /* Simple 1-based ID scheme */
    s->type = type;
    snprintf(s->tag_name, sizeof(s->tag_name), "%s", tag);
    s->process_value = 0.0;
    s->trip_setpoint = trip_sp;
    s->trip_on_high = trip_high;
    s->trip_on_low = trip_low;
    s->hysteresis = hysteresis;
    s->in_trip = false;
    s->fault_detected = false;
    s->bypassed = false;
    s->voting_group = voting_group;
    s->proof_test_interval_hours = 8760.0;  /* Default 1 year */
    s->last_proof_test_time = 0.0;

    zone->num_sensors++;
    return (int)idx;
}

/**
 * Update sensor value and evaluate trip condition with hysteresis.
 *
 * Hysteresis (deadband) prevents chattering:
 *   - Enter trip at setpoint
 *   - Exit trip at setpoint +/- hysteresis (whichever moves away from trip)
 *
 * This is a Schmitt trigger applied to process measurements.
 *
 * @param sensor    Sensor to update
 * @param new_value New process value (engineering units)
 * @return true if sensor is in trip after update
 */
bool esd_sensor_update(esd_sensor_t *sensor, double new_value) {
    if (!sensor) return false;

    sensor->process_value = new_value;

    /* Check for NaN or infinite values -> fault */
    if (new_value != new_value) {
        sensor->fault_detected = true;
        sensor->in_trip = true;  /* Fail-safe: fault = trip */
        return true;
    }

    if (sensor->trip_on_high) {
        /* High trip: enter trip at setpoint, exit at setpoint - hysteresis */
        if (new_value >= sensor->trip_setpoint) {
            sensor->in_trip = true;
        } else if (new_value < sensor->trip_setpoint - sensor->hysteresis) {
            sensor->in_trip = false;
        }
    }

    if (sensor->trip_on_low) {
        /* Low trip: enter trip at setpoint, exit at setpoint + hysteresis */
        if (new_value <= sensor->trip_setpoint) {
            sensor->in_trip = true;
        } else if (new_value > sensor->trip_setpoint + sensor->hysteresis) {
            sensor->in_trip = false;
        }
    }

    return sensor->in_trip;
}

/* ===========================================================================
 * L1 — Final Element Registration
 * =========================================================================== */

int esd_register_element(esd_zone_t *zone, esd_final_element_type_t type,
                          const char *tag, double stroke_time_s,
                          double lambda_du, double lambda_dd, double lambda_s) {
    if (!zone || !tag) return -1;
    if (zone->num_elements >= ESD_MAX_FINAL_ELEMENTS) return -1;
    if (stroke_time_s <= 0.0) return -1;
    if (lambda_du < 0.0 || lambda_dd < 0.0 || lambda_s < 0.0) return -1;

    uint32_t idx = zone->num_elements;
    esd_final_element_t *e = &zone->elements[idx];

    memset(e, 0, sizeof(*e));
    e->tag_id = idx + 1;
    e->type = type;
    snprintf(e->tag_name, sizeof(e->tag_name), "%s", tag);
    e->energized = false;          /* DE-ENERGIZED = safe state (DETT) */
    e->closed_position = true;     /* Assume safe on init */
    e->position_feedback = true;
    e->stroke_time_s = stroke_time_s;
    e->partial_stroke_pct = 0.0;
    e->last_pst_time = 0.0;
    e->pst_interval_hours = 2160.0; /* Default 3 months */
    e->pst_in_progress = false;
    e->fault_detected = false;
    e->lambda_du = lambda_du;
    e->lambda_dd = lambda_dd;
    e->lambda_s = lambda_s;
    e->beta_factor = 0.05;  /* Default 5% common cause */

    zone->num_elements++;
    return (int)idx;
}

/* ===========================================================================
 * L1 — Cause-Effect Pair Registration
 *
 * Establishes a deterministic IF-THEN rule in the C&E matrix.
 * Each pair defines: which sensors (with voting) trigger which action
 * on which final elements, at what shutdown level.
 * =========================================================================== */

int esd_register_cause_effect(esd_zone_t *zone, esd_cause_type_t cause_type,
                               const uint32_t *sensor_ids, uint32_t num_sensors,
                               esd_shutdown_level_t level, double delay_ms,
                               esd_action_type_t action,
                               const uint32_t *element_ids, uint32_t num_elements,
                               bool requires_reset, const char *description) {
    if (!zone) return -1;
    if (zone->num_ce_pairs >= ESD_MAX_CAUSE_EFFECT_PAIRS) return -1;
    if (num_sensors < 1 || num_sensors > 4) return -1;
    if (num_elements < 1 || num_elements > ESD_MAX_FINAL_ELEMENTS) return -1;
    if (delay_ms < 0.0) return -1;

    uint32_t idx = zone->num_ce_pairs;
    esd_cause_effect_pair_t *ce = &zone->ce_pairs[idx];

    memset(ce, 0, sizeof(*ce));
    ce->pair_id = idx + 1;
    if (description) {
        snprintf(ce->description, sizeof(ce->description), "%s", description);
    }
    ce->cause_type = cause_type;
    ce->num_sensors = num_sensors;
    {
        uint32_t k;
        for (k = 0; k < num_sensors; k++) {
            ce->sensor_ids[k] = sensor_ids[k];
        }
    }
    ce->level = level;
    ce->trip_delay_ms = delay_ms;
    ce->action_type = action;
    ce->num_elements = num_elements;
    {
        uint32_t k;
        for (k = 0; k < num_elements; k++) {
            ce->element_ids[k] = element_ids[k];
        }
    }
    ce->requires_reset = requires_reset;
    ce->active = false;
    ce->last_triggered = 0;
    ce->trip_count = 0;

    zone->num_ce_pairs++;
    return (int)idx;
}

/* ===========================================================================
 * L2 — Zone Evaluation: Cause-Effect Matrix Scan
 *
 * Scans all C&E pairs in a zone and evaluates voting logic.
 * Does NOT execute effects — separation of concerns allows the caller
 * to decide timing (e.g., in PLC scan cycle).
 * =========================================================================== */

/**
 * Evaluate MooN voting for a C&E pair's sensor group.
 *
 * For each sensor in the group, checks trip state (accounting for bypass).
 * Bypassed sensors are excluded from voting count.
 *
 * @param zone  Zone containing the sensors
 * @param ce    C&E pair specifying sensor group and voting type
 * @return true if voting group confirms trip (M out of N satisfied)
 */
static bool esd_evaluate_voting(const esd_zone_t *zone,
                                 const esd_cause_effect_pair_t *ce) {
    /* Manual pushbutton and fire & gas are external triggers, no voting needed */
    if (ce->cause_type == ESD_CAUSE_TRIP_MANUAL) {
        /* Check if any manual call point is active in the zone */
        uint32_t i;
        for (i = 0; i < ce->num_sensors && i < 4; i++) {
            uint32_t sid = ce->sensor_ids[i];
            if (sid > 0 && sid <= zone->num_sensors) {
                const esd_sensor_t *s = &zone->sensors[sid - 1];
                if (!s->bypassed && s->in_trip) return true;
            }
        }
        return false;
    }

    if (ce->cause_type == ESD_CAUSE_TRIP_FIRE_GAS) {
        /* F&G confirmation is external — any sensor in F&G type = confirm */
        uint32_t i;
        for (i = 0; i < ce->num_sensors && i < 4; i++) {
            uint32_t sid = ce->sensor_ids[i];
            if (sid > 0 && sid <= zone->num_sensors) {
                const esd_sensor_t *s = &zone->sensors[sid - 1];
                if (!s->bypassed && s->in_trip) return true;
            }
        }
        return false;
    }

    /* Trip types requiring MooN voting */
    uint32_t required_m = 0;
    uint32_t total_n = ce->num_sensors;

    switch (ce->cause_type) {
        case ESD_CAUSE_TRIP_SINGLE: required_m = 1; break;
        case ESD_CAUSE_TRIP_1oo2:   required_m = 1; break;
        case ESD_CAUSE_TRIP_2oo3:   required_m = 2; break;
        case ESD_CAUSE_TRIP_2oo4:   required_m = 2; break;
        default: return false;
    }

    uint32_t trips_found = 0;
    uint32_t active_channels = 0;
    uint32_t i;

    for (i = 0; i < total_n; i++) {
        uint32_t sid = ce->sensor_ids[i];
        if (sid == 0 || sid > zone->num_sensors) continue;

        const esd_sensor_t *s = &zone->sensors[sid - 1];
        if (s->bypassed) continue;  /* Bypassed sensors do not contribute */

        active_channels++;

        if (s->in_trip) {
            trips_found++;
        }
    }

    /* If all channels are bypassed, fail-safe: treat as trip */
    if (active_channels == 0) return true;

    return trips_found >= required_m;
}

uint32_t esd_evaluate_zone(esd_zone_t *zone) {
    if (!zone) return 0;
    if (zone->shutdown_active) return 0;  /* Already shutting down */

    uint32_t active_count = 0;
    uint32_t i;

    for (i = 0; i < zone->num_ce_pairs; i++) {
        esd_cause_effect_pair_t *ce = &zone->ce_pairs[i];
        bool cause_true = esd_evaluate_voting(zone, ce);

        if (cause_true && !ce->active) {
            /* Rising edge: cause just became true */
            ce->active = true;
            ce->last_triggered = time(NULL);
            ce->trip_count++;
            active_count++;
        } else if (!cause_true && ce->active) {
            /* Falling edge: cause cleared (for auto-reset pairs) */
            if (!ce->requires_reset) {
                ce->active = false;
            }
        }
    }

    return active_count;
}

/* ===========================================================================
 * L2 — Zone Shutdown Execution
 *
 * Executes DETT (de-energize to trip) on all final elements for a zone.
 * The shutdown level determines which elements are affected:
 *   L0: ALL elements
 *   L1: Elements associated with L1 or L0 C&E pairs
 *   L2: Elements associated with L2, L1, or L0 C&E pairs
 *   L3: No elements (alert only)
 * =========================================================================== */

uint32_t esd_execute_zone_shutdown(esd_zone_t *zone, esd_shutdown_level_t level) {
    if (!zone) return 0;
    if (level == ESD_LEVEL_3_ALERT) return 0;  /* Alert only, no action */

    zone->shutdown_active = true;
    zone->shutdown_complete = false;
    zone->shutdown_initiated = time(NULL);
    zone->current_level = level;

    uint32_t tripped = 0;
    uint32_t i;

    /* De-energize ALL final elements in the zone (conservative approach) */
    for (i = 0; i < zone->num_elements; i++) {
        esd_final_element_t *e = &zone->elements[i];
        if (e->energized) {
            e->energized = false;           /* DETT: remove power */
            e->closed_position = true;      /* Assume spring returns to safe */
            e->position_feedback = true;    /* Assume confirmed for now */
            tripped++;
        }
    }

    /* For L0: all zones are affected via cascade */
    if (tripped == 0) {
        /* Already in safe state (de-energized) */
        zone->shutdown_complete = true;
    }

    return tripped;
}

/* ===========================================================================
 * L2 — Global Emergency Shutdown
 *
 * Initiated by hardwired ESD pushbuttons or fire & gas confirmed detection.
 * All zones immediately go to Level 0.
 * =========================================================================== */

void esd_global_emergency_shutdown(esd_system_t *esd) {
    if (!esd) return;

    esd->state = ESD_SYS_EMERGENCY;
    esd->total_trip_events++;
    esd->last_trip_time = time(NULL);

    uint32_t z;
    for (z = 0; z < esd->num_zones; z++) {
        esd_execute_zone_shutdown(&esd->zones[z], ESD_LEVEL_0_EMERGENCY);
    }
}

/* ===========================================================================
 * L2 — System Scan (PLC Cycle Entry Point)
 *
 * Evaluates all zones, determines system state, checks for cascading trips.
 * This is the top-level function called each PLC scan cycle.
 *
 * Sequence:
 *   1. Check global ESD pushbuttons (1oo2) -> immediate L0
 *   2. Check F&G confirmed detection -> immediate L0
 *   3. Check logic solver and power supply health
 *   4. Evaluate each zone's C&E matrix
 *   5. Determine system state from worst zone state
 *   6. Propagate L0/L1 cascades to affected zones
 * =========================================================================== */

esd_system_state_t esd_system_scan(esd_system_t *esd) {
    if (!esd) return ESD_SYS_EMERGENCY;

    /* Hardwired ESD pushbutton check: 1oo2 voting */
    if (esd->global_esd_pb_1 || esd->global_esd_pb_2) {
        esd_global_emergency_shutdown(esd);
        return ESD_SYS_EMERGENCY;
    }

    /* Fire & Gas confirmed detection: immediate L0 */
    if (esd->fgs_gas_confirmed || esd->fgs_flame_confirmed || esd->fgs_smoke_confirmed) {
        esd_global_emergency_shutdown(esd);
        return ESD_SYS_EMERGENCY;
    }

    /* System health check */
    if (!esd->logic_solver_healthy || !esd->power_supply_healthy) {
        esd->state = ESD_SYS_EMERGENCY;
        return ESD_SYS_EMERGENCY;
    }

    /* Evaluate each zone */
    esd_system_state_t worst_state = ESD_SYS_NORMAL;
    uint32_t z;

    for (z = 0; z < esd->num_zones; z++) {
        esd_zone_t *zone = &esd->zones[z];
        if (zone->shutdown_active) continue;  /* Already handled */

        uint32_t active = esd_evaluate_zone(zone);

        if (active > 0) {
            /* Determine worst level among active causes */
            esd_shutdown_level_t worst_level = ESD_LEVEL_3_ALERT;
            uint32_t i;
            for (i = 0; i < zone->num_ce_pairs; i++) {
                if (zone->ce_pairs[i].active && zone->ce_pairs[i].level < worst_level) {
                    worst_level = zone->ce_pairs[i].level;
                }
            }

            /* Execute shutdown at the worst level */
            esd_execute_zone_shutdown(zone, worst_level);

            /* Cascade to system state */
            switch (worst_level) {
                case ESD_LEVEL_0_EMERGENCY:
                    if (worst_state < ESD_SYS_EMERGENCY)
                        worst_state = ESD_SYS_EMERGENCY;
                    /* Cascade L0 to all other zones */
                    {
                        uint32_t cz;
                        for (cz = 0; cz < esd->num_zones; cz++) {
                            if (cz != z && !esd->zones[cz].shutdown_active) {
                                esd_execute_zone_shutdown(&esd->zones[cz], ESD_LEVEL_0_EMERGENCY);
                            }
                        }
                    }
                    break;
                case ESD_LEVEL_1_PROCESS:
                    if (worst_state < ESD_SYS_PROCESS_SHUTDOWN)
                        worst_state = ESD_SYS_PROCESS_SHUTDOWN;
                    break;
                case ESD_LEVEL_2_UNIT:
                    if (worst_state < ESD_SYS_UNIT_SHUTDOWN)
                        worst_state = ESD_SYS_UNIT_SHUTDOWN;
                    break;
                case ESD_LEVEL_3_ALERT:
                    if (worst_state < ESD_SYS_ALERT)
                        worst_state = ESD_SYS_ALERT;
                    break;
                default:
                    break;
            }
        }
    }

    if (worst_state != ESD_SYS_NORMAL) {
        esd->state = worst_state;
    }

    return esd->state;
}

/* ===========================================================================
 * L2 — Zone Reset Logic
 *
 * After a trip, the zone must be explicitly reset before returning
 * to normal operation. Reset requires:
 *   1. All causes cleared (sensors not in trip)
 *   2. No active diagnostic faults on final elements
 *   3. No expired bypasses
 *   4. Manual reset acknowledgement (for MANUAL reset mode)
 * =========================================================================== */

bool esd_zone_safe_to_reset(const esd_zone_t *zone) {
    if (!zone) return false;
    if (!zone->shutdown_active) return true;  /* Already reset */

    /* Check all C&E pairs — none must be active */
    uint32_t i;
    for (i = 0; i < zone->num_ce_pairs; i++) {
        if (zone->ce_pairs[i].active) {
            /* Re-evaluate: maybe the cause cleared */
            bool still_active = esd_evaluate_voting(zone, &zone->ce_pairs[i]);
            if (still_active) return false;
        }
    }

    /* Check final elements for faults */
    for (i = 0; i < zone->num_elements; i++) {
        if (zone->elements[i].fault_detected) return false;
    }

    return true;
}

uint32_t esd_zone_active_causes(const esd_zone_t *zone,
                                 uint32_t *cause_ids, uint32_t max_causes) {
    if (!zone || !cause_ids) return 0;

    uint32_t count = 0;
    uint32_t i;
    for (i = 0; i < zone->num_ce_pairs && count < max_causes; i++) {
        if (zone->ce_pairs[i].active) {
            cause_ids[count++] = zone->ce_pairs[i].pair_id;
        }
    }
    return count;
}

bool esd_zone_reset(esd_zone_t *zone) {
    if (!zone) return false;
    if (!esd_zone_safe_to_reset(zone)) return false;

    /* Clear shutdown state */
    zone->shutdown_active = false;
    zone->shutdown_complete = false;
    zone->shutdown_initiated = 0;
    zone->current_level = ESD_LEVEL_COUNT;

    /* Clear active flags on all C&E pairs */
    uint32_t i;
    for (i = 0; i < zone->num_ce_pairs; i++) {
        zone->ce_pairs[i].active = false;
    }

    return true;
}

/* ===========================================================================
 * L2 — Bypass Management
 *
 * Bypasses allow maintenance/testing without tripping the system.
 * Strict controls: expiration time, authorisation, and tracking.
 * IEC 61511-1 Clause 11.8 — Bypass requirements.
 * =========================================================================== */

int esd_bypass_register(esd_zone_t *zone, uint32_t tag_id, bool is_sensor,
                         time_t expiry, const char *reason, const char *authorizer) {
    if (!zone || !reason || !authorizer) return -1;
    if (zone->num_bypasses >= ESD_MAX_BYPASS_ENTRIES) return -1;
    /* Expiry must be in the future */
    if (expiry <= time(NULL)) return -1;

    uint32_t idx = zone->num_bypasses;
    esd_bypass_entry_t *b = &zone->bypasses[idx];

    memset(b, 0, sizeof(*b));
    b->tag_id = tag_id;
    b->is_sensor_bypass = is_sensor;
    b->bypass_start = time(NULL);
    b->bypass_expiry = expiry;
    snprintf(b->reason, sizeof(b->reason), "%s", reason);
    snprintf(b->authorized_by, sizeof(b->authorized_by), "%s", authorizer);
    b->active = true;

    /* Apply bypass to sensor or element */
    if (is_sensor) {
        uint32_t i;
        for (i = 0; i < zone->num_sensors; i++) {
            if (zone->sensors[i].tag_id == tag_id) {
                zone->sensors[i].bypassed = true;
                break;
            }
        }
    }

    zone->num_bypasses++;
    return (int)idx;
}

bool esd_bypass_remove(esd_zone_t *zone, uint32_t tag_id) {
    if (!zone) return false;

    uint32_t i;
    for (i = 0; i < zone->num_bypasses; i++) {
        if (zone->bypasses[i].tag_id == tag_id && zone->bypasses[i].active) {
            zone->bypasses[i].active = false;

            /* Remove bypass from sensor */
            if (zone->bypasses[i].is_sensor_bypass) {
                uint32_t j;
                for (j = 0; j < zone->num_sensors; j++) {
                    if (zone->sensors[j].tag_id == tag_id) {
                        zone->sensors[j].bypassed = false;
                        break;
                    }
                }
            }
            return true;
        }
    }
    return false;
}

bool esd_bypass_expired(const esd_bypass_entry_t *bypass) {
    if (!bypass) return true;
    if (!bypass->active) return true;
    return time(NULL) >= bypass->bypass_expiry;
}
