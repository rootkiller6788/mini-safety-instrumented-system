/*
 * sis_pst_partial_stroke.h ? Partial Stroke Testing
 * Reference: ISA-TR96.05.01:2012, IEC 61508-6:2010 B.3.2.5
 *
 * Partial Stroke Testing (PST) partially exercises a final element
 * (typically a valve) without fully interrupting the process. Typically
 * 10-20% of full stroke travel, enough to detect stiction and some
 * mechanical degradation while maintaining process continuity.
 *
 * Key benefits:
 *   - Increases diagnostic coverage between full proof tests
 *   - Reduces effective PFD_avg without increasing full test frequency
 *   - Detects dangerous failures earlier
 *   - Reduces demand on full proof test resources
 *
 * Limitations:
 *   - Does not detect all failure modes (e.g., seat leakage)
 *   - Requires smart positioners with PST capability
 *   - May cause process disturbance if not properly tuned
 */
#ifndef SIS_PST_PARTIAL_STROKE_H
#define SIS_PST_PARTIAL_STROKE_H

#include "sis_prooftest_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* PST Configuration for a valve actuator */
typedef struct {
    double    pst_travel_percent;    /* Valve travel during PST [0-100] */
    double    pst_ramp_rate;         /* Ramp rate [%/s] */
    double    pst_dwell_time_s;      /* Dwell at PST position [s] */
    double    pst_interval_h;        /* Interval between PSTs [h] */
    double    pst_dc_achieved;       /* Diagnostic coverage from PST [0-1] */
    int       pst_enabled;           /* 1 if PST functionality active */
    int       pst_on_failure_action; /* 1=go to safe state on PST fail */
    char      valve_tag[64];         /* Associated valve tag */
} sis_pst_config_t;

/* PST Analysis Result */
typedef struct {
    double    effective_pfd_with_pst;
    double    effective_pfd_without_pst;
    double    pfd_reduction_percent;
    double    equivalent_ti_reduction_h;
    double    pst_detection_probability;
    double    mean_time_to_detect_h;
    int       pst_economically_justified;
    double    annual_saving_usd;
} sis_pst_analysis_t;

/* PST Trend Data (for condition monitoring) */
typedef struct {
    double    timestamp_h;
    double    breakaway_pressure_bar;
    double    stroke_time_s;
    double    hysteresis_percent;
    double    overshoot_percent;
    int       anomaly_detected;
} sis_pst_trend_point_t;

/* PST Trend History */
#define PST_TREND_MAX_POINTS 1000
typedef struct {
    sis_pst_trend_point_t points[PST_TREND_MAX_POINTS];
    int    n_points;
    double trend_start_h;
    double trend_end_h;
    double breakaway_slope;
    double stroke_time_slope;
    int    maintenance_recommended;
    int    degradation_detected;
    double remaining_life_estimate_h;
} sis_pst_trend_t;

/* API */
void   pst_config_init(sis_pst_config_t *cfg, const char *valve_tag);
double pst_calc_diagnostic_coverage(double travel_percent,
                                      double breakaway_threshold,
                                      double max_torque_available);
double pst_calc_effective_pfd(double lambda_du, double ti_full_h,
                                double pst_interval_h, double pst_dc,
                                double beta, sis_voting_arch_t arch);
double pst_calc_detection_probability(double pst_dc, double lambda_du,
                                        double pst_interval_h);
double pst_calc_equivalent_ti(double pfd_target, double lambda_du,
                                double pst_dc, double pst_interval_h);
double pst_optimize_interval(double lambda_du, double pfd_target,
                               double pst_dc, double *out_effective_pfd);
void   pst_analyze(sis_pst_analysis_t *analysis,
                    double lambda_du, double ti_full_h,
                    double pst_interval_h, double pst_dc,
                    double beta, sis_voting_arch_t arch);
void   pst_trend_init(sis_pst_trend_t *trend);
int    pst_trend_add_point(sis_pst_trend_t *trend,
                             const sis_pst_trend_point_t *point);
void   pst_trend_analyze(sis_pst_trend_t *trend);
double pst_trend_predict_failure(const sis_pst_trend_t *trend,
                                   double threshold_value);
double pst_cost_benefit(double annual_full_test_cost,
                          double pst_annual_cost,
                          double pfd_reduction,
                          double cost_per_dangerous_failure,
                          double demand_rate);
int    pst_validate_config(const sis_pst_config_t *cfg);

#ifdef __cplusplus
}
#endif

#endif /* SIS_PST_PARTIAL_STROKE_H */
