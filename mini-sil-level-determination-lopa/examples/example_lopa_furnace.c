#include "lopa_scenario.h"
#include "lopa_risk.h"
#include "lopa_calibration.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(void) {
    printf("=== Example 3: Furnace Explosion LOPA ===\n");
    printf("START\n");
    lopa_scenario_t scn;
    lopa_scenario_init(&scn, 3, "Furnace firebox explosion");
    lopa_ie_t ie; ie_init(&ie, IE_GENERIC_FAILURE, "Fuel gas valve leak");
    ie_set_frequency(&ie, 0.02, 0.005, 0.05, FREQ_SOURCE_OREDA);
    lopa_scenario_set_ie(&scn, &ie);
    lopa_consequence_t cons;
    consequence_init(&cons, CONSEQUENCE_SAFETY, SEVERITY_CATASTROPHIC);
    strncpy(cons.description, "Firebox explosion", LOPA_MAX_DESC_LEN-1);
    consequence_set_tolerable_frequency(&cons, 1.0e-6);
    lopa_scenario_set_consequence(&scn, &cons);
    printf("adding IPLs\n");
    lopa_ipl_t purge; ipl_init(&purge, IPL_OPERATOR_RESPONSE, "Purge cycle");
    ipl_set_pfd(&purge, 0.1); purge.is_independent = 1;
    lopa_scenario_add_ipl(&scn, &purge);
    lopa_ipl_t gas; ipl_init(&gas, IPL_GAS_DETECTION, "Gas detection");
    ipl_set_pfd(&gas, 0.05); gas.is_independent = 1;
    lopa_scenario_add_ipl(&scn, &gas);
    printf("IPLs added\n");
    printf("validating\n");
    lopa_scenario_validate(&scn);
    printf("valid\n");
    printf("determining SIL\n");
    lopa_scenario_determine_sil(&scn);
    printf("MEL=%.2e RRF=%.0f SIL=%s\n",
           scn.mitigated_event_likelihood, scn.required_rrf,
           lopa_scenario_get_sil_name(scn.required_sil));
    printf("Example 3 complete.\n");
    return 0;
}
