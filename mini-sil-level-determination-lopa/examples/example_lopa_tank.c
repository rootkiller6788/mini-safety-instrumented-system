#include "lopa_scenario.h"
#include "lopa_risk.h"
#include "lopa_calibration.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(void) {
    printf("=== Example 2: Tank Overflow LOPA ===\n");
    printf("START\n");
    lopa_scenario_t scn;
    lopa_scenario_init(&scn, 2, "Toxic tank overflow");
    lopa_ie_t ie; ie_init(&ie, IE_CONTROL_LOOP_FAILURE, "BPCS Level fails high");
    ie_set_frequency(&ie, 0.1, 0.05, 0.2, FREQ_SOURCE_COMPANY_DB);
    lopa_scenario_set_ie(&scn, &ie);
    lopa_consequence_t cons;
    consequence_init(&cons, CONSEQUENCE_SAFETY, SEVERITY_MAJOR);
    strncpy(cons.description, "Toxic release", LOPA_MAX_DESC_LEN-1);
    consequence_set_tolerable_frequency(&cons, 1.0e-5);
    lopa_scenario_set_consequence(&scn, &cons);
    printf("adding IPLs\n");
    lopa_ipl_t alarm; ipl_init(&alarm, IPL_OPERATOR_ALARM, "High Level Alarm");
    ipl_set_pfd(&alarm, 0.1); alarm.is_independent = 1;
    lopa_scenario_add_ipl(&scn, &alarm);
    lopa_ipl_t dike; ipl_init(&dike, IPL_DIKE_BUND, "Dike");
    ipl_set_pfd(&dike, 0.01); dike.is_independent = 1;
    lopa_scenario_add_ipl(&scn, &dike);
    lopa_cm_t occ; cm_init(&occ, CM_OCCUPANCY, 0.5); occ.is_independent = 1;
    lopa_scenario_add_cm(&scn, &occ);
    printf("IPLs added\n");
    printf("validating\n");
    lopa_scenario_validate(&scn);
    printf("valid\n");
    printf("determining SIL\n");
    lopa_scenario_determine_sil(&scn);
    printf("MEL=%.2e RRF=%.0f SIL=%s\n",
           scn.mitigated_event_likelihood, scn.required_rrf,
           lopa_scenario_get_sil_name(scn.required_sil));
    printf("Example 2 complete.\n");
    return 0;
}
