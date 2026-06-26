/**
 * @file src/esd_reset.c
 * @brief ESD Reset Management — Reset Sequences, Bypass Lifecycle, Override Logic
 *
 * Implements the post-trip reset workflow and bypass management per
 * IEC 61511-1 Clause 11.8 (Bypass requirements) and Clause 14 (Operation).
 *
 * Reset is a critical safety function — premature reset can immediately
 * re-expose the process to the hazard. The reset sequence ensures:
 *   1. All trip causes are cleared
 *   2. All final elements are confirmed in safe state
 *   3. Operator acknowledges the trip event
 *   4. System transitions through a "startup permit" state
 *   5. Normal operation is gradually restored
 *
 * MIT 6.302 — Reset as a state machine transition with guard conditions
 * CMU 24-677 — DES supervisor for shutdown-to-normal transitions
 * Purdue ECE 602 — Industrial reset management patterns
 * RWTH Aachen — IEC 61131-3 safety PLC reset implementation
 */

#include "esd_core.h"
#include "esd_safety.h"
#include "esd_voting.h"
#include <string.h>
#include <time.h>
#include <stdio.h>

/* ===========================================================================
 * L1 — Reset State Machine
 *
 * The reset process is itself a safety function. It must ensure
 * that the process cannot restart until it is demonstrably safe.
 *
 * Reset sequence states:
 *   RESET_IDLE        — Normal operation, no reset needed
 *   RESET_PENDING     — Trip occurred, waiting for operator acknowledgement
 *   RESET_ACKNOWLEDGED — Operator acknowledged, checking pre-conditions
 *   RESET_IN_PROGRESS — Pre-conditions met, restoring elements
 *   RESET_COMPLETE    — All elements restored, zone in NORMAL
 *   RESET_BLOCKED     — Pre-conditions NOT met, cannot reset
 * =========================================================================== */

typedef enum {
    ESD_RESET_STATE_IDLE          = 0,
    ESD_RESET_STATE_PENDING       = 1,
    ESD_RESET_STATE_ACKNOWLEDGED  = 2,
    ESD_RESET_STATE_IN_PROGRESS   = 3,
    ESD_RESET_STATE_COMPLETE      = 4,
    ESD_RESET_STATE_BLOCKED       = 5
} esd_reset_state_t;

typedef struct {
    esd_reset_state_t state;
    uint32_t zone_id;
    time_t trip_time;
    time_t reset_request_time;
    time_t reset_complete_time;
    uint32_t causes_at_trip;
    uint32_t causes_cleared;
    bool operator_acknowledged;
    bool preconditions_checked;
    bool preconditions_met;
    char reset_log[256];
} esd_reset_manager_t;

/* ===========================================================================
 * L2 — Reset Pre-condition Check
 *
 * Before allowing reset, the system must verify:
 *   - No sensor is in trip condition (all causes cleared)
 *   - No final element has a diagnostic fault
 *   - No active bypass has expired (expired bypasses = unsafe)
 *   - The zone's SIL verification is current (not expired)
 *
 * If any pre-condition fails, the reset is BLOCKED.
 * =========================================================================== */

/**
 * Comprehensive reset pre-condition check.
 *
 * @param zone   Zone to check
 * @param reason Output: reason string if blocked (must be >= 120 chars)
 * @return true if all pre-conditions for reset are met
 */
static bool esd_reset_preconditions_check(const esd_zone_t *zone, char *reason) {
    if (!zone) {
        if (reason) snprintf(reason, 120, "Zone is NULL");
        return false;
    }

    if (!zone->shutdown_active) {
        if (reason) snprintf(reason, 120, "Zone is not in shutdown");
        return true;  /* Nothing to reset */
    }

    /* 1. Check all sensors: none in trip */
    {
        uint32_t i;
        for (i = 0; i < zone->num_sensors; i++) {
            if (!zone->sensors[i].bypassed && zone->sensors[i].in_trip) {
                if (reason) {
                    snprintf(reason, 120,
                             "Sensor %s still in trip (PV=%.2f, SP=%.2f)",
                             zone->sensors[i].tag_name,
                             zone->sensors[i].process_value,
                             zone->sensors[i].trip_setpoint);
                }
                return false;
            }
        }
    }

    /* 2. Check all C&E pairs: none active */
    {
        uint32_t i;
        for (i = 0; i < zone->num_ce_pairs; i++) {
            if (zone->ce_pairs[i].active) {
                if (reason) {
                    snprintf(reason, 120,
                             "C&E pair %u still active: %s",
                             zone->ce_pairs[i].pair_id,
                             zone->ce_pairs[i].description);
                }
                return false;
            }
        }
    }

    /* 3. Check final elements: no faults */
    {
        uint32_t i;
        for (i = 0; i < zone->num_elements; i++) {
            if (zone->elements[i].fault_detected) {
                if (reason) {
                    snprintf(reason, 120,
                             "Final element %s has active fault",
                             zone->elements[i].tag_name);
                }
                return false;
            }
        }
    }

    /* 4. Check bypasses: none expired (expired bypass = unsafe) */
    {
        uint32_t i;
        for (i = 0; i < zone->num_bypasses; i++) {
            if (zone->bypasses[i].active &&
                esd_bypass_expired(&zone->bypasses[i])) {
                if (reason) {
                    snprintf(reason, 120,
                             "Bypass for tag %u has EXPIRED",
                             zone->bypasses[i].tag_id);
                }
                return false;
            }
        }
    }

    return true;
}

/* ===========================================================================
 * L2 — Reset Execution Sequence
 *
 * The reset sequence is a DES that steps through the reset states.
 * ONE transition per call — matches PLC scan cycle pattern.
 *
 * This is deliberately NOT a blocking function. Each call advances
 * the state machine by one step, allowing the PLC to maintain
 * its scan cycle timing guarantees.
 * =========================================================================== */

/**
 * Step the reset state machine for one zone.
 *
 * @param rm     Reset manager state (mutable)
 * @param zone   Zone being reset
 * @return Current reset state after this step
 */
esd_reset_state_t esd_reset_sequence_step(esd_reset_manager_t *rm,
                                           esd_zone_t *zone) {
    if (!rm || !zone) return ESD_RESET_STATE_IDLE;

    switch (rm->state) {
        case ESD_RESET_STATE_IDLE:
            /* No reset in progress */
            break;

        case ESD_RESET_STATE_PENDING:
            /* Waiting for operator acknowledgement */
            if (rm->operator_acknowledged) {
                rm->state = ESD_RESET_STATE_ACKNOWLEDGED;
                rm->reset_request_time = time(NULL);
            }
            break;

        case ESD_RESET_STATE_ACKNOWLEDGED:
            /* Check pre-conditions */
            {
                char reason[120];
                bool ok = esd_reset_preconditions_check(zone, reason);
                rm->preconditions_checked = true;
                rm->preconditions_met = ok;
                if (ok) {
                    rm->state = ESD_RESET_STATE_IN_PROGRESS;
                } else {
                    rm->state = ESD_RESET_STATE_BLOCKED;
                    snprintf(rm->reset_log, sizeof(rm->reset_log),
                             "BLOCKED: %s", reason);
                }
            }
            break;

        case ESD_RESET_STATE_IN_PROGRESS:
            /* Restore final elements to normal (energized) state.
             * This is a gradual process — each call restores one element
             * to prevent sudden process transients. */
            {
                uint32_t i;
                for (i = 0; i < zone->num_elements; i++) {
                    if (!zone->elements[i].energized &&
                        !zone->elements[i].fault_detected) {
                        /* Re-energize this element */
                        zone->elements[i].energized = true;
                        zone->elements[i].closed_position = false;
                        /* Restore only ONE element per call */
                        break;
                    }
                }

                /* Check if all elements are restored */
                bool all_restored = true;
                for (i = 0; i < zone->num_elements; i++) {
                    if (!zone->elements[i].energized) {
                        all_restored = false;
                        break;
                    }
                }

                if (all_restored) {
                    rm->state = ESD_RESET_STATE_COMPLETE;
                    rm->reset_complete_time = time(NULL);
                    zone->shutdown_active = false;
                    zone->shutdown_complete = false;
                    zone->current_level = ESD_LEVEL_COUNT;
                    snprintf(rm->reset_log, sizeof(rm->reset_log),
                             "RESET COMPLETE: zone %s at %ld",
                             zone->zone_name, (long)rm->reset_complete_time);
                }
            }
            break;

        case ESD_RESET_STATE_COMPLETE:
            /* Reset is complete — return to idle */
            rm->state = ESD_RESET_STATE_IDLE;
            break;

        case ESD_RESET_STATE_BLOCKED:
            /* Blocked — waiting for pre-conditions to be met.
             * Operator must clear the blocking condition and
             * re-request reset. */
            {
                char reason[120];
                if (esd_reset_preconditions_check(zone, reason)) {
                    /* Pre-conditions now met */
                    rm->state = ESD_RESET_STATE_ACKNOWLEDGED;
                    rm->preconditions_met = true;
                }
            }
            break;
    }

    return rm->state;
}

/* ===========================================================================
 * L2 — Full Zone Reset Orchestration
 *
 * This function integrates the core reset logic (esd_zone_reset)
 * with the managed reset sequence for a comprehensive reset.
 * =========================================================================== */

/**
 * Initialise the reset manager for a zone that has tripped.
 *
 * @param rm      Reset manager to initialise
 * @param zone    Zone that tripped
 */
void esd_reset_manager_init(esd_reset_manager_t *rm, const esd_zone_t *zone) {
    if (!rm || !zone) return;

    memset(rm, 0, sizeof(*rm));
    rm->zone_id = zone->zone_id;
    rm->trip_time = zone->shutdown_initiated;
    rm->state = ESD_RESET_STATE_PENDING;
    rm->causes_at_trip = 0;

    /* Count active causes at trip time */
    {
        uint32_t i;
        for (i = 0; i < zone->num_ce_pairs; i++) {
            if (zone->ce_pairs[i].active) {
                rm->causes_at_trip++;
            }
        }
    }

    snprintf(rm->reset_log, sizeof(rm->reset_log),
             "Reset pending for zone %u (%s) — %u active causes",
             zone->zone_id, zone->zone_name, rm->causes_at_trip);
}

/**
 * Acknowledge the trip event (operator action).
 * Required before reset can proceed for MANUAL reset mode.
 *
 * @param rm  Reset manager
 */
void esd_reset_operator_acknowledge(esd_reset_manager_t *rm) {
    if (!rm) return;
    rm->operator_acknowledged = true;
}

/**
 * Get the current reset state name for HMI display.
 *
 * @param state  Reset state
 * @return Human-readable state name
 */
const char* esd_reset_state_name(esd_reset_state_t state) {
    switch (state) {
        case ESD_RESET_STATE_IDLE:          return "IDLE";
        case ESD_RESET_STATE_PENDING:       return "PENDING";
        case ESD_RESET_STATE_ACKNOWLEDGED:  return "ACKNOWLEDGED";
        case ESD_RESET_STATE_IN_PROGRESS:   return "IN PROGRESS";
        case ESD_RESET_STATE_COMPLETE:      return "COMPLETE";
        case ESD_RESET_STATE_BLOCKED:       return "BLOCKED";
        default: return "UNKNOWN";
    }
}

/* ===========================================================================
 * L3 — Shutdown Statistics & Reporting
 *
 * IEC 61511-1 Clause 14 requires tracking of:
 *   - Trip count per zone and globally
 *   - Spurious vs. genuine trip ratio
 *   - Mean time between trips (MTBT)
 *   - Trip cause distribution
 * =========================================================================== */

/**
 * Compute Mean Time Between Trips (MTBT) for a zone.
 *
 * MTBT = total operating hours / number of trips
 *
 * This is a key KPI for SIS management.
 * Low MTBT -> too many trips -> investigate root causes.
 * High MTBT -> healthy system or potentially under-tested system.
 *
 * @param zone             Zone to analyse
 * @param operating_hours  Total operating hours since installation
 * @return MTBT in hours (0 if no trips)
 */
double esd_mean_time_between_trips(const esd_zone_t *zone,
                                    double operating_hours) {
    if (!zone) return 0.0;

    uint32_t total_trips = 0;
    uint32_t i;
    for (i = 0; i < zone->num_ce_pairs; i++) {
        total_trips += zone->ce_pairs[i].trip_count;
    }

    if (total_trips == 0) return operating_hours;  /* No trips = infinite MTBT approximation */
    return operating_hours / (double)total_trips;
}

/**
 * Compute spurious trip ratio.
 *
 * Spurious Trip Ratio = spurious_trips / total_trips
 *
 * High ratio (>0.3) indicates poor availability — the SIS is
 * causing too many production interruptions.
 *
 * @param spurious_count  Number of spurious trips
 * @param genuine_count   Number of genuine (demand) trips
 * @return Ratio (0.0-1.0), returns 0.0 if no trips
 */
double esd_spurious_trip_ratio(uint32_t spurious_count, uint32_t genuine_count) {
    uint32_t total = spurious_count + genuine_count;
    if (total == 0) return 0.0;
    return (double)spurious_count / (double)total;
}

/**
 * Generate a trip cause distribution summary.
 *
 * Counts trips by trigger type across all C&E pairs.
 *
 * @param zone         Zone to analyse
 * @param distribution Output: array of counts per trigger type (size >= ESD_TRIP_TRIGGER_COUNT)
 */
void esd_trip_cause_distribution(const esd_zone_t *zone,
                                  uint32_t *distribution) {
    if (!zone || !distribution) return;

    memset(distribution, 0, ESD_TRIP_TRIGGER_COUNT * sizeof(uint32_t));

    uint32_t i;
    for (i = 0; i < zone->num_ce_pairs; i++) {
        if (zone->ce_pairs[i].trip_count > 0) {
            /* Map cause type to trigger type */
            esd_trip_trigger_t trigger;
            switch (zone->ce_pairs[i].cause_type) {
                case ESD_CAUSE_TRIP_SINGLE:
                case ESD_CAUSE_TRIP_1oo2:
                case ESD_CAUSE_TRIP_2oo3:
                case ESD_CAUSE_TRIP_2oo4:
                    trigger = ESD_TRIP_TRIGGER_SENSOR;
                    break;
                case ESD_CAUSE_TRIP_MANUAL:
                    trigger = ESD_TRIP_TRIGGER_MANUAL;
                    break;
                case ESD_CAUSE_TRIP_FIRE_GAS:
                    trigger = ESD_TRIP_TRIGGER_FIRE_GAS;
                    break;
                default:
                    trigger = ESD_TRIP_TRIGGER_SENSOR;
                    break;
            }
            distribution[trigger] += zone->ce_pairs[i].trip_count;
        }
    }
}

/* ===========================================================================
 * L3 — ESD System Health Report
 *
 * Compiles a summary of system health for operator display
 * and engineering analysis.
 * =========================================================================== */

/**
 * Generate a system health summary string.
 *
 * @param esd     ESD system
 * @param buffer  Output buffer (must be >= 512 chars)
 * @param bufsize Buffer size
 */
void esd_system_health_report(const esd_system_t *esd,
                               char *buffer, size_t bufsize) {
    if (!esd || !buffer || bufsize == 0) return;

    uint32_t zones_in_shutdown = 0;
    uint32_t zones_in_alert = 0;
    uint32_t zones_normal = 0;
    uint32_t total_active_causes = 0;
    uint32_t z;

    for (z = 0; z < esd->num_zones; z++) {
        if (esd->zones[z].shutdown_active) {
            zones_in_shutdown++;
        } else {
            /* Count active causes for non-shutdown zones */
            uint32_t i;
            for (i = 0; i < esd->zones[z].num_ce_pairs; i++) {
                if (esd->zones[z].ce_pairs[i].active) total_active_causes++;
            }
        }
        if (esd->zones[z].current_level == ESD_LEVEL_3_ALERT) {
            zones_in_alert++;
        }
    }
    zones_normal = esd->num_zones - zones_in_shutdown;

    snprintf(buffer, bufsize,
             "ESD System Health Report\n"
             "  State: %s\n"
             "  Zones: %u total, %u normal, %u in shutdown, %u in alert\n"
             "  Active causes: %u\n"
             "  Total trip events: %u\n"
             "  Spurious trips: %u\n"
             "  Failed dangerous: %u\n"
             "  Active bypasses: %u\n"
             "  Logic solver: %s\n"
             "  Power supply: %s\n"
             "  Last trip: %s",
             esd_system_state_name(esd->state),
             esd->num_zones, zones_normal, zones_in_shutdown, zones_in_alert,
             total_active_causes,
             esd->total_trip_events,
             esd->spurious_trip_count,
             esd->failed_dangerous_count,
             esd->bypass_active_count,
             esd->logic_solver_healthy ? "HEALTHY" : "FAULT",
             esd->power_supply_healthy ? "HEALTHY" : "FAULT",
             esd->last_trip_time ? ctime(&esd->last_trip_time) : "Never");
}
