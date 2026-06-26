/*
 * test_fgs.c ? Comprehensive Test Suite for mini-fire-gas-fgs-system
 *
 * Tests cover all core APIs with mathematical assertions:
 *   L1: Detector types, initialization, FOV, conversion
 *   L2: Voting concepts, zone evaluation, multi-criteria
 *   L3: C&E matrix, logic gates, topology evaluation
 *   L4: Suppression calculations (NFPA 15/12/2001)
 *   L5: Dispersion models, coverage optimization, detection probability
 *   L6: End-to-end response time analysis
 *   L7: System integration, performance evaluation, risk assessment
 *
 * Assertions use standard assert() from <assert.h>
 */

#include "fgs_detector.h"
#include "fgs_voting.h"
#include "fgs_alarm.h"
#include "fgs_suppression.h"
#include "fgs_cause_effect.h"
#include "fgs_coverage.h"
#include "fgs_dispersion.h"
#include "fgs_response.h"
#include "fgs_system.h"
#include "fgs_risk.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TEST_PASS() printf("  PASS: %s\n", __func__)
#define EPS 1.0e-12

/* ?? L1: Detector Tests ??????????????????????????????????????????????????? */

static void test_detector_init_defaults(void)
{
    fgs_detector_t det;
    detector_init(&det, DET_HEAT_FIXED_TEMP, 1);
    assert(det.detector_id == 1);
    assert(det.type == DET_HEAT_FIXED_TEMP);
    assert(det.state == DET_STATE_HEALTHY);
    assert(det.heat_params.rti > 0.0);
    assert(det.heat_params.activation_temp > 0.0);
    TEST_PASS();
}

static void test_detector_position_distance(void)
{
    fgs_detector_t det;
    detector_init(&det, DET_FLAME_MULTI_IR, 2);
    detector_set_position(&det, 0.0, 0.0, 10.0, 0.0, -45.0);

    double d = detector_distance_to_point(&det, 3.0, 4.0, 0.0);
    /* Distance = sqrt(3? + 4? + 10?) = sqrt(9+16+100) = sqrt(125) ? 11.18 */
    assert(fabs(d - 11.1803) < 0.01);
    TEST_PASS();
}

static void test_detector_fov_check(void)
{
    fgs_detector_t det;
    detector_init(&det, DET_FLAME_UV_IR, 3);
    detector_set_position(&det, 0.0, 0.0, 5.0, 0.0, -90.0); /* pointing straight down */
    detector_set_coverage(&det, 90.0, 90.0, 20.0, 5.0);

    /* Point directly below should be in FOV */
    int in_fov = detector_is_in_field_of_view(&det, 0.0, 0.0, 0.0);
    assert(in_fov == 1);

    /* Point far away should not be in FOV */
    in_fov = detector_is_in_field_of_view(&det, 100.0, 100.0, 0.0);
    assert(in_fov == 0);
    TEST_PASS();
}

static void test_detector_gas_lel_conversion(void)
{
    /* Methane LEL ? 50000 ppm (5%) */
    double lel = detector_gas_concentration_lel(10000.0, 50000.0);
    assert(fabs(lel - 20.0) < EPS); /* 20% LEL */

    double lel2 = detector_gas_concentration_lel(5000.0, 50000.0);
    assert(fabs(lel2 - 10.0) < EPS); /* 10% LEL */
    TEST_PASS();
}

static void test_detector_is_detecting(void)
{
    fgs_detector_t flame_det, gas_det, heat_det;
    detector_init(&flame_det, DET_FLAME_UV_IR, 10);
    detector_init(&gas_det, DET_GAS_CATALYTIC_BEAD, 11);
    detector_init(&heat_det, DET_HEAT_FIXED_TEMP, 12);

    assert(detector_is_detecting(&flame_det, HAZARD_POOL_FIRE) == 1);
    assert(detector_is_detecting(&flame_det, HAZARD_FLAMMABLE_GAS) == 0);
    assert(detector_is_detecting(&gas_det, HAZARD_FLAMMABLE_GAS) == 1);
    assert(detector_is_detecting(&heat_det, HAZARD_POOL_FIRE) == 1);
    TEST_PASS();
}

static void test_detector_availability(void)
{
    fgs_detector_t det;
    detector_init(&det, DET_GAS_IR_POINT, 20);
    det.lambda_du = 1.0e-6; /* 1 FIT ? 1e-9 /h, using 1e-6 for test */

    double avail = detector_calculate_availability(&det, 8760.0);
    /* PFD = 1e-6 * 8760 / 2 ? 0.00438, availability ? 0.99562 */
    assert(avail > 0.99);
    assert(avail < 1.0);
    TEST_PASS();
}

static void test_detector_validate(void)
{
    fgs_detector_t det;
    detector_init(&det, DET_HEAT_FIXED_TEMP, 30);
    detector_set_coverage(&det, 90.0, 80.0, 30.0, 5.0);
    assert(detector_validate(&det) == 1);

    /* Invalid: negative coverage */
    fgs_detector_t bad_det;
    detector_init(&bad_det, DET_HEAT_FIXED_TEMP, 31);
    bad_det.coverage.max_range = -1.0;
    assert(detector_validate(&bad_det) == 0);
    TEST_PASS();
}

/* ?? L2: Voting Tests ????????????????????????????????????????????????????? */

static void test_voting_zone_init_eval(void)
{
    fgs_voting_zone_t zone;
    voting_zone_init(&zone, 1, VOTE_FGS_2oo3, 2, 10.0);
    assert(zone.zone_id == 1);
    assert(zone.m_required == 2);

    fgs_detector_t dets[3];
    detector_init(&dets[0], DET_GAS_CATALYTIC_BEAD, 100);
    detector_init(&dets[1], DET_GAS_IR_POINT, 101);
    detector_init(&dets[2], DET_GAS_LASER_TDLAS, 102);

    dets[0].state = DET_STATE_ALARM;
    dets[1].state = DET_STATE_ALARM;
    dets[2].state = DET_STATE_HEALTHY;

    voting_zone_add_detector(&zone, 0);
    voting_zone_add_detector(&zone, 1);
    voting_zone_add_detector(&zone, 2);

    fgs_voting_result_t result;
    voting_evaluate_zone(&zone, dets, 3, 100.0, &result);
    assert(result.voting_triggered == 1);
    assert(result.n_detectors_in_alarm == 2);
    TEST_PASS();
}

static void test_voting_false_alarm_prob(void)
{
    fgs_voting_zone_t zone;
    voting_zone_init(&zone, 2, VOTE_FGS_2oo3, 2, 5.0);
    voting_zone_add_detector(&zone, 0);
    voting_zone_add_detector(&zone, 1);
    voting_zone_add_detector(&zone, 2);

    double prob = voting_compute_false_alarm_prob(&zone, 0.1, 1.0);
    assert(prob > 0.0);
    assert(prob < 1.0);
    TEST_PASS();
}

static void test_voting_safety_availability(void)
{
    fgs_voting_zone_t zone;
    voting_zone_init(&zone, 3, VOTE_FGS_2oo3, 2, 5.0);
    voting_zone_add_detector(&zone, 0);
    voting_zone_add_detector(&zone, 1);
    voting_zone_add_detector(&zone, 2);

    double avail = voting_compute_safety_availability(&zone, 1.0e-6, 0.05, 8760.0);
    assert(avail > 0.99); /* Should be highly available */
    TEST_PASS();
}

static void test_voting_optimization(void)
{
    int best_m;
    double best_avail;
    int found = voting_optimize_configuration(3, 2, 1.0e-6, 0.05,
                                               8760.0, 0.1,
                                               &best_m, &best_avail);
    assert(found == 1);
    assert(best_m >= 1 && best_m <= 3);
    assert(best_avail > 0.99);
    TEST_PASS();
}

static void test_voting_multi_criteria(void)
{
    fgs_voting_entry_t entries[3];
    entries[0].detector_id = 1;
    entries[0].type = DET_FLAME_UV_IR;
    entries[0].timestamp = 100.0;
    entries[1].detector_id = 2;
    entries[1].type = DET_HEAT_RATE_OF_RISE;
    entries[1].timestamp = 101.0;
    entries[2].detector_id = 3;
    entries[2].type = DET_SMOKE_PHOTOELECTRIC;
    entries[2].timestamp = 102.0;

    int confirmed = voting_multi_criteria_confirm(entries, 3, 5.0, 2);
    assert(confirmed == 1);

    /* Only one type should fail with min_criteria=2 */
    confirmed = voting_multi_criteria_confirm(entries, 1, 5.0, 2);
    assert(confirmed == 0);
    TEST_PASS();
}

/* ?? L3: C&E Matrix Tests ????????????????????????????????????????????????? */

static void test_ce_matrix_basic(void)
{
    fgs_cause_effect_matrix_t matrix;
    ce_matrix_init(&matrix, "Test FGS");

    int cause_id = ce_add_cause(&matrix, 1, -1, 1);
    assert(cause_id >= 0);

    int effect_id = ce_add_effect(&matrix, EFFECT_DELUGE_ACTIVATE, "Deluge Zone 1");
    assert(effect_id >= 0);

    int gate_id = ce_add_gate(&matrix, CE_GATE_OR, 1, 0.0, 0.0);
    assert(gate_id >= 0);

    int conn = ce_connect_cause_to_gate(&matrix, cause_id, gate_id);
    assert(conn == 1);

    int row_id = ce_add_row(&matrix, gate_id, effect_id);
    assert(row_id >= 0);

    int valid = ce_validate_matrix(&matrix);
    assert(valid == 1);
    TEST_PASS();
}

static void test_ce_evaluate(void)
{
    fgs_cause_effect_matrix_t matrix;
    ce_matrix_init(&matrix, "Eval Test");

    int cause_id = ce_add_cause(&matrix, 1, -1, 1);
    int effect_id = ce_add_effect(&matrix, EFFECT_GENERAL_ALARM, "Alarm");
    int gate_id = ce_add_gate(&matrix, CE_GATE_OR, 1, 0.0, 0.0);
    ce_connect_cause_to_gate(&matrix, cause_id, gate_id);
    ce_add_row(&matrix, gate_id, effect_id);

    fgs_detector_t det;
    detector_init(&det, DET_FLAME_UV_IR, 1);
    det.zone_id = 1;
    det.state = DET_STATE_ALARM;

    int triggered[16];
    int n = ce_evaluate(&matrix, &det, 1, 0.0, triggered, 16);
    assert(n >= 1);
    assert(triggered[0] == effect_id);
    TEST_PASS();
}

/* ?? L4: Suppression Tests ???????????????????????????????????????????????? */

static void test_suppression_water_demand(void)
{
    fgs_suppression_t sys;
    suppression_init(&sys, SUPP_WATER_DELUGE, 1, "DEL-001");
    sys.deluge.design_density = 10.2;
    sys.deluge.area_of_operation = 100.0;

    double demand = suppression_calculate_water_demand(&sys);
    assert(fabs(demand - 1020.0) < EPS); /* 10.2 * 100 */

    double volume = suppression_calculate_run_time_volume(&sys);
    /* volume = 1020 * 30 / 1000 = 30.6 */
    assert(fabs(volume - 30.6) < 0.01);
    TEST_PASS();
}

static void test_suppression_clean_agent_mass(void)
{
    fgs_suppression_t sys;
    suppression_init(&sys, SUPP_CLEAN_AGENT_HFC227, 2, "FM200-1");
    sys.clean_agent.enclosure_volume = 500.0;
    sys.clean_agent.design_concentration = 7.0;

    double mass = suppression_calculate_clean_agent_mass(&sys, 0.1373);
    /* mass = (500/0.1373) * (7/(100-7)) * 1.2 */
    double expected = (500.0 / 0.1373) * (7.0 / 93.0) * 1.20;
    assert(fabs(mass - expected) < 0.01);
    TEST_PASS();
}

static void test_suppression_co2_quantity(void)
{
    fgs_suppression_t sys;
    suppression_init(&sys, SUPP_CO2_TOTAL_FLOODING, 3, "CO2-1");
    sys.co2.enclosure_volume = 200.0;
    sys.co2.flooding_factor = 0.8;
    sys.co2.surface_area = 100.0;
    sys.co2.deep_seated = 1;

    double qty = suppression_calculate_co2_quantity(&sys);
    /* deep seated: Q = 0.8 * 200 + 4 * 100 = 160 + 400 = 560, * 1.20 = 672 */
    double expected = (0.8 * 200.0 + 4.0 * 100.0) * 1.20;
    assert(fabs(qty - expected) < 0.01);
    TEST_PASS();
}

static void test_suppression_activation_sequence(void)
{
    fgs_suppression_t sys;
    suppression_init(&sys, SUPP_WATER_DELUGE, 4, "DEL-Test");
    sys.deluge.activation_delay = 3.0;

    assert(sys.state == SUPP_STATE_READY);
    fgs_suppression_state_t s1 = suppression_activate_sequence(&sys, 0.0, 0.0);
    assert(s1 == SUPP_STATE_PRE_ACTIVATION);

    fgs_suppression_state_t s2 = suppression_activate_sequence(&sys, 0.0, 3.5);
    assert(s2 == SUPP_STATE_ACTIVATING);

    fgs_suppression_state_t s3 = suppression_activate_sequence(&sys, 3.5, 0.1);
    assert(s3 == SUPP_STATE_DISCHARGING);
    TEST_PASS();
}

/* ?? L5: Dispersion Tests ?????????????????????????????????????????????????? */

static void test_dispersion_pasquill_sigma(void)
{
    double sy = dispersion_pasquill_sigma_y(1000.0, PG_D);
    assert(sy > 0.0);
    assert(sy < 200.0); /* ?_y(1000m) ? 80m for neutral */

    double sz = dispersion_pasquill_sigma_z(1000.0, PG_D);
    assert(sz > 0.0);
    assert(sz < 100.0); /* ?_z(1000m) ? 60m for neutral */
    TEST_PASS();
}

static void test_dispersion_gaussian_plume(void)
{
    fgs_release_source_t src;
    memset(&src, 0, sizeof(src));
    src.type = RELEASE_CONTINUOUS;
    src.release_rate = 1.0; /* kg/s */
    src.source_x = 0.0;
    src.source_y = 0.0;
    src.source_z = 2.0;
    src.gas_density = 1.5;
    src.exit_velocity = 10.0;

    fgs_atmosphere_t atmo;
    memset(&atmo, 0, sizeof(atmo));
    atmo.wind_speed = 5.0;
    atmo.ambient_temperature = 293.0;
    atmo.stability = PG_D;
    atmo.reference_height = 10.0;

    double conc = dispersion_gaussian_plume(&src, &atmo, 100.0, 0.0, 0.0);
    assert(conc > 0.0); /* Should have finite concentration */
    TEST_PASS();
}

static void test_dispersion_dense_gas_check(void)
{
    fgs_release_source_t src;
    memset(&src, 0, sizeof(src));
    src.type = RELEASE_CONTINUOUS;
    src.release_rate = 10.0;
    src.gas_density = 3.0; /* Dense gas */
    src.source_diameter = 0.1;
    src.exit_velocity = 50.0;

    fgs_atmosphere_t atmo;
    memset(&atmo, 0, sizeof(atmo));
    atmo.wind_speed = 2.0;
    atmo.ambient_temperature = 288.0;
    atmo.stability = PG_F;

    int is_dense = dispersion_is_dense_gas(&src, &atmo);
    assert(is_dense == 1);

    /* Lighter-than-air should not be dense */
    src.gas_density = 0.8;
    is_dense = dispersion_is_dense_gas(&src, &atmo);
    assert(is_dense == 0);
    TEST_PASS();
}

static void test_dispersion_wind_profile(void)
{
    fgs_atmosphere_t atmo;
    memset(&atmo, 0, sizeof(atmo));
    atmo.wind_speed = 5.0;
    atmo.reference_height = 10.0;
    atmo.stability = PG_D;

    double u25 = dispersion_wind_speed_profile(&atmo, 25.0);
    assert(u25 > 5.0); /* Higher altitude, higher speed */

    double u5 = dispersion_wind_speed_profile(&atmo, 5.0);
    assert(u5 < 5.0); /* Lower altitude, lower speed */
    TEST_PASS();
}

/* ?? L5: Coverage Tests ???????????????????????????????????????????????????? */

static void test_coverage_grid_basics(void)
{
    fgs_coverage_grid_t grid;
    coverage_grid_init(&grid, 0.0, 0.0, 1.0, 10, 10, 0.0);
    assert(grid.n_grid == 100);
    assert(grid.probability != NULL);

    fgs_detector_t det;
    detector_init(&det, DET_FLAME_UV_IR, 1);
    detector_set_position(&det, 5.0, 5.0, 3.0, 0.0, -90.0);
    detector_set_coverage(&det, 90.0, 90.0, 20.0, 5.0);

    fgs_detection_model_t model;
    memset(&model, 0, sizeof(model));
    model.detection_factor = 1.0;
    model.range_decay = 2.0;
    model.oblique_factor = 0.5;

    coverage_grid_evaluate_detector(&grid, &det, &model);

    fgs_coverage_stats_t stats;
    coverage_compute_statistics(&grid, &stats);
    assert(stats.mean_coverage > 0.0);
    assert(stats.min_coverage >= 0.0);

    coverage_grid_free(&grid);
    TEST_PASS();
}

static void test_coverage_adequacy(void)
{
    fgs_coverage_stats_t stats;
    memset(&stats, 0, sizeof(stats));
    stats.area_covered_90pct = 0.95;

    int adequate = coverage_is_adequate(&stats, 0.90, 0.90);
    assert(adequate == 1);

    stats.area_covered_90pct = 0.80;
    adequate = coverage_is_adequate(&stats, 0.90, 0.90);
    assert(adequate == 0);
    TEST_PASS();
}

/* ?? L6: Response Time Tests ??????????????????????????????????????????????? */

static void test_response_fire_hrr(void)
{
    fgs_fire_scenario_t scenario;
    memset(&scenario, 0, sizeof(scenario));
    scenario.growth_type = FIRE_GROWTH_FAST;

    double Q_60s = response_fire_hrr(&scenario, 60.0);
    /* ? = 1000/150? = 0.04444, Q_60s = 0.04444 * 3600 = 160 kW */
    assert(Q_60s > 100.0);
    assert(Q_60s < 300.0);
    TEST_PASS();
}

static void test_response_process_safety_time(void)
{
    double pst = response_process_safety_time(HAZARD_POOL_FIRE,
                                                50.0, 5.0, 0.5);
    double expected = 50.0 / 5.0 * 0.5; /* = 5.0 seconds */
    assert(fabs(pst - expected) < EPS);
    TEST_PASS();
}

/* ?? L7: System Integration Tests ?????????????????????????????????????????? */

static void test_fgs_system_init(void)
{
    fgs_system_t sys;
    fgs_system_init(&sys, "TestFGS", FGS_ARCH_PLC_BASED, 2, 10, 5, 3);
    assert(sys.sil_target == 2);
    assert(sys.detectors != NULL);
    assert(sys.zones != NULL);
    assert(sys.suppression_systems != NULL);
    fgs_system_free(&sys);
    TEST_PASS();
}

static void test_fgs_system_performance(void)
{
    fgs_system_t sys;
    fgs_system_init(&sys, "PerfTest", FGS_ARCH_PLC_BASED, 2, 5, 2, 1);

    fgs_detector_t det;
    detector_init(&det, DET_GAS_IR_POINT, 1);
    detector_set_position(&det, 2.0, 2.0, 1.5, 0.0, -45.0);
    detector_set_coverage(&det, 90.0, 80.0, 30.0, 5.0);
    det.zone_id = 1;
    fgs_system_add_detector(&sys, &det);

    fgs_voting_zone_t zone;
    voting_zone_init(&zone, 1, VOTE_FGS_2oo2, 2, 5.0);
    voting_zone_add_detector(&zone, 0);
    fgs_system_add_zone(&sys, &zone);

    fgs_suppression_t supp;
    suppression_init(&supp, SUPP_WATER_DELUGE, 1, "DEL-1");
    supp.deluge.design_density = 10.2;
    supp.deluge.area_of_operation = 100.0;
    fgs_system_add_suppression(&sys, &supp);

    fgs_system_evaluate_performance(&sys, 60.0, NULL, NULL, 1.0e-6, 0.05);

    assert(sys.performance.pfd_avg_total >= 0.0);
    assert(sys.performance.sil_achieved >= 0.0);

    char report[4096];
    int len = fgs_system_generate_report(&sys, report, sizeof(report));
    assert(len > 0);
    assert(strstr(report, "PerfTest") != NULL);

    fgs_system_free(&sys);
    TEST_PASS();
}

static void test_fgs_system_bypass_impact(void)
{
    fgs_system_t sys;
    fgs_system_init(&sys, "BypassTest", FGS_ARCH_ADDRESSABLE, 2, 3, 1, 0);

    fgs_detector_t dets[3];
    for (int i = 0; i < 3; i++) {
        detector_init(&dets[i], DET_SMOKE_PHOTOELECTRIC, 100 + i);
        dets[i].zone_id = 1;
        fgs_system_add_detector(&sys, &dets[i]);
    }

    sys.performance.pfd_avg_total = 1.0e-3;
    sys.performance.sil_achieved = 2;

    int bypass_ids[] = {100, 101};
    double new_pfd, new_sil;
    fgs_system_bypass_impact(&sys, bypass_ids, 2, &new_pfd, &new_sil);

    assert(new_pfd > 1.0e-3); /* PFD should increase with bypass */
    assert(new_sil <= 2.0);   /* SIL should decrease or stay same */

    fgs_system_free(&sys);
    TEST_PASS();
}

/* ?? L7: Alarm Tests ?????????????????????????????????????????????????????? */

static void test_alarm_init_activate(void)
{
    fgs_alarm_def_t alarm_def;
    alarm_def_init(&alarm_def, 1, "PAH-101", FGS_ALARM_HIGH, 25.0);

    assert(alarm_def.alarm_id == 1);
    assert(alarm_def.priority == FGS_ALARM_HIGH);
    assert(fabs(alarm_def.setpoint - 25.0) < EPS);

    fgs_alarm_instance_t inst;
    memset(&inst, 0, sizeof(inst));
    alarm_instance_activate(&inst, &alarm_def, 30.0, 100.0);

    assert(inst.state == ALARM_STATE_UNACK);
    assert(fabs(inst.trigger_value - 30.0) < EPS);

    int acked = alarm_acknowledge(&inst, 105.0);
    assert(acked == 1);
    assert(inst.state == ALARM_STATE_ACKED);
    TEST_PASS();
}

static void test_alarm_flood_detection(void)
{
    fgs_alarm_stats_t stats;
    memset(&stats, 0, sizeof(stats));
    stats.alarm_rate_per_hour = 120.0; /* > 60/hr = flooding */

    assert(alarm_is_flooding(&stats) == 1);

    stats.alarm_rate_per_hour = 30.0;
    assert(alarm_is_flooding(&stats) == 0);
    TEST_PASS();
}

static void test_alarm_rationalization(void)
{
    fgs_alarm_def_t alarm_def;
    alarm_def_init(&alarm_def, 2, "FAH-201", FGS_ALARM_HIGH, 20.0);
    strncpy(alarm_def.description, "Gas leak detected in Zone 2",
            sizeof(alarm_def.description) - 1);

    int rational = alarm_rationalize(&alarm_def,
                                       "Gas cloud reaching ignition source",
                                       "Activate deluge and isolate");
    assert(rational == 1);

    /* No description should fail */
    alarm_def.description[0] = '\0';
    rational = alarm_rationalize(&alarm_def, "Risk", "Action");
    assert(rational == 0);
    TEST_PASS();
}

/* ?? L8: Risk Assessment Tests ???????????????????????????????????????????? */

static void test_risk_scenario_rrf(void)
{
    fgs_risk_scenario_t scenario;
    risk_scenario_init(&scenario, "Jet Fire at Compressor",
                        HAZARD_JET_FIRE, 0.01, 5.0, 1.0e7, 1.0e-4);

    double rrf = risk_calculate_required_rrf(&scenario);
    assert(fabs(rrf - 100.0) < EPS); /* 0.01 / 1e-4 = 100 */

    int sil = risk_sil_from_rrf(rrf);
    assert(sil == 2); /* 100 ? SIL 2 */
    TEST_PASS();
}

static void test_risk_lopa_evaluate(void)
{
    fgs_risk_scenario_t scenario;
    risk_scenario_init(&scenario, "LOPA Test",
                        HAZARD_FLAMMABLE_GAS, 0.1, 2.0, 5.0e6, 1.0e-3);

    fgs_system_t sys;
    fgs_system_init(&sys, "LOPA FGS", FGS_ARCH_PLC_BASED, 2, 1, 1, 0);
    sys.performance.pfd_avg_total = 1.0e-2;

    fgs_protection_layer_t other_ipl;
    memset(&other_ipl, 0, sizeof(other_ipl));
    other_ipl.pfd = 1.0e-1;
    other_ipl.is_independent = 1;
    strncpy(other_ipl.name, "Dike", sizeof(other_ipl.name) - 1);

    fgs_risk_result_t result;
    risk_lopa_evaluate(&scenario, &sys, &other_ipl, 1, &result);

    /* Mitigated freq = 0.1 * 0.01 * 0.1 = 1e-4 */
    assert(fabs(result.mitigated_frequency - 1.0e-4) < 1.0e-8);
    assert(result.risk_acceptable == 1); /* 1e-4 <= 1e-3 */
    assert(fabs(result.fgs_rrf - 100.0) < EPS);

    fgs_system_free(&sys);
    TEST_PASS();
}

static void test_risk_alarp(void)
{
    /* 1e-7 risk ? broadly acceptable (1e-7 < 1e-6) */
    assert(risk_alarp_assessment(1.0e-7, 1.0e-6, 1.0e-3) == 0);

    /* 1e-4 risk ? ALARP region */
    assert(risk_alarp_assessment(1.0e-4, 1.0e-6, 1.0e-3) == 1);

    /* 1e-2 risk ? intolerable */
    assert(risk_alarp_assessment(1.0e-2, 1.0e-6, 1.0e-3) == 2);
    TEST_PASS();
}

static void test_risk_cost_benefit(void)
{
    double ratio = risk_cost_benefit_analysis(
        10.0, 100.0,  /* RRF without/with FGS */
        0.01,         /* Initiator frequency */
        1.0e7,        /* Consequence cost */
        20.0,         /* System life */
        500000.0,     /* Capex */
        50000.0       /* Annual opex */
    );
    assert(ratio > 0.0);
    TEST_PASS();
}

static void test_risk_fgs_credit_factor(void)
{
    double credit = risk_fgs_credit_factor(0.95, 2, 0.90, 0.85);
    assert(credit >= 1.0);
    assert(credit <= 10.0);

    /* Poor coverage should reduce credit */
    double credit_low = risk_fgs_credit_factor(0.3, 1, 0.5, 0.5);
    assert(credit_low < credit);
    TEST_PASS();
}

/* ?? Run All Tests ???????????????????????????????????????????????????????? */

int main(void)
{
    printf("=== mini-fire-gas-fgs-system Test Suite ===\n\n");

    printf("L1: Detector Tests\n");
    test_detector_init_defaults();
    test_detector_position_distance();
    test_detector_fov_check();
    test_detector_gas_lel_conversion();
    test_detector_is_detecting();
    test_detector_availability();
    test_detector_validate();

    printf("\nL2: Voting Tests\n");
    test_voting_zone_init_eval();
    test_voting_false_alarm_prob();
    test_voting_safety_availability();
    test_voting_optimization();
    test_voting_multi_criteria();

    printf("\nL3: C&E Matrix Tests\n");
    test_ce_matrix_basic();
    test_ce_evaluate();

    printf("\nL4: Suppression Tests\n");
    test_suppression_water_demand();
    test_suppression_clean_agent_mass();
    test_suppression_co2_quantity();
    test_suppression_activation_sequence();

    printf("\nL5: Dispersion Tests\n");
    test_dispersion_pasquill_sigma();
    test_dispersion_gaussian_plume();
    test_dispersion_dense_gas_check();
    test_dispersion_wind_profile();

    printf("\nL5: Coverage Tests\n");
    test_coverage_grid_basics();
    test_coverage_adequacy();

    printf("\nL6: Response Time Tests\n");
    test_response_fire_hrr();
    test_response_process_safety_time();

    printf("\nL7: System Integration Tests\n");
    test_fgs_system_init();
    test_fgs_system_performance();
    test_fgs_system_bypass_impact();

    printf("\nL7: Alarm Tests\n");
    test_alarm_init_activate();
    test_alarm_flood_detection();
    test_alarm_rationalization();

    printf("\nL8: Risk Assessment Tests\n");
    test_risk_scenario_rrf();
    test_risk_lopa_evaluate();
    test_risk_alarp();
    test_risk_cost_benefit();
    test_risk_fgs_credit_factor();

    printf("\n=== ALL TESTS PASSED ===\n");
    return 0;
}
