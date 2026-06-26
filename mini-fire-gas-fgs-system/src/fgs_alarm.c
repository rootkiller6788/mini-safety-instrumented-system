/*
 * fgs_alarm.c ? FGS Alarm Management Implementation
 * Reference: ISA 18.2:2016, EEMUA 191, NFPA 72:2022
 *
 * Implements alarm lifecycle: definition, activation, acknowledgment,
 * clearing, resetting, shelving, escalation, and flood detection.
 * Each function implements an independent knowledge point from
 * industrial alarm management engineering.
 */
#include "fgs_alarm.h"
#include <string.h>
#include <stdio.h>

/* ?? Alarm Definition ??????????????????????????????????????????????????????? */

void alarm_def_init(fgs_alarm_def_t *alarm, int id, const char *tag,
                     fgs_alarm_priority_t priority, double setpoint)
{
    if (!alarm || !tag) return;
    memset(alarm, 0, sizeof(fgs_alarm_def_t));
    alarm->alarm_id = id;
    strncpy(alarm->tag, tag, sizeof(alarm->tag) - 1);
    alarm->priority = priority;
    alarm->setpoint = setpoint;
    alarm->deadband = setpoint * 0.05;  /* 5% deadband default */
    alarm->on_delay = 0.0;   /* No delay by default */
    alarm->off_delay = 0.0;
    alarm->requires_ack = 1;
    alarm->max_ack_time = 300.0; /* 5 minutes default */
    alarm->latch_until_reset = 0;
    alarm->associated_suppression = -1;
    alarm->detector_id = -1;
    alarm->zone_id = -1;
}

/* ?? Alarm Instance Lifecycle ???????????????????????????????????????????????? */

void alarm_instance_activate(fgs_alarm_instance_t *inst,
                               const fgs_alarm_def_t *alarm_def,
                               double trigger_val, double current_time)
{
    if (!inst || !alarm_def) return;
    /* We don't use full memset to preserve instance_id if reused */
    inst->instance_id = alarm_def->alarm_id;
    inst->alarm_def_id = alarm_def->alarm_id;
    inst->state = ALARM_STATE_UNACK;
    inst->activation_time = current_time;
    inst->ack_time = 0.0;
    inst->cleared_time = 0.0;
    inst->trigger_value = trigger_val;
    inst->escalated = 0;
    inst->escalation_time = 0.0;
}

int alarm_acknowledge(fgs_alarm_instance_t *inst, double current_time)
{
    if (!inst) return 0;
    if (inst->state != ALARM_STATE_UNACK) return 0;
    inst->state = ALARM_STATE_ACKED;
    inst->ack_time = current_time;
    return 1;
}

int alarm_clear(fgs_alarm_instance_t *inst, double current_time)
{
    if (!inst) return 0;
    if (inst->state == ALARM_STATE_NORMAL ||
        inst->state == ALARM_STATE_RETURNING) return 0;

    inst->cleared_time = current_time;

    /* Transition based on current state */
    if (inst->state == ALARM_STATE_UNACK) {
        /* Condition cleared before acknowledged ? unusual but possible */
        inst->state = ALARM_STATE_RETURNING;
    } else if (inst->state == ALARM_STATE_ACKED) {
        inst->state = ALARM_STATE_RETURNING;
    }
    return 1;
}

int alarm_reset(fgs_alarm_instance_t *inst)
{
    if (!inst) return 0;
    if (inst->state == ALARM_STATE_RETURNING) {
        inst->state = ALARM_STATE_NORMAL;
        return 1;
    }
    return 0; /* Cannot reset unless in returning state */
}

/* ?? Escalation ?????????????????????????????????????????????????????????????? */

fgs_alarm_priority_t alarm_check_escalation(const fgs_alarm_instance_t *inst,
                                              const fgs_alarm_def_t *alarm_def,
                                              double current_time)
{
    if (!inst || !alarm_def) return 0;

    /* Only escalate if unacknowledged and exceeded max time */
    if (inst->state != ALARM_STATE_UNACK) return 0;

    double unack_duration = current_time - inst->activation_time;
    if (unack_duration <= alarm_def->max_ack_time) return 0;

    /* Escalate one level */
    if (alarm_def->priority >= FGS_ALARM_CRITICAL) {
        return FGS_ALARM_CRITICAL; /* Already at max */
    }
    return (fgs_alarm_priority_t)(alarm_def->priority + 1);
}

/* ?? Flood Detection (ISA 18.2) ????????????????????????????????????????????? */

int alarm_is_flooding(const fgs_alarm_stats_t *stats)
{
    if (!stats) return 0;
    /* ISA 18.2: >10 alarms per 10 minutes (600s) = flooding */
    double rate_per_10min = stats->alarm_rate_per_hour * 10.0 / 60.0;
    if (rate_per_10min > 10.0) return 1;

    /* Also check: >10 alarms per 10 minutes per operator is the standard,
     * but we don't have operator count, so use rate > 60/hr */
    if (stats->alarm_rate_per_hour > 60.0) return 1;

    return 0;
}

/* ?? Shelving ???????????????????????????????????????????????????????????????? */

void alarm_shelve(fgs_alarm_instance_t *inst, double shelve_duration,
                   double current_time)
{
    if (!inst) return;
    if (inst->state == ALARM_STATE_NORMAL || inst->state == ALARM_STATE_ACKED) {
        inst->state = ALARM_STATE_SHELVED;
        /* shelve_duration stored in cleared_time as end-of-shelve timestamp */
        inst->cleared_time = current_time + shelve_duration;
    }
}

void alarm_unshelve(fgs_alarm_instance_t *inst)
{
    if (!inst) return;
    if (inst->state == ALARM_STATE_SHELVED) {
        inst->state = ALARM_STATE_NORMAL;
        inst->cleared_time = 0.0;
    }
}

/* ?? Complete State Machine ????????????????????????????????????????????????? */

fgs_alarm_state_t alarm_state_machine(fgs_alarm_instance_t *inst,
                                        const fgs_alarm_def_t *alarm_def,
                                        int event, double current_time)
{
    if (!inst || !alarm_def) return ALARM_STATE_NORMAL;

    /* event values:
     *   0 = condition normal (below setpoint)
     *   1 = condition active (above setpoint)
     *   2 = operator acknowledgment
     *   3 = shelve command
     *   4 = unshelve command
     *   5 = manual reset
     */

    switch (event) {
    case 1: /* Condition active */
        if (inst->state == ALARM_STATE_NORMAL ||
            inst->state == ALARM_STATE_RETURNING) {
            inst->state = ALARM_STATE_UNACK;
            inst->activation_time = current_time;
            inst->trigger_value = alarm_def->setpoint;
        }
        if (inst->state == ALARM_STATE_SHELVED) {
            /* Shelved alarm reactivates if condition persists past shelve end */
            if (current_time >= inst->cleared_time) {
                inst->state = ALARM_STATE_UNACK;
            }
        }
        break;

    case 0: /* Condition normal */
        if (inst->state == ALARM_STATE_UNACK) {
            /* Latched or unlatched? */
            if (alarm_def->latch_until_reset) {
                /* Stay in alarm but can transition */
            } else {
                inst->state = ALARM_STATE_NORMAL;
            }
        } else if (inst->state == ALARM_STATE_ACKED) {
            if (alarm_def->latch_until_reset) {
                inst->state = ALARM_STATE_RETURNING;
            } else {
                inst->state = ALARM_STATE_NORMAL;
            }
        }
        if (inst->state == ALARM_STATE_SHELVED && current_time >= inst->cleared_time) {
            inst->state = ALARM_STATE_NORMAL;
        }
        break;

    case 2: /* Ack */
        if (inst->state == ALARM_STATE_UNACK) {
            inst->state = ALARM_STATE_ACKED;
            inst->ack_time = current_time;
        }
        break;

    case 3: /* Shelve */
        if (inst->state == ALARM_STATE_NORMAL || inst->state == ALARM_STATE_ACKED) {
            inst->state = ALARM_STATE_SHELVED;
        }
        break;

    case 4: /* Unshelve */
        if (inst->state == ALARM_STATE_SHELVED) {
            inst->state = ALARM_STATE_NORMAL;
        }
        break;

    case 5: /* Reset */
        if (inst->state == ALARM_STATE_RETURNING) {
            inst->state = ALARM_STATE_NORMAL;
        }
        break;

    default:
        break;
    }

    return inst->state;
}

/* ?? Alarm Rationalization (ISA 18.2 criteria) ?????????????????????????????? */

int alarm_rationalize(const fgs_alarm_def_t *alarm_def,
                       const char *consequence_description,
                       const char *action_description)
{
    if (!alarm_def) return 0;

    /* ISA 18.2 rationalization criteria:
     * (1) Indicates an abnormal situation
     * (2) Requires operator action
     * (3) Has a defined consequence of inaction
     * (4) Is unique (not redundant)
     */

    /* Check (1): Alarm has a non-trivial description */
    if (!alarm_def->description[0]) return 0;

    /* Check (2): Acknowledgement is configured (implies action needed) */
    if (!alarm_def->requires_ack) return 0;

    /* Check (3): Consequence must be described (caller passes this) */
    if (!consequence_description || !consequence_description[0]) return 0;

    /* Check (4): Action must be described */
    if (!action_description || !action_description[0]) return 0;

    /* Check (5): Priority must be appropriate for the setpoint */
    if (alarm_def->priority < FGS_ALARM_LOW) return 0;

    return 1;
}
