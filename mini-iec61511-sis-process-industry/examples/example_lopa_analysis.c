/*
 * example_lopa_analysis.c — LOPA Analysis Example
 * Reference: IEC 61511-3:2016 Annex A
 *
 * Demonstrates Layer of Protection Analysis (LOPA) for determining
 * the required SIL of safety instrumented functions.
 *
 * Scenario: Exothermic runaway in a batch reactor due to cooling failure.
 * Existing IPLs: BPCS, Operator Alarm, PRV.
 * Task: Determine if a SIF is needed and what SIL.
 */

#include <stdio.h>
#include <math.h>
#include "iec61511_lopa.h"

int main(void)
{
    printf("=========================================================\n");
    printf("  LOPA Analysis — Batch Reactor Exothermic Runaway\n");
    printf("=========================================================\n\n");

    iec61511_lopa_t lopa;
    iec61511_lopa_init(&lopa, "HAZOP-BR-2024", "Reactor BR-301");

    /* Scenario 1: Cooling water failure */
    printf("Scenario 1: Cooling Water Failure\n");
    printf("---------------------------------------------------------\n");

    int idx = iec61511_lopa_add_scenario(&lopa,
        "Loss of cooling → exothermic runaway → overpressure → rupture",
        IEC61511_SEVERITY_CATASTROPHIC);

    iec61511_lopa_scenario_t *s = &lopa.scenarios[idx];

    s->init_event_frequency = 0.1;
    s->prob_person_present  = 0.9;
    s->prob_ignition        = 0.5;
    s->prob_fatality        = 0.7;
    s->tolerable_frequency  = iec61511_lopa_tolerable_freq(IEC61511_SEVERITY_CATASTROPHIC);

    printf("  Initiating event freq: %.2f /year\n", s->init_event_frequency);
    printf("  Tolerable frequency:   %.1e /year\n\n", s->tolerable_frequency);

    /* Existing IPLs */
    printf("  Existing IPLs:\n");
    iec61511_lopa_add_ipl(s, IEC61511_IPL_BPCS, 1.0e-1, "BPCS temperature control loop");
    printf("    IPL 1: BPCS                PFD = 1.0e-1\n");
    iec61511_lopa_add_ipl(s, IEC61511_IPL_ALARM, 1.0e-1, "Operator response to HAH-301");
    printf("    IPL 2: Operator Alarm      PFD = 1.0e-1\n");
    iec61511_lopa_add_ipl(s, IEC61511_IPL_PRV, 1.0e-2, "PSV-301A/B relief valve");
    printf("    IPL 3: Pressure Relief     PFD = 1.0e-2\n\n");

    /* Compute */
    iec61511_lopa_compute(s);

    printf("  LOPA Results:\n");
    printf("    Unmitigated risk:  %.2e /year\n", s->unmitigated_risk);
    printf("    Mitigated risk:    %.2e /year\n", s->mitigated_risk);
    printf("    Tolerable risk:    %.2e /year\n", s->tolerable_frequency);

    double gap = s->mitigated_risk - s->tolerable_frequency;
    if (gap > 0.0) {
        printf("    RISK GAP:          %.2e /year\n", gap);
        printf("    Required SIF PFD:  %.2e\n", s->required_sif_pfd);
        printf("    Required SIL:      %d\n", (int)s->required_sil);
    } else {
        printf("    Risk is tolerable with existing IPLs.\n");
    }

    /* Scenario 2: Agitator failure */
    printf("\nScenario 2: Agitator Failure\n");
    printf("---------------------------------------------------------\n");

    int idx2 = iec61511_lopa_add_scenario(&lopa,
        "Agitator stops → hot spot → decomposition → runaway",
        IEC61511_SEVERITY_SEVERE);

    iec61511_lopa_scenario_t *s2 = &lopa.scenarios[idx2];
    s2->init_event_frequency = 0.3;
    s2->prob_person_present  = 0.9;
    s2->prob_ignition        = 0.3;
    s2->prob_fatality        = 0.5;
    s2->tolerable_frequency  = iec61511_lopa_tolerable_freq(IEC61511_SEVERITY_SEVERE);

    iec61511_lopa_add_ipl(s2, IEC61511_IPL_BPCS, 1.0e-1, "BPCS agitator speed monitor");
    iec61511_lopa_add_ipl(s2, IEC61511_IPL_ALARM, 1.0e-1, "Operator alarm low speed");

    iec61511_lopa_compute(s2);

    printf("  Mitigated risk:    %.2e /year\n", s2->mitigated_risk);
    double gap2 = s2->mitigated_risk - s2->tolerable_frequency;
    if (gap2 > 0.0) {
        printf("  RISK GAP:          %.2e /year\n", gap2);
        printf("  Required SIL:      %d\n", (int)s2->required_sil);
    } else {
        printf("  Risk is tolerable.\n");
    }

    /* Summary */
    printf("\n=========================================================\n");
    printf("  LOPA Summary\n");
    printf("  Scenarios analyzed: %d\n", lopa.num_scenarios);
    int sif_needed = 0;
    for (int i = 0; i < lopa.num_scenarios; i++) {
        if (!iec61511_lopa_risk_is_tolerable(&lopa.scenarios[i])) {
            sif_needed++;
        }
    }
    printf("  Scenarios needing SIF: %d\n", sif_needed);
    printf("=========================================================\n");

    iec61511_lopa_free(&lopa);
    return 0;
}