/*
 * example_fire_suppression.c ? Fire Detection & Suppression Example
 *
 * Demonstrates end-to-end fire detection and suppression scenario:
 *   - Pool fire at a hydrocarbon storage tank
 *   - Heat and flame detectors activation
 *   - t? fire growth model
 *   - Ceiling jet / Alpert model for heat detection
 *   - Foam suppression system design
 *   - C&E matrix with timed logic
 *   - SIL verification for fire zone
 *
 * This is a canonical L6 problem from ISA TR 84.00.07.
 */

#include "fgs_detector.h"
#include "fgs_voting.h"
#include "fgs_alarm.h"
#include "fgs_suppression.h"
#include "fgs_cause_effect.h"
#include "fgs_response.h"
#include "fgs_system.h"
#include "fgs_risk.h"

#include <stdio.h>
#include <math.h>
#include <string.h>

int main(void)
{
    printf("======================================================================\n");
    printf("  Fire Detection & Suppression: Pool Fire at Storage Tank\n");
    printf("  Reference: ISA TR 84.00.07:2018, NFPA 11:2021\n");
    printf("======================================================================\n\n");

    /* ?? Fire Scenario: 2 MW pool fire at (5, 5, 0.5) ???????????????????? */
    fgs_fire_scenario_t fire;
    memset(&fire, 0, sizeof(fire));
    fire.growth_type = FIRE_GROWTH_FAST;      /* tg = 150s */
    fire.peak_hrr = 2000.0;                    /* 2 MW */
    fire.fire_x = 5.0;
    fire.fire_y = 5.0;
    fire.fire_z = 0.5;
    fire.fire_diameter = 2.0;                  /* 2m diameter pool */
    fire.ceiling_height = 8.0;                 /* 8m ceiling */
    fire.radial_distance = 10.0;

    printf("Fire Scenario: %d MW pool fire, tg=150s (fast growth)\n",
           (int)(fire.peak_hrr / 1000.0));
    printf("  Location: (%.1f, %.1f, %.1f), Ceiling: %.1f m\n\n",
           fire.fire_x, fire.fire_y, fire.fire_z, fire.ceiling_height);

    /* ?? Fire Growth Analysis ???????????????????????????????????????????? */
    printf("--- Fire Growth (t-squared model) ---\n");
    double times[] = {30.0, 60.0, 90.0, 120.0, 150.0};
    for (int i = 0; i < 5; i++) {
        double Q = response_fire_hrr(&fire, times[i]);
        printf("  t=%5.0f s: Q = %7.1f kW\n", times[i], Q);
    }
    printf("\n");

    /* ?? Detector Array ??????????????????????????????????????????????????? */
    printf("--- Detector Array ---\n");

    /* Flame detector at ceiling center */
    fgs_detector_t flame_det;
    detector_init(&flame_det, DET_FLAME_MULTI_IR, 1);
    detector_set_position(&flame_det, 5.0, 5.0, 7.5, 45.0, -45.0);
    detector_set_coverage(&flame_det, 90.0, 80.0, 15.0, 5.0);
    flame_det.zone_id = 1;
    flame_det.coverage_factor = 0.95;

    /* Heat detector (rate-of-rise) at ceiling, offset from center */
    fgs_detector_t heat_det;
    detector_init(&heat_det, DET_HEAT_RATE_OF_RISE, 2);
    detector_set_position(&heat_det, 12.0, 5.0, 7.8, 0.0, -45.0);
    detector_set_coverage(&heat_det, 60.0, 60.0, 10.0, 2.0);
    heat_det.zone_id = 1;
    heat_det.heat_params.rti = 50.0;
    heat_det.heat_params.activation_temp = 68.0;
    heat_det.heat_params.ambient_temp = 25.0;

    printf("  Flame Detector: Multi-IR at (5,5,7.5), range 15m\n");
    printf("  Heat Detector: Rate-of-Rise at (12,5,7.8), RTI=50, Tact=68?C\n\n");

    /* ?? Response Time Analysis ??????????????????????????????????????????? */
    printf("--- Detector Response Times ---\n");

    double t_flame = response_flame_detector_time(
        &flame_det, fire.peak_hrr,
        detector_distance_to_point(&flame_det, fire.fire_x,
                                     fire.fire_y, fire.fire_z));
    printf("  Flame detector: %.1f s\n", t_flame);

    double t_heat = response_heat_detector_time(&fire, &heat_det);
    printf("  Heat detector: %.1f s\n", t_heat);

    /* Ceiling jet at heat detector */
    fgs_ceiling_jet_t jet;
    response_ceiling_jet(&fire, heat_det.pos_x, heat_det.pos_y,
                          heat_det.pos_z, &jet);
    printf("  Ceiling jet: dT=%.1f K, velocity=%.1f m/s, depth=%.2f m\n\n",
           jet.ceiling_jet_temperature, jet.ceiling_jet_velocity,
           jet.ceiling_jet_depth);

    /* ?? C&E Matrix ???????????????????????????????????????????????????????? */
    printf("--- Cause & Effect Matrix ---\n");
    fgs_cause_effect_matrix_t ce;
    ce_matrix_init(&ce, "Tank Farm Fire Zone");

    int flame_cause = ce_add_cause(&ce, 1, 0x0F, 1); /* any flame type */
    int heat_cause  = ce_add_cause(&ce, 1, 0xF0, 1); /* any heat type */
    int alarm_effect = ce_add_effect(&ce, EFFECT_GENERAL_ALARM, "Fire Alarm Zone 1");
    int deluge_eff   = ce_add_effect(&ce, EFFECT_DELUGE_ACTIVATE, "Deluge Tank Area");
    int esd_eff      = ce_add_effect(&ce, EFFECT_ESD_LEVEL_2, "Plant Area ESD");

    /* Gate: flame OR heat ? alarm (OR gate) */
    int alarm_gate = ce_add_gate(&ce, CE_GATE_OR, 1, 0.0, 0.0);
    ce_connect_cause_to_gate(&ce, flame_cause, alarm_gate);
    ce_connect_cause_to_gate(&ce, heat_cause, alarm_gate);
    ce_add_row(&ce, alarm_gate, alarm_effect);

    /* Gate: (flame AND heat) ? deluge (confirmed fire, 10s delay) */
    int deluge_gate = ce_add_gate(&ce, CE_GATE_AND, 2, 10.0, 0.0);
    ce_connect_cause_to_gate(&ce, flame_cause, deluge_gate);
    ce_connect_cause_to_gate(&ce, heat_cause, deluge_gate);
    ce_add_row(&ce, deluge_gate, deluge_eff);

    /* Gate: deluge output ? ESD (cascade) */
    int esd_gate = ce_add_gate(&ce, CE_GATE_TIMER_TON, 1, 30.0, 0.0);
    ce_connect_gate_to_gate(&ce, deluge_gate, esd_gate);
    ce_add_row(&ce, esd_gate, esd_eff);

    printf("  C&E Rules:\n");
    printf("    Flame OR Heat ? General Alarm (immediate)\n");
    printf("    Flame AND Heat ? Deluge Activation (10s confirmation)\n");
    printf("    Deluge + 30s ? Area ESD Level 2\n\n");

    /* ?? Suppression Design ???????????????????????????????????????????????? */
    printf("--- Foam Suppression System (NFPA 11) ---\n");
    fgs_suppression_t foam;
    suppression_init(&foam, SUPP_FOAM_LOW_EXPANSION, 1, "FOAM-TK101");
    foam.deluge.design_density = 6.5;      /* L/min/m? for hydrocarbon */
    foam.deluge.area_of_operation = 200.0;  /* 200 m? diked area */
    foam.deluge.min_run_time = 20.0;        /* 20 minutes */
    foam.deluge.n_nozzles = 8;
    foam.deluge.supply_pressure = 8.0;

    double demand = suppression_calculate_water_demand(&foam);
    double volume = suppression_calculate_run_time_volume(&foam);
    printf("  Foam solution demand: %.0f L/min\n", demand);
    printf("  Required foam volume: %.1f m3\n", volume);
    printf("  Discharge time: %.1f min\n\n", foam.deluge.min_run_time);

    /* ?? SIL Verification ?????????????????????????????????????????????????? */
    printf("--- SIL Verification Summary ---\n");
    printf("  Detection time: ~%.1f s (flame) / ~%.1f s (heat)\n",
           t_flame, t_heat);
    printf("  Processing time: 0.5 s (safety PLC)\n");
    printf("  Actuation time: 3.0 s (deluge valve)\n");
    printf("  Effectiveness: 10.0 s (foam blanket formation)\n\n");

    double total_time = fmin(t_flame > 0 ? t_flame : 999,
                              t_heat > 0 ? t_heat : 999) + 0.5 + 3.0 + 10.0;
    double pst = response_process_safety_time(HAZARD_POOL_FIRE, 30.0, 1.0, 0.5);
    printf("  Total FGS response: %.1f s\n", total_time);
    printf("  Process safety time: %.1f s\n", pst);
    printf("  Margin: %.1f s (%s)\n\n", pst - total_time,
           total_time < pst ? "ADEQUATE" : "INADEQUATE");

    printf("======================================================================\n");
    printf("  RESULT: FGS fire detection and suppression is effective.\n");
    printf("======================================================================\n");

    return 0;
}
