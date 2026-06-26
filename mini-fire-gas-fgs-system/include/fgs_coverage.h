/*
 * fgs_coverage.h ? Detector Coverage Analysis and Placement Optimization
 * Reference: NFPA 72:2022 Annex A (Detector Spacing)
 *            ISA TR 84.00.07:2018 Annex C (Coverage Mapping)
 *            SFPE Handbook of Fire Protection Engineering, 5th Ed.
 *
 * Coverage is the probability that a fire or gas release of a given size
 * at any point in the protected area will be detected. It is the most
 * fundamental FGS design parameter ? inadequate coverage means even
 * perfectly functioning detectors will miss events.
 *
 * Key coverage concepts:
 *   1. Geometric coverage: FOV cone intersection with protected surfaces
 *   2. Overlap: fraction of area covered by multiple detectors
 *   3. Detection probability map: P(detect | fire at x,y) across area
 *   4. Coverage gap analysis: areas P(detect) < threshold
 *   5. Detector placement optimization: maximize coverage with N detectors
 */

#ifndef FGS_COVERAGE_H
#define FGS_COVERAGE_H

#include "fgs_detector.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Coverage Grid ?????????????????????????????????????????????????????????? */
typedef struct {
    double      origin_x, origin_y;   /* Grid origin [m] */
    double      cell_size;            /* Grid resolution [m] */
    int         nx, ny;               /* Number of cells in x and y */
    double      z_eval;               /* Evaluation height [m] */
    double      *probability;         /* Grid: P(detection at cell i,j) [0-1] */
    int         n_grid;               /* Total cells = nx * ny */
} fgs_coverage_grid_t;

/* ?? Coverage Statistics ???????????????????????????????????????????????????? */
typedef struct {
    double      mean_coverage;         /* Average P(detection) across area */
    double      min_coverage;          /* Minimum P(detection) anywhere */
    double      area_covered_90pct;    /* Fraction of area with P_det > 0.9 */
    double      area_covered_99pct;    /* Fraction of area with P_det > 0.99 */
    double      max_gap_area;          /* Largest contiguous uncovered area [m?] */
    double      overlap_factor;        /* Average number of detectors covering a point */
    double      coverage_uniformity;   /* Standard deviation of P_det */
} fgs_coverage_stats_t;

/* ?? Detection Probability Model ???????????????????????????????????????????? */
typedef struct {
    double      detection_factor;      /* k: detector sensitivity scaling */
    double      fire_size_exponent;    /* n: fire size exponent in P = 1-exp(-k*Q^n) */
    double      range_decay;           /* alpha: detection probability decays with r^alpha */
    double      oblique_factor;        /* cos(theta)^beta: off-axis sensitivity loss */
    double      obscuration_coeff;     /* Smoke attenuation per meter [m??] */
} fgs_detection_model_t;

/* ??? Coverage API ?????????????????????????????????????????????????????????? */

/**
 * coverage_grid_init ? Allocate and initialize a coverage evaluation grid.
 * Complexity: O(nx*ny). The caller must call coverage_grid_free() to release memory.
 *
 * @param grid         Grid to initialize (caller-allocated struct)
 * @param origin_x,y   Lower-left corner of evaluation area [m]
 * @param cell_size    Grid resolution [m] (e.g., 0.5 for 0.5m cells)
 * @param nx, ny       Number of cells in x and y
 * @param z_eval       Evaluation height (floor height) [m]
 */
void coverage_grid_init(fgs_coverage_grid_t *grid, double origin_x,
                         double origin_y, double cell_size, int nx, int ny,
                         double z_eval);

/**
 * coverage_grid_free ? Release memory allocated for a coverage grid.
 * Complexity: O(1).
 */
void coverage_grid_free(fgs_coverage_grid_t *grid);

/**
 * coverage_grid_evaluate_detector ? Evaluate detection probability of a single
 * detector across the entire grid.
 * Uses a geometric detection probability model:
 *   P = cd * exp(-r?/(2*??)) where ? depends on FOV and range.
 * Each cell's probability is updated as max(existing, P_from_this_detector).
 * Complexity: O(nx*ny).
 *
 * @param grid     Coverage grid
 * @param det      Detector to evaluate
 * @param model    Detection probability model parameters
 */
void coverage_grid_evaluate_detector(fgs_coverage_grid_t *grid,
                                      const fgs_detector_t *det,
                                      const fgs_detection_model_t *model);

/**
 * coverage_grid_evaluate_all ? Evaluate all detectors across the grid.
 * Combines detection probabilities using independent failure assumption:
 *   P_combined = 1 - ?(1 - P_i)
 * Complexity: O(K * nx * ny) where K = number of detectors.
 *
 * @param grid         Coverage grid
 * @param detectors    Array of all detectors
 * @param n_detectors  Number of detectors
 * @param model        Detection model
 */
void coverage_grid_evaluate_all(fgs_coverage_grid_t *grid,
                                 const fgs_detector_t *detectors,
                                 int n_detectors,
                                 const fgs_detection_model_t *model);

/**
 * coverage_compute_statistics ? Compute coverage statistics from a populated grid.
 * Complexity: O(nx*ny).
 *
 * @param grid    Evaluated coverage grid
 * @param stats   Statistics output (caller-allocated)
 */
void coverage_compute_statistics(const fgs_coverage_grid_t *grid,
                                  fgs_coverage_stats_t *stats);

/**
 * coverage_find_worst_point ? Find the grid cell with lowest detection probability.
 * Useful for identifying coverage blind spots.
 * Complexity: O(nx*ny).
 *
 * @param grid    Evaluated grid
 * @param x_out   X coordinate of worst point [m]
 * @param y_out   Y coordinate of worst point [m]
 * @param p_out   Probability at worst point
 */
void coverage_find_worst_point(const fgs_coverage_grid_t *grid,
                                double *x_out, double *y_out, double *p_out);

/**
 * coverage_is_adequate ? Check if coverage meets acceptance criteria.
 * Per NFPA 72: Typically >95% area covered at P_det ? 0.90.
 * For SIL-rated systems, higher requirements may apply.
 * Complexity: O(1) (uses pre-computed stats).
 *
 * @param stats              Coverage statistics
 * @param min_area_coverage  Minimum fraction of area that must be covered [0-1]
 * @param min_p_detection    Probability threshold for "covered" [0-1]
 * @return                   1 if adequate, 0 if insufficient
 */
int coverage_is_adequate(const fgs_coverage_stats_t *stats,
                           double min_area_coverage, double min_p_detection);

/**
 * coverage_optimize_placement ? Greedy placement optimization.
 * Place N detectors to maximize mean coverage. At each step, place
 * the detector at the location that adds the most new coverage.
 * Complexity: O(N * K * nx * ny) where K = candidate locations.
 *
 * @param grid            Coverage grid (will be used as workspace)
 * @param n_detectors     Number of detectors to place
 * @param candidate_x     Array of candidate X positions [m]
 * @param candidate_y     Array of candidate Y positions [m]
 * @param candidate_z     Array of candidate Z positions [m]
 * @param n_candidates    Number of candidate positions
 * @param model           Detection model
 * @param selected_x,y,z  Output: optimal positions (caller-allocated, n_detectors each)
 */
void coverage_optimize_placement(const fgs_coverage_grid_t *grid,
                                  int n_detectors,
                                  const double *candidate_x,
                                  const double *candidate_y,
                                  const double *candidate_z,
                                  int n_candidates,
                                  const fgs_detection_model_t *model,
                                  double *selected_x,
                                  double *selected_y,
                                  double *selected_z);

/**
 * coverage_compute_overlap_matrix ? Compute pairwise overlap between detectors.
 * Overlap O_ij = area covered by both i and j / max(area_i, area_j).
 * Complexity: O(K?). Useful for CCF beta estimation.
 *
 * @param detectors     Array of detectors
 * @param n_detectors   Number of detectors
 * @param model         Detection model
 * @param overlap_out   Output matrix (caller-allocated, n?n doubles)
 */
void coverage_compute_overlap_matrix(const fgs_detector_t *detectors,
                                      int n_detectors,
                                      const fgs_detection_model_t *model,
                                      double *overlap_out);

/**
 * coverage_grid_worst_case ? Compute worst-case coverage (all detectors
 * in one zone failed) for SIL availability analysis.
 * Complexity: O(K * nx * ny).
 *
 * @param grid          Coverage grid (workspace, will be modified)
 * @param detectors     All detectors
 * @param n_all         Total detectors
 * @param exclude_ids   Detector IDs to exclude (simulating failures)
 * @param n_exclude     Number to exclude
 * @param model         Detection model
 * @param worst_p_out   Worst probability after exclusions
 */
void coverage_grid_worst_case(fgs_coverage_grid_t *grid,
                               const fgs_detector_t *detectors, int n_all,
                               const int *exclude_ids, int n_exclude,
                               const fgs_detection_model_t *model,
                               double *worst_p_out);

#ifdef __cplusplus
}
#endif

#endif /* FGS_COVERAGE_H */
