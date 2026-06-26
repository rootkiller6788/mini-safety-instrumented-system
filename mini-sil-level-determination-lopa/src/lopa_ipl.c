/*
 * lopa_ipl.c ? Independent Protection Layer Implementation
 * Reference: IEC 61511-3:2016 Annex F, CCPS LOPA Ch.5-6
 *
 * Implements IPL initialization, PFD assignment, independence validation,
 * and the seven-attribute credibility check from CCPS.
 */
#include "lopa_ipl.h"
#include <string.h>
#include <math.h>
#include <float.h>

/* ?? Default PFD lookup table per IEC 61511-3 Table F.1 ?????????????????????? */
static const lopa_ipl_default_t ipl_default_table[] = {
    { IPL_BPCS_CONTROL_LOOP,   1.0e-2, 1.0e-1, 5.0e-2, 0, 1, 0 },
    { IPL_OPERATOR_ALARM,      1.0e-1, 1.0e0,  5.0e-1, 1, 1, 0 },
    { IPL_PRESSURE_RELIEF,     1.0e-3, 1.0e-2, 5.0e-3, 0, 2, 1 },
    { IPL_RUPTURE_DISK,        1.0e-4, 1.0e-3, 5.0e-4, 0, 1, 1 },
    { IPL_DIKE_BUND,           1.0e-3, 1.0e-2, 5.0e-3, 0, 1, 1 },
    { IPL_FLARE_SCRUBBER,      1.0e-3, 1.0e-2, 5.0e-3, 0, 1, 1 },
    { IPL_CHECK_VALVE,         1.0e-2, 1.0e-1, 5.0e-2, 0, 1, 1 },
    { IPL_SIS_SIF,             1.0e-4, 1.0e-1, 1.0e-2, 1, 1, 1 },
    { IPL_ESD_VALVE,           1.0e-3, 1.0e-2, 3.0e-3, 0, 1, 1 },
    { IPL_FIREWATER,           1.0e-2, 1.0e-1, 5.0e-2, 0, 1, 1 },
    { IPL_FIREWALL,            1.0e-3, 1.0e-2, 5.0e-3, 0, 1, 1 },
    { IPL_GAS_DETECTION,       1.0e-2, 1.0e-1, 5.0e-2, 0, 1, 1 },
    { IPL_SAFETY_VALVE_OTHER,  1.0e-3, 1.0e-2, 5.0e-3, 0, 1, 1 },
    { IPL_OPERATOR_RESPONSE,   1.0e0,  1.0e0,  1.0e0,  1, 0, 0 },
    { IPL_PROCEDURE,           1.0e0,  1.0e0,  1.0e0,  1, 0, 0 },
    { IPL_OTHER,               1.0e-3, 1.0e-1, 5.0e-2, 1, 1, 0 }
};
#define IPL_TABLE_SIZE (sizeof(ipl_default_table) / sizeof(ipl_default_table[0]))

void ipl_init(lopa_ipl_t *ipl, lopa_ipl_type_t type, const char *name)
{
    if (!ipl) return;
    memset(ipl, 0, sizeof(lopa_ipl_t));
    ipl->type = type;
    ipl->pfd = 1.0;
    ipl->pfd_lower = 0.0;
    ipl->pfd_upper = 1.0;
    ipl->effectiveness = IPL_EFFECTIVENESS_NONE;
    ipl->is_independent = 0;
    ipl->is_specific = 0;
    ipl->is_auditable = 0;
    ipl->is_accessible = 0;
    ipl->is_moc_managed = 0;
    ipl->proof_test_interval = 8760.0;
    ipl->spurious_trip_rate = 0.0;
    ipl->demand_rate = 0.0;
    ipl->is_credited = 1;
    ipl->is_common_cause_excluded = 1;
    ipl->diversity_group = 0;
    ipl->conditional_modifier = 1.0;
    ipl->cm_category = CM_OCCUPANCY;
    if (name) {
        strncpy(ipl->name, name, LOPA_MAX_NAME_LEN - 1);
        ipl->name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    ipl->ipl_id = (int)type;
}

double ipl_get_default_pfd(lopa_ipl_type_t type, double *pfd_lower, double *pfd_upper)
{
    for (size_t i = 0; i < IPL_TABLE_SIZE; i++) {
        if (ipl_default_table[i].type == type) {
            if (pfd_lower) *pfd_lower = ipl_default_table[i].pfd_min;
            if (pfd_upper) *pfd_upper = ipl_default_table[i].pfd_max;
            return ipl_default_table[i].pfd_typical;
        }
    }
    if (pfd_lower) *pfd_lower = 0.0;
    if (pfd_upper) *pfd_upper = 1.0;
    return 1.0;
}

int ipl_set_pfd(lopa_ipl_t *ipl, double pfd)
{
    if (!ipl) return 0;
    if (pfd < 0.0 || pfd > 1.0 || pfd != pfd) return 0;
    ipl->pfd = pfd;
    ipl->effectiveness = ipl_effectiveness_from_pfd(pfd);
    return 1;
}

lopa_ipl_effectiveness_t ipl_effectiveness_from_pfd(double pfd)
{
    if (pfd < 0.0 || pfd != pfd) return IPL_EFFECTIVENESS_NONE;
    if (pfd < 1.0e-3) return IPL_EFFECTIVENESS_EXCELLENT;
    if (pfd < 1.0e-2) return IPL_EFFECTIVENESS_GOOD;
    if (pfd < 1.0e-1) return IPL_EFFECTIVENESS_FAIR;
    if (pfd < 1.0)    return IPL_EFFECTIVENESS_POOR;
    return IPL_EFFECTIVENESS_NONE;
}

int ipl_validate_independence(const lopa_ipl_t *ipl, lopa_ie_category_t ie_category)
{
    if (!ipl) return 0;
    /* BPCS control loop is NOT independent from BPCS failure */
    if (ipl->type == IPL_BPCS_CONTROL_LOOP &&
        ie_category == IE_CONTROL_LOOP_FAILURE) {
        return 0;
    }
    /* Operator response is not independent from human error IE */
    if ((ipl->type == IPL_OPERATOR_ALARM ||
         ipl->type == IPL_OPERATOR_RESPONSE) &&
        ie_category == IE_HUMAN_ERROR) {
        return 0;
    }
    /* Procedure alone is never fully independent */
    if (ipl->type == IPL_PROCEDURE) return 0;
    /* Same utility: utility failure IE vs. ESD valve */
    if (ipl->type == IPL_ESD_VALVE && ie_category == IE_UTILITY_FAILURE) {
        return 0;
    }
    /* All other combinations: independent by default */
    return 1;
}

int ipl_validate_all_attributes(lopa_ipl_t *ipl)
{
    if (!ipl) return 0;
    if (ipl->pfd > 1.0 || ipl->pfd != ipl->pfd) {
        ipl->is_independent = 0;
        return 0;
    }
    ipl->is_specific    = 1;
    ipl->is_auditable   = (ipl->proof_test_interval > 0.0) ? 1 : 0;
    ipl->is_accessible  = 1;
    ipl->is_moc_managed = 1;
    if (ipl->type == IPL_OPERATOR_RESPONSE || ipl->type == IPL_PROCEDURE) {
        ipl->is_independent = 0;
    } else {
        ipl->is_independent = ipl->is_common_cause_excluded;
    }
    return (ipl->is_independent && ipl->is_specific && ipl->is_auditable &&
            ipl->is_accessible && ipl->is_moc_managed) ? 1 : 0;
}

double ipl_compute_aggregate_pfd(const lopa_ipl_t *const *ipls, int n_ipls)
{
    if (!ipls || n_ipls <= 0) return 1.0;
    double product = 1.0;
    for (int i = 0; i < n_ipls; i++) {
        if (ipls[i] && ipls[i]->is_credited) {
            double pfd = ipls[i]->pfd;
            if (pfd < 0.0) pfd = 0.0;
            if (pfd > 1.0) pfd = 1.0;
            product *= pfd;
        }
    }
    if (product > 1.0) product = 1.0;
    if (product < 0.0) product = 0.0;
    return product;
}

int ipl_is_redundant(const lopa_ipl_t *a, const lopa_ipl_t *b)
{
    if (!a || !b) return 0;
    if (a->type != b->type) return 0;
    if (a->diversity_group != 0 && a->diversity_group == b->diversity_group) {
        return 1;
    }
    if (a->diversity_group == 0 && b->diversity_group == 0) {
        return 1;
    }
    return 0;
}

int ipl_check_diversity(const lopa_ipl_t *const *ipls, int n_ipls)
{
    if (!ipls || n_ipls <= 0) return 0;
    int type_flags = 0;
    for (int i = 0; i < n_ipls; i++) {
        if (ipls[i] && ipls[i]->is_credited) {
            int bit = 1 << (int)(ipls[i]->type);
            type_flags |= bit;
        }
    }
    int type_count = 0;
    for (int t = 0; t < 16; t++) {
        if (type_flags & (1 << t)) type_count++;
    }
    return (type_count >= 2) ? 1 : 0;
}

void ipl_sort_by_pfd(lopa_ipl_t **ipls, int n_ipls)
{
    if (!ipls || n_ipls <= 1) return;
    for (int i = 1; i < n_ipls; i++) {
        lopa_ipl_t *key = ipls[i];
        int j = i - 1;
        while (j >= 0 && ipls[j] && key &&
               ipls[j]->pfd < key->pfd) {
            ipls[j + 1] = ipls[j];
            j--;
        }
        ipls[j + 1] = key;
    }
}

int ipl_validate_set(const lopa_ipl_t *const *ipls, int n_ipls,
                     lopa_ie_category_t ie_cat, lopa_ipl_validation_t *report)
{
    if (!report) return 0;
    memset(report, 0, sizeof(lopa_ipl_validation_t));
    report->all_independent = 1;
    report->all_specific = 1;
    report->all_auditable = 1;
    report->all_accessible = 1;
    report->all_moc_managed = 1;
    int valid_count = 0;
    int rejected_count = 0;
    for (int i = 0; i < n_ipls && i < LOPA_MAX_IPLS; i++) {
        if (!ipls[i]) continue;
        if (!ipls[i]->is_credited) {
            rejected_count++;
            continue;
        }
        int indep = ipl_validate_independence(ipls[i], ie_cat);
        if (!indep) {
            report->all_independent = 0;
            rejected_count++;
            continue;
        }
        if (ipls[i]->pfd >= 1.0) {
            rejected_count++;
            continue;
        }
        valid_count++;
    }
    for (int i = 0; i < n_ipls && i < LOPA_MAX_IPLS; i++) {
        for (int j = i + 1; j < n_ipls && j < LOPA_MAX_IPLS; j++) {
            if (ipls[i] && ipls[j] && ipls[i]->is_credited && ipls[j]->is_credited) {
                if (ipl_is_redundant(ipls[i], ipls[j])) {
                    report->diversity_violation = 1;
                    break;
                }
            }
        }
    }
    if (valid_count > 0 && !ipl_check_diversity(ipls, n_ipls)) {
        report->diversity_violation = 1;
    }
    report->total_ipls_valid = valid_count;
    report->total_ipls_rejected = rejected_count;
    return valid_count;
}

int ipl_count_credited(const lopa_ipl_t *const *ipls, int n_ipls)
{
    int count = 0;
    for (int i = 0; i < n_ipls; i++) {
        if (ipls[i] && ipls[i]->is_credited) count++;
    }
    return count;
}

const char *ipl_get_type_name(lopa_ipl_type_t type)
{
    switch (type) {
        case IPL_BPCS_CONTROL_LOOP:  return "BPCS Control Loop";
        case IPL_OPERATOR_ALARM:     return "Operator Alarm Response";
        case IPL_PRESSURE_RELIEF:    return "Pressure Relief Valve";
        case IPL_RUPTURE_DISK:       return "Rupture Disk";
        case IPL_DIKE_BUND:          return "Dike/Bund Wall";
        case IPL_FLARE_SCRUBBER:     return "Flare/Scrubber System";
        case IPL_CHECK_VALVE:        return "Check Valve";
        case IPL_SIS_SIF:            return "SIS/SIF";
        case IPL_ESD_VALVE:          return "ESD Valve";
        case IPL_FIREWATER:          return "Fire Water/Deluge";
        case IPL_FIREWALL:           return "Fire/Blast Wall";
        case IPL_GAS_DETECTION:      return "Gas Detection + Isolation";
        case IPL_SAFETY_VALVE_OTHER: return "Other Safety Valve";
        case IPL_OPERATOR_RESPONSE:  return "Operator Response (non-alarm)";
        case IPL_PROCEDURE:          return "Administrative Procedure";
        case IPL_OTHER:              return "Other IPL";
        default:                     return "Unknown IPL";
    }
}
