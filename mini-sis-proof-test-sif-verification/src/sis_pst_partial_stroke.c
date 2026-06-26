/*
 * sis_pst_partial_stroke.c ? Partial Stroke Testing Implementation
 * Reference: ISA-TR96.05.01:2012, IEC 61508-6:2010 B.3.2.5
 *
 * Implements PST diagnostic coverage modeling, effective PFD
 * calculation with PST benefit, PST interval optimization,
 * cost-benefit analysis, and PST trend monitoring for
 * predictive maintenance.
 *
 * Partial Stroke Testing is a key technology for extending
 * full proof test intervals while maintaining SIL compliance.
 * By partially exercising final elements (10-20% stroke),
 * dangerous failures are detected sooner without process
 * interruption.
 */
#include "sis_pst_partial_stroke.h"
#include <math.h>
#include <string.h>

/* ?? Internal Constants ?????????????????????????????????????????????????????? */
#define HOURS_PER_YEAR 8760.0

/* ?? PST Configuration ??????????????????????????????????????????????????????? */

void pst_config_init(sis_pst_config_t *cfg, const char *valve_tag)
{
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    if (valve_tag) {
        strncpy(cfg->valve_tag, valve_tag, sizeof(cfg->valve_tag) - 1);
        cfg->valve_tag[sizeof(cfg->valve_tag) - 1] = '\0';
    }
    cfg->pst_travel_percent   = 15.0;
    cfg->pst_ramp_rate        = 5.0;
    cfg->pst_dwell_time_s     = 2.0;
    cfg->pst_interval_h       = 720.0;  /* 1 month default */
    cfg->pst_dc_achieved      = 0.70;
    cfg->pst_enabled          = 1;
    cfg->pst_on_failure_action = 1;
}

/* ?? PST Diagnostic Coverage ????????????????????????????????????????????????? */

double pst_calc_diagnostic_coverage(double travel_percent,
                                      double breakaway_threshold,
                                      double max_torque_available)
{
    /*
     * Model the diagnostic coverage achieved by PST.
     *
     * PST detects failures by measuring:
     *   - Breakaway pressure (stiction detection)
     *   - Stroke time (friction, obstruction)
     *   - Position vs command (linkage, feedback)
     *   - Actuator pressure profile (leaks, spring degradation)
     *
     * DC model: a function of travel percentage and actuator capability.
     *
     * DC(travel%) = DC_max ? [1 - exp(-k ? travel%)]
     *
     * where k is a sensitivity parameter depending on the valve design.
     *
     * Typical DC achievable:
     *   - 10% travel: DC ? 50-60%
     *   - 15% travel: DC ? 60-70%
     *   - 20% travel: DC ? 70-80%
     *
     * Beyond ~30% travel, DC plateaus because remaining failure modes
     * (seat leakage, full stroke friction) require full stroke to detect.
     *
     * Reference: Summers (2006), "Partial Stroke Testing of
     *   Emergency Shutdown Valves."
     */
    if (travel_percent < 0.0) travel_percent = 0.0;
    if (travel_percent > 100.0) travel_percent = 100.0;

    /* Maximum achievable DC through PST */
    double dc_max = 0.85;  /* Cannot detect seat leakage, internal corrosion */

    /* Sensitivity: higher available torque ? better detection */
    double torque_margin = max_torque_available / breakaway_threshold;
    if (breakaway_threshold <= 0.0) torque_margin = 1.0;
    double k = 0.08 * torque_margin;
    if (k > 0.20) k = 0.20;

    double dc = dc_max * (1.0 - exp(-k * travel_percent));

    /* Clamp to physical limits */
    if (dc < 0.0) dc = 0.0;
    if (dc > dc_max) dc = dc_max;

    return dc;
}

/* ?? Effective PFD with PST ?????????????????????????????????????????????????? */

double pst_calc_effective_pfd(double lambda_du, double ti_full_h,
                                double pst_interval_h, double pst_dc,
                                double beta, sis_voting_arch_t arch)
{
    /*
     * Compute effective PFD_avg when PST is applied between full proof tests.
     *
     * PST acts as an intermediate diagnostic layer:
     *   - Between PSTs: PFD follows ??t/2 (like 1oo1)
     *   - PST detects fraction DC_pst of dangerous failures
     *   - PST resets the PFD for detected failures
     *   - Undetected failures continue accumulating
     *
     * Effective PFD model:
     *   PFD_eff = PFD_full_base ? (1 - DC_pst_effective)
     *
     * where DC_pst_effective = PST_dc ? (1 - exp(-n_pst_in_ti))
     *   n_pst_in_ti = TI_full / PST_interval
     *
     * This is a simplified model. More accurate analysis requires
     * Markov modeling of the four states:
     *   (OK, Failed-Detected-by-PST, Failed-Undetected, Failed-Detected-by-Full-Test)
     */
    if (lambda_du <= 0.0 || ti_full_h <= 0.0) return 0.0;
    if (pst_interval_h <= 0.0 || pst_dc <= 0.0) {
        return prooftest_calc_pfd(arch, lambda_du, ti_full_h, beta);
    }

    double pfd_full = prooftest_calc_pfd(arch, lambda_du, ti_full_h, beta);

    /* Number of PSTs per full proof test interval */
    double n_pst = ti_full_h / pst_interval_h;
    double pst_detection = 1.0 - exp(-pst_dc * n_pst);
    double dc_effective = pst_detection;

    /* Effective PFD: failures that escape both PST and full test */
    double pfd_eff = pfd_full * (1.0 - dc_effective);

    /* But common cause failures are not detected by PST */
    double pfd_cc = beta * lambda_du * ti_full_h / 2.0;
    double pfd_independent = pfd_eff - pfd_cc;
    if (pfd_independent < 0.0) pfd_independent = 0.0;

    return pfd_independent * (1.0 - dc_effective) + pfd_cc;
}

/* ?? PST Detection Probability ??????????????????????????????????????????????? */

double pst_calc_detection_probability(double pst_dc, double lambda_du,
                                        double pst_interval_h)
{
    /*
     * Probability that a dangerous failure is detected by PST
     * before the next demand or full proof test.
     *
     * Detection probability depends on:
     *   - PST diagnostic coverage (what fraction of failures are detectable)
     *   - Failure rate (how quickly failures accumulate)
     *   - PST interval (how frequently we check)
     *
     * Detection probability = 1 - probability(failure occurs AND escapes all PSTs)
     *   = 1 - (1 - pst_dc)^(expected PSTs between failure and demand)
     *
     * For small ?: expected PSTs ? 1/(??PST_interval)
     * For simplicity: P_detect ? PST_dc (conservative, first-order)
     *
     * More precise model:
     *   P_detect = PST_dc ? ??PST_interval / (1 + ??PST_interval)
     */
    (void)pst_interval_h;

    if (lambda_du <= 0.0) return 0.0;
    if (pst_dc <= 0.0) return 0.0;

    /* Mean time between failures in PST interval units */
    double mttf_du = 1.0 / lambda_du;
    double mttf_in_pst_units = mttf_du / pst_interval_h;

    /* Detection probability with multiple PST opportunities */
    return 1.0 - exp(-pst_dc / mttf_in_pst_units);
}

/* ?? Equivalent Proof Test Interval ?????????????????????????????????????????? */

double pst_calc_equivalent_ti(double pfd_target, double lambda_du,
                                double pst_dc, double pst_interval_h)
{
    /*
     * Calculate the equivalent full proof test interval when PST is used.
     *
     * PST reduces effective PFD, which means the full proof test
     * interval can be extended while maintaining the same SIL level.
     *
     * Equivalent TI = base TI / (1 - DC_pst_effective)
     *
     * Example:
     *   - Base TI for SIL 2 without PST: 1 year
     *   - With PST (DC=70%, monthly): effective TI can extend to ~3 years
     *
     * This extension must be justified through the safety lifecycle
     * and documented in the SRS.
     *
     * Practical limits: TI extension beyond 5? is rarely justified
     * due to uncertainty in PST DC estimation.
     */
    if (lambda_du <= 0.0 || pfd_target <= 0.0) return 876000.0;

    /* Base TI without PST */
    double ti_base = 2.0 * pfd_target / lambda_du;

    if (pst_dc <= 0.0 || pst_interval_h <= 0.0) return ti_base;

    /* Effective DC over the test interval */
    double n_pst = ti_base / pst_interval_h;
    double dc_eff = 1.0 - exp(-pst_dc * n_pst);

    /* Extended TI = base TI / (1 - dc_eff) */
    double scale = 1.0 / (1.0 - dc_eff);
    if (scale > 5.0) scale = 5.0;  /* Cap at 5x extension */

    return ti_base * scale;
}

/* ?? PST Interval Optimization ??????????????????????????????????????????????? */

double pst_optimize_interval(double lambda_du, double pfd_target,
                               double pst_dc, double *out_effective_pfd)
{
    /*
     * Find the optimal PST interval that minimizes total cost
     * while maintaining PFD_target.
     *
     * Trade-off:
     *   - More frequent PST: higher cost, lower PFD
     *   - Less frequent PST: lower cost, higher PFD
     *
     * We search for the maximum PST interval that satisfies:
     *   PFD_eff(PST_interval) ? PFD_target
     *
     * This is a constrained optimization problem solved by
     * binary search over PST interval.
     */
    if (lambda_du <= 0.0 || pfd_target <= 0.0) {
        if (out_effective_pfd) *out_effective_pfd = 0.0;
        return 876000.0;
    }
    if (pst_dc <= 0.0) {
        if (out_effective_pfd) *out_effective_pfd = pfd_target;
        return 8760.0;
    }

    /* Binary search for maximum PST interval */
    double lo = 24.0;      /* 1 day minimum */
    double hi = 8760.0;    /* 1 year maximum */
    double optimal = lo;

    double ti_full = 8760.0;  /* Assume 1-year full test interval */

    for (int iter = 0; iter < 40; iter++) {
        double mid = (lo + hi) / 2.0;
        double pfd = pst_calc_effective_pfd(lambda_du, ti_full,
                                             mid, pst_dc, 0.1, VOTE_1OO1);

        if (pfd <= pfd_target) {
            optimal = mid;
            lo = mid;  /* Try longer interval */
        } else {
            hi = mid;  /* Must test more frequently */
        }
    }

    if (out_effective_pfd) {
        *out_effective_pfd = pst_calc_effective_pfd(lambda_du, ti_full,
                                                      optimal, pst_dc,
                                                      0.1, VOTE_1OO1);
    }

    return optimal;
}

/* ?? PST Analysis ????????????????????????????????????????????????????????????? */

void pst_analyze(sis_pst_analysis_t *analysis,
                  double lambda_du, double ti_full_h,
                  double pst_interval_h, double pst_dc,
                  double beta, sis_voting_arch_t arch)
{
    /*
     * Complete PST analysis: compare PFD with and without PST,
     * compute reduction, equivalent TI extension, and economic
     * justification.
     *
     * This is the primary engineering deliverable for PST
     * justification in a safety case.
     */
    if (!analysis) return;
    memset(analysis, 0, sizeof(*analysis));

    analysis->effective_pfd_without_pst =
        prooftest_calc_pfd(arch, lambda_du, ti_full_h, beta);

    analysis->effective_pfd_with_pst =
        pst_calc_effective_pfd(lambda_du, ti_full_h,
                                pst_interval_h, pst_dc, beta, arch);

    if (analysis->effective_pfd_without_pst > 0.0) {
        analysis->pfd_reduction_percent =
            (analysis->effective_pfd_without_pst -
             analysis->effective_pfd_with_pst)
            / analysis->effective_pfd_without_pst * 100.0;
    }

    analysis->equivalent_ti_reduction_h =
        analysis->effective_pfd_without_pst > 0.0
        ? ti_full_h * (1.0 - analysis->pfd_reduction_percent / 100.0)
        : 0.0;

    analysis->pst_detection_probability =
        pst_calc_detection_probability(pst_dc, lambda_du, pst_interval_h);

    analysis->mean_time_to_detect_h =
        analysis->pst_detection_probability > 0.0
        ? pst_interval_h / analysis->pst_detection_probability
        : 876000.0;

    analysis->pst_economically_justified =
        (analysis->pfd_reduction_percent > 10.0) ? 1 : 0;

    analysis->annual_saving_usd = 0.0;  /* Requires cost model input */
}

/* ?? PST Cost-Benefit ???????????????????????????????????????????????????????? */

double pst_cost_benefit(double annual_full_test_cost,
                          double pst_annual_cost,
                          double pfd_reduction,
                          double cost_per_dangerous_failure,
                          double demand_rate)
{
    (void)annual_full_test_cost;  /* Reserved for full test interval extension savings */
    /*
     * Economic analysis of PST implementation.
     *
     * Benefit = demand_rate ? PFD_reduction ? cost_per_failure
     * Net benefit = Benefit - pst_annual_cost
     *
     * If net benefit > 0, PST is economically justified.
     *
     * Additionally, PST may allow extending full proof test intervals,
     * which provides additional savings:
     *   Saving = annual_full_test_cost - (annual_full_test_cost / extension_factor)
     */
    double safety_benefit = demand_rate * pfd_reduction * cost_per_dangerous_failure;
    return safety_benefit - pst_annual_cost;
}

/* ?? PST Configuration Validation ???????????????????????????????????????????? */

int pst_validate_config(const sis_pst_config_t *cfg)
{
    /*
     * Validate PST configuration for operational feasibility.
     *
     * Checks:
     *   - Travel percentage in valid range [0, 100]
     *   - Ramp rate positive and reasonable
     *   - Dwell time non-negative
     *   - Interval reasonable (between 1 day and 1 year)
     *   - DC in valid range [0, 1]
     */
    if (!cfg) return 0;
    if (cfg->pst_travel_percent < 0.0 || cfg->pst_travel_percent > 100.0)
        return 0;
    if (cfg->pst_ramp_rate <= 0.0 || cfg->pst_ramp_rate > 100.0)
        return 0;
    if (cfg->pst_dwell_time_s < 0.0)
        return 0;
    if (cfg->pst_interval_h < 24.0 || cfg->pst_interval_h > 87600.0)
        return 0;
    if (cfg->pst_dc_achieved < 0.0 || cfg->pst_dc_achieved > 1.0)
        return 0;
    return 1;
}

/* ?? PST Trend Monitoring ???????????????????????????????????????????????????? */

void pst_trend_init(sis_pst_trend_t *trend)
{
    if (!trend) return;
    memset(trend, 0, sizeof(*trend));
    trend->trend_start_h = -1.0;
    trend->trend_end_h   = -1.0;
    trend->remaining_life_estimate_h = 876000.0;
}

int pst_trend_add_point(sis_pst_trend_t *trend,
                          const sis_pst_trend_point_t *point)
{
    /*
     * Add a PST measurement point to the trend history.
     *
     * PST trends track valve health over time:
     *   - Increasing breakaway pressure ? stiction developing
     *   - Increasing stroke time ? friction or obstruction
     *   - Increasing hysteresis ? linkage wear
     *
     * When degradation is detected, PST recommends maintenance
     * before the valve fails dangerously.
     */
    if (!trend || !point) return -1;
    if (trend->n_points >= PST_TREND_MAX_POINTS) return -2;

    trend->points[trend->n_points] = *point;
    trend->n_points++;

    if (trend->trend_start_h < 0.0 || point->timestamp_h < trend->trend_start_h) {
        trend->trend_start_h = point->timestamp_h;
    }
    if (point->timestamp_h > trend->trend_end_h) {
        trend->trend_end_h = point->timestamp_h;
    }

    return trend->n_points;
}

void pst_trend_analyze(sis_pst_trend_t *trend)
{
    /*
     * Analyze PST trend data for degradation detection.
     *
     * Linear regression on breakaway pressure and stroke time
     * to detect trending that indicates developing failure.
     *
     * Degradation indicator: slope of regression line.
     *   - Positive slope in breakaway pressure: increasing stiction
     *   - Positive slope in stroke time: increasing friction
     *
     * If slope exceeds threshold, maintenance is recommended.
     *
     * Remaining life estimate: extrapolate to failure threshold.
     *   t_remaining = (threshold - current) / slope
     */
    if (!trend || trend->n_points < 3) return;

    /* Linear regression on breakaway pressure */
    double sum_t = 0.0, sum_bp = 0.0, sum_t2 = 0.0, sum_t_bp = 0.0;
    double sum_st = 0.0, sum_t_st = 0.0;

    for (int i = 0; i < trend->n_points; i++) {
        double t = trend->points[i].timestamp_h;
        double bp = trend->points[i].breakaway_pressure_bar;
        double st = trend->points[i].stroke_time_s;

        sum_t += t;
        sum_bp += bp;
        sum_t2 += t * t;
        sum_t_bp += t * bp;
        sum_st += st;
        sum_t_st += t * st;
    }

    double n = (double)trend->n_points;
    double denom_t = n * sum_t2 - sum_t * sum_t;
    if (fabs(denom_t) < 1e-9) return;

    trend->breakaway_slope = (n * sum_t_bp - sum_t * sum_bp) / denom_t;
    trend->stroke_time_slope = (n * sum_t_st - sum_t * sum_st) / denom_t;

    /* Degradation detection thresholds */
    double bp_slope_threshold = 1e-5;   /* bar per hour */
    double st_slope_threshold = 1e-7;   /* seconds per hour */

    if (trend->breakaway_slope > bp_slope_threshold ||
        trend->stroke_time_slope > st_slope_threshold) {
        trend->degradation_detected = 1;
        trend->maintenance_recommended = 1;
    }

    /* Remaining life estimate */
    if (trend->breakaway_slope > 0.0) {
        double current_bp = trend->points[trend->n_points - 1].breakaway_pressure_bar;
        double failure_bp = 1.5 * current_bp;  /* 50% increase = failure */
        trend->remaining_life_estimate_h =
            (failure_bp - current_bp) / trend->breakaway_slope;
    }
}

double pst_trend_predict_failure(const sis_pst_trend_t *trend,
                                   double threshold_value)
{
    /*
     * Predict time to failure based on PST trend analysis.
     *
     * Uses linear extrapolation of the breakaway pressure trend.
     * This is a simple prognostic model; more sophisticated approaches
     * use Kalman filtering or Weibull analysis for remaining useful life.
     */
    if (!trend || trend->n_points < 2 || trend->breakaway_slope <= 0.0) {
        return 876000.0;  /* No prediction possible, assume far future */
    }

    double current_bp = trend->points[trend->n_points - 1].breakaway_pressure_bar;
    if (current_bp >= threshold_value) return 0.0;  /* Already failed */

    return (threshold_value - current_bp) / trend->breakaway_slope;
}
