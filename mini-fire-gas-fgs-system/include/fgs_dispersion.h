/*
 * fgs_dispersion.h ? Gas Dispersion Modeling for FGS Detector Placement
 * Reference: CCPS Guidelines for Consequence Analysis (AIChE, 1999)
 *            Lees' Loss Prevention in the Process Industries, 4th Ed.
 *            Turner (1970) Workbook on Atmospheric Dispersion Estimates
 *            HSE UK Gas Dispersion Models
 *
 * Gas dispersion modeling is essential for:
 *   1. Determining detector placement (where will gas go?)
 *   2. Estimating detection time for SIL verification
 *   3. Assessing detector coverage adequacy
 *   4. Setting alarm thresholds based on predicted concentrations
 *
 * Model types implemented:
 *   - Gaussian plume (neutral buoyancy, steady-state release)
 *   - Gaussian puff (instantaneous release)
 *   - Heavy gas box model (dense gas slumping and spread)
 *   - Dense gas transition criterion (Richardson number)
 *   - Simplified jet dispersion (momentum-dominated release)
 */

#ifndef FGS_DISPERSION_H
#define FGS_DISPERSION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Atmospheric Stability Class (Pasquill-Gifford) ???????????????????????? */
typedef enum {
    PG_A = 0,  /* Very unstable ? sunny, light wind */
    PG_B = 1,  /* Unstable ? sunny, moderate wind */
    PG_C = 2,  /* Slightly unstable ? sunny, strong wind or cloudy/moderate */
    PG_D = 3,  /* Neutral ? overcast, day or night */
    PG_E = 4,  /* Slightly stable ? night, light wind */
    PG_F = 5   /* Stable ? night, clear sky, very light wind */
} fgs_pasquill_stability_t;

/* ?? Release Type ?????????????????????????????????????????????????????????? */
typedef enum {
    RELEASE_CONTINUOUS     = 0,  /* Steady-state jet or pool evaporation */
    RELEASE_INSTANTANEOUS  = 1,  /* Catastrophic vessel rupture */
    RELEASE_TIME_VARYING   = 2,  /* Time-varying release rate */
    RELEASE_BUOYANT_PLUME  = 3,  /* Hot, buoyant release */
    RELEASE_DENSE_GAS      = 4   /* Cold or high-MW gas (slumping) */
} fgs_release_type_t;

/* ?? Release Source Parameters ?????????????????????????????????????????????? */
typedef struct {
    fgs_release_type_t type;
    double      release_rate;           /* Mass release rate [kg/s] */
    double      total_mass;             /* For instantaneous: total mass [kg] */
    double      source_x, source_y, source_z;  /* Source position [m] */
    double      source_diameter;        /* Orifice/hole diameter [m] */
    double      exit_velocity;          /* Exit velocity [m/s] */
    double      exit_temperature;       /* Exit temperature [K] */
    double      gas_molecular_weight;   /* [g/mol] */
    double      gas_density;            /* At release conditions [kg/m?] */
    double      lel_concentration;      /* Lower Explosive Limit [kg/m? or % v/v] */
    double      toxic_endpoint;         /* ERPG-2 / IDLH concentration [kg/m?] */
    double      duration;               /* For continuous: release duration [s] */
} fgs_release_source_t;

/* ?? Atmospheric Conditions ???????????????????????????????????????????????? */
typedef struct {
    double      wind_speed;             /* At reference height (10m) [m/s] */
    double      wind_direction;         /* Wind from direction [deg, 0=North] */
    double      ambient_temperature;    /* [K] */
    double      ambient_pressure;       /* [Pa] */
    double      relative_humidity;      /* [0-1] */
    fgs_pasquill_stability_t stability;
    double      surface_roughness;      /* z0 [m] ? 0.0002 open water, 1.0 urban */
    double      mixing_height;          /* Atmospheric boundary layer depth [m] */
    double      reference_height;       /* Wind measurement height [m] */
} fgs_atmosphere_t;

/* ?? Dispersion Result at a Point ?????????????????????????????????????????? */
typedef struct {
    double      concentration;          /* Time-averaged concentration [kg/m?] */
    double      peak_concentration;     /* Maximum instantaneous concentration */
    double      arrival_time;           /* Time to first detection at this point [s] */
    double      dose;                   /* Integrated concentration ? time [kg?s/m?] */
    double      concentration_lel_pct;   /* % of LEL */
    int         is_flammable;           /* 1 if concentration > LEL * safety_factor */
    int         is_toxic;               /* 1 if concentration > toxic endpoint */
} fgs_dispersion_point_t;

/* ?? Dispersion Cloud Snapshot ????????????????????????????????????????????? */
typedef struct {
    int         nx, ny, nz;             /* Grid dimensions */
    double      dx, dy, dz;             /* Grid spacing [m] */
    double      *concentration;         /* 3D concentration field [kg/m?] */
    double      current_time;           /* Time since release start [s] */
    double      cloud_mass;             /* Total mass in cloud [kg] */
    double      cloud_volume;           /* Effective cloud volume [m?] */
    double      centroid_x, centroid_y; /* Cloud center of mass [m] */
} fgs_dispersion_cloud_t;

/* ?? Heavy Gas Box Model Parameters ???????????????????????????????????????? */
typedef struct {
    double      initial_radius;         /* Source radius for box model [m] */
    double      initial_height;         /* Cloud height [m] */
    double      air_entrainment_coeff;  /* Edge entrainment coefficient */
    double      top_entrainment_coeff;  /* Top entrainment coefficient */
    double      gravity_spread_rate;    /* Gravitational slumping rate */
    double      transition_sigma;       /* Std dev at which to switch to Gaussian */
} fgs_dense_gas_params_t;

/* ??? Dispersion API ???????????????????????????????????????????????????????? */

/**
 * dispersion_pasquill_sigma_y ? Pasquill-Gifford horizontal dispersion
 * parameter ?_y as function of downwind distance x.
 * ?_y(x) = a * x^b, where a,b depend on stability class.
 * Complexity: O(1). Source: Turner (1970).
 *
 * @param x             Downwind distance [m]
 * @param stability     Pasquill stability class
 * @return              ?_y [m]
 */
double dispersion_pasquill_sigma_y(double x, fgs_pasquill_stability_t stability);

/**
 * dispersion_pasquill_sigma_z ? Pasquill-Gifford vertical dispersion ?_z.
 * Complexity: O(1). Source: Turner (1970).
 */
double dispersion_pasquill_sigma_z(double x, fgs_pasquill_stability_t stability);

/**
 * dispersion_gaussian_plume ? Calculate concentration at a point using
 * the standard Gaussian plume model for continuous releases.
 *
 * C(x,y,z) = (Q / (2? * u * ?_y * ?_z)) *
 *            exp(-y?/(2?_y?)) *
 *            [exp(-(z-H)?/(2?_z?)) + exp(-(z+H)?/(2?_z?))]
 *
 * Where: Q = release rate, u = wind speed, H = release height,
 *        ?_y, ?_z = dispersion parameters
 *
 * Complexity: O(1). Source: Turner (1970), Pasquill (1961).
 *
 * @param source    Release source parameters
 * @param atmo      Atmospheric conditions
 * @param x,y,z     Receptor point coordinates (relative to source) [m]
 * @return          Steady-state concentration [kg/m?]
 */
double dispersion_gaussian_plume(const fgs_release_source_t *source,
                                  const fgs_atmosphere_t *atmo,
                                  double x, double y, double z);

/**
 * dispersion_gaussian_puff ? Calculate concentration from an instantaneous
 * release using the Gaussian puff model.
 *
 * C(x,y,z,t) = (M / ((2?)^1.5 ?_x ?_y ?_z)) *
 *              exp(-0.5 * ((x-ut)/?_x)? - 0.5*(y/?_y)?) *
 *              [exp(-0.5*(z-H)?/?_z?) + exp(-0.5*(z+H)?/?_z?)]
 *
 * Complexity: O(1).
 *
 * @param source    Release source parameters (total_mass used)
 * @param atmo      Atmospheric conditions
 * @param x,y,z     Receptor point (relative to source) [m]
 * @param time      Time since release [s]
 * @return          Concentration at this point and time [kg/m?]
 */
double dispersion_gaussian_puff(const fgs_release_source_t *source,
                                 const fgs_atmosphere_t *atmo,
                                 double x, double y, double z, double time);

/**
 * dispersion_is_dense_gas ? Determine if a release behaves as a dense gas.
 * Criterion: Richardson number Ri? > Ri_critical
 *   Ri? = g * (?_gas - ?_air) / ?_air * V?^(1/3) / u*?
 * where V? = initial volume flow rate, u* = friction velocity.
 * Complexity: O(1). Source: Britter & McQuaid (1988).
 *
 * @param source    Release parameters
 * @param atmo      Atmospheric conditions
 * @return          1 if release is dense gas, 0 if passive/neutral
 */
int dispersion_is_dense_gas(const fgs_release_source_t *source,
                             const fgs_atmosphere_t *atmo);

/**
 * dispersion_dense_gas_box ? Heavy gas box model for instantaneous releases.
 * Models cloud as a cylindrical "box" that:
 *   1. Slumps gravitationally (radius increases)
 *   2. Height decreases
 *   3. Entrains air at edges and top
 *   4. Heats up via ground heat transfer
 *   5. Transitions to Gaussian when density difference < threshold
 *
 * Returns cloud radius and concentration at time t.
 * Complexity: O(1). Source: Cox & Carpenter (1980).
 *
 * @param source      Release parameters
 * @param atmo        Atmospheric conditions
 * @param params      Dense gas model parameters
 * @param time        Time after release [s]
 * @param radius_out  Cloud radius at time t [m]
 * @param height_out  Cloud height at time t [m]
 * @param conc_out    Average cloud concentration [kg/m?]
 */
void dispersion_dense_gas_box(const fgs_release_source_t *source,
                               const fgs_atmosphere_t *atmo,
                               const fgs_dense_gas_params_t *params,
                               double time,
                               double *radius_out, double *height_out,
                               double *conc_out);

/**
 * dispersion_detection_time ? Estimate time for gas cloud to reach a
 * concentration threshold at a given point.
 * Uses Gaussian plume/puff model depending on release type.
 * Complexity: O(1).
 *
 * @param source        Release parameters
 * @param atmo          Atmospheric conditions
 * @param x, y, z       Receptor point [m]
 * @param threshold     Detection threshold concentration [kg/m?]
 * @return              Estimated time to detection [s], or -1 if never detected
 */
double dispersion_detection_time(const fgs_release_source_t *source,
                                  const fgs_atmosphere_t *atmo,
                                  double x, double y, double z,
                                  double threshold);

/**
 * dispersion_cloud_volume_concentration ? Calculate the volume of the
 * flammable cloud (concentration between LEL and UEL).
 * Approximate integration using Gaussian model properties.
 * Complexity: O(1).
 *
 * @param source    Release parameters
 * @param atmo      Atmospheric conditions
 * @param uel        Upper Explosive Limit [kg/m?]
 * @param volume_out Flammable cloud volume [m?]
 */
void dispersion_cloud_volume_concentration(const fgs_release_source_t *source,
                                            const fgs_atmosphere_t *atmo,
                                            double uel, double *volume_out);

/**
 * dispersion_wind_speed_profile ? Compute wind speed at height z using
 * the power-law profile:
 *   u(z) = u_ref * (z / z_ref)^p
 * where p depends on stability and surface roughness.
 * Complexity: O(1).
 *
 * @param atmo      Atmospheric conditions
 * @param height    Target height [m]
 * @return          Wind speed at height [m/s]
 */
double dispersion_wind_speed_profile(const fgs_atmosphere_t *atmo,
                                      double height);

/**
 * dispersion_downwind_distance_to_lel ? Calculate the maximum downwind
 * distance where concentration drops below LEL.
 * Useful for determining detector placement boundaries.
 * Uses the Gaussian plume centerline concentration formula, solved for x.
 * Complexity: O(log(max_x/min_x)) using iterative search.
 *
 * @param source    Release parameters
 * @param atmo      Atmospheric conditions
 * @param lel       Lower Explosive Limit [kg/m?]
 * @param z_receptor Receptor height [m]
 * @return          Maximum downwind distance to LEL [m], or -1 if error
 */
double dispersion_downwind_distance_to_lel(const fgs_release_source_t *source,
                                            const fgs_atmosphere_t *atmo,
                                            double lel, double z_receptor);

#ifdef __cplusplus
}
#endif

#endif /* FGS_DISPERSION_H */
