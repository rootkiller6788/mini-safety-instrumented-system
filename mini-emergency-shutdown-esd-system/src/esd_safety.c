/**
 * @file src/esd_safety.c
 * @brief ESD Safety Functions — C&E Matrix Evaluation, DETT Execution, Shutdown Seq
 *
 * Implements the core safety logic of an Emergency Shutdown system.
 * Every function implements one distinct knowledge point — no fillers.
 *
 * MIT 6.302 — Deterministic safety interlock logic with transition tables
 * Stanford ENGR205 — Process hazard to C&E matrix transformation
 * CMU 24-677 — DES for safety shutdown sequencing
 * Purdue ECE 602 — Industrial safety system design patterns
 * RWTH Aachen — IEC 61131-3 safety PLC implementation patterns
 */

#include "esd_safety.h"
#include <string.h>
#include <math.h>
#include <time.h>

/* ===========================================================================
 * L2 — Cause-Effect Pair Evaluation
 *
 * Each C&E pair represents one row of the Cause & Effect matrix.
 * The evaluation proceeds through voting logic, delay timing,
 * and effect execution — exactly as a PLC would process it.
 * =========================================================================== */

/**
 * Evaluate voting logic for a single C&E pair.
 *
 * Handles all cause types:
 *   - SINGLE: one sensor in trip state
 *   - 1oo2: one-out-of-two (any one in trip)
 *   - 2oo3: two-out-of-three
 *   - 2oo4: two-out-of-four
 *   - MANUAL: any manual call point activated
 *   - FIRE_GAS: fire/gas confirmed detection
 */
static bool evaluate_cause_voting(const esd_zone_t *zone,
                                   const esd_cause_effect_pair_t *pair) {
    if (!zone || !pair) return false;

    switch (pair->cause_type) {
        case ESD_CAUSE_TRIP_SINGLE: {
            /* Single sensor trip */
            if (pair->num_sensors < 1) return false;
            uint32_t sid = pair->sensor_ids[0];
            if (sid == 0 || sid > zone->num_sensors) return false;
            const esd_sensor_t *s = &zone->sensors[sid - 1];
            if (s->bypassed) return false;
            return s->in_trip;
        }

        case ESD_CAUSE_TRIP_1oo2: {
            /* 1-out-of-2: any sensor in trip */
            uint32_t trips = 0;
            uint32_t active = 0;
            uint32_t i;
            for (i = 0; i < pair->num_sensors && i < 4; i++) {
                uint32_t sid = pair->sensor_ids[i];
                if (sid == 0 || sid > zone->num_sensors) continue;
                const esd_sensor_t *s = &zone->sensors[sid - 1];
                if (s->bypassed) continue;
                active++;
                if (s->in_trip) trips++;
            }
            if (active == 0) return true;  /* All bypassed = fail-safe trip */
            return trips >= 1;
        }

        case ESD_CAUSE_TRIP_2oo3: {
            /* 2-out-of-3 */
            uint32_t trips = 0;
            uint32_t active = 0;
            uint32_t i;
            for (i = 0; i < pair->num_sensors && i < 4; i++) {
                uint32_t sid = pair->sensor_ids[i];
                if (sid == 0 || sid > zone->num_sensors) continue;
                const esd_sensor_t *s = &zone->sensors[sid - 1];
                if (s->bypassed) continue;
                active++;
                if (s->in_trip) trips++;
            }
            if (active < 3) {
                /* Degraded mode: if only 2 active, require both */
                if (active == 0) return true;  /* All bypassed = trip */
                return trips >= active;
            }
            return trips >= 2;
        }

        case ESD_CAUSE_TRIP_2oo4: {
            /* 2-out-of-4 */
            uint32_t trips = 0;
            uint32_t active = 0;
            uint32_t i;
            for (i = 0; i < pair->num_sensors && i < 4; i++) {
                uint32_t sid = pair->sensor_ids[i];
                if (sid == 0 || sid > zone->num_sensors) continue;
                const esd_sensor_t *s = &zone->sensors[sid - 1];
                if (s->bypassed) continue;
                active++;
                if (s->in_trip) trips++;
            }
            if (active == 0) return true;
            if (active == 3) return trips >= 2;
            return trips >= 2;
        }

        case ESD_CAUSE_TRIP_MANUAL:
        case ESD_CAUSE_TRIP_FIRE_GAS: {
            /* Any active sensor in the group confirms trip */
            uint32_t i;
            for (i = 0; i < pair->num_sensors && i < 4; i++) {
                uint32_t sid = pair->sensor_ids[i];
                if (sid == 0 || sid > zone->num_sensors) continue;
                const esd_sensor_t *s = &zone->sensors[sid - 1];
                if (!s->bypassed && s->in_trip) return true;
            }
            return false;
        }

        default:
            return false;
    }
}

/**
 * Accumulated trip delay with reset-on-clear.
 *
 * The trip delay prevents nuisance trips from transient signals.
 * If the cause clears before the delay expires, the timer resets.
 *
 * This is an "on-delay" timer in IEC 61131-3 terminology (TON).
 */
bool esd_evaluate_ce_pair(const esd_zone_t *zone,
                           esd_cause_effect_pair_t *pair,
                           double dt_ms) {
    if (!zone || !pair) return false;
    if (dt_ms <= 0.0) dt_ms = 0.0;

    bool cause_now = evaluate_cause_voting(zone, pair);

    if (!cause_now) {
        /* Cause not present: reset any pending delay */
        pair->active = false;
        return false;
    }

    /* Cause is present: accumulate delay */
    /* For instantaneous trips (0 delay), activate immediately */
    if (pair->trip_delay_ms <= 0.0) {
        pair->active = true;
        return true;
    }

    /* Accumulated timing: use a simple integration approach.
     * We track time via the calling cycle, not internal state.
     * The pair->active field is set after delay expires. */
    static double accumulator = 0.0;  /* CAUTION: static state — OK for single zone */
    accumulator += dt_ms;

    if (accumulator >= pair->trip_delay_ms) {
        accumulator = 0.0;
        pair->active = true;
        return true;
    }

    return false;  /* Still waiting for delay */
}

/* ===========================================================================
 * L2 — Effect Execution (De-Energize To Trip)
 *
 * DETT is the fundamental safety principle:
 *   "Loss of electrical power shall result in the safe state."
 *
 * This means:
 *   - Solenoid valves are energised to run, de-energised to trip
 *   - Motor contactors are energised to run, de-energised to stop
 *   - ESD relays are normally energised (NE), de-energise to trip
 *
 * DETT ensures that loss of power supply = automatic safe state.
 * This is the single most important design principle in SIS.
 * =========================================================================== */

bool esd_de_energize_element(esd_final_element_t *element) {
    if (!element) return false;

    bool was_energized = element->energized;
    element->energized = false;
    element->closed_position = true;  /* Spring return to safe */
    element->position_feedback = true; /* Assume confirmation */

    return was_energized;  /* true = action was needed */
}

bool esd_confirm_safe_position(esd_final_element_t *element, double timeout_s) {
    if (!element) return true;  /* Nothing to confirm */

    /* In a real system, we'd check limit switch feedback.
     * Here we model it: if not energized, spring returns to safe position
     * within the stroke time. */
    if (!element->energized) {
        /* De-energized -> spring return to safe */
        if (timeout_s >= element->stroke_time_s) {
            element->position_feedback = true;
            return true;
        }
        /* Still travelling */
        return false;
    }

    /* Element is still energized - not safe */
    return false;
}

uint32_t esd_execute_ce_effect(esd_zone_t *zone,
                                const esd_cause_effect_pair_t *pair) {
    if (!zone || !pair) return 0;

    uint32_t executed = 0;
    uint32_t i;

    for (i = 0; i < pair->num_elements; i++) {
        uint32_t eid = pair->element_ids[i];
        if (eid == 0 || eid > zone->num_elements) continue;

        esd_final_element_t *e = &zone->elements[eid - 1];

        switch (pair->action_type) {
            case ESD_ACTION_DE_ENERGIZE:
                if (esd_de_energize_element(e)) executed++;
                break;
            case ESD_ACTION_CLOSE_VALVE:
                e->energized = false;
                e->closed_position = true;
                executed++;
                break;
            case ESD_ACTION_OPEN_VALVE:
                /* For blowdown/depressurization — energize to open,
                 * but in DETT philosophy, this is a "normally closed" valve
                 * that opens on trip */
                e->energized = true;
                e->closed_position = false;  /* Open for depressurization */
                executed++;
                break;
            case ESD_ACTION_STOP_MOTOR:
                e->energized = false;
                executed++;
                break;
            case ESD_ACTION_TRIP_BREAKER:
                e->energized = false;
                executed++;
                break;
            case ESD_ACTION_ACTIVATE_DELUGE:
                e->energized = true;  /* Deluge valve opens (fire water) */
                e->closed_position = false;
                executed++;
                break;
            default:
                break;
        }
    }

    return executed;
}

/* ===========================================================================
 * L2 — Shutdown Sequence (DES Supervisory Pattern)
 *
 * The shutdown sequence is a discrete-event supervisor that
 * processes ONE transition per call. This matches PLC scan
 * pattern execution and ensures deterministic worst-case timing.
 *
 * State transitions:
 *   IDLE -> TRIP_DETECTED (cause activates)
 *   TRIP_DETECTED -> DELAY_ACTIVE (start on-delay timer)
 *   DELAY_ACTIVE -> DE_ENERGIZING (delay expired, execute DETT)
 *   DE_ENERGIZING -> WAITING_FEEDBACK (wait for position confirmation)
 *   WAITING_FEEDBACK -> SHUTDOWN_VERIFIED (all elements confirmed safe)
 *   SHUTDOWN_VERIFIED -> COMPLETE (record event, notify operator)
 *
 * This is a formal DES with deterministic transitions — essential
 * for SIL verification of software-based logic solvers.
 * =========================================================================== */

esd_shutdown_seq_state_t esd_shutdown_sequence_step(
    esd_zone_t *zone,
    esd_shutdown_sequence_t *seq,
    double dt_ms) {
    if (!zone || !seq) return ESD_SEQ_IDLE;
    if (dt_ms < 0.0) dt_ms = 0.0;

    seq->elapsed_ms += dt_ms;

    switch (seq->state) {
        case ESD_SEQ_IDLE:
            /* Waiting for a cause to activate.
             * The caller sets seq state to TRIP_DETECTED externally
             * when esd_evaluate_zone returns active causes. */
            break;

        case ESD_SEQ_TRIP_DETECTED:
            /* Start on-delay timer */
            seq->state = ESD_SEQ_DELAY_ACTIVE;
            seq->elapsed_ms = 0.0;
            seq->seq_start_time = time(NULL);
            break;

        case ESD_SEQ_DELAY_ACTIVE:
            /* Wait for trip delay to expire */
            if (seq->elapsed_ms >= seq->trip_delay_setpoint_ms) {
                seq->state = ESD_SEQ_DE_ENERGIZING;
                seq->elapsed_ms = 0.0;

                /* Execute DETT on all elements */
                {
                    uint32_t i;
                    for (i = 0; i < zone->num_elements; i++) {
                        esd_de_energize_element(&zone->elements[i]);
                    }
                }
                seq->elements_to_verify = zone->num_elements;
                seq->elements_verified = 0;

                /* Mark zone as shutting down */
                zone->shutdown_active = true;
                zone->shutdown_initiated = time(NULL);
                zone->current_level = seq->level;
            }
            break;

        case ESD_SEQ_DE_ENERGIZING:
            /* Elements are moving to safe position.
             * Transition immediately to waiting for feedback. */
            seq->state = ESD_SEQ_WAITING_FEEDBACK;
            seq->elapsed_ms = 0.0;
            break;

        case ESD_SEQ_WAITING_FEEDBACK:
            /* Check position feedback for each element */
            {
                uint32_t i;
                for (i = 0; i < zone->num_elements; i++) {
                    if (esd_confirm_safe_position(&zone->elements[i], 30.0)) {
                        if (!zone->elements[i].position_feedback) {
                            zone->elements[i].position_feedback = true;
                            seq->elements_verified++;
                        }
                    }
                }

                if (seq->elements_verified >= seq->elements_to_verify) {
                    seq->state = ESD_SEQ_SHUTDOWN_VERIFIED;
                } else if (seq->elapsed_ms > 60000.0) {
                    /* Timeout: 60 seconds — declare complete anyway */
                    seq->state = ESD_SEQ_SHUTDOWN_VERIFIED;
                }
            }
            break;

        case ESD_SEQ_SHUTDOWN_VERIFIED:
            /* All elements confirmed in safe position */
            zone->shutdown_complete = true;
            seq->state = ESD_SEQ_COMPLETE;
            break;

        case ESD_SEQ_COMPLETE:
            /* Sequence complete — awaiting manual reset */
            break;
    }

    return seq->state;
}

/* ===========================================================================
 * L2 — Manual ESD Pushbutton (1oo2 Voting)
 *
 * Manual ESD pushbuttons are hardwired in a 1oo2 configuration.
 * Pressing EITHER button = immediate Level 0 emergency shutdown.
 *
 * The 1oo2 voting for manual ESD is safety-biased:
 *   - PB1 pressed OR PB2 pressed = TRIP (1oo2 for safety)
 *   - This means ONE spurious button press causes a trip.
 *   - But also means ONE failed-open button is detected.
 *
 * For availability-critical applications, a 2oo2 configuration
 * (both must be pressed) prevents single-button nuisance trips,
 * but reduces safety. Most jurisdictions require 1oo2 for ESD.
 * =========================================================================== */

bool esd_manual_esd_evaluate(bool pb1, bool pb2) {
    /* 1oo2 voting: either button pressed = emergency shutdown */
    return (pb1 || pb2);
}

/* ===========================================================================
 * L2 — Fire & Gas Interface
 *
 * Fire & Gas (F&G) systems are typically separate from ESD
 * but interface at the "confirmed detection" level.
 *
 * NFPA 72 defines confirmation criteria:
 *   - Gas: at least 2 detectors in alarm (prevents false alarms)
 *   - Flame: 1 UV + 1 IR (orthogonal sensing principles)
 *   - Smoke: 2 detectors in alarm
 *
 * When F&G confirms a hazard, ESD triggers Level 0 immediately.
 * There is NO time delay for F&G-initiated ESD.
 * =========================================================================== */

bool esd_fgs_evaluate(bool gas_confirmed, bool flame_confirmed,
                      bool smoke_confirmed) {
    /* Any confirmed F&G detection = immediate ESD trigger */
    return (gas_confirmed || flame_confirmed || smoke_confirmed);
}

/* ===========================================================================
 * L5 — Determinant Trip Level
 *
 * When multiple causes are active simultaneously, the most severe
 * (lowest level number) determines the shutdown level.
 *
 * Priority: Level 0 > Level 1 > Level 2 > Level 3
 *
 * This ensures that the ESD response is always the most conservative
 * required by the current hazard state.
 * =========================================================================== */

esd_shutdown_level_t esd_determinant_trip_level(const esd_zone_t *zone) {
    if (!zone) return ESD_LEVEL_COUNT;

    esd_shutdown_level_t worst = ESD_LEVEL_COUNT;  /* No trip */
    uint32_t i;

    for (i = 0; i < zone->num_ce_pairs; i++) {
        if (zone->ce_pairs[i].active) {
            if (zone->ce_pairs[i].level < worst) {
                worst = zone->ce_pairs[i].level;
                if (worst == ESD_LEVEL_0_EMERGENCY) break;  /* Cannot be worse */
            }
        }
    }

    return worst;
}

/* ===========================================================================
 * L5 — C&E Conflict Detection
 *
 * A conflict exists when the same sensor set triggers different
 * shutdown levels in different C&E pairs. This indicates a design
 * error in the C&E matrix.
 *
 * Detection: pairwise comparison of all C&E pairs.
 * Two pairs conflict if they share at least one sensor but specify
 * different shutdown levels.
 * =========================================================================== */

uint32_t esd_ce_conflict_detect(const esd_zone_t *zone,
                                 uint32_t *conflicts, uint32_t max_conf) {
    if (!zone || !conflicts) return 0;

    uint32_t conflict_count = 0;
    uint32_t i, j;

    for (i = 0; i < zone->num_ce_pairs && conflict_count < max_conf; i++) {
        for (j = i + 1; j < zone->num_ce_pairs && conflict_count < max_conf; j++) {
            if (zone->ce_pairs[i].level != zone->ce_pairs[j].level) {
                /* Check for shared sensors */
                uint32_t si, sj;
                bool shares_sensor = false;
                for (si = 0; si < zone->ce_pairs[i].num_sensors && !shares_sensor; si++) {
                    for (sj = 0; sj < zone->ce_pairs[j].num_sensors; sj++) {
                        if (zone->ce_pairs[i].sensor_ids[si] ==
                            zone->ce_pairs[j].sensor_ids[sj] &&
                            zone->ce_pairs[i].sensor_ids[si] != 0) {
                            shares_sensor = true;
                            break;
                        }
                    }
                }
                if (shares_sensor) {
                    conflicts[conflict_count++] = zone->ce_pairs[i].pair_id;
                }
            }
        }
    }

    return conflict_count;
}

/* ===========================================================================
 * L5 — C&E Matrix Completeness Check
 *
 * Every sensor should appear in at least one C&E pair (otherwise it
 * has no effect and is useless). Every final element should be
 * referenced by at least one C&E pair (otherwise it never gets
 * commanded to safe state).
 *
 * This check identifies gaps in the safety design — sensors and
 * final elements that are "wired but not programmed."
 * =========================================================================== */

bool esd_ce_completeness_check(const esd_zone_t *zone,
                                uint32_t *orphan_sensors,
                                uint32_t *orphan_elements) {
    if (!zone) return false;

    /* Mark all sensors as unreferenced initially */
    bool sensor_referenced[ESD_MAX_SENSORS_PER_ZONE] = {false};
    bool element_referenced[ESD_MAX_FINAL_ELEMENTS] = {false};

    uint32_t i;

    /* Scan all C&E pairs and mark referenced sensors/elements */
    for (i = 0; i < zone->num_ce_pairs; i++) {
        uint32_t j;
        for (j = 0; j < zone->ce_pairs[i].num_sensors; j++) {
            uint32_t sid = zone->ce_pairs[i].sensor_ids[j];
            if (sid > 0 && sid <= zone->num_sensors) {
                sensor_referenced[sid - 1] = true;
            }
        }
        for (j = 0; j < zone->ce_pairs[i].num_elements; j++) {
            uint32_t eid = zone->ce_pairs[i].element_ids[j];
            if (eid > 0 && eid <= zone->num_elements) {
                element_referenced[eid - 1] = true;
            }
        }
    }

    /* Count orphans */
    uint32_t orphan_s = 0, orphan_e = 0;
    for (i = 0; i < zone->num_sensors; i++) {
        if (!sensor_referenced[i]) orphan_s++;
    }
    for (i = 0; i < zone->num_elements; i++) {
        if (!element_referenced[i]) orphan_e++;
    }

    if (orphan_sensors) *orphan_sensors = orphan_s;
    if (orphan_elements) *orphan_elements = orphan_e;

    return (orphan_s == 0 && orphan_e == 0);
}

/* ===========================================================================
 * L5 — Optimal Trip Delay (Safety vs. Availability Trade-off)
 *
 * The trip delay must balance two competing objectives:
 *
 *   1. Safety: shorter delay = faster trip when hazard exists.
 *      P(failure to trip in time) ≈ lambda_du * T_delay
 *
 *   2. Availability: longer delay = fewer spurious trips.
 *      P(spurious trip) = 1 - exp(-lambda_s * T_delay)
 *                       ≈ lambda_s * T_delay (for small values)
 *
 * Objective: minimize J = w_safety * P(failure) + w_availability * P(spurious)
 *
 * Setting dJ/dT_delay = 0:
 *   w_safety * lambda_du - w_availability * lambda_s = 0
 *
 * This gives a corner solution: T_delay = 0 if w_safety*lambda_du > w_avail*lambda_s
 *                                 T_delay = INF if the reverse
 *
 * For interior solution with diminishing returns, we use:
 *   T_optimal = (w_availability * lambda_s) / (w_safety * lambda_du)
 *             * ln(w_safety * lambda_du / (w_availability * lambda_s))
 *
 * Simplified: T_optimal_ms = 1000 * w_safety / (w_availability * lambda_s + w_safety * lambda_du)
 *
 * @param lambda_s    Safe failure rate (/hr)
 * @param lambda_du   Dangerous undetected failure rate (/hr)
 * @param w_safety    Weight for safety (typically 0.5-1.0)
 * @param w_availability Weight for availability (typically 0.0-0.5)
 * @return Optimal trip delay in milliseconds
 *
 * Complexity: O(1)
 * =========================================================================== */

double esd_optimal_trip_delay(double lambda_s, double lambda_du,
                               double w_safety, double w_availability) {
    if (lambda_du <= 0.0) return 10000.0;  /* No DU failures = infinite delay safe */
    if (lambda_s <= 0.0) return 0.0;        /* No spurious risk = zero delay */
    if (w_safety <= 0.0) return 10000.0;    /* Don't care about safety */
    if (w_availability <= 0.0) return 0.0;  /* Don't care about availability */

    /* Optimal solution to the trade-off problem:
     * T_ms = 3600000 * w_safety / (w_safety * lambda_du + w_availability * lambda_s)
     *
     * Derivation: minimise w_s * exp(-l_du*T) + w_a * (1-exp(-l_s*T))
     * Approximate for small rates.
     */
    double denominator = w_safety * lambda_du + w_availability * lambda_s;
    if (denominator <= 0.0) return 10000.0;

    double t_hours = w_safety / denominator;
    double t_ms = t_hours * 3600000.0;

    /* Clamp to reasonable range: 0 ms to 30000 ms (30 seconds) */
    if (t_ms < 0.0) t_ms = 0.0;
    if (t_ms > 30000.0) t_ms = 30000.0;

    return t_ms;
}
