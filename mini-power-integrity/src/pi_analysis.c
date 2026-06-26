/**
 * @file pi_analysis.c
 * @brief PDN Frequency Analysis, S-Parameters and Noise Coupling
 *
 * Implements S-to-Z parameter conversion, impedance peak finding,
 * Simultaneous Switching Noise (SSN) analysis, eye diagram estimation,
 * and PDN effectiveness metrics.
 *
 * Knowledge Coverage:
 *   L2: SSN, eye diagram from power noise
 *   L3: S, Z, Y parameter matrices, complex signal flow graphs
 *   L5: Peak finding, decoupling effectiveness, FOM
 *   L6: SSN analysis, eye diagram prediction
 *   L8: Stability margin analysis
 *
 * References:
 *   - Pozar "Microwave Engineering" (2012), Ch 4
 *   - Paul (2006), Ch 7 "EMC and Signal Integrity"
 *   - Bogatin (2018), Ch 12 "S-Parameters for Power Integrity"
 */

#include "pi_analysis.h"
#include <math.h>
#include <complex.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ==========================================================================
 * L3: S-Parameter Conversion
 * ========================================================================== */

/**
 * Convert one-port S11 to impedance.
 *
 * L3: The reflection coefficient ¦£ = S11 relates to impedance by:
 *   Z_in = Z0 * (1 + S11) / (1 - S11)
 *
 * This is derived from the definition:
 *   S11 = (Z_in - Z0) / (Z_in + Z0)
 *
 * Solving for Z_in gives the formula above.
 *
 * Physical meaning:
 *   S11 = 0:  Perfect match (Z_in = Z0)
 *   S11 = 1:  Open circuit (Z_in -> infinity)
 *   S11 = -1: Short circuit (Z_in = 0)
 *
 * Complexity: O(1)
 * Reference: Pozar (2012), Eq. 4.55
 */
double complex pi_sparam_s11_to_impedance(double complex S11, double Z0)
{
    if (Z0 <= 0.0) return 0.0;

    double complex numerator = 1.0 + S11;
    double complex denominator = 1.0 - S11;

    /* Guard against division by zero (S11 = 1, open circuit) */
    if (cabs(denominator) < 1e-15) {
        return DBL_MAX + 0.0 * I;
    }

    return Z0 * numerator / denominator;
}

/**
 * Convert impedance to one-port S11.
 *
 * S11 = (Z - Z0) / (Z + Z0)
 *
 * Complexity: O(1)
 */
double complex pi_impedance_to_sparam_s11(double complex Z, double Z0)
{
    if (Z0 <= 0.0) return 1.0 + 0.0 * I;

    double complex numerator = Z - Z0;
    double complex denominator = Z + Z0;

    if (cabs(denominator) < 1e-15) {
        return 1.0 + 0.0 * I; /* Z = -Z0 gives |S11| -> inf */
    }

    return numerator / denominator;
}

/**
 * Convert 2-port S-parameters to Z-parameters.
 *
 * L3: The S-to-Z conversion for a two-port network:
 *
 *   Z = Z0 * (I + S) * (I - S)^(-1)
 *
 * Where I is the 2x2 identity matrix and S is the S-parameter matrix.
 *
 * In component form:
 *   Delta_S = (1-S11)*(1-S22) - S12*S21
 *   Z11 = Z0 * ((1+S11)*(1-S22) + S12*S21) / Delta_S
 *   Z12 = Z0 * (2*S12) / Delta_S
 *   Z21 = Z0 * (2*S21) / Delta_S
 *   Z22 = Z0 * ((1-S11)*(1+S22) + S12*S21) / Delta_S
 *
 * Complexity: O(1)
 * Reference: Pozar (2012), Ch 4.4
 */
void pi_sparam_to_z_matrix(double complex S11, double complex S12,
                           double complex S21, double complex S22,
                           double Z0,
                           double complex *Z11, double complex *Z12,
                           double complex *Z21, double complex *Z22)
{
    if (!Z11 || !Z12 || !Z21 || !Z22) return;

    double complex Delta_S = (1.0 - S11) * (1.0 - S22) - S12 * S21;

    if (cabs(Delta_S) < 1e-15) {
        *Z11 = *Z12 = *Z21 = *Z22 = DBL_MAX + 0.0 * I;
        return;
    }

    *Z11 = Z0 * ((1.0 + S11) * (1.0 - S22) + S12 * S21) / Delta_S;
    *Z12 = Z0 * 2.0 * S12 / Delta_S;
    *Z21 = Z0 * 2.0 * S21 / Delta_S;
    *Z22 = Z0 * ((1.0 - S11) * (1.0 + S22) + S12 * S21) / Delta_S;
}

/**
 * Convert 2-port Z-parameters to S-parameters.
 *
 * L3: The inverse transformation:
 *
 *   S = (Z/Z0 - I) * (Z/Z0 + I)^(-1)
 *
 * Component form:
 *   Z01 = Z11/Z0, Z02 = Z12/Z0, Z03 = Z21/Z0, Z04 = Z22/Z0
 *   Delta_Z = (Z01+1)*(Z04+1) - Z02*Z03
 *   S11 = ((Z01-1)*(Z04+1) - Z02*Z03) / Delta_Z
 *   S12 = 2*Z02 / Delta_Z
 *   S21 = 2*Z03 / Delta_Z
 *   S22 = ((Z01+1)*(Z04-1) - Z02*Z03) / Delta_Z
 *
 * Complexity: O(1)
 * Reference: Pozar (2012), Ch 4.4
 */
void pi_z_to_sparam_matrix(double complex Z11, double complex Z12,
                           double complex Z21, double complex Z22,
                           double Z0,
                           double complex *S11, double complex *S12,
                           double complex *S21, double complex *S22)
{
    if (!S11 || !S12 || !S21 || !S22 || Z0 <= 0.0) return;

    double complex z11 = Z11 / Z0;
    double complex z12 = Z12 / Z0;
    double complex z21 = Z21 / Z0;
    double complex z22 = Z22 / Z0;

    double complex Delta_Z = (z11 + 1.0) * (z22 + 1.0) - z12 * z21;

    if (cabs(Delta_Z) < 1e-15) {
        *S11 = *S22 = 1.0;
        *S12 = *S21 = 0.0;
        return;
    }

    *S11 = ((z11 - 1.0) * (z22 + 1.0) - z12 * z21) / Delta_Z;
    *S12 = 2.0 * z12 / Delta_Z;
    *S21 = 2.0 * z21 / Delta_Z;
    *S22 = ((z11 + 1.0) * (z22 - 1.0) - z12 * z21) / Delta_Z;
}

/**
 * Cascade two 2-port S-parameter networks.
 *
 * L3: Signal flow graph algebra for cascaded networks:
 *
 *   S11_total = S11a + S12a*S11b*S21a / (1 - S22a*S11b)
 *   S12_total = S12a*S12b / (1 - S22a*S11b)
 *   S21_total = S21a*S21b / (1 - S22a*S11b)
 *   S22_total = S22b + S12b*S22a*S21b / (1 - S22a*S11b)
 *
 * For PDN: This models cascaded stages like VRM output impedance
 * followed by PCB plane impedance.
 *
 * Complexity: O(1)
 * Reference: Pozar (2012), Ch 4.6
 */
void pi_sparam_cascade(double complex S11a, double complex S12a,
                       double complex S21a, double complex S22a,
                       double complex S11b, double complex S12b,
                       double complex S21b, double complex S22b,
                       double complex *S11t, double complex *S12t,
                       double complex *S21t, double complex *S22t)
{
    if (!S11t || !S12t || !S21t || !S22t) return;

    double complex denom = 1.0 - S22a * S11b;

    if (cabs(denom) < 1e-15) {
        *S11t = *S22t = 1.0;
        *S12t = *S21t = 0.0;
        return;
    }

    *S11t = S11a + S12a * S11b * S21a / denom;
    *S12t = S12a * S12b / denom;
    *S21t = S21a * S21b / denom;
    *S22t = S22b + S12b * S22a * S21b / denom;
}

/* ==========================================================================
 * L5: Impedance Peak Finding
 * ========================================================================== */

/**
 * Find impedance peaks in a frequency-domain profile.
 *
 * L5 Algorithm: Three-point peak detection:
 *   A peak at index i exists if:
 *     Z[i] > Z[i-1] AND Z[i] > Z[i+1] AND Z[i] > threshold
 *
 * For each peak found, compute:
 *   - Q factor from 3dB bandwidth
 *   - 3dB bandwidth by linear interpolation
 *
 * Complexity: O(N) where N = num_points
 */
int pi_find_impedance_peaks(const double *frequencies,
                            const double *Z_magnitudes,
                            int num_points,
                            PiImpedancePeak *peaks,
                            int max_peaks)
{
    if (!frequencies || !Z_magnitudes || !peaks || max_peaks <= 0) return 0;
    if (num_points < 3) return 0;

    int num_found = 0;

    for (int i = 1; i < num_points - 1 && num_found < max_peaks; i++) {
        /* Check for local maximum */
        if (Z_magnitudes[i] <= Z_magnitudes[i-1]) continue;
        if (Z_magnitudes[i] <= Z_magnitudes[i+1]) continue;

        double f_peak = frequencies[i];
        double Z_peak = Z_magnitudes[i];
        double Z_3dB = Z_peak / sqrt(2.0); /* -3dB point */

        /* Find lower 3dB frequency by linear interpolation */
        double f_lower = f_peak;
        for (int j = i - 1; j >= 0; j--) {
            if (Z_magnitudes[j] <= Z_3dB) {
                /* Linear interpolation */
                double df = frequencies[j+1] - frequencies[j];
                double dZ = Z_magnitudes[j+1] - Z_magnitudes[j];
                if (fabs(dZ) > 1e-15) {
                    f_lower = frequencies[j] + (Z_3dB - Z_magnitudes[j]) * df / dZ;
                } else {
                    f_lower = frequencies[j];
                }
                break;
            }
        }

        /* Find upper 3dB frequency by linear interpolation */
        double f_upper = f_peak;
        for (int j = i + 1; j < num_points; j++) {
            if (Z_magnitudes[j] <= Z_3dB) {
                double df = frequencies[j] - frequencies[j-1];
                double dZ = Z_magnitudes[j] - Z_magnitudes[j-1];
                if (fabs(dZ) > 1e-15) {
                    f_upper = frequencies[j-1] + (Z_3dB - Z_magnitudes[j-1]) * df / dZ;
                } else {
                    f_upper = frequencies[j];
                }
                break;
            }
        }

        double bw_3dB = f_upper - f_lower;
        double Q = (bw_3dB > 0.0) ? f_peak / bw_3dB : 100.0;

        peaks[num_found].frequency = f_peak;
        peaks[num_found].Z_magnitude = Z_peak;
        peaks[num_found].Q_factor = Q;
        peaks[num_found].width_3dB = bw_3dB;
        peaks[num_found].cause = "auto-detected";
        num_found++;
    }

    return num_found;
}

/**
 * Compute Q factor from 3dB bandwidth.
 *
 * L3: Q = f_res / BW_3dB
 *
 * Q > 10: High Q, sharp resonance
 * Q < 1: Low Q, broad resonance
 *
 * Complexity: O(1)
 */
double pi_q_from_3dB_bandwidth(double f_resonance,
                                double f_lower_3dB,
                                double f_upper_3dB)
{
    double bw = f_upper_3dB - f_lower_3dB;
    if (bw <= 0.0) return 1000.0; /* High Q (very narrow) */
    return f_resonance / bw;
}

/* ==========================================================================
 * L6: Simultaneous Switching Noise (SSN) Analysis
 * ========================================================================== */

/**
 * Compute SSN voltage and timing impact.
 *
 * L6 Canonical Problem: When N CMOS drivers switch simultaneously,
 * the rapid current change through the PDN inductance causes
 * voltage noise:
 *
 *   V_SSN = N * L_eff * dI/dt
 *         = N * L_eff * I_per_driver / t_rise
 *
 * This is the fundamental mechanism of Simultaneous Switching Noise,
 * also called "ground bounce" or "delta-I noise."
 *
 * The resistive contribution is:
 *   V_SSN_R = N * R_eff * I_per_driver
 *
 * Total peak SSN voltage:
 *   V_SSN_peak = V_SSN_R + V_SSN_L
 *              = N * I_per_driver * (R_eff + L_eff / t_rise)
 *
 * RMS estimate (assuming triangular waveform):
 *   V_SSN_rms = V_SSN_peak / sqrt(3)
 *
 * Reference: Paul (2006), Ch 7.3; Bogatin (2018), Ch 9.4
 */
void pi_ssn_analyze(PiSSNAnalysis *ssn)
{
    if (!ssn || ssn->num_drivers <= 0) return;
    if (ssn->tr_rise <= 0.0) ssn->tr_rise = 1e-12; /* 1 ps minimum */

    double I_total = (double)ssn->num_drivers * ssn->I_per_driver;
    double dI_dt = I_total / ssn->tr_rise;

    /* Inductive contribution (dominant at fast edges) */
    double V_L = ssn->L_effective * dI_dt;

    /* Resistive contribution (dominant for DC/slow edges) */
    double V_R = ssn->R_effective * I_total;

    ssn->V_ssn_peak = V_R + V_L;
    ssn->V_ssn_rms = ssn->V_ssn_peak / sqrt(3.0);

    /* Timing pushout: reduced supply voltage increases gate delay */
    /* t_pd ~ 1 / (V_dd - V_th), so delta_t / t_pd ~ delta_V / (V_dd - V_th) */
    double V_th = 0.3 * ssn->V_dd; /* Typical threshold ~0.3*Vdd */
    double V_effective = ssn->V_dd - ssn->V_ssn_peak;
    if (V_effective <= V_th) V_effective = V_th + 0.01;

    /* Assume nominal delay of 100ps for a typical gate */
    double t_pd_nominal = 100e-12;
    double t_pd_degraded = t_pd_nominal * (ssn->V_dd - V_th) / (V_effective - V_th);
    ssn->timing_pushout = t_pd_degraded - t_pd_nominal;
    if (ssn->timing_pushout < 0.0) ssn->timing_pushout = 0.0;
}

/**
 * Compute timing pushout due to SSN.
 *
 * L6: Supply droop increases propagation delay:
 *   delta_t = t_pd_nominal * V_ssn / (V_dd - V_th)
 *
 * Complexity: O(1)
 */
double pi_ssn_timing_pushout(const PiSSNAnalysis *ssn, double t_pd_nominal)
{
    if (!ssn || ssn->V_dd <= 0.0) return 0.0;

    double V_th = 0.3 * ssn->V_dd;
    double V_eff = ssn->V_dd - ssn->V_ssn_peak;
    if (V_eff <= V_th) V_eff = V_th + 0.001;

    return t_pd_nominal * (ssn->V_dd - V_th) / (V_eff - V_th) - t_pd_nominal;
}

/* ==========================================================================
 * L6: Eye Diagram from Supply Noise
 * ========================================================================== */

/**
 * Estimate eye closure from supply noise.
 *
 * L6: Power supply noise directly reduces the eye opening.
 *
 * Eye height reduction:
 *   The supply noise couples to the signal through the PSRR
 *   (Power Supply Rejection Ratio). For a simple CMOS inverter:
 *
 *   V_OH = V_dd (ideal)
 *   V_OH_real = V_dd - V_noise_pp
 *   Eye height = V_swing - 2 * V_noise_rms * sqrt(2)
 *
 * Jitter from supply noise:
 *   The noise on the supply modulates the switching threshold,
 *   causing timing jitter:
 *
 *   delta_t = V_noise / (dV/dt)
 *   where dV/dt ~ 0.8 * V_swing / t_rise (for 20-80% rise time)
 *
 *   t_jitter_rms = V_noise_rms / slew_rate
 *
 * Complexity: O(1)
 * Reference: Bogatin (2018), Ch 10 "Power-Aware Signal Integrity"
 */
void pi_eye_from_supply_noise(double V_swing, double t_rise,
                               double V_noise_rms, double data_rate,
                               PiEyeMetrics *metrics)
{
    if (!metrics) return;
    memset(metrics, 0, sizeof(PiEyeMetrics));

    metrics->V_supply_ideal = V_swing;
    metrics->V_noise_rms = V_noise_rms;

    /* Eye height: swing reduced by noise */
    /* Peak-to-peak noise ~ 6 * RMS for Gaussian (99.7%) */
    double V_noise_pp = V_noise_rms * 6.0;
    metrics->eye_height_V = V_swing - V_noise_pp;
    if (metrics->eye_height_V < 0.0) metrics->eye_height_V = 0.0;

    /* Jitter from supply noise via slew rate */
    double slew_rate = 0.8 * V_swing / t_rise;
    if (slew_rate > 0.0) {
        metrics->jitter_rms_sec = V_noise_rms / slew_rate;
        metrics->jitter_pp_sec = V_noise_pp / slew_rate;
    }

    /* Eye width: 1 UI minus jitter */
    double UI = 1.0 / data_rate;
    metrics->eye_width_UI = (UI - metrics->jitter_pp_sec) / UI;
    if (metrics->eye_width_UI < 0.0) metrics->eye_width_UI = 0.0;

    /* BER estimate using Q-factor method */
    double Q_eye = metrics->eye_height_V / (2.0 * V_noise_rms);
    if (Q_eye > 0.0) {
        /* erfc approximation: erfc(x) ~ exp(-x^2) / (x * sqrt(pi)) */
        double x = Q_eye / sqrt(2.0);
        metrics->BER_estimate = 0.5 * erfc(x);
    } else {
        metrics->BER_estimate = 0.5;
    }
}

/**
 * Estimate BER from eye metrics.
 *
 * L6: BER = 0.5 * erfc(Q / sqrt(2))
 *
 * Using Abramowitz & Stegun approximation for erfc.
 *
 * Complexity: O(1)
 */
double pi_ber_from_eye_metrics(const PiEyeMetrics *metrics)
{
    if (!metrics) return 0.5;
    return metrics->BER_estimate;
}

/* ==========================================================================
 * L5: Decoupling Effectiveness & FOM
 * ========================================================================== */

/**
 * Compute decoupling effectiveness across frequency band.
 *
 * L5: effectiveness = (1/N) * sum over k=1..N of I(Z_k <= Z_target)
 * where I() is the indicator function.
 *
 * A value of 1.0 means the impedance is below Z_target at all
 * tested frequencies (fully compliant).
 *
 * Complexity: O(N)
 */
double pi_decoupling_effectiveness(const double *frequencies,
                                    const double *Z_magnitudes,
                                    int num_points,
                                    double Z_target)
{
    if (!frequencies || !Z_magnitudes || num_points <= 0 || Z_target <= 0.0) {
        return 0.0;
    }

    int compliant_points = 0;
    for (int i = 0; i < num_points; i++) {
        if (Z_magnitudes[i] <= Z_target) {
            compliant_points++;
        }
    }

    return (double)compliant_points / (double)num_points;
}

/**
 * Compute PDN Figure of Merit.
 *
 * L5: FOM = C_total / (L_total * R_total)
 *
 * Rationale:
 *   - Larger C: more charge storage (good)
 *   - Smaller L: faster transient response (good)
 *   - Smaller R: lower DC losses (good)
 *
 * This provides a single-number comparison metric for PDN designs.
 * Higher FOM = better PDN.
 *
 * Complexity: O(1)
 */
double pi_pdn_figure_of_merit(double C_total, double L_total, double R_total)
{
    if (L_total <= 0.0 || R_total <= 0.0) return 0.0;
    return C_total / (L_total * R_total);
}

/* ==========================================================================
 * L8: Stability Margin Analysis
 * ========================================================================== */

/**
 * Check PDN stability using Middlebrook criterion.
 *
 * L8: For cascaded PDN stages, the Middlebrook criterion prevents
 * oscillation due to impedance interaction:
 *
 *   T_M = |Z_out_source| / |Z_in_load| << 1  at all frequencies
 *
 * Stability margin in dB:
 *   margin = -20 * log10(max_freq(|Z_out| / |Z_in|))
 *
 * Positive margin: stable (|Z_out| < |Z_in|)
 * Margin < 6 dB: marginal stability risk
 * Negative margin: potential oscillation
 *
 * Complexity: O(N) per frequency sweep
 * Reference: Middlebrook (1976), "Input Filter Considerations"
 */
double pi_pdn_stability_margin(const double complex *Z_source,
                                const double complex *Z_load,
                                int num_points)
{
    if (!Z_source || !Z_load || num_points <= 0) return -100.0;

    double max_ratio = 0.0;

    for (int i = 0; i < num_points; i++) {
        double Zs_mag = cabs(Z_source[i]);
        double Zl_mag = cabs(Z_load[i]);

        if (Zl_mag > 1e-15) {
            double ratio = Zs_mag / Zl_mag;
            if (ratio > max_ratio) max_ratio = ratio;
        }
    }

    if (max_ratio <= 0.0) return 100.0; /* Ideal: infinite margin */

    /* Convert to dB (positive = stable margin) */
    return -20.0 * log10(max_ratio);
}
