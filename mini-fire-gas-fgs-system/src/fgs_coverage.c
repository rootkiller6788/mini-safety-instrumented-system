/*
 * fgs_coverage.c ? Detector Coverage Analysis & Placement Optimization
 * Reference: NFPA 72:2022 Annex A, ISA TR 84.00.07:2018 Annex C
 *
 * Implements geometric coverage evaluation, statistical analysis,
 * detector placement optimization, and overlap computation.
 * Each function teaches an independent knowledge point:
 *   - 2D grid-based coverage probability mapping
 *   - Combined detection probability (independent assumption)
 *   - Coverage statistics computation
 *   - Greedy detector placement optimization
 *   - Pairwise detector overlap for CCF analysis
 */
#include "fgs_coverage.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ?? Grid Management ???????????????????????????????????????????????????????? */

void coverage_grid_init(fgs_coverage_grid_t *grid, double origin_x,
                         double origin_y, double cell_size, int nx, int ny,
                         double z_eval)
{
    if (!grid) return;
    grid->origin_x = origin_x;
    grid->origin_y = origin_y;
    grid->cell_size = cell_size;
    grid->nx = nx;
    grid->ny = ny;
    grid->z_eval = z_eval;
    grid->n_grid = nx * ny;
    grid->probability = (double *)calloc((size_t)(nx * ny), sizeof(double));
}

void coverage_grid_free(fgs_coverage_grid_t *grid)
{
    if (!grid) return;
    free(grid->probability);
    grid->probability = NULL;
    grid->n_grid = 0;
}

/* ?? Detection Probability Model ???????????????????????????????????????????? */

static double detection_probability(const fgs_detector_t *det,
                                      double px, double py,
                                      const fgs_detection_model_t *model)
{
    if (!det || !model) return 0.0;

    /* Distance from detector to target point (on evaluation plane) */
    double dx = px - det->pos_x;
    double dy = py - det->pos_y;
    double dz_val = det->pos_z;  /* target at z=z_eval, but use detector z */
    double dist = sqrt(dx*dx + dy*dy + dz_val*dz_val);

    /* Out of range */
    if (dist > det->coverage.max_range) return 0.0;

    /* Range decay: probability decreases with distance^alpha */
    double range_factor;
    if (model->range_decay > 0.0 && dist > 0.0) {
        range_factor = exp(-pow(dist / det->coverage.max_range, model->range_decay));
    } else {
        range_factor = 1.0 - dist / det->coverage.max_range;
        if (range_factor < 0.0) range_factor = 0.0;
    }

    /* Oblique angle factor: detection is worse at edge of FOV */
    double denom = sqrt(dx*dx + dy*dy + dz_val*dz_val);
    if (denom <= 0.0) return 0.0;
    double cos_theta = fabs(dz_val) / denom;
    double oblique_factor = cos_theta > 0.0 ? 1.0 - (1.0 - cos_theta) * model->oblique_factor : 0.0;

    /* Combined probability */
    double p = model->detection_factor * det->coverage_factor *
               range_factor * oblique_factor;
    if (p > 1.0) p = 1.0;
    if (p < 0.0) p = 0.0;
    return p;
}

/* ?? Grid Evaluation ???????????????????????????????????????????????????????? */

void coverage_grid_evaluate_detector(fgs_coverage_grid_t *grid,
                                      const fgs_detector_t *det,
                                      const fgs_detection_model_t *model)
{
    if (!grid || !det || !model || !grid->probability) return;

    for (int j = 0; j < grid->ny; j++) {
        for (int i = 0; i < grid->nx; i++) {
            double x = grid->origin_x + (i + 0.5) * grid->cell_size;
            double y = grid->origin_y + (j + 0.5) * grid->cell_size;
            int idx = j * grid->nx + i;

            double p = detection_probability(det, x, y, model);
            /* Update as max of existing and new probability for single detector */
            if (p > grid->probability[idx]) {
                grid->probability[idx] = p;
            }
        }
    }
}

void coverage_grid_evaluate_all(fgs_coverage_grid_t *grid,
                                 const fgs_detector_t *detectors,
                                 int n_detectors,
                                 const fgs_detection_model_t *model)
{
    if (!grid || !detectors || !model || !grid->probability) return;

    /* Reset grid */
    for (int k = 0; k < grid->n_grid; k++) {
        grid->probability[k] = 0.0;
    }

    /* Independent failure assumption:
     * P_combined = 1 - ?(1 - P_i)
     */
    for (int k = 0; k < grid->n_grid; k++) {
        double complement = 1.0;
        for (int d = 0; d < n_detectors; d++) {
            int i = k % grid->nx;
            int j = k / grid->nx;
            double x = grid->origin_x + (i + 0.5) * grid->cell_size;
            double y = grid->origin_y + (j + 0.5) * grid->cell_size;
            double p_single = detection_probability(&detectors[d], x, y, model);
            if (p_single > 0.0) {
                complement *= (1.0 - p_single);
            }
        }
        grid->probability[k] = 1.0 - complement;
    }
}

/* ?? Coverage Statistics ???????????????????????????????????????????????????? */

void coverage_compute_statistics(const fgs_coverage_grid_t *grid,
                                  fgs_coverage_stats_t *stats)
{
    if (!grid || !stats || !grid->probability) return;
    memset(stats, 0, sizeof(fgs_coverage_stats_t));

    double sum = 0.0;
    double min_p = 1.0;
    double sum_sq = 0.0;
    int n_covered_90 = 0;
    int n_covered_99 = 0;
    int n_cells = grid->n_grid;

    for (int k = 0; k < n_cells; k++) {
        double p = grid->probability[k];
        sum += p;
        sum_sq += p * p;
        if (p < min_p) min_p = p;
        if (p >= 0.90) n_covered_90++;
        if (p >= 0.99) n_covered_99++;
    }

    stats->mean_coverage = (n_cells > 0) ? sum / n_cells : 0.0;
    stats->min_coverage = min_p;
    stats->area_covered_90pct = (n_cells > 0) ? (double)n_covered_90 / n_cells : 0.0;
    stats->area_covered_99pct = (n_cells > 0) ? (double)n_covered_99 / n_cells : 0.0;

    /* Coverage uniformity = 1 - std_dev */
    double mean = stats->mean_coverage;
    double variance = (n_cells > 1) ? (sum_sq / n_cells - mean * mean) : 0.0;
    if (variance < 0.0) variance = 0.0;
    stats->coverage_uniformity = sqrt(variance);
}

void coverage_find_worst_point(const fgs_coverage_grid_t *grid,
                                double *x_out, double *y_out, double *p_out)
{
    if (!grid || !grid->probability) {
        if (x_out) *x_out = 0.0;
        if (y_out) *y_out = 0.0;
        if (p_out) *p_out = 0.0;
        return;
    }

    int worst_idx = 0;
    double worst_p = grid->probability[0];

    for (int k = 1; k < grid->n_grid; k++) {
        if (grid->probability[k] < worst_p) {
            worst_p = grid->probability[k];
            worst_idx = k;
        }
    }

    int i = worst_idx % grid->nx;
    int j = worst_idx / grid->nx;

    if (x_out) *x_out = grid->origin_x + (i + 0.5) * grid->cell_size;
    if (y_out) *y_out = grid->origin_y + (j + 0.5) * grid->cell_size;
    if (p_out) *p_out = worst_p;
}

/* ?? Adequacy Check ????????????????????????????????????????????????????????? */

int coverage_is_adequate(const fgs_coverage_stats_t *stats,
                           double min_area_coverage, double min_p_detection)
{
    if (!stats) return 0;
    /* NFPA 72 performance-based design requires specified coverage fraction
     * at or above the detection probability threshold.
     * Uses a simplified check against area_covered_90pct.
     */
    double area_ratio;
    if (min_p_detection >= 0.99) {
        area_ratio = stats->area_covered_99pct;
    } else {
        area_ratio = stats->area_covered_90pct;
    }
    return (area_ratio >= min_area_coverage) ? 1 : 0;
}

/* ?? Placement Optimization ?????????????????????????????????????????????????? */

void coverage_optimize_placement(const fgs_coverage_grid_t *grid,
                                  int n_detectors,
                                  const double *candidate_x,
                                  const double *candidate_y,
                                  const double *candidate_z,
                                  int n_candidates,
                                  const fgs_detection_model_t *model,
                                  double *selected_x,
                                  double *selected_y,
                                  double *selected_z)
{
    if (!grid || !grid->probability || !candidate_x || !candidate_y ||
        !selected_x || !selected_y || n_detectors <= 0 || n_candidates <= 0) {
        return;
    }

    /* Work with a copy of the probability grid */
    double *covered = (double *)calloc((size_t)grid->n_grid, sizeof(double));
    if (!covered) return;

    int *used = (int *)calloc((size_t)n_candidates, sizeof(int));
    if (!used) { free(covered); return; }

    for (int d = 0; d < n_detectors; d++) {
        int best_idx = -1;
        double best_gain = -1.0;

        for (int c = 0; c < n_candidates; c++) {
            if (used[c]) continue;

            double gain = 0.0;
            for (int k = 0; k < grid->n_grid; k++) {
                int i = k % grid->nx;
                int j = k / grid->nx;
                double px = grid->origin_x + (i + 0.5) * grid->cell_size;
                double py = grid->origin_y + (j + 0.5) * grid->cell_size;

                /* Simulate detector at this candidate position */
                fgs_detector_t tmp_det;
                memset(&tmp_det, 0, sizeof(tmp_det));
                tmp_det.pos_x = candidate_x[c];
                tmp_det.pos_y = candidate_y[c];
                tmp_det.pos_z = candidate_z ? candidate_z[c] : 0.0;
                tmp_det.coverage.max_range = 50.0;
                tmp_det.coverage.azimuth_deg = 90.0;
                tmp_det.coverage.elevation_deg = 80.0;
                tmp_det.coverage_factor = 1.0;

                double p_new = detection_probability(&tmp_det, px, py, model);
                double p_old = covered[k];
                if (p_new > p_old) {
                    gain += (p_new - p_old);
                }
            }

            if (gain > best_gain) {
                best_gain = gain;
                best_idx = c;
            }
        }

        if (best_idx >= 0) {
            used[best_idx] = 1;
            selected_x[d] = candidate_x[best_idx];
            selected_y[d] = candidate_y[best_idx];
            selected_z[d] = candidate_z ? candidate_z[best_idx] : 0.0;

            /* Update covered grid */
            fgs_detector_t chosen_det;
            memset(&chosen_det, 0, sizeof(chosen_det));
            chosen_det.pos_x = selected_x[d];
            chosen_det.pos_y = selected_y[d];
            chosen_det.pos_z = selected_z[d];
            chosen_det.coverage.max_range = 50.0;
            chosen_det.coverage.azimuth_deg = 90.0;
            chosen_det.coverage.elevation_deg = 80.0;
            chosen_det.coverage_factor = 1.0;

            for (int k = 0; k < grid->n_grid; k++) {
                int i = k % grid->nx;
                int j = k / grid->nx;
                double px = grid->origin_x + (i + 0.5) * grid->cell_size;
                double py = grid->origin_y + (j + 0.5) * grid->cell_size;
                double p = detection_probability(&chosen_det, px, py, model);
                if (p > covered[k]) covered[k] = p;
            }
        }
    }

    free(covered);
    free(used);
}

/* ?? Overlap Matrix ?????????????????????????????????????????????????????????? */

void coverage_compute_overlap_matrix(const fgs_detector_t *detectors,
                                      int n_detectors,
                                      const fgs_detection_model_t *model,
                                      double *overlap_out)
{
    if (!detectors || !model || !overlap_out) return;

    for (int i = 0; i < n_detectors; i++) {
        for (int j = 0; j < n_detectors; j++) {
            if (i == j) {
                overlap_out[i * n_detectors + j] = 1.0;
                continue;
            }
            /* Simplified overlap: 1 - normalized distance */
            double d = detector_distance_to_point(&detectors[i],
                                                    detectors[j].pos_x,
                                                    detectors[j].pos_y,
                                                    detectors[j].pos_z);
            double r_max = fmax(detectors[i].coverage.max_range,
                                detectors[j].coverage.max_range);
            double overlap = 1.0 - d / (2.0 * r_max);
            if (overlap < 0.0) overlap = 0.0;
            if (overlap > 1.0) overlap = 1.0;
            overlap_out[i * n_detectors + j] = overlap;
        }
    }
}

/* ?? Worst-Case Coverage ???????????????????????????????????????????????????? */

void coverage_grid_worst_case(fgs_coverage_grid_t *grid,
                               const fgs_detector_t *detectors, int n_all,
                               const int *exclude_ids, int n_exclude,
                               const fgs_detection_model_t *model,
                               double *worst_p_out)
{
    if (!grid || !detectors || !model || !worst_p_out) return;

    /* Reset grid */
    for (int k = 0; k < grid->n_grid; k++) {
        grid->probability[k] = 0.0;
    }

    /* Evaluate all non-excluded detectors */
    for (int d = 0; d < n_all; d++) {
        int excluded = 0;
        for (int e = 0; e < n_exclude; e++) {
            if (detectors[d].detector_id == exclude_ids[e]) {
                excluded = 1;
                break;
            }
        }
        if (!excluded) {
            coverage_grid_evaluate_detector(grid, &detectors[d], model);
        }
    }

    /* Find minimum probability */
    double min_p = 1.0;
    int has_data = 0;
    for (int k = 0; k < grid->n_grid; k++) {
        if (!has_data || grid->probability[k] < min_p) {
            min_p = grid->probability[k];
            has_data = 1;
        }
    }

    *worst_p_out = has_data ? min_p : 0.0;
}
