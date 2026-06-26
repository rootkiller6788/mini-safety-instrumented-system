/*
 * lopa_common.h ? Common Types and Constants for LOPA Methodology
 * Reference: IEC 61511-3:2016 Annex F, CCPS "Layer of Protection Analysis" (2001)
 *
 * This header provides the foundational type system for Layer of Protection
 * Analysis (LOPA), a semi-quantitative method for determining required Safety
 * Integrity Levels (SIL) for Safety Instrumented Functions (SIFs).
 *
 * LOPA is positioned between qualitative HAZOP and fully quantitative QRA:
 *   HAZOP ? LOPA ? QRA
 *
 * The method analyzes:
 *   1. Initiating event frequency (IE)
 *   2. Independent Protection Layers (IPLs) and their PFDs
 *   3. Conditional modifiers (occupancy, ignition, etc.)
 *   4. Consequence severity and tolerable frequency
 *   5. Gap ? Required Risk Reduction ? Target SIL
 */

#ifndef LOPA_COMMON_H
#define LOPA_COMMON_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LOPA_MAX_IPLS           20
#define LOPA_MAX_SCENARIOS      50
#define LOPA_MAX_NAME_LEN       128
#define LOPA_MAX_DESC_LEN       512
#define LOPA_MIN_CREDIBLE_FREQ  1.0e-4
#define LOPA_DEFAULT_TOLERABLE_FATALITY 1.0e-5

typedef enum {
    SEVERITY_NEGLIGIBLE   = 0,
    SEVERITY_MINOR        = 1,
    SEVERITY_MODERATE     = 2,
    SEVERITY_MAJOR        = 3,
    SEVERITY_CATASTROPHIC = 4
} lopa_severity_t;

typedef enum {
    CONSEQUENCE_SAFETY          = 0,
    CONSEQUENCE_ENVIRONMENTAL   = 1,
    CONSEQUENCE_ASSET           = 2,
    CONSEQUENCE_PRODUCTION      = 3,
    CONSEQUENCE_REPUTATION      = 4
} lopa_consequence_type_t;

typedef enum {
    IE_GENERIC_FAILURE       = 0,
    IE_CONTROL_LOOP_FAILURE  = 1,
    IE_HUMAN_ERROR           = 2,
    IE_EXTERNAL_EVENT        = 3,
    IE_PROCESS_UPSET         = 4,
    IE_UTILITY_FAILURE       = 5,
    IE_ISOLATION_FAILURE     = 6,
    IE_OTHER                 = 7
} lopa_ie_category_t;

typedef enum {
    CM_OCCUPANCY            = 0,
    CM_IGNITION             = 1,
    CM_FATALITY             = 2,
    CM_ESCAPE_EVACUATION    = 3,
    CM_DETECTION            = 4,
    CM_CONTAINMENT          = 5
} lopa_cm_category_t;

typedef enum {
    IPL_BPCS_CONTROL_LOOP   = 0,
    IPL_OPERATOR_ALARM      = 1,
    IPL_PRESSURE_RELIEF     = 2,
    IPL_RUPTURE_DISK        = 3,
    IPL_DIKE_BUND           = 4,
    IPL_FLARE_SCRUBBER      = 5,
    IPL_CHECK_VALVE         = 6,
    IPL_SIS_SIF             = 7,
    IPL_ESD_VALVE           = 8,
    IPL_FIREWATER           = 9,
    IPL_FIREWALL            = 10,
    IPL_GAS_DETECTION       = 11,
    IPL_SAFETY_VALVE_OTHER  = 12,
    IPL_OPERATOR_RESPONSE   = 13,
    IPL_PROCEDURE           = 14,
    IPL_OTHER               = 15
} lopa_ipl_type_t;

typedef enum {
    IPL_EFFECTIVENESS_EXCELLENT = 0,
    IPL_EFFECTIVENESS_GOOD      = 1,
    IPL_EFFECTIVENESS_FAIR      = 2,
    IPL_EFFECTIVENESS_POOR      = 3,
    IPL_EFFECTIVENESS_NONE      = 4
} lopa_ipl_effectiveness_t;

typedef enum {
    LOPA_RESULT_NO_SIF_NEEDED     = 0,
    LOPA_RESULT_SIF_NEEDED_SIL1   = 1,
    LOPA_RESULT_SIF_NEEDED_SIL2   = 2,
    LOPA_RESULT_SIF_NEEDED_SIL3   = 3,
    LOPA_RESULT_SIF_NEEDED_SIL4   = 4,
    LOPA_RESULT_INHERENTLY_SAFER  = 5,
    LOPA_RESULT_DATA_INSUFFICIENT = 6
} lopa_result_t;

typedef enum {
    LOPA_SIL_NONE   = 0,
    LOPA_SIL_1      = 1,
    LOPA_SIL_2      = 2,
    LOPA_SIL_3      = 3,
    LOPA_SIL_4      = 4,
    LOPA_SIL_BEYOND = 5
} lopa_sil_level_t;

static inline double lopa_safe_divide(double numerator, double denominator,
                                       double fallback)
{
    if (denominator > -1e-300 && denominator < 1e-300) {
        return fallback;
    }
    return numerator / denominator;
}

#ifdef __cplusplus
}
#endif

#endif /* LOPA_COMMON_H */
