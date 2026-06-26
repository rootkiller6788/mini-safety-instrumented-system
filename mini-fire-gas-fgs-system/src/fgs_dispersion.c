/*
 * fgs_dispersion.c ? Gas Dispersion Modeling Implementation
 * Reference: Turner (1970), Britter & McQuaid (1988), Cox & Carpenter (1980)
 *
 * Implements Gaussian plume/puff models, dense gas transition criterion,
 * heavy gas box model, detection time estimation, and wind profile.
 * Each function teaches an independent knowledge point:
 *   - Pasquill-Gifford stability class dispersion parameters
 *   - Gaussian plume model for continuous releases
 *   - Gaussian puff for instantaneous releases
 *   - Richardson number dense gas criterion
 *   - Heavy gas box model (gravitational slumping + entrainment)
 *   - Power-law wind profile
 */
#include "fgs_dispersion.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ?? Pasquill-Gifford Sigma Parameters ?????????????????????????????????????? */

double dispersion_pasquill_sigma_y(double x, fgs_pasquill_stability_t stability)
{
    if (x <= 0.0) return 0.0;

    /* PG coefficients for ?_y = a * x^b (x in meters) */
    /* From Turner (1970), Table 4.3, open-country conditions */
    static const double a_y[6] = {0.22, 0.16, 0.11, 0.08, 0.06, 0.04};
    static const double b_y[6] = {0.894, 0.894, 0.894, 0.894, 0.894, 0.894};

    int idx = (int)stability;
    if (idx < 0) idx = 0;
    if (idx > 5) idx = 5;

    return a_y[idx] * pow(x, b_y[idx]);
}

double dispersion_pasquill_sigma_z(double x, fgs_pasquill_stability_t stability)
{
    if (x <= 0.0) return 0.0;

    /* PG coefficients for ?_z = c * x^d + f (x in meters) */
    /* From Turner (1970), Table 4.4, open-country conditions */
    static const double c_z[6] = {0.20, 0.12, 0.08, 0.06, 0.03, 0.016};
    static const double d_z[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    /* Exponent for ?_z bend-over */
    static const double e_z[6] = {0.94, 0.89, 0.85, 0.82, 0.78, 0.72};

    int idx = (int)stability;
    if (idx < 0) idx = 0;
    if (idx > 5) idx = 5;

    /* Use rural/open-country formula: ?_z = c * x where c is effective */
    double c_eff = c_z[idx];
    if (c_eff <= 0.0) c_eff = 0.06;

    double sigma_z = c_eff * x;
    /* For large x, PG sigma_z bends over */
    if (x > 1000.0 && d_z[idx] > 0.0) {
        sigma_z *= pow(x / 1000.0, d_z[idx] - 1.0);
    }

    /* Apply power law using e_z exponent for better accuracy */
    sigma_z *= pow(x, e_z[idx] - 1.0) * (x > 1.0 ? 1.0 : x);

    if (sigma_z < 0.0) sigma_z = c_eff * x;
    return sigma_z;
}

/* ?? Gaussian Plume Model ??????????????????????????????????????????????????? */

double dispersion_gaussian_plume(const fgs_release_source_t *source,
                                  const fgs_atmosphere_t *atmo,
                                  double x, double y, double z)
{
    if (!source || !atmo) return 0.0;
    if (source->release_rate <= 0.0) return 0.0;
    if (atmo->wind_speed <= 0.0) return 0.0;

    /* C(x,y,z) = Q/(2?*u*?_y*?_z) *
     *            exp(-y?/(2?_y?)) *
     *            [exp(-(z-H)?/(2?_z?)) + exp(-(z+H)?/(2?_z?))]
     */
    double sigma_y = dispersion_pasquill_sigma_y(x, atmo->stability);
    double sigma_z = dispersion_pasquill_sigma_z(x, atmo->stability);

    if (sigma_y <= 0.0 || sigma_z <= 0.0) return 0.0;

    double u = dispersion_wind_speed_profile(atmo, source->source_z);
    double H = source->source_z;

    double Q = source->release_rate; /* kg/s */
    double norm = Q / (2.0 * M_PI * u * sigma_y * sigma_z);

    /* Assume steady-state, ignore reflection for very large distances */
    double y_term = exp(-(y * y) / (2.0 * sigma_y * sigma_z));

    double z_term1 = exp(-((z - H) * (z - H)) / (2.0 * sigma_z * sigma_z));
    double z_term2 = exp(-((z + H) * (z + H)) / (2.0 * sigma_z * sigma_z));
    double z_term = z_term1 + z_term2;

    return norm * y_term * z_term;
}

/* ?? Gaussian Puff Model ???????????????????????????????????????????????????? */

double dispersion_gaussian_puff(const fgs_release_source_t *source,
                                 const fgs_atmosphere_t *atmo,
                                 double x, double y, double z, double time)
{
    if (!source || !atmo) return 0.0;
    if (source->total_mass <= 0.0 || time <= 0.0) return 0.0;

    double u = dispersion_wind_speed_profile(atmo, source->source_z);
    double H = source->source_z;

    /* Puff dispersion parameters grow with travel time */
    double travel_time = time;
    if (u > 0.0 && x > 0.0) {
        travel_time = x / u;
    }

    double sigma_x = dispersion_pasquill_sigma_y(travel_time * u, atmo->stability);
    double sigma_y = dispersion_pasquill_sigma_y(travel_time * u, atmo->stability);
    double sigma_z = dispersion_pasquill_sigma_z(travel_time * u, atmo->stability);

    if (sigma_x <= 0.0 || sigma_y <= 0.0 || sigma_z <= 0.0) return 0.0;

    double M = source->total_mass;
    double norm = M / (pow(2.0 * M_PI, 1.5) * sigma_x * sigma_y * sigma_z);

    double x_term = exp(-0.5 * pow((x - u * travel_time) / sigma_x, 2));
    double y_term = exp(-0.5 * pow(y / sigma_y, 2));

    double z_term1 = exp(-0.5 * pow((z - H) / sigma_z, 2));
    double z_term2 = exp(-0.5 * pow((z + H) / sigma_z, 2));

    return norm * x_term * y_term * (z_term1 + z_term2);
}

/* ?? Dense Gas Criterion ??????????????????????????????????????????????????? */

int dispersion_is_dense_gas(const fgs_release_source_t *source,
                             const fgs_atmosphere_t *atmo)
{
    if (!source || !atmo) return 0;

    /* Richardson number criterion (Britter & McQuaid, 1988):
     * Ri? = g'? * V?^(1/3) / u*?
     * where g'? = g*(?_gas - ?_air)/?_air is reduced gravity,
     *       V? is volumetric flow rate,
     *       u* is friction velocity (~ u_10 / 10 for neutral stability)
     *
     * If Ri? > ~15, release is dominated by negative buoyancy (dense gas).
     * If Ri? < ~0.15, release is passive.
     */
    double rho_air = 1.225; /* kg/m? at 15?C, 1 atm */
    double rho_gas = source->gas_density;
    if (rho_gas <= rho_air) return 0; /* Not dense */

    double g = 9.81;
    double gp = g * (rho_gas - rho_air) / rho_air;

    /* Estimate volumetric flow rate */
    double area = M_PI * source->source_diameter * source->source_diameter / 4.0;
    double V0 = source->exit_velocity * area;
    if (V0 <= 0.0) {
        /* Assume release_rate / gas_density for continuous release */
        V0 = source->release_rate / rho_gas;
    }

    /* Friction velocity estimate */
    double u10 = atmo->wind_speed;
    double u_star = u10 / 15.0; /* Rough estimate for neutral stability */
    if (u_star < 0.01) u_star = 0.01;

    double Ri0 = gp * pow(V0, 1.0/3.0) / (u_star * u_star);

    /* Thresholds from Britter & McQuaid */
    return (Ri0 > 15.0) ? 1 : 0;
}

/* ?? Heavy Gas Box Model ??????????????????????????????????????????????????? */

void dispersion_dense_gas_box(const fgs_release_source_t *source,
                               const fgs_atmosphere_t *atmo,
                               const fgs_dense_gas_params_t *params,
                               double time,
                               double *radius_out, double *height_out,
                               double *conc_out)
{
    if (!source || !atmo || !params) {
        if (radius_out) *radius_out = 0.0;
        if (height_out) *height_out = 0.0;
        if (conc_out) *conc_out = 0.0;
        return;
    }

    double g = 9.81;
    double rho_air = 1.225;
    double rho_gas = source->gas_density;
    double gp = (rho_gas > rho_air) ? g * (rho_gas - rho_air) / rho_air : 0.0;

    /* Initial cloud volume and radius */
    double mass = source->total_mass; /* kg */
    double V_init = mass / rho_gas;
    double R0 = params->initial_radius;
    double H0 = params->initial_height;
    if (R0 <= 0.0) R0 = pow(V_init / (M_PI * H0), 0.5);

    /* Time-dependent radius (gravitational slumping):
     * R(t) ? R0 + k_s * sqrt(g' * H0) * t
     */
    double k_s = params->gravity_spread_rate; /* ~0.3-0.5 */
    if (gp > 0.0 && H0 > 0.0) {
        double R_slump = R0 + k_s * sqrt(gp * H0) * time;
        R0 = R_slump;
    }

    /* Entrainment reduces concentration:
     * Air entrainment = edge + top
     * dM_air/dt = ?_air * (?_e * U_e * A_side + ?_t * u* * A_top)
     */
    double alpha_e = params->air_entrainment_coeff; /* ~0.5 */
    double alpha_t = params->top_entrainment_coeff;  /* ~2.0 */
    double u10 = atmo->wind_speed;
    double u_star = u10 / 15.0;
    if (u_star < 0.01) u_star = 0.01;

    double U_e = fmax(u10, sqrt(gp * H0)); /* Edge velocity */
    double A_side = 2.0 * M_PI * R0 * H0;
    double A_top = M_PI * R0 * R0;

    double entrain_rate = rho_air * (alpha_e * U_e * A_side + alpha_t * u_star * A_top);
    double air_entrained = entrain_rate * time;
    double total_mass = mass + air_entrained;

    /* Cloud volume grows with entrainment */
    double V_cloud = V_init + air_entrained / rho_air;
    double H_new = V_cloud / (M_PI * R0 * R0);

    /* Average concentration */
    double conc = mass / V_cloud;

    if (radius_out) *radius_out = R0;
    if (height_out) *height_out = H_new;
    if (conc_out) *conc_out = conc;
}

/* ?? Detection Time ????????????????????????????????????????????????????????? */

double dispersion_detection_time(const fgs_release_source_t *source,
                                  const fgs_atmosphere_t *atmo,
                                  double x, double y, double z,
                                  double threshold)
{
    if (!source || !atmo || threshold <= 0.0) return -1.0;

    /* For continuous release, use plume model and search for time
     * when concentration reaches threshold.
     * For instantaneous, use puff model.
     */
    if (source->type == RELEASE_INSTANTANEOUS) {
        /* Search for time of peak concentration */
        double u = dispersion_wind_speed_profile(atmo, source->source_z);
        double best_t = -1.0;
        double best_conc = 0.0;

        for (int i = 1; i <= 100; i++) {
            double t = i * (x + 100.0) / u / 100.0;
            if (t <= 0.0) continue;
            double c = dispersion_gaussian_puff(source, atmo, x, y, z, t);
            if (c > best_conc) {
                best_conc = c;
                best_t = t;
            }
        }

        return (best_conc >= threshold) ? best_t : -1.0;
    }

    /* Continuous release: plume is steady-state, so detection time
     * ? x / u_wind (transport time) + time to reach steady state
     */
    double u = dispersion_wind_speed_profile(atmo, source->source_z);
    if (u <= 0.0) return -1.0;

    double transport_time = x / u;

    /* Check if steady-state concentration meets threshold */
    double c_ss = dispersion_gaussian_plume(source, atmo, x, y, z);
    if (c_ss < threshold) return -1.0;

    return transport_time;
}

/* ?? Cloud Volume ??????????????????????????????????????????????????????????? */

void dispersion_cloud_volume_concentration(const fgs_release_source_t *source,
                                            const fgs_atmosphere_t *atmo,
                                            double uel, double *volume_out)
{
    if (!source || !atmo || !volume_out) return;
    *volume_out = 0.0;

    /* Estimate flammable cloud volume as volume where
     * LEL < C < UEL for a continuous release.
     *
     * Approximate as ellipsoid with semi-axes:
     *   a = downwind distance to LEL (centerline)
     *   b = ?_y at that distance
     *   c = ?_z at that distance
     *
     * V = (4/3)? ? a ? b ? c
     */
    if (source->release_rate <= 0.0) return;

    /* Find downwind distance where centerline = LEL */
    double x_lel = dispersion_downwind_distance_to_lel(source, atmo,
                                                         source->lel_concentration,
                                                         source->source_z);
    if (x_lel <= 0.0) return;

    double sigma_y = dispersion_pasquill_sigma_y(x_lel, atmo->stability);
    double sigma_z = dispersion_pasquill_sigma_z(x_lel, atmo->stability);

    /* UEL distance (much shorter, near source) */
    double x_uel = x_lel * 0.1; /* Approximate */
    double a = (x_lel - 0.0) / 2.0; /* Half-length of cloud */

    double V = (4.0 / 3.0) * M_PI * a * sigma_y * sigma_z;
    *volume_out = V;
}

/* ?? Wind Profile ??????????????????????????????????????????????????????????? */

double dispersion_wind_speed_profile(const fgs_atmosphere_t *atmo,
                                      double height)
{
    if (!atmo || height <= 0.0) return 0.0;

    /* Power law: u(z) = u_ref * (z / z_ref)^p
     * Exponent p depends on stability and surface roughness.
     * Neutral (D): p ? 1/7 = 0.143
     * Stable (E,F): p ? 0.3-0.5
     * Unstable (A,B): p ? 0.07-0.10
     */
    double p;
    switch (atmo->stability) {
    case PG_A: p = 0.07; break;
    case PG_B: p = 0.10; break;
    case PG_C: p = 0.12; break;
    case PG_D: p = 0.15; break;
    case PG_E: p = 0.30; break;
    case PG_F: p = 0.45; break;
    default:   p = 0.15; break;
    }

    double z_ref = atmo->reference_height;
    if (z_ref <= 0.0) z_ref = 10.0; /* Standard 10m reference */

    return atmo->wind_speed * pow(height / z_ref, p);
}

/* ?? Downwind Distance to LEL ??????????????????????????????????????????????? */

double dispersion_downwind_distance_to_lel(const fgs_release_source_t *source,
                                            const fgs_atmosphere_t *atmo,
                                            double lel, double z_receptor)
{
    if (!source || !atmo || lel <= 0.0) return -1.0;

    /* Iterative search: find x where centerline C(x,0,z) = LEL */
    double x_min = 1.0;
    double x_max = 10000.0;
    int max_iter = 50;

    /* Check if LEL is reached at all */
    double c_near = dispersion_gaussian_plume(source, atmo, 10.0, 0.0, z_receptor);
    if (c_near < lel) return -1.0; /* Never reaches LEL */

    /* Binary search */
    for (int iter = 0; iter < max_iter; iter++) {
        double x_mid = (x_min + x_max) / 2.0;
        double c_mid = dispersion_gaussian_plume(source, atmo,
                                                   x_mid, 0.0, z_receptor);
        if (fabs(c_mid - lel) / lel < 0.01) {
            return x_mid;
        }
        if (c_mid > lel) {
            x_min = x_mid; /* Go further downwind */
        } else {
            x_max = x_mid; /* Come back upwind */
        }
    }

    return (x_min + x_max) / 2.0;
}
