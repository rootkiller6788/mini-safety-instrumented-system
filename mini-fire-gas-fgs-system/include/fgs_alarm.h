/*
 * fgs_alarm.h ? FGS Alarm Management, Escalation, and Rationalization
 * Reference: NFPA 72:2022 Chapter 10 (Fundamentals), Chapter 23 (Protected Premises)
 *            ISA 18.2:2016 Management of Alarm Systems for the Process Industries
 *            EEMUA 191 Alarm Systems ? A Guide to Design, Management and Procurement
 *
 * FGS alarm management is critical because:
 *   1. Missed alarms = catastrophic safety failure (unacceptable)
 *   2. Nuisance alarms = spurious shutdowns ($1M+/day in petrochemical)
 *   3. Alarm floods overwhelm operators during emergencies
 *
 * Alarm hierarchy:
 *   Level 1 ? Pre-alarm / Warning (operator awareness, no automatic action)
 *   Level 2 ? Alarm (operator must respond within T minutes)
 *   Level 3 ? Action / Executive Action (automatic safety action triggered)
 *   Level 4 ? Critical / ESD (confirmed fire/gas, facility-wide shutdown)
 */

#ifndef FGS_ALARM_H
#define FGS_ALARM_H

#include "fgs_detector.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Alarm Priority Levels ???????????????????????????????????????????????? */
typedef enum {
    FGS_ALARM_LOG_ONLY     = 0,  /* Recorded but not displayed */
    FGS_ALARM_LOW          = 1,  /* Informational */
    FGS_ALARM_MEDIUM       = 2,  /* Operator action required */
    FGS_ALARM_HIGH         = 3,  /* Immediate operator action */
    FGS_ALARM_CRITICAL     = 4   /* Automatic safety action (ESD level) */
} fgs_alarm_priority_t;

/* ?? Alarm State Machine States ???????????????????????????????????????????? */
typedef enum {
    ALARM_STATE_NORMAL      = 0,
    ALARM_STATE_UNACK       = 1,  /* Alarm raised, not acknowledged */
    ALARM_STATE_ACKED       = 2,  /* Acknowledged, condition persists */
    ALARM_STATE_RETURNING   = 3,  /* Condition cleared, waiting for reset */
    ALARM_STATE_SHELVED     = 4,  /* Temporarily suppressed */
    ALARM_STATE_OUT_OF_SERVICE = 5,
    ALARM_STATE_SUPPRESSED  = 6   /* Design-suppressed (e.g., startup) */
} fgs_alarm_state_t;

/* ?? Alarm Definition ????????????????????????????????????????????????????? */
typedef struct {
    int           alarm_id;
    char          tag[32];
    char          description[128];
    fgs_alarm_priority_t priority;
    double        setpoint;              /* Trigger threshold */
    double        deadband;              /* Hysteresis to prevent chatter */
    double        on_delay;              /* Time condition must persist [s] */
    double        off_delay;             /* Time after condition clears [s] */
    int           requires_ack;          /* 1 = must be acknowledged */
    double        max_ack_time;          /* Allowed time before escalation [s] */
    int           latch_until_reset;     /* 1 = latched even if condition clears */
    int           associated_suppression; /* Index of linked suppression action */
    int           zone_id;               /* Source zone */
    int           detector_id;           /* Source detector (-1 for derived alarms) */
} fgs_alarm_def_t;

/* ?? Active Alarm Instance ????????????????????????????????????????????????? */
typedef struct {
    int           instance_id;
    int           alarm_def_id;          /* Reference to alarm definition */
    fgs_alarm_state_t state;
    double        activation_time;       /* Absolute time alarm was raised */
    double        ack_time;              /* Time alarm was acknowledged */
    double        cleared_time;          /* Time condition cleared */
    double        trigger_value;         /* Value that caused activation */
    int           escalated;             /* 1 if escalated to higher level */
    double        escalation_time;
} fgs_alarm_instance_t;

/* ?? Alarm Management Statistics ??????????????????????????????????????????? */
typedef struct {
    int           n_alarms_total;
    int           n_alarms_active;
    int           n_alarms_unack;
    int           n_alarms_critical;
    int           n_nuisance_alarms;     /* Alarms that self-cleared < 60s */
    int           n_stale_alarms;        /* Active > 24h */
    double        alarm_rate_per_hour;   /* Current alarm rate */
    double        peak_alarm_rate;       /* Peak alarm rate observed */
    double        avg_ack_time;          /* Mean time to acknowledge [s] */
    int           flooding_detected;     /* >10 alarms / 10 min per ISA 18.2 */
} fgs_alarm_stats_t;

/* ??? Alarm API ???????????????????????????????????????????????????????????? */

/**
 * alarm_def_init ? Initialize an alarm definition with defaults.
 * Complexity: O(1).
 *
 * @param alarm     Alarm definition (caller-allocated)
 * @param id        Unique alarm ID
 * @param tag       Alarm tag name (e.g., "PAH-101")
 * @param priority  Alarm priority level
 * @param setpoint  Trigger setpoint in engineering units
 */
void alarm_def_init(fgs_alarm_def_t *alarm, int id, const char *tag,
                     fgs_alarm_priority_t priority, double setpoint);

/**
 * alarm_instance_activate ? Create and activate an alarm instance.
 * Complexity: O(1).
 *
 * @param inst        Alarm instance output (caller-allocated)
 * @param alarm_def   Alarm definition to instantiate
 * @param trigger_val Value that triggered the alarm
 * @param current_time Current simulation time [s]
 */
void alarm_instance_activate(fgs_alarm_instance_t *inst,
                               const fgs_alarm_def_t *alarm_def,
                               double trigger_val, double current_time);

/**
 * alarm_acknowledge ? Operator acknowledges an active alarm.
 * Transitions state from UNACK to ACKED.
 * Complexity: O(1).
 *
 * @param inst          Alarm instance
 * @param current_time  Time of acknowledgment [s]
 * @return              1 if ack was needed and applied, 0 otherwise
 */
int alarm_acknowledge(fgs_alarm_instance_t *inst, double current_time);

/**
 * alarm_clear ? Clear an alarm condition.
 * Transitions based on alarm definition (latched or returning).
 * Complexity: O(1).
 *
 * @param inst          Alarm instance
 * @param current_time  Time condition cleared [s]
 * @return              1 if alarm was active and is now cleared/reset
 */
int alarm_clear(fgs_alarm_instance_t *inst, double current_time);

/**
 * alarm_reset ? Manual reset after condition has cleared (for latched alarms).
 * Complexity: O(1).
 *
 * @param inst  Alarm instance
 * @return      1 if reset was valid, 0 if alarm still active
 */
int alarm_reset(fgs_alarm_instance_t *inst);

/**
 * alarm_check_escalation ? Check if alarm has exceeded its max allowed
 * unacknowledged time and should be escalated.
 *
 * Per EEMUA 191: if alarm remains unacknowledged beyond its defined
 * max_ack_time, it should escalate to the next priority level and/or
 * trigger automatic action.
 * Complexity: O(1).
 *
 * @param inst          Alarm instance
 * @param alarm_def     Alarm definition
 * @param current_time  Current time [s]
 * @return              New priority level (0 if no escalation needed)
 */
fgs_alarm_priority_t alarm_check_escalation(const fgs_alarm_instance_t *inst,
                                              const fgs_alarm_def_t *alarm_def,
                                              double current_time);

/**
 * alarm_is_flooding ? Detect alarm flood per ISA 18.2 criteria.
 * ISA 18.2 defines alarm flood as >10 alarms per 10 minutes per operator.
 * Complexity: O(N) where N = active alarms.
 *
 * @param stats     Alarm statistics (updated externally)
 * @return          1 if flooding condition detected
 */
int alarm_is_flooding(const fgs_alarm_stats_t *stats);

/**
 * alarm_shelve ? Temporarily suppress an alarm (e.g., during maintenance).
 * Complexity: O(1).
 *
 * @param inst              Alarm instance
 * @param shelve_duration   How long to shelve [s]
 * @param current_time      Current time
 */
void alarm_shelve(fgs_alarm_instance_t *inst, double shelve_duration,
                   double current_time);

/**
 * alarm_unshelve ? Restore a shelved alarm to active monitoring.
 * Complexity: O(1).
 *
 * @param inst  Alarm instance
 */
void alarm_unshelve(fgs_alarm_instance_t *inst);

/**
 * alarm_state_machine ? Full alarm state machine transition logic.
 * Implements the complete state diagram from ISA 18.2 / EEMUA 191
 * with all transitions: NORMAL?UNACK?ACKED?RETURNING?NORMAL,
 * plus shelving and OOS states.
 * Complexity: O(1).
 *
 * @param inst          Current alarm instance state
 * @param alarm_def     Alarm definition (for latching config)
 * @param event         0=condition_normal, 1=condition_active, 2=ack,
 *                      3=shelve, 4=unshelve, 5=reset
 * @param current_time  Current time for timestamping
 * @return              New alarm state
 */
fgs_alarm_state_t alarm_state_machine(fgs_alarm_instance_t *inst,
                                        const fgs_alarm_def_t *alarm_def,
                                        int event, double current_time);

/**
 * alarm_rationalize ? Rationalization check: is this alarm necessary?
 * Per ISA 18.2, alarms should meet all criteria:
 *   (1) Indicates an abnormal situation
 *   (2) Requires operator action
 *   (3) Has a defined consequence of inaction
 *   (4) Is unique (no other alarm covers the same condition)
 * Complexity: O(1).
 *
 * @param alarm_def   Alarm to rationalize
 * @param consequence_description  Text description of consequence
 * @param action_description       Text description of required action
 * @return              1 if alarm passes rationalization, 0 if should be
 *                      downgraded to alert or removed
 */
int alarm_rationalize(const fgs_alarm_def_t *alarm_def,
                       const char *consequence_description,
                       const char *action_description);

#ifdef __cplusplus
}
#endif

#endif /* FGS_ALARM_H */
