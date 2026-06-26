/**
 * @file include/esd_safety.h
 * @brief ESD Safety Functions — Cause-Effect Matrix, Trip Logic, Shutdown Sequences
 *
 * Reference Standards:
 *   - IEC 61511-1:2016 Part 1 — SIS Requirements for Process Industry
 *   - ISA-84.00.01 — Functional Safety: SIS Applications
 *   - API RP 14C section 3 — Safety Analysis Functions
 *   - ISO 10418 — Offshore Production Installations
 *
 * Knowledge Coverage: L2 (Core Concepts), L3 (Structures), L5 (Algorithms)
 *
 * This module implements the core safety logic of an ESD system:
 *   1. Cause-effect matrix evaluation — the deterministic IF-THEN rules
 *   2. De-energize to trip (DETT) execution
 *   3. Shutdown sequence timing and verification
 *   4. Trip event recording and audit trail
 *
 * MIT 6.302 — Deterministic safety interlock logic
 * Stanford ENGR205 — Process hazard analysis to C&E matrix
 * CMU 24-677 — DES for safety shutdown sequencing
 * Purdue ECE 602 — Industrial safety system design patterns
 * RWTH Aachen — IEC 61131-3 safety PLC implementation
 */

#ifndef ESD_SAFETY_H
#define ESD_SAFETY_H

#include "esd_core.h"
#include "esd_voting.h"
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* ===========================================================================
 * L1 — Trip Event Record (IEC 61511-1 section 15 — Audit Trail)
 *
 * Every trip must be recorded for regulatory compliance.
 * Records support root cause analysis and SIL verification audits.
 * =========================================================================== */

typedef enum {
    ESD_TRIP_TRIGGER_SENSOR       = 0,
    ESD_TRIP_TRIGGER_MANUAL       = 1,
    ESD_TRIP_TRIGGER_FIRE_GAS     = 2,
    ESD_TRIP_TRIGGER_ESD_PB       = 3,
    ESD_TRIP_TRIGGER_POWER_LOSS   = 4,
    ESD_TRIP_TRIGGER_LOGIC_FAULT  = 5,
    ESD_TRIP_TRIGGER_COUNT        = 6
} esd_trip_trigger_t;

typedef struct {
    uint32_t           event_id;
    time_t             timestamp;
    uint32_t           zone_id;
    esd_shutdown_level_t level;
    esd_trip_trigger_t trigger_type;
    uint32_t           cause_pair_id;
    char               description[120];
    double             trip_delay_actual_ms;
    uint32_t           elements_tripped;
    double             total_response_time_ms;
} esd_trip_event_t;

#define ESD_TRIP_LOG_SIZE 256

/* ===========================================================================
 * L2 — Cause-Effect Matrix Evaluation
 *
 * The C&E matrix is the heart of ESD logic. For each cause-effect pair:
 *
 *   1. Evaluate the voting logic on the sensor group
 *   2. If cause is TRUE and was previously FALSE -> trip delay timer starts
 *   3. If cause stays TRUE for trip_delay_ms -> activate effect
 *   4. If cause goes FALSE before delay -> abort (nuisance trip prevention)
 *
 * The evaluation is deterministic and repeatable — essential for SIL systems.
 * =========================================================================== */

typedef struct {
    double accumulated_ms;    /**< Time cause has been active */
    bool   timer_running;     /**< Delay timer is counting */
} esd_trip_delay_state_t;

/**
 * Evaluate a single cause-effect pair.
 *
 * @param zone   Zone containing sensors and C&E pairs
 * @param pair   The cause-effect pair to evaluate
 * @param dt_ms  Time delta since last evaluation (ms)
 * @return true if this pair triggers (effect should execute)
 *
 * Complexity: O(s + e) where s=sensors in voting group, e=affected elements
 */
bool esd_evaluate_ce_pair(const esd_zone_t *zone,
                           esd_cause_effect_pair_t *pair,
                           double dt_ms);

/**
 * Execute the effect action on all specified final elements.
 *
 * @param zone   Zone containing final elements
 * @param pair   The triggered C&E pair
 * @return Number of elements successfully transitioned to safe state
 *
 * Complexity: O(e) where e=num_elements in the pair
 */
uint32_t esd_execute_ce_effect(esd_zone_t *zone,
                                const esd_cause_effect_pair_t *pair);

/**
 * De-energize a single final element (DETT principle).
 *
 * For valves: de-energize solenoid -> valve closes via spring return.
 * For motors: de-energize contactor -> motor stops.
 * For circuit breakers: trip coil activated.
 *
 * This is the fundamental safety action. Loss of power = safe state.
 *
 * @param element  Final element to de-energize
 * @return true if element was energized and is now de-energized
 *
 * Complexity: O(1)
 */
bool esd_de_energize_element(esd_final_element_t *element);

/**
 * Check that a final element has reached its safe position.
 *
 * Uses position feedback (limit switch) to confirm.
 *
 * @param element   Element to verify
 * @param timeout_s Maximum time to wait for confirmation
 * @return true if in safe position or timeout expired
 *
 * Complexity: O(1)
 */
bool esd_confirm_safe_position(esd_final_element_t *element, double timeout_s);

/* ===========================================================================
 * L2 — Shutdown Sequence Management
 *
 * A shutdown is not instantaneous — it follows a timed sequence:
 *   1. Trip signal detected -> start timer
 *   2. On-delay timer expires -> de-energize final elements
 *   3. Wait for position feedback (or timeout)
 *   4. Confirm all elements in safe state
 *   5. Record trip event
 *   6. Set zone state -> SHUTDOWN
 *   7. Wait for manual reset
 * =========================================================================== */

typedef enum {
    ESD_SEQ_IDLE            = 0,
    ESD_SEQ_TRIP_DETECTED   = 1,
    ESD_SEQ_DELAY_ACTIVE    = 2,
    ESD_SEQ_DE_ENERGIZING   = 3,
    ESD_SEQ_WAITING_FEEDBACK = 4,
    ESD_SEQ_SHUTDOWN_VERIFIED = 5,
    ESD_SEQ_COMPLETE        = 6
} esd_shutdown_seq_state_t;

typedef struct {
    esd_shutdown_seq_state_t state;
    esd_shutdown_level_t level;
    double elapsed_ms;
    double trip_delay_setpoint_ms;
    uint32_t elements_to_verify;
    uint32_t elements_verified;
    time_t  seq_start_time;
    uint32_t active_ce_pair_id;
} esd_shutdown_sequence_t;

/**
 * Step the shutdown sequence for one zone by one time increment.
 * Designed for per-cycle execution in PLC scan pattern.
 *
 * @param zone   Zone to process
 * @param seq    Sequence state machine (mutable)
 * @param dt_ms  Time delta since last call (ms)
 * @return Current sequence state after this step
 *
 * Complexity: O(e) where e = elements in zone
 */
esd_shutdown_seq_state_t esd_shutdown_sequence_step(
    esd_zone_t *zone,
    esd_shutdown_sequence_t *seq,
    double dt_ms);

/* ===========================================================================
 * L2 — Manual ESD Pushbutton Logic (1oo2)
 *
 * Manual ESD buttons are hardwired in a 1oo2 configuration:
 * either button pressed = immediate emergency shutdown.
 *
 * No software voting delay — this is a hardwired safety function.
 * Software only monitors the state for recording purposes.
 * =========================================================================== */

/**
 * Evaluate manual ESD pushbutton state.
 * Returns true if emergency shutdown is required.
 *
 * @param pb1  Physical pushbutton 1 state (true = pressed)
 * @param pb2  Physical pushbutton 2 state (true = pressed)
 * @return true if ESD required (1oo2 voting)
 *
 * Complexity: O(1)
 */
bool esd_manual_esd_evaluate(bool pb1, bool pb2);

/* ===========================================================================
 * L2 — Fire & Gas Interface
 *
 * ESD systems integrate with Fire & Gas (FGS) systems.
 * FGS confirmed detection = immediate Level 0 ESD trigger.
 *
 * Confirmation criteria per NFPA 72:
 *   - Gas: 2 detectors above alarm setpoint (voting)
 *   - Flame: 1 UV + 1 IR detector (orthogonal technology)
 *   - Smoke: 2 detectors in alarm
 * =========================================================================== */

/**
 * Evaluate fire & gas system status for ESD trigger.
 *
 * @param gas_confirmed    Gas detection confirmed (FGS output)
 * @param flame_confirmed  Flame detection confirmed (FGS output)
 * @param smoke_confirmed  Smoke detection confirmed (FGS output)
 * @return true if ESD required due to fire/gas event
 *
 * Complexity: O(1)
 */
bool esd_fgs_evaluate(bool gas_confirmed, bool flame_confirmed,
                      bool smoke_confirmed);

/* ===========================================================================
 * L5 — Cause-Effect Matrix Analysis Algorithms
 * =========================================================================== */

/**
 * Compute the determinant trip level for a zone.
 *
 * The highest-priority active cause determines the shutdown level:
 *   L0 > L1 > L2 > L3
 *
 * @param zone  Zone with active C&E pairs
 * @return Highest active shutdown level, or ESD_LEVEL_COUNT if no trips
 *
 * Complexity: O(n) where n = number of C&E pairs
 */
esd_shutdown_level_t esd_determinant_trip_level(const esd_zone_t *zone);

/**
 * Check for conflicting C&E rules (same cause -> different levels).
 * Returns number of conflicts found.
 *
 * @param zone      Zone to analyse
 * @param conflicts Output array of conflicting pair IDs
 * @param max_conf  Size of conflicts array
 * @return Number of conflicts found (0 = clean)
 *
 * Complexity: O(n^2) pairwise comparison
 */
uint32_t esd_ce_conflict_detect(const esd_zone_t *zone,
                                 uint32_t *conflicts, uint32_t max_conf);

/**
 * Validate C&E matrix completeness.
 * Checks that every sensor and every final element is referenced
 * in at least one cause-effect pair.
 *
 * @param zone          Zone to validate
 * @param orphan_sensors Output: count of unreferenced sensors
 * @param orphan_elements Output: count of unreferenced elements
 * @return true if matrix is complete (all referenced)
 *
 * Complexity: O(s * c + e * c) where s=sensors, e=elements, c=CE pairs
 */
bool esd_ce_completeness_check(const esd_zone_t *zone,
                                uint32_t *orphan_sensors,
                                uint32_t *orphan_elements);

/**
 * Compute optimal trip delay to balance safety vs. spurious trips.
 *
 * Uses the exponential decay model:
 *   P(spurious in delay) = 1 - exp(-lambda_s * T_delay)
 *   P(failure to trip) = lambda_du * T_delay (linear approximation)
 *
 * Optimal delay minimises: w1*P(spurious) + w2*P(failure_to_trip)
 *
 * @param lambda_s    Safe failure rate (/hr)
 * @param lambda_du   Dangerous undetected failure rate (/hr)
 * @param w_safety    Weight for safety (higher = shorter delay)
 * @param w_availability Weight for availability (higher = longer delay)
 * @return Optimal trip delay in milliseconds
 *
 * Complexity: O(1) — closed-form derivative solution
 */
double esd_optimal_trip_delay(double lambda_s, double lambda_du,
                               double w_safety, double w_availability);

#endif /* ESD_SAFETY_H */
