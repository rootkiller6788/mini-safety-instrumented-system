/*
 * fgs_cause_effect.c ? Cause & Effect Matrix Implementation
 * Reference: ISA TR 84.00.07:2018, NFPA 72:2022
 *
 * Implements the C&E matrix engine: gate logic evaluation,
 * cause activation checking, matrix validation, and export.
 * Each function teaches an independent knowledge point:
 *   - Deterministic safety logic (OR, AND, NOT, XOR, VOTE)
 *   - Timer logic (TON/TOF) for delay and persistence
 *   - Matrix topological evaluation
 *   - C&E validation for completeness
 */
#include "fgs_cause_effect.h"
#include <string.h>
#include <stdio.h>

/* ?? Matrix Initialization ?????????????????????????????????????????????????? */

void ce_matrix_init(fgs_cause_effect_matrix_t *matrix, const char *name)
{
    if (!matrix) return;
    memset(matrix, 0, sizeof(fgs_cause_effect_matrix_t));
    if (name) {
        strncpy(matrix->name, name, sizeof(matrix->name) - 1);
    }
    matrix->cycle_time = 0.1;
    matrix->scan_time = 0.5;
}

/* ?? Add Elements ???????????????????????????????????????????????????????????? */

int ce_add_cause(fgs_cause_effect_matrix_t *matrix, int zone_id,
                  int det_type_mask, int min_level)
{
    if (!matrix || matrix->n_causes >= 64) return -1;
    int id = matrix->n_causes;
    fgs_ce_cause_t *c = &matrix->causes[id];
    memset(c, 0, sizeof(fgs_ce_cause_t));
    c->cause_id = id;
    c->zone_id = zone_id;
    c->detector_type_mask = det_type_mask;
    c->min_alarm_level = min_level;
    c->time_delay_arm = 0.0;
    c->time_delay_disarm = 0.0;
    matrix->n_causes++;
    return id;
}

int ce_add_effect(fgs_cause_effect_matrix_t *matrix,
                   fgs_effect_type_t type, const char *desc)
{
    if (!matrix || matrix->n_effects >= 32) return -1;
    int id = matrix->n_effects;
    fgs_ce_effect_t *e = &matrix->effects[id];
    memset(e, 0, sizeof(fgs_ce_effect_t));
    e->effect_id = id;
    e->type = type;
    e->suppression_sys_id = -1;
    e->priority = 0;
    e->requires_manual_confirm = 0;
    if (desc) {
        strncpy(e->description, desc, sizeof(e->description) - 1);
    }
    matrix->n_effects++;
    return id;
}

int ce_add_gate(fgs_cause_effect_matrix_t *matrix,
                 fgs_ce_gate_type_t gate_type, int m_req,
                 double t1, double t2)
{
    if (!matrix || matrix->n_gates >= 64) return -1;
    int id = matrix->n_gates;
    fgs_ce_gate_t *g = &matrix->gates[id];
    memset(g, 0, sizeof(fgs_ce_gate_t));
    g->gate_id = id;
    g->type = gate_type;
    g->m_required = m_req > 0 ? m_req : 1;
    g->time_param_1 = t1;
    g->time_param_2 = t2;
    matrix->n_gates++;
    return id;
}

int ce_add_row(fgs_cause_effect_matrix_t *matrix, int gate_id, int effect_id)
{
    if (!matrix || matrix->n_rows >= 32) return -1;
    if (gate_id < 0 || gate_id >= matrix->n_gates) return -1;
    if (effect_id < 0 || effect_id >= matrix->n_effects) return -1;
    int id = matrix->n_rows;
    fgs_ce_row_t *r = &matrix->rows[id];
    memset(r, 0, sizeof(fgs_ce_row_t));
    r->row_id = id;
    r->effect = matrix->effects[effect_id];
    r->gate = matrix->gates[gate_id];
    r->execute_on_rise = 1;
    r->execute_on_fall = 0;
    matrix->n_rows++;
    return id;
}

/* ?? Connections ???????????????????????????????????????????????????????????? */

int ce_connect_cause_to_gate(fgs_cause_effect_matrix_t *matrix,
                               int cause_id, int gate_id)
{
    if (!matrix) return 0;
    if (cause_id < 0 || cause_id >= matrix->n_causes) return 0;
    if (gate_id < 0 || gate_id >= matrix->n_gates) return 0;
    fgs_ce_gate_t *g = &matrix->gates[gate_id];
    if (g->n_input_causes >= 16) return 0;
    g->input_cause_ids[g->n_input_causes++] = cause_id;
    return 1;
}

int ce_connect_gate_to_gate(fgs_cause_effect_matrix_t *matrix,
                              int src_gate, int dst_gate)
{
    if (!matrix) return 0;
    if (src_gate < 0 || src_gate >= matrix->n_gates) return 0;
    if (dst_gate < 0 || dst_gate >= matrix->n_gates) return 0;
    fgs_ce_gate_t *g = &matrix->gates[dst_gate];
    if (g->n_input_gates >= 8) return 0;
    g->input_gate_ids[g->n_input_gates++] = src_gate;
    return 1;
}

/* ?? Cause Evaluation ??????????????????????????????????????????????????????? */

int ce_cause_is_active(const fgs_cause_effect_matrix_t *matrix,
                        int cause_id,
                        const fgs_detector_t *detectors, int n_det,
                        double time)
{
    if (!matrix || !detectors) return 0;
    if (cause_id < 0 || cause_id >= matrix->n_causes) return 0;
    (void)time;

    const fgs_ce_cause_t *cause = &matrix->causes[cause_id];

    /* Check all detectors: must be in alarm, in correct zone, correct type */
    for (int i = 0; i < n_det; i++) {
        const fgs_detector_t *det = &detectors[i];

        /* Check zone */
        if (cause->zone_id >= 0 && det->zone_id != cause->zone_id) continue;

        /* Check detector type matches mask */
        int type_bit = 1 << ((int)det->type & 0x1F);
        if (cause->detector_type_mask != 0 &&
            !(cause->detector_type_mask & type_bit)) continue;

        /* Check alarm state */
        if (det->state != DET_STATE_ALARM) continue;

        /* Check alarm level */
        /* (min_alarm_level mapped: 0=pre-alarm, 1=alarm) */
        int det_level = (det->state == DET_STATE_ALARM) ? 1 : 0;
        if (det_level < cause->min_alarm_level) continue;

        /* This detector satisfies the cause */
        if (cause->invert) return 0;
        return 1;
    }

    /* Handle normally-closed (inverted) contacts */
    return cause->invert ? 1 : 0;
}

/* ?? Gate Evaluation ???????????????????????????????????????????????????????? */

static int ce_evaluate_gate(fgs_cause_effect_matrix_t *matrix,
                             int gate_id,
                             const fgs_detector_t *detectors, int n_det,
                             double time);

static int ce_gate_output(fgs_cause_effect_matrix_t *matrix,
                            int gate_id,
                            const fgs_detector_t *detectors, int n_det,
                            double time)
{
    return ce_evaluate_gate(matrix, gate_id, detectors, n_det, time);
}

static int ce_evaluate_gate(fgs_cause_effect_matrix_t *matrix,
                             int gate_id,
                             const fgs_detector_t *detectors, int n_det,
                             double time)
{
    if (gate_id < 0 || gate_id >= matrix->n_gates) return 0;
    fgs_ce_gate_t *g = &matrix->gates[gate_id];

    /* Evaluate input causes */
    int cause_values[16] = {0};
    int active_causes = 0;
    for (int i = 0; i < g->n_input_causes; i++) {
        cause_values[i] = ce_cause_is_active(matrix, g->input_cause_ids[i],
                                               detectors, n_det, time);
        if (cause_values[i]) active_causes++;
    }

    /* Evaluate input gates recursively */
    int gate_values[8] = {0};
    int active_gates = 0;
    for (int i = 0; i < g->n_input_gates; i++) {
        gate_values[i] = ce_gate_output(matrix, g->input_gate_ids[i],
                                          detectors, n_det, time);
        if (gate_values[i]) active_gates++;
    }

    int result = 0;

    switch (g->type) {
    case CE_GATE_OR:
        result = (active_causes + active_gates) > 0 ? 1 : 0;
        break;

    case CE_GATE_AND:
        {
            int total_inputs = g->n_input_causes + g->n_input_gates;
            if (total_inputs == 0) break;
            result = ((active_causes + active_gates) == total_inputs) ? 1 : 0;
        }
        break;

    case CE_GATE_NOT:
        result = (active_causes + active_gates) == 0 ? 1 : 0;
        break;

    case CE_GATE_XOR:
        result = (active_causes + active_gates) == 1 ? 1 : 0;
        break;

    case CE_GATE_VOTE_MooN:
        result = ((active_causes + active_gates) >= g->m_required) ? 1 : 0;
        break;

    case CE_GATE_TIMER_TON:
        /* ON delay: output goes true after input has been true for T1 seconds */
        if (active_causes + active_gates > 0) {
            if (g->last_state_change_time == 0.0) {
                g->last_state_change_time = time;
            }
            if (time - g->last_state_change_time >= g->time_param_1) {
                result = 1;
            }
        } else {
            g->last_state_change_time = 0.0;
        }
        break;

    case CE_GATE_TIMER_TOF:
        /* OFF delay: output stays true for T1 seconds after input goes false */
        if (active_causes + active_gates > 0) {
            result = 1;
            g->last_state_change_time = time;
        } else if (g->last_state_change_time > 0.0 &&
                   time - g->last_state_change_time < g->time_param_1) {
            result = 1;
        }
        break;

    case CE_GATE_TIME_WINDOW:
        result = (active_causes + active_gates) > 0 ? 1 : 0;
        break;

    case CE_GATE_PRIORITY:
        /* Highest priority input dominates */
        {
            int best_prio = -1;
            for (int i = 0; i < g->n_input_causes; i++) {
                if (cause_values[i]) {
                    /* Use effect priority as cause priority proxy */
                    if (g->input_cause_ids[i] > best_prio) {
                        best_prio = g->input_cause_ids[i];
                        result = 1;
                    }
                }
            }
        }
        break;

    default:
        break;
    }

    return result;
}

/* ?? Full C&E Evaluation ???????????????????????????????????????????????????? */

int ce_evaluate(fgs_cause_effect_matrix_t *matrix,
                 const fgs_detector_t *detectors, int n_detectors,
                 double current_time,
                 int *triggered_effects, int max_effects)
{
    if (!matrix || !detectors || !triggered_effects) return 0;

    int n_triggered = 0;

    /* Evaluate each row */
    for (int r = 0; r < matrix->n_rows; r++) {
        fgs_ce_row_t *row = &matrix->rows[r];

        /* Evaluate the gate */
        int gate_result = ce_evaluate_gate(matrix, row->gate.gate_id,
                                            detectors, n_detectors,
                                            current_time);
        int prev_output = row->output_state;
        row->output_state = gate_result;

        /* Check rise/fall transitions */
        int should_execute = 0;
        if (row->execute_on_rise && gate_result && !prev_output)
            should_execute = 1;
        if (row->execute_on_fall && !gate_result && prev_output)
            should_execute = 1;

        /* Check minimum dwell time */
        if (should_execute && row->min_dwell_time > 0.0 &&
            row->last_execution_time > 0.0) {
            if (current_time - row->last_execution_time < row->min_dwell_time) {
                should_execute = 0;
            }
        }

        /* Check that row has actual effect logic */
        if (should_execute && row->gate.n_input_causes + row->gate.n_input_gates > 0) {
            if (n_triggered < max_effects) {
                triggered_effects[n_triggered++] = row->effect.effect_id;
            }
            row->last_execution_time = current_time;
            row->output_active = 1;
        }

        if (!gate_result) {
            row->output_active = 0;
        }
    }

    return n_triggered;
}

/* ?? Matrix Validation ????????????????????????????????????????????????????? */

int ce_validate_matrix(const fgs_cause_effect_matrix_t *matrix)
{
    if (!matrix) return 0;

    /* Check: causes exist */
    if (matrix->n_causes <= 0) return 0;

    /* Check: effects exist */
    if (matrix->n_effects <= 0) return 0;

    /* Check: all IDs are valid */
    for (int i = 0; i < matrix->n_gates; i++) {
        const fgs_ce_gate_t *g = &matrix->gates[i];
        for (int j = 0; j < g->n_input_causes; j++) {
            if (g->input_cause_ids[j] < 0 ||
                g->input_cause_ids[j] >= matrix->n_causes) return 0;
        }
        for (int j = 0; j < g->n_input_gates; j++) {
            if (g->input_gate_ids[j] < 0 ||
                g->input_gate_ids[j] >= matrix->n_gates) return 0;
            if (g->input_gate_ids[j] == i) return 0; /* Self-loop */
        }
    }

    /* Check: every row has at least one cause or gate input */
    for (int i = 0; i < matrix->n_rows; i++) {
        const fgs_ce_gate_t *g = &matrix->rows[i].gate;
        if (g->n_input_causes == 0 && g->n_input_gates == 0) return 0;
    }

    return 1;
}

/* ?? Export ????????????????????????????????????????????????????????????????? */

int ce_export_matrix(const fgs_cause_effect_matrix_t *matrix,
                      char *buffer, int buf_size)
{
    if (!matrix || !buffer || buf_size <= 0) return 0;

    int pos = 0;
    pos += snprintf(buffer + pos, buf_size - pos,
                    "C&E Matrix: %s\n", matrix->name);
    pos += snprintf(buffer + pos, buf_size - pos,
                    "  Causes: %d  Effects: %d  Gates: %d  Rows: %d\n",
                    matrix->n_causes, matrix->n_effects,
                    matrix->n_gates, matrix->n_rows);
    pos += snprintf(buffer + pos, buf_size - pos,
                    "  Cycle: %.2fs  Scan: %.2fs\n",
                    matrix->cycle_time, matrix->scan_time);

    for (int i = 0; i < matrix->n_rows && pos < buf_size - 1; i++) {
        pos += snprintf(buffer + pos, buf_size - pos,
                        "  Row %d: Effect %d (%s) <- Gate %d\n",
                        i,
                        matrix->rows[i].effect.effect_id,
                        matrix->rows[i].effect.description,
                        matrix->rows[i].gate.gate_id);
    }

    return pos;
}
