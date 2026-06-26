/**
 * @file si_core.c
 * @brief High-Speed Signal Integrity — Core Implementation
 *
 * Implements: dielectric/conductor material database, skin depth, bandwidth/rise-time
 * relationships, Q-function and BER/SNR computations, reflection coefficients,
 * termination network design, jitter budget calculations.
 */

#include "si_core.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * L1: Dielectric Material Database
 *
 * Data source: Isola, Rogers Corp., Panasonic datasheets at 1 GHz.
 * Additional reference: IPC-4101 (Specification for Base Materials)
 * ============================================================================ */

static const si_dielectric_t dielectric_database[] = {
    { SI_MAT_FR4_STANDARD,    "FR-4 Standard",        4.30, 0.020, 130.0, -0.0005 },
    { SI_MAT_FR4_LOW_LOSS,    "FR-4 Low-Loss",        3.90, 0.010, 150.0, -0.0004 },
    { SI_MAT_ISOLA_370HR,     "Isola 370HR",          3.70, 0.009, 180.0, -0.00035},
    { SI_MAT_MEGTRON_6,       "Panasonic Megtron 6",  3.60, 0.004, 200.0, -0.0003 },
    { SI_MAT_ROGERS_4350B,    "Rogers RO4350B",       3.48, 0.0037, 280.0, -0.00015},
    { SI_MAT_ROGERS_4003C,    "Rogers RO4003C",       3.38, 0.0027, 280.0, -0.00012},
    { SI_MAT_TEFLON,          "PTFE Teflon",          2.10, 0.0002, 200.0, -0.0001 },
    { SI_MAT_CUSTOM,          "Custom Defined",       4.00, 0.010, 150.0,  0.0     }
};

static const int dielectric_count = sizeof(dielectric_database) / sizeof(dielectric_database[0]);

const si_dielectric_t *si_dielectric_lookup(si_material_type_t type) {
    for (int i = 0; i < dielectric_count; i++) {
        if (dielectric_database[i].type == type) return &dielectric_database[i];
    }
    return &dielectric_database[0]; /* Default: FR-4 standard */
}

/* ============================================================================
 * L1: Conductor Material Database
 *
 * Reference: NIST data for conductivity
 * ============================================================================ */

static const si_conductor_t conductor_database[] = {
    { SI_CONDUCTOR_COPPER,   "Copper (Cu)",    5.80e7, 1.0, 3.9e-3, 8960.0 },
    { SI_CONDUCTOR_SILVER,   "Silver (Ag)",    6.30e7, 1.0, 3.8e-3, 10500.0 },
    { SI_CONDUCTOR_GOLD,     "Gold (Au)",      4.10e7, 1.0, 3.4e-3, 19300.0 },
    { SI_CONDUCTOR_ALUMINUM, "Aluminum (Al)",  3.50e7, 1.0, 3.9e-3, 2700.0  },
    { SI_CONDUCTOR_TIN,      "Tin (Sn)",       8.70e6, 1.0, 4.2e-3, 7300.0  },
    { SI_CONDUCTOR_NICKEL,   "Nickel (Ni)",    1.40e7, 1.0, 6.0e-3, 8900.0  }
};

static const int conductor_count = sizeof(conductor_database) / sizeof(conductor_database[0]);

const si_conductor_t *si_conductor_lookup(si_conductor_type_t type) {
    for (int i = 0; i < conductor_count; i++) {
        if (conductor_database[i].type == type) return &conductor_database[i];
    }
    return &conductor_database[0]; /* Default: Copper */
}

/* ============================================================================
 * L1: Skin Depth Computation
 *
 * delta = 1 / sqrt(pi * f * mu0 * mur * sigma)
 *
 * At 1 GHz for copper: delta = 1/sqrt(pi*1e9 * 4*pi*1e-7 * 1 * 5.8e7)
 *                              ~ 2.09 um
 * ============================================================================ */

double si_skin_depth(const si_conductor_t *cond, double freq_hz) {
    if (!cond || freq_hz <= 0.0) return 0.0;
    double mu = SI_VACUUM_PERMEABILITY * cond->permeability_relative;
    double denominator = sqrt(M_PI * freq_hz * mu * cond->conductivity_s_per_m);
    return (denominator > 0.0) ? 1.0 / denominator : 0.0;
}

double si_trace_ac_resistance(const si_conductor_t *cond,
                               double width_m, double thickness_m,
                               double length_m, double freq_hz) {
    if (!cond || width_m <= 0.0 || length_m <= 0.0) return 0.0;

    /* DC resistance */
    double area_m2 = width_m * thickness_m;
    if (area_m2 <= 0.0) return 1e6;  /* effectively open */
    double r_dc = length_m / (cond->conductivity_s_per_m * area_m2);

    double delta = si_skin_depth(cond, freq_hz);
    if (delta <= 0.0) return r_dc;

    /* For a rectangular trace, AC resistance approximation:
       Rac/Rdc ~ t/delta for delta < t/2
       Cross-sectional area for AC: perimeter_eff * delta */
    double effective_perimeter = 2.0 * (width_m + thickness_m);
    /* Effective AC cross-section area */
    double ac_area = effective_perimeter * delta;
    if (ac_area <= 0.0) return r_dc * 100.0;  /* very high frequency limit */

    double r_ac = length_m / (cond->conductivity_s_per_m * ac_area);

    /* Parallel combination: the effective resistance is the greater of DC or AC */
    return (r_ac > r_dc) ? r_ac : r_dc;
}

/* ============================================================================
 * L1: Bandwidth — Rise Time Relationships
 *
 * For Gaussian step: BW_3dB * tr ~ 0.35 (single-pole model)
 * For practical digital: f_knee = 0.5 / tr (Johnson & Graham formula)
 * ============================================================================ */

double si_bandwidth_from_rise_time(double tr_ps) {
    if (tr_ps <= 0.0) return 1e6;  /* return huge bandwidth */
    /* BW(GHz) = 0.35 / tr(ns) = 350 / tr(ps) */
    return 350.0 / tr_ps;
}

double si_rise_time_from_bandwidth(double bw_ghz) {
    if (bw_ghz <= 0.0) return 1e6;
    /* tr(ps) = 0.35 / BW(GHz) * 1000 = 350 / BW(GHz) */
    return 350.0 / bw_ghz;
}

double si_knee_frequency(double tr_ps) {
    if (tr_ps <= 0.0) return 1e6;
    /* f_knee(GHz) = 0.5 / tr(ns) = 500 / tr(ps) */
    return 500.0 / tr_ps;
}

double si_critical_length(double tr_ps, double delay_per_meter) {
    if (tr_ps <= 0.0 || delay_per_meter <= 0.0) return 0.0;
    /* L_crit = tr / (6 * td_per_meter) */
    /* Convert tr_ps to ns: tr_ns = tr_ps / 1000 */
    double tr_ns = tr_ps / 1000.0;
    return tr_ns / (6.0 * delay_per_meter);
}

/* ============================================================================
 * L1: Q-Function (Gaussian Tail Probability)
 *
 * Accurate rational approximation from Abramowitz & Stegun 7.1.26:
 *   Q(x) = Z(x) * (b1*t + b2*t^2 + b3*t^3 + b4*t^4 + b5*t^5)
 *   Z(x) = (1/sqrt(2*pi)) * exp(-x^2/2)
 *   t = 1 / (1 + p*x), p = 0.2316419
 *
 * Maximum absolute error < 7.5e-8
 * ============================================================================ */

double si_q_function(double x) {
    if (x < 0.0) return 1.0 - si_q_function(-x);
    if (x > 20.0) return 0.0;  /* numerically zero beyond this */

    const double p  = 0.2316419;
    const double b1 = 0.319381530;
    const double b2 = -0.356563782;
    const double b3 = 1.781477937;
    const double b4 = -1.821255978;
    const double b5 = 1.330274429;

    double t = 1.0 / (1.0 + p * x);
    double z = exp(-0.5 * x * x) / sqrt(2.0 * M_PI);
    double poly = t * (b1 + t * (b2 + t * (b3 + t * (b4 + t * b5))));
    return z * poly;
}

/* ============================================================================
 * L1: Inverse Q-Function
 *
 * Uses Newton-Raphson iteration:
 *   x_{n+1} = x_n + (Q(x_n) - y) / (exp(-x_n^2/2)/sqrt(2*pi))
 *
 * Initial guess from simple approximation:
 *   x0 = sqrt(-2 * ln(y * sqrt(2*pi))) for small y
 * ============================================================================ */

double si_q_inverse(double y) {
    if (y >= 0.5) return 0.0;
    if (y <= 0.0) return 20.0;

    /* Binary search: Q(x) is monotonic decreasing */
    double lo = 0.0;
    double hi = 20.0;

    /* Tighten hi based on approximation */
    double est = sqrt(-2.0 * log(y * sqrt(2.0 * M_PI)));
    if (est > 0.0 && est < 18.0) {
        lo = est * 0.5;
        hi = est * 2.0;
        if (hi > 20.0) hi = 20.0;
    }

    for (int iter = 0; iter < 60; iter++) {
        double mid = (lo + hi) / 2.0;
        double qm = si_q_function(mid);
        if (qm > y) {
            lo = mid;  /* Q too high, need larger x */
        } else {
            hi = mid;  /* Q too low, need smaller x */
        }
        if (hi - lo < 1e-12) break;
    }
    return (lo + hi) / 2.0;
}

/* ============================================================================
 * L1: BER Computation from SNR
 *
 * For binary NRZ with AWGN: BER = Q(sqrt(2 * SNR_lin))
 * SNR_dB = 10 * log10(SNR_lin)
 * ============================================================================ */

double si_ber_from_snr(double snr_db) {
    double snr_lin = pow(10.0, snr_db / 10.0);
    return si_q_function(sqrt(2.0 * snr_lin));
}

double si_snr_from_ber(double ber) {
    if (ber >= 0.5) return 0.0;
    if (ber <= 0.0) return 100.0;
    double x = si_q_inverse(ber);
    /* BER = Q(sqrt(2*SNR))  =>  sqrt(2*SNR) = Q^{-1}(BER) */
    double snr_lin = (x * x) / 2.0;
    return 10.0 * log10(snr_lin);
}

/* ============================================================================
 * L1: Thermal Noise Power
 *
 * P_noise = k * T * B  [Watts]
 * Vn_rms = sqrt(4 * k * T * B * R)  [Volts RMS]
 *
 * At T = 290K: kT = -174 dBm/Hz
 * ============================================================================ */

double si_thermal_noise_power(double temp_k, double bw_hz) {
    return SI_BOLTZMANN_JPERK * temp_k * bw_hz;
}

double si_noise_voltage_rms(double temp_k, double bw_hz, double resistance_ohm) {
    if (resistance_ohm < 0.0) return 0.0;
    return sqrt(4.0 * SI_BOLTZMANN_JPERK * temp_k * bw_hz * resistance_ohm);
}

/* ============================================================================
 * L1: Jitter Budget — Dual-Dirac Model
 *
 * TJ(BER) = 2 * Q^{-1}(BER/2) * sigma_RJ + DJ_pp
 *
 * The factor 2 accounts for both eyes (left and right transitions).
 * Q^{-1}(BER/2) gives the number of sigmas for a single-sided tail.
 *
 * For BER = 1e-12: Q^{-1}(5e-13) ~ 7.035
 *   2 * 7.035 = 14.07 (hence the "14-sigma" rule of thumb)
 * For BER = 1e-15: Q^{-1}(5e-16) ~ 7.942
 *   2 * 7.942 = 15.88
 * ============================================================================ */

double si_tj_at_ber(double rj_rms_ps, double dj_pp_ps, double ber) {
    if (ber <= 0.0) return 1e6;  /* effectively infinite */
    if (ber >= 0.5) return dj_pp_ps;
    double half_ber = ber / 2.0;
    if (half_ber <= 0.0) half_ber = 1e-16;
    double q_inv = si_q_inverse(half_ber);
    return 2.0 * q_inv * rj_rms_ps + dj_pp_ps;
}

double si_unit_interval(double data_rate_gbps) {
    if (data_rate_gbps <= 0.0) return 1e6;
    return 1000.0 / data_rate_gbps;  /* UI in ps = 1e12 / (1e9 * gbps) = 1000/gbps */
}

double si_eye_width(double ui_ps, double tj_pp_ps) {
    double width = ui_ps - tj_pp_ps;
    return (width > 0.0) ? width : 0.0;
}

/* ============================================================================
 * L2: Reflection Coefficient
 *
 * Gamma = (ZL - Z0) / (ZL + Z0)
 *
 * For a complex load ZL = R + jX:
 *   Gamma = ((R - Z0) + jX) / ((R + Z0) + jX)
 *
 * Special cases:
 *   ZL = Z0 (matched)  => Gamma = 0
 *   ZL = inf (open)    => Gamma = 1
 *   ZL = 0 (short)     => Gamma = -1
 * ============================================================================ */

double complex si_reflection_coefficient(double zl_real, double zl_imag, double z0) {
    if (z0 <= 0.0) return 1.0 + 0.0*I;

    double complex zl = zl_real + zl_imag * I;
    double complex z0_c = z0 + 0.0*I;

    /* Handle edge cases */
    if (zl_real >= 1e12 && fabs(zl_imag) < 1e12) return 1.0 + 0.0*I;  /* open */
    if (zl_real <= 1e-12 && fabs(zl_imag) < 1e-12) return -1.0 + 0.0*I; /* short */

    return (zl - z0_c) / (zl + z0_c);
}

double si_vswr_from_gamma(double gamma_mag) {
    if (gamma_mag >= 1.0) return 1e6;
    if (gamma_mag < 0.0) gamma_mag = 0.0;
    return (1.0 + gamma_mag) / (1.0 - gamma_mag);
}

double si_return_loss_from_gamma(double gamma_mag) {
    if (gamma_mag <= 0.0) return 100.0;  /* perfect match */
    return -20.0 * log10(gamma_mag);
}

double si_delivered_power(double complex gamma, double power_incident) {
    double mag_sq = cabs(gamma);
    mag_sq *= mag_sq;  /* |Gamma|^2 */
    return power_incident * (1.0 - mag_sq);
}

/* ============================================================================
 * L2: Termination Network Design
 *
 * 1. Series termination: In high-speed CMOS circuits, the driver output
 *    impedance is typically 10-30 Ohms. Adding a series resistor Rs brings
 *    the total source impedance to Z0.
 *
 * 2. Thevenin termination uses a resistor divider to provide both impedance
 *    match and appropriate DC bias level. Common in multi-drop buses.
 *
 *    Constraints:
 *      R1 || R2 = Z0           (impedance matching)
 *      VDD * R2/(R1+R2) = VTT  (bias voltage)
 *
 *    Solving:
 *      R1 = Z0 * VDD / VTT
 *      R2 = Z0 * VDD / (VDD - VTT)
 *      (This form has VTT at the junction and Z0 seen as parallel)
 *
 *    Better formulation if VTT < VDD/2:
 *      R2 = Z0 * VDD / VTT
 *      R1 = R2 * (VDD/VTT - 1)/ (R2/Z0 - VDD/VTT)
 *      Actually: R1 = VDD*Z0/VTT - Z0,  R2 = Z0*VDD/(VDD-VTT)
 *    Wait, let me re-derive:
 *      R1||R2 = Z0 => R1*R2/(R1+R2) = Z0
 *      VDD*R2/(R1+R2) = VTT => R2/(R1+R2) = VTT/VDD
 *
 *    Let alpha = VTT/VDD, then R2 = alpha*(R1+R2) => R1 = (1-alpha)/alpha * R2
 *    Sub into parallel: (R1*R2)/(R1+R2) = Z0
 *      R2 * (1-alpha)/alpha * R2 / (R2/alpha) = R2*(1-alpha) = Z0
 *    => R2 = Z0/(1-alpha) = Z0*VDD/(VDD-VTT)
 *    => R1 = Z0/alpha = Z0*VDD/VTT
 * ============================================================================ */

double si_series_termination_resistor(double z0, double r_driver) {
    if (z0 < r_driver) return 0.0;  /* driver Z already > Z0, can't series terminate */
    return z0 - r_driver;
}

void si_thevenin_termination(double z0, double vdd, double vtt,
                              double *r1_out, double *r2_out) {
    if (vtt <= 0.0 || vtt >= vdd || z0 <= 0.0) {
        *r1_out = z0;
        *r2_out = z0;
        return;
    }
    double alpha = vtt / vdd;
    *r1_out = z0 / alpha;              /* R1 = Z0 * VDD / VTT */
    *r2_out = z0 / (1.0 - alpha);      /* R2 = Z0 * VDD / (VDD - VTT) */
}

void si_thevenin_equivalent(double r1, double r2, double vdd,
                             double *zth_out, double *vth_out) {
    if (r1 <= 0.0 || r2 <= 0.0) {
        *zth_out = 0.0;
        *vth_out = 0.0;
        return;
    }
    *zth_out = (r1 * r2) / (r1 + r2);
    *vth_out = vdd * r2 / (r1 + r2);
}

/* ============================================================================
 * L2: Electrically Long Criterion
 *
 * Rule of thumb: If the propagation delay > 1/6 of the rise time,
 * transmission line effects MUST be considered.
 *
 * Propagation delay Td = length / vp = length * td_per_meter(ns/m) * 1e-9 (s)
 * tr/6 = tr(ps)/6000 (ns)
 * ============================================================================ */

int si_is_electrically_long(double length_m, double delay_per_meter, double tr_ps) {
    if (length_m <= 0.0 || delay_per_meter <= 0.0 || tr_ps <= 0.0) return 0;
    double delay_ns = length_m * delay_per_meter;
    double tr_sixth_ns = tr_ps / 6.0;
    return (delay_ns > tr_sixth_ns) ? 1 : 0;
}
