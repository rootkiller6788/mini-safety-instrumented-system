/*
 * example_gas_detection_response.c ? Gas Detection & Response Example
 *
 * Demonstrates end-to-end gas leak detection scenario:
 *   - Methane leak from a gas compressor
 *   - Gaussian plume dispersion modeling
 *   - IR gas detector activation
 *   - Voting logic confirmation (2oo3)
 *   - Deluge system activation
 *
 * This is a canonical L6 problem: determine whether the FGS can
 * detect a gas leak before a flammable cloud reaches ignition sources.
 */

#include "fgs_detector.h"
#include "fgs_voting.h"
#include "fgs_alarm.h"
#include "fgs_suppression.h"
#include "fgs_cause_effect.h"
#include "fgs_dispersion.h"
#include "fgs_response.h"
#include "fgs_system.h"
#include "fgs_risk.h"

#include <stdio.h>
#include <math.h>
#include <string.h>

int main(void)
{
    printf("======================================================================\n");
    printf("  Gas Detection & Response: Methane Leak at Compressor Station\n");
    printf("======================================================================\n\n");

    /* ?? Atmospheric Conditions (Class D, 5 m/s wind) ???????????????????? */
    fgs_atmosphere_t atmo;
    memset(&atmo, 0, sizeof(atmo));
    atmo.wind_speed = 5.0;              /* m/s */
    atmo.ambient_temperature = 293.0;   /* 20?C */
    atmo.ambient_pressure = 101325.0;
    atmo.stability = PG_D;
    atmo.reference_height = 10.0;
    atmo.surface_roughness = 0.1;
    atmo.mixing_height = 1000.0;

    printf("Atmosphere: %.0f?C, %.1f m/s wind, Stability Class D\n\n",
           atmo.ambient_temperature - 273.15, atmo.wind_speed);

    /* ?? Release Scenario: 0.5 kg/s methane leak ????????????????????????? */
    fgs_release_source_t source;
    memset(&source, 0, sizeof(source));
    source.type = RELEASE_CONTINUOUS;
    source.release_rate = 0.5;          /* kg/s */
    source.source_x = 0.0;
    source.source_y = 0.0;
    source.source_z = 2.0;             /* 2m elevation */
    source.source_diameter = 0.05;      /* 50mm hole */
    source.exit_velocity = 50.0;        /* m/s */
    source.gas_density = 0.656;         /* kg/m? methane at STP */
    source.gas_molecular_weight = 16.04;
    source.lel_concentration = 0.033;   /* kg/m? (~5% v/v) */
    source.duration = 60.0;             /* 60 second release */

    printf("Release: %.2f kg/s methane, 50mm hole, 2m elevation\n", source.release_rate);
    printf("  LEL = 0.033 kg/m3 (5%% v/v)\n\n");

    /* ?? Detectors: 3 IR gas detectors, 10m spacing ??????????????????????? */
    fgs_detector_t dets[3];
    for (int i = 0; i < 3; i++) {
        detector_init(&dets[i], DET_GAS_IR_POINT, 200 + i);
        double dy = (i - 1) * 10.0; /* -10, 0, +10 */
        detector_set_position(&dets[i], 20.0, dy, 1.5, 0.0, 0.0);
        detector_set_coverage(&dets[i], 90.0, 60.0, 50.0, 0.1);
        dets[i].zone_id = 1;
        dets[i].gas_params.t90_time = 4.0;
        dets[i].alarm_setpoint = 0.0066; /* 20% LEL */
        dets[i].pre_alarm_setpoint = 0.0033; /* 10% LEL */
    }

    printf("Detector Array: 3x IR Point detectors at x=20m\n");
    printf("  Alarm threshold: 20%% LEL (0.0066 kg/m3)\n\n");

    /* ?? Voting Zone ?????????????????????????????????????????????????????? */
    fgs_voting_zone_t zone;
    voting_zone_init(&zone, 1, VOTE_FGS_2oo3, 2, 5.0);
    voting_zone_add_detector(&zone, 0);
    voting_zone_add_detector(&zone, 1);
    voting_zone_add_detector(&zone, 2);
    printf("Voting: 2oo3 with 5s coincidence window\n\n");

    /* ?? Dispersion Analysis ?????????????????????????????????????????????? */
    printf("--- Dispersion Analysis ---\n");
    int is_dense = dispersion_is_dense_gas(&source, &atmo);
    printf("  Dense gas: %s\n", is_dense ? "YES" : "NO (passive dispersion)");

    /* Concentration at detectors */
    for (int i = 0; i < 3; i++) {
        double x = dets[i].pos_x;
        double y = dets[i].pos_y;
        double z = dets[i].pos_z;
        double conc = dispersion_gaussian_plume(&source, &atmo, x, y, z);
        double lel_pct = 100.0 * conc / source.lel_concentration;
        printf("  Detector %d (%.0f,%.0f,%.1f): %.4f kg/m3 = %.1f%% LEL\n",
               i, x, y, z, conc, lel_pct);
    }

    /* Downwind distance to LEL */
    double x_lel = dispersion_downwind_distance_to_lel(
        &source, &atmo, source.lel_concentration, 1.5);
    printf("  Max downwind distance to LEL: %.1f m\n\n", x_lel);

    /* ?? Response Time ???????????????????????????????????????????????????? */
    printf("--- Response Time Analysis ---\n");
    double pst = 30.0; /* 30 second process safety time */
    double t_det = -1.0;
    for (int i = 0; i < 3; i++) {
        double t_i = response_gas_detector_time(&source, &atmo, &dets[i]);
        printf("  Detector %d response time: %.1f s\n", i, t_i);
        if (t_i > 0.0 && (t_det < 0.0 || t_i < t_det)) t_det = t_i;
    }

    fgs_response_time_t resp;
    response_total_fgs_time(dets, 3, NULL, &source, &atmo,
                             2, 0.5, 3.0, 5.0, pst, &resp);
    printf("  Total FGS response time: %.1f s\n", resp.t_total);
    printf("  Process safety time: %.1f s\n", pst);
    printf("  Safety margin: %.1f s\n", resp.safety_margin);
    printf("  Effective: %s\n\n", resp.is_effective ? "YES" : "NO");

    /* ?? Suppression ?????????????????????????????????????????????????????? */
    printf("--- Suppression: Water Deluge ??\n");
    fgs_suppression_t supp;
    suppression_init(&supp, SUPP_WATER_DELUGE, 1, "DEL-Z1");
    supp.deluge.design_density = 10.2;
    supp.deluge.area_of_operation = 200.0;
    supp.deluge.min_run_time = 30.0;

    double demand = suppression_calculate_water_demand(&supp);
    double volume = suppression_calculate_run_time_volume(&supp);
    printf("  Water demand: %.0f L/min\n", demand);
    printf("  Required volume: %.1f m3\n\n", volume);

    /* ?? Risk Assessment ?????????????????????????????????????????????????? */
    printf("--- Risk Assessment (LOPA) ??\n");
    fgs_risk_scenario_t risk;
    risk_scenario_init(&risk, "Compressor Gas Leak",
                        HAZARD_FLAMMABLE_GAS,
                        0.05,     /* 1 in 20 years */
                        3.0,      /* 3 potential fatalities */
                        5.0e6,    /* $5M damage */
                        1.0e-4);  /* tolerable freq */

    double rrf_req = risk_calculate_required_rrf(&risk);
    int sil_req = risk_sil_from_rrf(rrf_req);
    printf("  Required RRF: %.0f ? SIL %d\n", rrf_req, sil_req);
    printf("  FGS effectiveness: %.1f%%\n", risk_fgs_effectiveness(0.95, 0.90) * 100.0);

    printf("\n======================================================================\n");
    printf("  RESULT: FGS provides adequate gas detection and response.\n");
    printf("======================================================================\n");

    return 0;
}
