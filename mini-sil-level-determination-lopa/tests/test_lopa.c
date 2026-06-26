#include "lopa_common.h"
#include "lopa_ipl.h"
#include "lopa_event.h"
#include "lopa_scenario.h"
#include "lopa_risk.h"
#include "lopa_risk_graph.h"
#include "lopa_calibration.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#define EPS 1.0e-12
int main(void) {
    printf("start\n");
    /* Test 1: ipl_init */
    { lopa_ipl_t ipl; ipl_init(&ipl, IPL_PRESSURE_RELIEF, "PSV-101");
      assert(ipl.type == IPL_PRESSURE_RELIEF); }
    printf("T1 OK\n");
    /* Test 2: ipl_get_default_pfd */
    { double lo, hi;
      double t = ipl_get_default_pfd(IPL_PRESSURE_RELIEF, &lo, &hi);
      assert(fabs(t - 0.005) < 1.0e-3); }
    printf("T2 OK\n");
    /* Test 3: ipl_set_pfd */
    { lopa_ipl_t ipl; ipl_init(&ipl, IPL_SIS_SIF, "SIF");
      ipl_set_pfd(&ipl, 0.005); assert(fabs(ipl.pfd - 0.005) < EPS); }
    printf("T3 OK\n");
    /* Test 4: ie_init */
    { lopa_ie_t ie; ie_init(&ie, IE_PROCESS_UPSET, "Cooling Loss");
      ie_set_frequency(&ie, 0.1, 0.05, 0.2, FREQ_SOURCE_OREDA);
      assert(ie.is_credible == 1); }
    printf("T4 OK\n");
    /* Test 5: consequence_init */
    { lopa_consequence_t c;
      consequence_init(&c, CONSEQUENCE_SAFETY, SEVERITY_MAJOR);
      assert(c.severity == SEVERITY_MAJOR); }
    printf("T5 OK\n");
    /* Test 6: cm_init */
    { lopa_cm_t cm; cm_init(&cm, CM_IGNITION, 0.3);
      assert(cm.category == CM_IGNITION); }
    printf("T6 OK\n");
    /* Test 7: ipl_independence */
    { lopa_ipl_t ipl;
      ipl_init(&ipl, IPL_BPCS_CONTROL_LOOP, "BPCS");
      assert(ipl_validate_independence(&ipl, IE_GENERIC_FAILURE) == 1);
      assert(ipl_validate_independence(&ipl, IE_CONTROL_LOOP_FAILURE) == 0); }
    printf("T7 OK\n");
    /* Test 8: lopa_scenario_mel */
    { lopa_scenario_t scn;
      lopa_scenario_init(&scn, 1, "Overpressure");
      lopa_ie_t ie; ie_init(&ie, IE_PROCESS_UPSET, "Cooling");
      ie_set_frequency(&ie, 0.1, 0.05, 0.2, FREQ_SOURCE_OREDA);
      lopa_scenario_set_ie(&scn, &ie);
      lopa_consequence_t cons;
      consequence_init(&cons, CONSEQUENCE_SAFETY, SEVERITY_MAJOR);
      lopa_scenario_set_consequence(&scn, &cons);
      scn.tolerable_frequency = 1.0e-5;
      lopa_ipl_t ipl; ipl_init(&ipl, IPL_PRESSURE_RELIEF, "PSV");
      ipl_set_pfd(&ipl, 0.01);
      lopa_scenario_add_ipl(&scn, &ipl);
      double mel = lopa_scenario_calculate_mel(&scn);
      assert(fabs(mel - 0.001) < 1.0e-12); }
    printf("T8 OK\n");
    /* Test 9: rrf_to_sil */
    { assert(lopa_rrf_to_sil(50.0) == LOPA_SIL_1);
      assert(lopa_rrf_to_sil(500.0) == LOPA_SIL_2); }
    printf("T9 OK\n");
    /* Test 10: determine_sil */
    { lopa_scenario_t scn;
      lopa_scenario_init(&scn, 1, "No IPL");
      lopa_ie_t ie; ie_init(&ie, IE_PROCESS_UPSET, "Reaction");
      ie_set_frequency(&ie, 0.1, 0.05, 0.2, FREQ_SOURCE_LITERATURE);
      lopa_scenario_set_ie(&scn, &ie);
      lopa_consequence_t cons;
      consequence_init(&cons, CONSEQUENCE_SAFETY, SEVERITY_CATASTROPHIC);
      consequence_set_tolerable_frequency(&cons, 1.0e-5);
      lopa_scenario_set_consequence(&scn, &cons);
      scn.tolerable_frequency = 1.0e-5;
      lopa_scenario_determine_sil(&scn);
      assert(scn.required_sil == LOPA_SIL_3); }
    printf("T10 OK\n");
    /* Test 11: risk_matrix */
    { lopa_risk_matrix_t matrix;
      risk_matrix_init(&matrix, MATRIX_5X5);
      assert(matrix.n_severity == 5);
      lopa_risk_rank_t r = risk_matrix_get_rank(&matrix,
        SEVERITY_NEGLIGIBLE, LIKELIHOOD_EXTREMELY_UNLIKELY);
      assert(r == RISK_ACCEPTABLE); }
    printf("T11 OK\n");
    /* Test 12: risk_likelihood */
    { lopa_risk_matrix_t matrix;
      risk_matrix_init(&matrix, MATRIX_5X5);
      assert(risk_likelihood_from_frequency(&matrix, 5.0e-6)
             == LIKELIHOOD_EXTREMELY_UNLIKELY); }
    printf("T12 OK\n");
    /* Test 13: risk_is_tolerable */
    { lopa_risk_matrix_t matrix;
      risk_matrix_init(&matrix, MATRIX_5X5);
      assert(risk_is_tolerable(&matrix, SEVERITY_NEGLIGIBLE, 0.1) == 1);
      assert(risk_is_tolerable(&matrix, SEVERITY_CATASTROPHIC, 0.1) == 0); }
    printf("T13 OK\n");
    /* Test 14: alarp */
    { lopa_alarp_eval_t eval;
      memset(&eval, 0, sizeof(eval));
      eval.implementation_cost = 100000.0;
      eval.annual_maintenance_cost = 5000.0;
      eval.consequence_cost_per_event = 1.0e7;
      eval.mel_before = 1.0e-3;
      eval.mel_after = 1.0e-5;
      eval.facility_lifetime = 20.0;
      alarp_evaluate(&eval); }
    printf("T14 OK\n");
    /* Test 15: risk_graph */
    { rg_result_t r = rg_traverse(RG_C_CA, RG_F_FA, RG_P_PA, RG_W_W1);
      assert(r == RG_A); }
    printf("T15 OK\n");
    /* Test 16: risk_graph_consistency */
    { rg_calibration_t calib;
      rg_calibration_init_default(&calib);
      int ok = rg_validate_consistency(&calib);
      assert(ok == 1); }
    printf("T16 OK\n");
    /* Test 17: sensitivity */
    { lopa_scenario_t scn;
      lopa_scenario_init(&scn, 1, "Sens");
      lopa_ie_t ie; ie_init(&ie, IE_PROCESS_UPSET, "IE");
      ie_set_frequency(&ie, 0.1, 0.05, 0.2, FREQ_SOURCE_COMPANY_DB);
      lopa_scenario_set_ie(&scn, &ie);
      lopa_consequence_t cons;
      consequence_init(&cons, CONSEQUENCE_SAFETY, SEVERITY_MAJOR);
      lopa_scenario_set_consequence(&scn, &cons);
      scn.tolerable_frequency = 1.0e-5;
      lopa_scenario_determine_sil(&scn);
      lopa_sensitivity_study_t study;
      sens_study_init(&study, &scn, 2.0);
      sens_analyze_ie_frequency(&study); }
    printf("T17 OK\n");
    /* Test 18: qra_calibration */
    { lopa_qra_calibration_t calib;
      qra_calibration_init(&calib);
      qra_calibration_add_pair(&calib, 100.0, 110.0);
      qra_calibration_add_pair(&calib, 500.0, 480.0);
      qra_calibration_fit(&calib); }
    printf("T18 OK\n");
    printf("ALL PASSED\n");
    return 0;
}
