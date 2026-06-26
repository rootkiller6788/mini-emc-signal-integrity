/**
 * @file si_crosstalk.c
 * @brief Crosstalk Analysis — NEXT and FEXT for High-Speed Interconnects
 *
 * Reference: Howard Johnson, "High-Speed Signal Propagation" (2003) — Chapter 5
 * Reference: Stephen H. Hall, "Advanced Signal Integrity" (2009) — Chapter 8
 * Reference: Clayton R. Paul, "Analysis of Multiconductor Transmission Lines" (2nd Ed, 2008)
 *
 * L1: NEXT, FEXT, coupling coefficient definitions
 * L2: Mutual inductance/capacitance coupling mechanisms
 * L3: Multiconductor TL coupling matrix
 * L5: Crosstalk computation from geometry and S-parameters
 * L6: Crosstalk budget for parallel bus and SerDes channels
 */

#include "si_crosstalk.h"
#include "si_core.h"
#include "si_transmission.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * L1: Crosstalk Coupling Parameters
 *
 * NEXT (Near-End Crosstalk): Noise measured at the source end of victim
 * FEXT (Far-End Crosstalk): Noise measured at the load end of victim
 *
 * For a homogeneous medium with weak coupling:
 *   NEXT = (1/4) * (Lm/L + Cm/C) * (1 - exp(-2*gamma*l))
 *   FEXT = (1/2) * (Lm/L - Cm/C) * l * dV_aggressor/dt
 *
 * For microstrip (inhomogeneous): Lm/L != Cm/C, so both NEXT and FEXT exist.
 * For stripline (homogeneous): Lm/L = Cm/C, so FEXT is zero (theoretically).
 * ============================================================================ */

/**
 * Compute per-unit-length mutual inductance between two parallel traces.
 *
 * Simplified formula for edge-to-edge spacing s, height h above plane:
 * Lm = (mu0 / (2*pi)) * ln(1 + (2h/s)^2)
 *
 * @param s Edge-to-edge spacing (um)
 * @param h Height above reference plane (um)
 * @return Mutual inductance per meter (H/m)
 */
double si_mutual_inductance_per_meter(double s, double h) {
    if (s <= 0.0 || h <= 0.0) return 0.0;

    double ratio = 2.0 * h / s;
    return (SI_VACUUM_PERMEABILITY / (2.0 * M_PI)) * log(1.0 + ratio * ratio);
}

/**
 * Compute per-unit-length mutual capacitance between two parallel traces.
 *
 * Simplified formula using even/odd mode analysis:
 * Cm = (C_even - C_odd) / 2
 * Where C_even = er_eff_even * e0 * w / (h_eff_even)
 * and similar for odd mode.
 *
 * Simpler: Cm ~ (er_eff * e0 / pi) * ln(1 + (2h/s))
 *
 * @param s Edge-to-edge spacing (um)
 * @param h Height above plane (um)
 * @param er Dielectric constant
 * @return Mutual capacitance per meter (F/m)
 */
double si_mutual_capacitance_per_meter(double s, double h, double er) {
    if (s <= 0.0 || h <= 0.0) return 0.0;

    double er_eff = (er + 1.0) / 2.0;
    double ratio = 2.0 * h / s;
    return (er_eff * SI_VACUUM_PERMITTIVITY / M_PI) * log(1.0 + ratio);
}

/* ============================================================================
 * L2: NEXT (Near-End Crosstalk) Computation
 *
 * For a lossless, matched-terminated transmission line with weak coupling:
 *
 * NEXT(f) = (1/4) * (k_L + k_C) * (1 - exp(-2*j*beta*l))
 *
 * where k_L = Lm/L (inductive coupling coefficient)
 *       k_C = Cm/C (capacitive coupling coefficient)
 *
 * Maximum NEXT magnitude: |NEXT|_max = (1/2) * |k_L + k_C| / 2
 * (when electrical length = odd multiple of quarter wavelength)
 *
 * In dB: NEXT_dB = 20*log10(|NEXT|)
 * ============================================================================ */

double si_next_voltage_ratio(double lm, double cm, double l_self, double c_self,
                              double freq_hz, double length_m,
                              double er_eff, int homogeneous) {
    if (l_self <= 0.0 || c_self <= 0.0) return 0.0;

    double k_l = lm / l_self;
    double k_c = cm / c_self;

    if (homogeneous) {
        /* In homogeneous medium, k_L = k_C, NEXT is independent of frequency */
        return fabs(k_l) / 2.0;
    }

    /* Phase constant */
    double vp = SI_SPEED_OF_LIGHT_MPS / sqrt(er_eff);
    double beta = 2.0 * M_PI * freq_hz / vp;

    /* |1 - exp(-2j*beta*l)| = |1 - cos(2*beta*l) + j*sin(2*beta*l)|
                               = 2*|sin(beta*l)| */
    double sin_term = fabs(sin(beta * length_m));

    return fabs(k_l + k_c) * sin_term / 2.0;
}

double si_fext_voltage_ratio(double lm, double cm, double l_self, double c_self,
                              double freq_hz, double length_m,
                              double tr_ps, int homogeneous) {
    (void)freq_hz;  /* reserved for frequency-dependent FEXT model */
    if (l_self <= 0.0 || c_self <= 0.0) return 0.0;

    double k_l = lm / l_self;
    double k_c = cm / c_self;

    if (homogeneous) {
        /* FEXT = 0 for homogeneous medium (TEM mode) */
        return 0.0;
    }

    /* For inhomogeneous microstrip: FEXT proportional to length and edge rate */
    /* Phase velocity: vp = 1/sqrt(L*C) for lossless TL */
    double vp = 1.0 / sqrt(l_self * c_self);
    double tr_s = tr_ps * 1e-12;

    /* FEXT peak ~ (1/2) * (k_L - k_C) * length / (vp * tr) */
    double k_diff = k_l - k_c;
    double fext_peak = fabs(k_diff) * length_m / (2.0 * vp * tr_s);

    return (fext_peak < 1.0) ? fext_peak : 1.0;
}

/* ============================================================================
 * L5: Crosstalk Budget from S-Parameters
 *
 * Given 4-port S-parameters of two coupled lines:
 *   NEXT = S31 (port 1 -> port 3)
 *   FEXT = S41 (port 1 -> port 4)
 *
 * Port assignments: P1=aggressor_in, P2=aggressor_out, P3=victim_near, P4=victim_far
 * ============================================================================ */

/**
 * Compute crosstalk from 4-port S-parameters.
 *
 * @param s_4port 4x4 S-matrix at one frequency (interleaved)
 * @param next_db Output: NEXT magnitude in dB
 * @param fext_db Output: FEXT magnitude in dB
 */
void si_crosstalk_from_s_params(const double complex *s_4port,
                                 double *next_db, double *fext_db) {
    if (!s_4port) {
        if (next_db) *next_db = -100.0;
        if (fext_db) *fext_db = -100.0;
        return;
    }

    /* NEXT = S31 */
    double complex s31 = s_4port[2 * 4 + 0];  /* row 2 (P3), col 0 (P1) */
    double mag_next = cabs(s31);
    if (next_db) *next_db = (mag_next > 0.0) ? 20.0 * log10(mag_next) : -100.0;

    /* FEXT = S41 */
    double complex s41 = s_4port[3 * 4 + 0];  /* row 3 (P4), col 0 (P1) */
    double mag_fext = cabs(s41);
    if (fext_db) *fext_db = (mag_fext > 0.0) ? 20.0 * log10(mag_fext) : -100.0;
}

/* ============================================================================
 * L6: Parallel Bus Crosstalk Analysis
 *
 * For N parallel traces, the victim sees crosstalk from all aggressors.
 * Worst case: all aggressors switch simultaneously in the same direction.
 *
 * Total NEXT = sum_i NEXT_i (voltage sum for weak coupling)
 * Total FEXT = sum_i FEXT_i (voltage sum)
 *
 * In a DDR bus, the center trace is typically the worst victim.
 * ============================================================================ */

/**
 * Analyze parallel bus crosstalk for a victim trace.
 *
 * @param s_spacings Array of edge-to-edge spacing to each aggressor (um)
 * @param num_aggressors Number of neighboring aggressors
 * @param h Height above plane (um)
 * @param er Dielectric constant
 * @param tr_ps Rise time (ps)
 * @param length_m Trace length (m)
 * @param l_self Self-inductance per meter (H/m)
 * @param c_self Self-capacitance per meter (F/m)
 * @param next_total Output: Total NEXT voltage ratio
 * @param fext_total Output: Total FEXT voltage ratio
 */
void si_bus_crosstalk_analysis(const double *s_spacings,
                                int num_aggressors, double h, double er,
                                double tr_ps, double length_m,
                                double l_self, double c_self,
                                double *next_total, double *fext_total) {
    double total_next = 0.0;
    double total_fext = 0.0;

    double er_eff = (er + 1.0) / 2.0;
    double freq_knee = 0.5 / (tr_ps * 1e-12);  /* knee frequency */

    for (int i = 0; i < num_aggressors; i++) {
        double s = s_spacings[i];

        double lm = si_mutual_inductance_per_meter(s, h);
        double cm = si_mutual_capacitance_per_meter(s, h, er);

        /* NEXT and FEXT contributions (voltage ratio to aggressor) */
        double next_i = si_next_voltage_ratio(lm, cm, l_self, c_self,
                                               freq_knee, length_m, er_eff, 0);
        double fext_i = si_fext_voltage_ratio(lm, cm, l_self, c_self,
                                               freq_knee, length_m, tr_ps, 0);

        total_next += next_i;
        total_fext += fext_i;
    }

    *next_total = total_next;
    *fext_total = total_fext;
}

/* ============================================================================
 * L5: Crosstalk Coupled Length Analysis
 *
 * The crosstalk saturates when the coupled length exceeds the critical
 * length. After saturation, additional length does not increase crosstalk.
 *
 * L_sat_NEXT ~ tr / (2 * td_per_meter)  (for NEXT)
 *
 * For FEXT in microstrip (inhomogeneous), crosstalk increases linearly
 * with length (no saturation).
 * ============================================================================ */

/**
 * Compute the critical coupled length for NEXT saturation.
 * L_sat = tr / (2 * td)  where td is propagation delay per meter.
 *
 * @param tr_ps Rise time (ps)
 * @param td_ns_per_m Propagation delay (ns/m)
 * @return Saturation length in meters
 */
double si_next_saturation_length(double tr_ps, double td_ns_per_m) {
    if (td_ns_per_m <= 0.0) return 1.0;
    double tr_ns = tr_ps / 1000.0;
    return tr_ns / (2.0 * td_ns_per_m);
}

/* ============================================================================
 * L6: Crosstalk Mitigation Strategies
 *
 * 1. Increase spacing (s > 3h effectively decouples)
 * 2. Guard traces (grounded trace between aggressor and victim)
 * 3. Differential signaling (common-mode rejection)
 * 4. Serpentine routing to reduce parallel runs
 * 5. Layer assignment (orthogonal routing on adjacent layers)
 * ============================================================================ */

/**
 * Estimate the spacing required for a target crosstalk isolation.
 *
 * Rough empirical formula for microstrip:
 * Xtalk(dB) ~ -20 * log10(1 + s/h) - 10 * log10(l / l_sat) for s/h < 3
 * For s/h > 3: Xtalk(dB) ~ -30 * log10(s/h) - 15
 *
 * @param target_isolation_db Desired isolation in dB (e.g., 30)
 * @param h Height above plane (um)
 * @param length_m Coupled length (m)
 * @param tr_ps Rise time (ps)
 * @param td_ns_per_m Propagation delay (ns/m)
 * @return Required spacing in um
 */
double si_crosstalk_required_spacing(double target_isolation_db,
                                      double h, double length_m,
                                      double tr_ps, double td_ns_per_m) {
    if (target_isolation_db <= 0.0) return h * 0.5;

    double l_sat = si_next_saturation_length(tr_ps, td_ns_per_m);
    double effective_length = (length_m < l_sat) ? length_m : l_sat;

    /* Rough inverse: s/h ~ 10^((target + 10*log10(l/l_sat)) / 20) - 1 */
    double length_factor = (effective_length > 0.0) ?
                            10.0 * log10(effective_length / (l_sat + 1e-9)) : 0.0;
    if (length_factor < 0.0) length_factor = 0.0;

    double sh_ratio = pow(10.0, (target_isolation_db + length_factor) / 20.0) - 1.0;
    if (sh_ratio < 0.1) sh_ratio = 0.1;
    if (sh_ratio > 20.0) sh_ratio = 20.0;

    return sh_ratio * h;
}

/* ============================================================================
 * L6: FEXT Cancellation Techniques
 *
 * In microstrip, FEXT cannot be eliminated but can be mitigated through:
 * 1. Tabbed routing (periodic tabs to equalize even/odd mode velocities)
 * 2. Dielectric overlay to homogenize the medium
 * 3. Active crosstalk cancellation (multi-input DFE/FEXT canceller)
 *
 * The FEXT cancellation filter mimics the FEXT transfer function:
 * H_FEXT(f) = j * 2*pi*f * length * (Lm - Cm*Z0^2) / (2*Z0) * exp(-j*beta*l)
 * ============================================================================ */

/**
 * Compute the FEXT cancellation filter coefficient for active cancellation.
 * Simplified single-tap model.
 *
 * @param lm Mutual inductance (H/m)
 * @param cm Mutual capacitance (F/m)
 * @param l_self Self-inductance (H/m)
 * @param c_self Self-capacitance (F/m)
 * @param length_m Coupled length (m)
 * @return FEXT cancellation coefficient (dimensionless)
 */
double si_fext_cancellation_coefficient(double lm, double cm,
                                         double l_self, double c_self,
                                         double length_m) {
    if (l_self <= 0.0 || c_self <= 0.0) return 0.0;

    double z0_sq = l_self / c_self;
    double k_diff = (lm - cm * z0_sq) / (2.0 * l_self);

    return k_diff * length_m;
}
