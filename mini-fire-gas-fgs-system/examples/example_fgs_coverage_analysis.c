/*
 * example_fgs_coverage_analysis.c ? FGS Coverage Analysis & Detector Placement
 *
 * Demonstrates geometric coverage analysis for FGS detector placement:
 *   - Coverage grid evaluation for a process area (20m x 20m)
 *   - Multiple flame and gas detector coverage mapping
 *   - Coverage statistics computation
 *   - Worst-point identification (blind spot detection)
 *   - Greedy detector placement optimization
 *   - Coverage adequacy verification per NFPA 72
 *
 * This is a canonical L6 problem from ISA TR 84.00.07 Annex C.
 */

#include "fgs_detector.h"
#include "fgs_voting.h"
#include "fgs_coverage.h"
#include "fgs_system.h"

#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

int main(void)
{
    printf("======================================================================\n");
    printf("  FGS Coverage Analysis: Process Area Detector Placement\n");
    printf("  Reference: ISA TR 84.00.07:2018 Annex C, NFPA 72:2022 Annex A\n");
    printf("======================================================================\n\n");

    /* ?? Area Definition ?????????????????????????????????????????????????? */
    double area_width  = 20.0;  /* 20m x 20m process skid */
    double area_depth  = 20.0;
    double cell_size   = 0.5;   /* 0.5m grid resolution */
    int nx = (int)(area_width / cell_size);   /* 40 cells */
    int ny = (int)(area_depth / cell_size);   /* 40 cells */

    printf("Protected Area: %.0f x %.0f m\n", area_width, area_depth);
    printf("Grid: %d x %d cells (%.1f m resolution)\n\n", nx, ny, cell_size);

    /* ?? Coverage Grid ???????????????????????????????????????????????????? */
    fgs_coverage_grid_t grid;
    coverage_grid_init(&grid, 0.0, 0.0, cell_size, nx, ny, 1.0);
    printf("Coverage grid allocated: %d cells\n\n", grid.n_grid);

    /* ?? Detection Model ?????????????????????????????????????????????????? */
    fgs_detection_model_t model;
    memset(&model, 0, sizeof(model));
    model.detection_factor = 0.98;
    model.range_decay = 2.0;
    model.oblique_factor = 0.3;
    model.fire_size_exponent = 1.5;

    printf("Detection Model: k=%.2f, range_decay=%.1f, oblique_factor=%.1f\n\n",
           model.detection_factor, model.range_decay, model.oblique_factor);

    /* ?? Manual Detector Placement ???????????????????????????????????????? */
    printf("--- Manual Detector Placement ??\n");

    /* Place 4 flame detectors at corners */
    fgs_detector_t manual_dets[4];
    double positions[4][3] = {
        {5.0, 5.0, 6.0},
        {15.0, 5.0, 6.0},
        {5.0, 15.0, 6.0},
        {15.0, 15.0, 6.0}
    };

    for (int i = 0; i < 4; i++) {
        detector_init(&manual_dets[i], DET_FLAME_UV_IR, 300 + i);
        detector_set_position(&manual_dets[i],
                              positions[i][0], positions[i][1], positions[i][2],
                              0.0, -45.0);
        detector_set_coverage(&manual_dets[i], 90.0, 80.0, 12.0, 5.0);
        printf("  Detector %d: Flame UV/IR at (%.0f, %.0f, %.0f), range %.0fm\n",
               i, positions[i][0], positions[i][1], positions[i][2],
               manual_dets[i].coverage.max_range);
    }
    printf("\n");

    /* ?? Coverage Evaluation ??????????????????????????????????????????????? */
    printf("--- Coverage Evaluation (Manual Placement) ---\n");
    coverage_grid_evaluate_all(&grid, manual_dets, 4, &model);

    fgs_coverage_stats_t stats;
    coverage_compute_statistics(&grid, &stats);

    printf("  Mean coverage:       %.3f\n", stats.mean_coverage);
    printf("  Min coverage:        %.3f\n", stats.min_coverage);
    printf("  Area covered >=90%%:  %.1f%%\n", stats.area_covered_90pct * 100.0);
    printf("  Area covered >=99%%:  %.1f%%\n", stats.area_covered_99pct * 100.0);
    printf("  Coverage uniformity: %.3f (std dev)\n\n", stats.coverage_uniformity);

    /* ?? Blind Spot Analysis ??????????????????????????????????????????????? */
    double worst_x, worst_y, worst_p;
    coverage_find_worst_point(&grid, &worst_x, &worst_y, &worst_p);
    printf("  Worst point: (%.1f, %.1f) ? P_det = %.3f\n",
           worst_x, worst_y, worst_p);

    int adequate = coverage_is_adequate(&stats, 0.90, 0.90);
    printf("  Coverage adequate per NFPA 72: %s\n\n",
           adequate ? "YES" : "NO ? need more detectors");

    /* ?? Optimized Detector Placement ????????????????????????????????????? */
    printf("--- Coverage-Optimized Detector Placement ---\n");

    int n_candidates = 36; /* 6x6 grid of candidate positions */
    double *cand_x = (double *)malloc((size_t)n_candidates * sizeof(double));
    double *cand_y = (double *)malloc((size_t)n_candidates * sizeof(double));
    double *cand_z = (double *)malloc((size_t)n_candidates * sizeof(double));

    int idx = 0;
    for (int j = 0; j < 6; j++) {
        for (int i = 0; i < 6; i++) {
            cand_x[idx] = 1.0 + i * 3.6;
            cand_y[idx] = 1.0 + j * 3.6;
            cand_z[idx] = 6.0;
            idx++;
        }
    }

    /* Optimize 6 detectors */
    int n_opt = 6;
    double *opt_x = (double *)calloc((size_t)n_opt, sizeof(double));
    double *opt_y = (double *)calloc((size_t)n_opt, sizeof(double));
    double *opt_z = (double *)calloc((size_t)n_opt, sizeof(double));

    coverage_optimize_placement(&grid, n_opt, cand_x, cand_y, cand_z,
                                 n_candidates, &model, opt_x, opt_y, opt_z);

    printf("  Optimized %d detector positions:\n", n_opt);
    for (int i = 0; i < n_opt; i++) {
        printf("    Detector %d: (%.1f, %.1f, %.1f)\n",
               i, opt_x[i], opt_y[i], opt_z[i]);
    }
    printf("\n");

    /* ?? Re-evaluate with optimized positions ?????????????????????????????? */
    fgs_detector_t *opt_dets = (fgs_detector_t *)calloc((size_t)n_opt,
                                                         sizeof(fgs_detector_t));
    for (int i = 0; i < n_opt; i++) {
        detector_init(&opt_dets[i], DET_FLAME_UV_IR, 400 + i);
        detector_set_position(&opt_dets[i], opt_x[i], opt_y[i], opt_z[i],
                              0.0, -45.0);
        detector_set_coverage(&opt_dets[i], 90.0, 80.0, 12.0, 5.0);
    }

    fgs_coverage_grid_t grid2;
    coverage_grid_init(&grid2, 0.0, 0.0, cell_size, nx, ny, 1.0);
    coverage_grid_evaluate_all(&grid2, opt_dets, n_opt, &model);

    fgs_coverage_stats_t stats2;
    coverage_compute_statistics(&grid2, &stats2);

    printf("--- Optimized Coverage Results ---\n");
    printf("  Mean coverage:       %.3f (was %.3f)\n",
           stats2.mean_coverage, stats.mean_coverage);
    printf("  Min coverage:        %.3f (was %.3f)\n",
           stats2.min_coverage, stats.min_coverage);
    printf("  Area covered >=90%%:  %.1f%% (was %.1f%%)\n",
           stats2.area_covered_90pct * 100.0,
           stats.area_covered_90pct * 100.0);

    adequate = coverage_is_adequate(&stats2, 0.90, 0.90);
    printf("  Coverage adequate per NFPA 72: %s\n\n",
           adequate ? "YES ?" : "NO");

    /* ?? Detector Overlap (for CCF estimation) ???????????????????????????? */
    printf("--- Detector Overlap Matrix (CCF Analysis) ---\n");
    double *overlap = (double *)calloc((size_t)(n_opt * n_opt), sizeof(double));
    coverage_compute_overlap_matrix(opt_dets, n_opt, &model, overlap);

    for (int i = 0; i < n_opt; i++) {
        printf("  Det %d: ", i);
        for (int j = 0; j < n_opt; j++) {
            printf("%.2f ", overlap[i * n_opt + j]);
        }
        printf("\n");
    }

    /* ?? Cleanup ?????????????????????????????????????????????????????????? */
    free(overlap);
    free(opt_dets);
    free(opt_x); free(opt_y); free(opt_z);
    free(cand_x); free(cand_y); free(cand_z);
    coverage_grid_free(&grid);
    coverage_grid_free(&grid2);

    printf("\n======================================================================\n");
    printf("  RESULT: Coverage analysis complete. Optimized placement achieves\n");
    printf("          %.1f%% area coverage at P_det >= 90%%.\n",
           stats2.area_covered_90pct * 100.0);
    printf("======================================================================\n");

    return 0;
}
