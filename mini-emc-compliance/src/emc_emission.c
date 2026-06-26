/**
 * @file emc_emission.c
 * @brief EMI Emission Prediction — DM/CM Radiation, Clock Harmonics, Pre-compliance
 *
 * Implements:
 *   - L1: DM loop radiation, CM cable radiation
 *   - L3: Fourier analysis of trapezoidal clock harmonics
 *   - L4: PCB trace radiation (Ott's equations)
 *   - L5: Pre-compliance emission scanning algorithms
 *   - L6: Full pre-compliance report generation
 *
 * References:
 *   - Ott, H.W. "EMC Engineering" Ch.11-12
 *   - Paul, C.R. "Introduction to EMC" Ch.3
 *   - CISPR 16-2-3 (RE measurement)
 */

#include "emc_emission.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L1: Differential-Mode Loop Radiation
 * ============================================================================
 *
 * For a small loop (magnetic dipole) carrying DM current:
 *
 * Far-field E_max (theta = 90°, broadside):
 *   |E| = (eta0 * beta^2 * I * A) / (4 * pi * r)
 *   where eta0 = 377Ω, beta = 2*pi/lambda, I = current [A], A = loop area [m^2]
 *
 * Simplifying (numerical form):
 *   |E| ≈ 1.316e-14 * f^2 * I * A / r   [V/m]
 *
 * This formula is valid for r > lambda/(2*pi) (far field) and
 * loop dimensions << lambda.
 *
 * For near-field extrapolation, magnetic field H falls as 1/r^3.
 * E/H ratio transitions from low-Z to Z0 with distance.
 */

double emc_dm_radiation_loop(double current_dm_A, double loop_area_m2,
                              double freq_hz, double distance_m)
{
    if (current_dm_A <= 0.0 || loop_area_m2 <= 0.0 ||
        freq_hz <= 0.0 || distance_m <= 0.0) {
        return 0.0;
    }

    /* |E| = (Z0 * pi * I * A * f^2) / (c^2 * r)  [exact] */
    double Z0 = EMC_Z0_OHMS;
    double c  = EMC_C0_MPS;
    double numerator = Z0 * M_PI * current_dm_A * loop_area_m2 * freq_hz * freq_hz;
    double denominator = c * c * distance_m;

    return numerator / denominator;
}

double emc_cm_radiation_cable(double current_cm_A, double cable_length_m,
                               double freq_hz, double distance_m)
{
    if (current_cm_A <= 0.0 || cable_length_m <= 0.0 ||
        freq_hz <= 0.0 || distance_m <= 0.0) {
        return 0.0;
    }

    /* For a short monopole (L << lambda):
     * |E_max| = (Z0 * I * L * f) / (2 * c * r)
     *
     * For L approaching lambda/4, the pattern changes, but this
     * remains a reasonable upper bound for EMC prediction.
     *
     * The full expression (Ott Eq. 11-27):
     * |E| ≈ 1.257e-6 * f * I * L / r   [V/m]
     *
     * which gives the same as:
     * |E| = (Z0 * I * L * f) / (2 * c * r)
     *     = (377 * I * L * f) / (2 * 3e8 * r)
     *     = 6.283e-7 * I * L * f / r   [V/m]
     *
     * Both are equivalent (within small numerical differences).
     */
    double Z0 = EMC_Z0_OHMS;
    double c  = EMC_C0_MPS;

    /* Use the exact formula */
    return (Z0 * current_cm_A * cable_length_m * freq_hz) /
           (2.0 * c * distance_m);
}

/* ============================================================================
 * L3: Fourier Harmonic Analysis of Trapezoidal Clock Waveforms
 * ============================================================================
 *
 * A periodic trapezoidal waveform with:
 *   - Amplitude A, period T, pulse width tau = D*T (D = duty cycle)
 *   - Rise time tr, fall time tf
 *
 * Fourier series (exponential form):
 *   v(t) = sum_{n=-inf}^{inf} C_n * exp(j*2*pi*n*f0*t)
 *
 * where:
 *   C_n = (A*tau/T) * sinc(pi*n*tau/T) * sinc(pi*n*tr/T)
 *
 * with sinc(x) = sin(x)/x (unnormalized, engineering convention).
 *
 * The magnitude |C_n| gives the harmonic amplitude.
 *
 * Envelope breakpoints:
 *   f1 = 1/(pi*tau) — first corner (pulse-width determined)
 *   f2 = 1/(pi*tr)  — second corner (rise-time determined)
 *
 * Below f1: flat at 2A*tau/T (peak-to-peak equivalent)
 * f1 to f2: -20 dB/decade roll-off
 * Above f2: -40 dB/decade roll-off
 *
 * This is the most important concept in EMC clock management:
 * slowing rise times (increasing tr) lowers f2 and reduces
 * high-frequency emissions by 40 dB/decade.
 *
 * Reference: Paul Ch.3, Ott Ch.11
 */

double emc_clock_harmonic_amplitude(const emc_clock_params_t *params, int n)
{
    if (!params || n <= 0 || params->fundamental_hz <= 0.0 ||
        params->duty_cycle <= 0.0 || params->duty_cycle >= 1.0) {
        return 0.0;
    }

    double T  = 1.0 / params->fundamental_hz;        /* Period [s]     */
    double tau = params->duty_cycle * T;               /* Pulse width    */
    double tr = params->rise_time_s;
    double tf = params->fall_time_s;
    double A  = params->amplitude_v;

    /* Use average rise/fall time */
    double tr_avg = (tr + tf) / 2.0;

    /* sinc(pi*n*tau/T) using unnormalized sinc */
    double arg_tau = M_PI * n * tau / T;
    double sinc_tau = (fabs(arg_tau) < 1e-12) ? 1.0 : sin(arg_tau) / arg_tau;

    double arg_tr = M_PI * n * tr_avg / T;
    double sinc_tr = (fabs(arg_tr) < 1e-12) ? 1.0 : sin(arg_tr) / arg_tr;

    /* |C_n| = 2*A*(tau/T)*|sinc_tau|*|sinc_tr| */
    return 2.0 * A * (tau / T) * fabs(sinc_tau) * fabs(sinc_tr);
}

double emc_clock_harmonic_dbuv(const emc_clock_params_t *params, int n)
{
    double amplitude_v = emc_clock_harmonic_amplitude(params, n);
    if (amplitude_v <= 0.0) return -DBL_MAX;
    return 20.0 * log10(amplitude_v / 1e-6);
}

double emc_clock_peak_harmonic(const emc_clock_params_t *params,
                                int nmax, int *n_peak)
{
    if (!params || nmax <= 0) {
        if (n_peak) *n_peak = 0;
        return 0.0;
    }

    double max_amp = 0.0;
    int peak_idx = 1;

    for (int n = 1; n <= nmax; n++) {
        double amp = emc_clock_harmonic_amplitude(params, n);
        if (amp > max_amp) {
            max_amp = amp;
            peak_idx = n;
        }
    }

    if (n_peak) *n_peak = peak_idx;
    return max_amp;
}

double emc_clock_f1_corner(const emc_clock_params_t *params)
{
    if (!params || params->fundamental_hz <= 0.0 || params->duty_cycle <= 0.0) {
        return 0.0;
    }
    double tau = params->duty_cycle / params->fundamental_hz;
    return 1.0 / (M_PI * tau);
}

double emc_clock_f2_corner(const emc_clock_params_t *params)
{
    if (!params || params->rise_time_s <= 0.0) {
        return INFINITY;
    }
    return 1.0 / (M_PI * params->rise_time_s);
}

double emc_clock_spectral_envelope(const emc_clock_params_t *params,
                                    double freq_hz)
{
    if (!params || freq_hz <= 0.0) return 0.0;

    double T   = 1.0 / params->fundamental_hz;
    double tau = params->duty_cycle * T;
    double tr  = (params->rise_time_s + params->fall_time_s) / 2.0;
    double A   = params->amplitude_v;

    /* Continuous envelope (single-sided magnitude spectrum):
     * S(f) = 2*A*tau * |sinc(pi*f*tau)| * |sinc(pi*f*tr)|
     */
    double arg_tau = M_PI * freq_hz * tau;
    double sinc_tau = (fabs(arg_tau) < 1e-12) ? 1.0 : sin(arg_tau) / arg_tau;

    double arg_tr = M_PI * freq_hz * tr;
    double sinc_tr = (fabs(arg_tr) < 1e-12) ? 1.0 : sin(arg_tr) / arg_tr;

    return 2.0 * A * tau * fabs(sinc_tau) * fabs(sinc_tr);
}

/* ============================================================================
 * L4: PCB Trace Radiation
 * ============================================================================
 *
 * For microstrip traces above a ground plane:
 *
 * The signal current flows out on the trace and returns on the
 * ground plane. At low frequencies, the return current spreads out;
 * at high frequencies (skin effect), it concentrates directly under
 * the trace, minimizing the loop area.
 *
 * Effective loop area: A_eff ≈ L_trace * h  (h = height above plane)
 *
 * The DM emission from this loop:
 *   |E| = (Z0 * pi * I * A_eff * f^2) / (c^2 * r)
 *
 * For maximum emission, the differential current is the peak
 * harmonic current from the clock waveform analysis.
 *
 * Reference: Ott Ch.16, Paul Ch.4
 */

double emc_trace_loop_area(const emc_pcb_trace_t *trace)
{
    if (!trace || trace->trace_length_m <= 0.0 ||
        trace->height_above_plane_m <= 0.0) {
        return 0.0;
    }
    return trace->trace_length_m * trace->height_above_plane_m;
}

double emc_trace_radiation(const emc_pcb_trace_t *trace,
                            double current_dm_A, double freq_hz,
                            double distance_m)
{
    if (!trace || current_dm_A <= 0.0) return 0.0;

    double loop_area = emc_trace_loop_area(trace);
    if (loop_area <= 0.0) return 0.0;

    return emc_dm_radiation_loop(current_dm_A, loop_area, freq_hz, distance_m);
}

double emc_trace_max_current(const emc_pcb_trace_t *trace, double freq_hz,
                              double distance_m, double limit_vpm)
{
    if (!trace || limit_vpm <= 0.0 || freq_hz <= 0.0) return INFINITY;

    double loop_area = emc_trace_loop_area(trace);
    if (loop_area <= 0.0) return INFINITY;

    double Z0 = EMC_Z0_OHMS;
    double c  = EMC_C0_MPS;

    /* Solve: E_limit = (Z0*pi*I_max*A*f^2)/(c^2*r)
     *   I_max = E_limit * c^2 * r / (Z0*pi*A*f^2) */
    double I_max = limit_vpm * c * c * distance_m /
                   (Z0 * M_PI * loop_area * freq_hz * freq_hz);
    return I_max;
}

/* ============================================================================
 * L5: Pre-Compliance Emission Scan
 * ============================================================================
 *
 * A pre-compliance scan sweeps through frequencies and evaluates
 * predicted emissions against regulatory limits at each point.
 *
 * This is the algorithmic core of radiated emission pre-compliance:
 * 1. For each frequency in the scan range
 * 2. Compute the predicted E-field from the PCB trace
 * 3. Look up the regulatory limit at that frequency
 * 4. Compute margin (= limit - measured)
 * 5. Flag marginal (< 6 dB margin) and failing (negative margin)
 */

void emc_precomp_scan_trace(const emc_pcb_trace_t *trace,
                             double current_dm_A,
                             double f_start_hz, double f_end_hz,
                             int num_points,
                             emc_emission_class_t eclass,
                             double distance_m,
                             emc_precomp_scan_point_t *results_out)
{
    if (!trace || !results_out || num_points <= 0 ||
        f_start_hz >= f_end_hz || current_dm_A <= 0.0) {
        return;
    }

    double log_start = log10(f_start_hz);
    double log_end   = log10(f_end_hz);
    double log_step  = (log_end - log_start) / (double)(num_points - 1);

    for (int i = 0; i < num_points; i++) {
        double freq_hz = pow(10.0, log_start + log_step * i);

        /* Predict emission */
        double e_field_vpm = emc_trace_radiation(trace, current_dm_A,
                                                  freq_hz, distance_m);
        double measured_dbuvpm = emc_v_to_dbuv(e_field_vpm);

        /* Get limit */
        double limit_dbuvpm = emc_fcc15_radiated_limit(freq_hz, eclass,
                                                        distance_m);

        results_out[i].freq_hz = freq_hz;
        results_out[i].measured_dbuv_per_m = measured_dbuvpm;
        results_out[i].limit_dbuv_per_m = limit_dbuvpm;

        if (limit_dbuvpm <= -DBL_MAX * 0.5) {
            results_out[i].margin_db = DBL_MAX;
            results_out[i].is_over_limit = 0;
            results_out[i].is_marginal = 0;
        } else {
            results_out[i].margin_db = limit_dbuvpm - measured_dbuvpm;
            results_out[i].is_over_limit = (results_out[i].margin_db < 0.0) ? 1 : 0;
            results_out[i].is_marginal = (results_out[i].margin_db >= 0.0 &&
                                           results_out[i].margin_db < 6.0) ? 1 : 0;
        }
    }
}

int emc_precomp_find_worst(const emc_precomp_scan_point_t *results,
                            int num_points,
                            double *worst_margin, double *worst_freq)
{
    if (!results || num_points <= 0) {
        if (worst_margin) *worst_margin = 0.0;
        if (worst_freq) *worst_freq = 0.0;
        return -1;
    }

    int worst_idx = 0;
    double worst_val = results[0].margin_db;

    for (int i = 1; i < num_points; i++) {
        if (results[i].margin_db < worst_val) {
            worst_val = results[i].margin_db;
            worst_idx = i;
        }
    }

    if (worst_margin) *worst_margin = worst_val;
    if (worst_freq) *worst_freq = results[worst_idx].freq_hz;
    return worst_idx;
}

void emc_precomp_count_issues(const emc_precomp_scan_point_t *results,
                               int num_points,
                               double marginal_threshold_db,
                               int *count_marginal, int *count_failing)
{
    int marginal = 0, failing = 0;

    if (!results) {
        if (count_marginal) *count_marginal = 0;
        if (count_failing) *count_failing = 0;
        return;
    }

    for (int i = 0; i < num_points; i++) {
        if (results[i].margin_db < 0.0) {
            failing++;
        } else if (results[i].margin_db < marginal_threshold_db) {
            marginal++;
        }
    }

    if (count_marginal) *count_marginal = marginal;
    if (count_failing) *count_failing = failing;
}

/* ============================================================================
 * L6: Canonical Problem — Full Pre-Compliance Report
 * ============================================================================
 *
 * Generates a comprehensive pre-compliance report for a clock-driven
 * PCB trace by evaluating harmonic emissions at each clock harmonic
 * within the radiated emission frequency range.
 */

void emc_precomp_clock_trace_report(emc_precomp_report_t *report_out,
                                     const emc_pcb_trace_t *trace,
                                     const emc_clock_params_t *clock,
                                     emc_emission_class_t eclass,
                                     double distance_m,
                                     int max_harmonic,
                                     emc_precomp_scan_point_t *scan_points)
{
    if (!report_out || !trace || !clock || !scan_points || max_harmonic <= 0) {
        return;
    }

    memset(report_out, 0, sizeof(*report_out));
    strncpy(report_out->device_name, "Clock-Trace EMC Pre-Compliance",
            sizeof(report_out->device_name) - 1);

    report_out->f_start_hz = clock->fundamental_hz;
    report_out->f_end_hz = clock->fundamental_hz * max_harmonic;
    report_out->num_points = max_harmonic;
    report_out->scan_points = scan_points;
    report_out->scan_point_count = max_harmonic;

    double worst_margin = DBL_MAX;
    double worst_freq = 0.0;

    for (int n = 1; n <= max_harmonic; n++) {
        double freq_hz = clock->fundamental_hz * n;

        /* Harmonic amplitude from clock waveform */
        double harmonic_amp_v = emc_clock_harmonic_amplitude(clock, n);

        /* Assume harmonic current is proportional to voltage
         * For a 50Ω system: I ≈ V / 50 */
        double harmonic_current_a = harmonic_amp_v / 50.0;

        /* Radiated emission */
        double e_field_vpm = emc_trace_radiation(trace, harmonic_current_a,
                                                  freq_hz, distance_m);
        double measured_dbuvpm = emc_v_to_dbuv(e_field_vpm);

        double limit_dbuvpm = emc_fcc15_radiated_limit(freq_hz, eclass,
                                                        distance_m);

        scan_points[n-1].freq_hz = freq_hz;
        scan_points[n-1].measured_dbuv_per_m = measured_dbuvpm;
        scan_points[n-1].limit_dbuv_per_m = limit_dbuvpm;

        if (limit_dbuvpm <= -DBL_MAX * 0.5) {
            scan_points[n-1].margin_db = DBL_MAX;
            scan_points[n-1].is_over_limit = 0;
            scan_points[n-1].is_marginal = 0;
        } else {
            scan_points[n-1].margin_db = limit_dbuvpm - measured_dbuvpm;
            scan_points[n-1].is_over_limit =
                (scan_points[n-1].margin_db < 0.0) ? 1 : 0;
            scan_points[n-1].is_marginal =
                (scan_points[n-1].margin_db >= 0.0 &&
                 scan_points[n-1].margin_db < 6.0) ? 1 : 0;
        }

        if (scan_points[n-1].margin_db < worst_margin) {
            worst_margin = scan_points[n-1].margin_db;
            worst_freq = freq_hz;
        }
    }

    report_out->worst_margin_db = worst_margin;
    report_out->worst_freq_hz = worst_freq;

    emc_precomp_count_issues(scan_points, max_harmonic, 6.0,
                              &report_out->marginal_count,
                              &report_out->failing_count);

    report_out->overall_pass = (report_out->failing_count == 0) ? 1 : 0;
}
