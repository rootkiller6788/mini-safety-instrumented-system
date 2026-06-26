#include "lopa_scenario.h"
#include "lopa_risk.h"
#include "lopa_calibration.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
int main(void) {
    printf("START\n");
    lopa_scenario_t scn;
    lopa_scenario_init(&scn, 1, "Test");
    lopa_ie_t ie; ie_init(&ie, IE_PROCESS_UPSET, "IE");
    ie_set_frequency(&ie, 0.1, 0.05, 0.2, FREQ_SOURCE_OREDA);
    lopa_scenario_set_ie(&scn, &ie);
    lopa_consequence_t cons;
    consequence_init(&cons, CONSEQUENCE_SAFETY, SEVERITY_MAJOR);
    strncpy(cons.description, "Test desc", 9);
    consequence_set_tolerable_frequency(&cons, 1.0e-5);
    lopa_scenario_set_consequence(&scn, &cons);
    printf("adding IPL\n");
    lopa_ipl_t bpcs; ipl_init(&bpcs, IPL_BPCS_CONTROL_LOOP, "BPCS-PIC-101");
    ipl_set_pfd(&bpcs, 0.1); bpcs.is_independent = 1;
    lopa_scenario_add_ipl(&scn, &bpcs);
    printf("IPL added\n");
    printf("validating\n");
    lopa_scenario_validate(&scn);
    printf("valid\n");
    printf("determining SIL\n");
    lopa_scenario_determine_sil(&scn);
    printf("determined SIL=%d\n", (int)scn.required_sil);
    printf("DONE\n");
    return 0;
}
