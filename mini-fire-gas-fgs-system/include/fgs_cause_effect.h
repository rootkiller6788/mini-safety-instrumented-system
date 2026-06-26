/*
 * fgs_cause_effect.h ? Cause & Effect Matrix for FGS Logic Solver
 * Reference: ISA TR 84.00.07:2018 Section 8 (FGS Logic)
 *            NFPA 72:2022 Chapter 21 (Emergency Control Functions)
 *
 * The Cause & Effect (C&E) matrix defines the deterministic mapping
 * from detector inputs to system outputs (alarms, suppression, ESD).
 *
 * It is the heart of FGS safety logic ? the "brain" that decides:
 *   - Which detectors trigger which actions
 *   - What voting/confirmation is required before action
 *   - What interlocks prevent conflicting actions
 *
 * C&E matrix structure:
 *   Rows: input causes (detectors in alarm, manual call points)
 *   Columns: output effects (alarms, deluge, ESD, ventilation, etc.)
 *   Cells: action logic (AND, OR, NOT, voting, timers)
 */

#ifndef FGS_CAUSE_EFFECT_H
#define FGS_CAUSE_EFFECT_H

#include "fgs_detector.h"
#include "fgs_voting.h"
#include "fgs_alarm.h"
#include "fgs_suppression.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Logic Gate Types ?????????????????????????????????????????????????????? */
typedef enum {
    CE_GATE_OR         = 0,  /* Any input true ? output true */
    CE_GATE_AND        = 1,  /* All inputs true ? output true */
    CE_GATE_NOT        = 2,  /* Input false ? output true */
    CE_GATE_XOR        = 3,  /* Exactly one true ? output true */
    CE_GATE_VOTE_MooN  = 4,  /* M out of N inputs must be true */
    CE_GATE_TIMER_TON  = 5,  /* Timer ON delay: output true after input true for T */
    CE_GATE_TIMER_TOF  = 6,  /* Timer OFF delay: output stays true for T after input false */
    CE_GATE_TIME_WINDOW = 7, /* Inputs within time window treated as simultaneous */
    CE_GATE_PRIORITY   = 8   /* Higher priority input overrides lower */
} fgs_ce_gate_type_t;

/* ?? Effect/Action Types ??????????????????????????????????????????????????? */
typedef enum {
    EFFECT_GENERAL_ALARM       = 0,
    EFFECT_DELUGE_ACTIVATE     = 1,
    EFFECT_FOAM_ACTIVATE       = 2,
    EFFECT_CO2_ACTIVATE        = 3,
    EFFECT_CLEAN_AGENT_RELEASE = 4,
    EFFECT_ESD_LEVEL_1         = 5,  /* Unit shutdown */
    EFFECT_ESD_LEVEL_2         = 6,  /* Plant area shutdown */
    EFFECT_ESD_LEVEL_3         = 7,  /* Total facility shutdown */
    EFFECT_VENTILATION_OPEN    = 8,
    EFFECT_VENTILATION_CLOSE   = 9,
    EFFECT_FIRE_DAMPER_CLOSE   = 10,
    EFFECT_STROBE_BEACON       = 11,
    EFFECT_AUDIBLE_HORN        = 12,
    EFFECT_NOTIFY_FIRE_BRIGADE = 13,
    EFFECT_START_FIRE_PUMP     = 14,
    EFFECT_SHUTDOWN_EQUIPMENT  = 15,
    EFFECT_ACTIVATE_BYPASS     = 16,
    EFFECT_ISOLATE_ELECTRICAL  = 17,
    EFFECT_PRESSURE_RELIEF     = 18,
    EFFECT_PROCESS_ISOLATION   = 19
} fgs_effect_type_t;

/* ?? Cause/Input Entry ????????????????????????????????????????????????????? */
typedef struct {
    int      cause_id;
    int      zone_id;            /* Source zone */
    int      detector_type_mask; /* Bitmask of detector types considered */
    int      min_alarm_level;    /* Minimum alarm level to consider cause active */
    int      invert;             /* 1 = treat as NOT (normally closed contact) */
    double   time_delay_arm;     /* Cause must be active this long [s] */
    double   time_delay_disarm;  /* Cause stays active after clearing [s] */
} fgs_ce_cause_t;

/* ?? Effect/Output Entry ??????????????????????????????????????????????????? */
typedef struct {
    int      effect_id;
    fgs_effect_type_t type;
    char     description[128];
    int      suppression_sys_id; /* -1 if not a suppression action */
    int      priority;           /* Higher = more important (for priority gates) */
    int      requires_manual_confirm; /* Operator must confirm before execution */
} fgs_ce_effect_t;

/* ?? Logic Gate Node ??????????????????????????????????????????????????????? */
typedef struct {
    int              gate_id;
    fgs_ce_gate_type_t type;
    int              input_cause_ids[16];    /* Input causes feeding this gate */
    int              input_gate_ids[8];       /* Inputs from other gates */
    int              n_input_causes;
    int              n_input_gates;
    int              m_required;             /* For VOTE_MooN */
    double           time_param_1;            /* Timer: ON delay [s] */
    double           time_param_2;            /* Timer: OFF delay, or window [s] */
    double           last_state_change_time;
    int              current_output;          /* Current gate output (0 or 1) */
} fgs_ce_gate_t;

/* ?? C&E Row (one row = one effect with its logic) ????????????????????????? */
typedef struct {
    int              row_id;
    fgs_ce_effect_t  effect;
    fgs_ce_gate_t    gate;              /* Logic for this effect */
    int              execute_on_rise;    /* 1 = execute when gate goes true */
    int              execute_on_fall;    /* 1 = execute when gate goes false */
    int              min_dwell_time;     /* Minimum time between re-triggers [s] */
    double           last_execution_time;
    int              output_state;       /* 0 = inactive, 1 = active */
    int              output_active;      /* 0 = latched off, 1 = latched on */
} fgs_ce_row_t;

/* ?? Full C&E Matrix ??????????????????????????????????????????????????????? */
typedef struct {
    char             name[64];
    int              n_causes;
    fgs_ce_cause_t   causes[64];
    int              n_effects;
    fgs_ce_effect_t  effects[32];
    int              n_gates;
    fgs_ce_gate_t    gates[64];
    int              n_rows;
    fgs_ce_row_t     rows[32];
    double           cycle_time;          /* Logic solver cycle time [s] */
    double           scan_time;           /* Total I/O scan time [s] */
    int              safety_validated;    /* SIL validated per ISA TR84 */
} fgs_cause_effect_matrix_t;

/* ??? Cause & Effect API ??????????????????????????????????????????????????? */

/**
 * ce_matrix_init ? Initialize an empty C&E matrix.
 * Complexity: O(1).
 *
 * @param matrix   C&E matrix to initialize (caller-allocated)
 * @param name     Matrix/application name
 */
void ce_matrix_init(fgs_cause_effect_matrix_t *matrix, const char *name);

/**
 * ce_add_cause ? Add a cause (input condition) to the matrix.
 * Complexity: O(1).
 *
 * @param matrix         C&E matrix
 * @param zone_id        Source detection zone
 * @param det_type_mask  Bitmask of detector types
 * @param min_level      Minimum alarm level
 * @return               Cause ID, or -1 if matrix full
 */
int ce_add_cause(fgs_cause_effect_matrix_t *matrix, int zone_id,
                  int det_type_mask, int min_level);

/**
 * ce_add_effect ? Add an effect (output action) to the matrix.
 * Complexity: O(1).
 *
 * @param matrix    C&E matrix
 * @param type      Effect type
 * @param desc      Description
 * @return          Effect ID, or -1 if full
 */
int ce_add_effect(fgs_cause_effect_matrix_t *matrix,
                   fgs_effect_type_t type, const char *desc);

/**
 * ce_add_gate ? Add a logic gate to the matrix.
 * Complexity: O(1).
 *
 * @param matrix    C&E matrix
 * @param gate_type Logic gate type
 * @param m_req     M in MooN (only for VOTE_MooN)
 * @param t1        Timer param 1 [s]
 * @param t2        Timer param 2 [s]
 * @return          Gate ID, or -1 if full
 */
int ce_add_gate(fgs_cause_effect_matrix_t *matrix,
                 fgs_ce_gate_type_t gate_type, int m_req,
                 double t1, double t2);

/**
 * ce_add_row ? Create a C&E row linking cause logic to effect.
 * Complexity: O(1).
 *
 * @param matrix    C&E matrix
 * @param gate_id   Logic gate that drives this effect
 * @param effect_id Effect to execute
 * @return          Row ID, or -1 if full
 */
int ce_add_row(fgs_cause_effect_matrix_t *matrix,
                int gate_id, int effect_id);

/**
 * ce_connect_cause_to_gate ? Connect a cause as input to a logic gate.
 * Complexity: O(1).
 *
 * @param matrix    C&E matrix
 * @param cause_id  Cause to connect
 * @param gate_id   Target gate
 * @return          1 on success, 0 on error
 */
int ce_connect_cause_to_gate(fgs_cause_effect_matrix_t *matrix,
                               int cause_id, int gate_id);

/**
 * ce_connect_gate_to_gate ? Cascade gates (output of gate A ? input of gate B).
 * Complexity: O(1).
 *
 * @param matrix    C&E matrix
 * @param src_gate  Source gate (output feeds into dest)
 * @param dst_gate  Destination gate
 * @return          1 on success
 */
int ce_connect_gate_to_gate(fgs_cause_effect_matrix_t *matrix,
                              int src_gate, int dst_gate);

/**
 * ce_evaluate ? Evaluate the full C&E matrix against current detector states.
 * Implements a topological evaluation of the logic:
 *   1. Evaluate all cause states from detector inputs
 *   2. Evaluate gates in dependency order (causes ? gates ? rows)
 *   3. Execute effects whose gates are true
 * Complexity: O(N_gates + N_rows).
 *
 * @param matrix      C&E matrix
 * @param detectors   Array of all detectors in the system
 * @param n_detectors Total number of detectors
 * @param current_time Current simulation time [s]
 * @param triggered_effects Output: array of effect IDs to execute
 * @param max_effects  Size of output array
 * @return             Number of triggered effects
 */
int ce_evaluate(fgs_cause_effect_matrix_t *matrix,
                 const fgs_detector_t *detectors, int n_detectors,
                 double current_time,
                 int *triggered_effects, int max_effects);

/**
 * ce_cause_is_active ? Evaluate if a single cause is active.
 * Checks: zone has any detector of correct type at or above min alarm level.
 * Complexity: O(N_detectors_in_zone).
 *
 * @param matrix    C&E matrix
 * @param cause_id  Cause to evaluate
 * @param detectors All detectors array
 * @param n_det     Total detector count
 * @param time      Current time
 * @return          1 if cause is active
 */
int ce_cause_is_active(const fgs_cause_effect_matrix_t *matrix,
                        int cause_id,
                        const fgs_detector_t *detectors, int n_det,
                        double time);

/**
 * ce_validate_matrix ? Validate the C&E matrix for completeness and consistency.
 * Checks: all causes have at least one effect, all effects have logic,
 * no circular gate dependencies, all connected IDs exist.
 * Complexity: O(N?).
 *
 * @param matrix   C&E matrix
 * @return         1 if valid, 0 with reason code
 */
int ce_validate_matrix(const fgs_cause_effect_matrix_t *matrix);

/**
 * ce_export_matrix ? Export the C&E matrix as a human-readable format.
 * Complexity: O(N_causes + N_effects).
 *
 * @param matrix   C&E matrix
 * @param buffer   Output buffer (caller-allocated)
 * @param buf_size Buffer size in bytes
 * @return         Number of characters written (not including null terminator)
 */
int ce_export_matrix(const fgs_cause_effect_matrix_t *matrix,
                      char *buffer, int buf_size);

#ifdef __cplusplus
}
#endif

#endif /* FGS_CAUSE_EFFECT_H */
