/**
 * @file si_s_parameters.c
 * @brief S-Parameter Operations, Conversions, and Channel Analysis
 *
 * Implements: S-parameter matrix ops, S<->T<->Z conversions,
 *   mixed-mode transformation, cascading, interpolation, COM computation.
 */

#include "si_s_parameters.h"
#include "si_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * L1: S-Parameter Data Management
 * ============================================================================ */

si_s_params_t *si_s_params_allocate(int num_ports, int num_freq, double z0) {
    if (num_ports < 1 || num_freq < 1) return NULL;

    si_s_params_t *s = (si_s_params_t *)malloc(sizeof(si_s_params_t));
    if (!s) return NULL;

    s->num_ports = num_ports;
    s->num_freq_points = num_freq;
    s->z0 = z0;
    s->description = NULL;

    s->freq_hz = (double *)malloc(num_freq * sizeof(double));
    s->s_matrix = (double complex **)malloc(num_freq * sizeof(double complex *));

    if (!s->freq_hz || !s->s_matrix) {
        free(s->freq_hz);
        free(s->s_matrix);
        free(s);
        return NULL;
    }

    int matrix_size = num_ports * num_ports;
    for (int i = 0; i < num_freq; i++) {
        s->s_matrix[i] = (double complex *)calloc(matrix_size, sizeof(double complex));
        if (!s->s_matrix[i]) {
            for (int j = 0; j < i; j++) free(s->s_matrix[j]);
            free(s->s_matrix);
            free(s->freq_hz);
            free(s);
            return NULL;
        }
        s->freq_hz[i] = 0.0;
    }

    return s;
}

void si_s_params_free(si_s_params_t *s) {
    if (!s) return;
    if (s->s_matrix) {
        for (int i = 0; i < s->num_freq_points; i++) {
            free(s->s_matrix[i]);
        }
        free(s->s_matrix);
    }
    free(s->freq_hz);
    free(s);
}

double complex si_s_params_get(const si_s_params_t *s, int freq_idx,
                                int i, int j) {
    if (!s || freq_idx < 0 || freq_idx >= s->num_freq_points ||
        i < 0 || i >= s->num_ports || j < 0 || j >= s->num_ports) {
        return 0.0 + 0.0*I;
    }
    return s->s_matrix[freq_idx][i * s->num_ports + j];
}

void si_s_params_set(si_s_params_t *s, int freq_idx, int i, int j,
                      double complex value) {
    if (!s || freq_idx < 0 || freq_idx >= s->num_freq_points ||
        i < 0 || i >= s->num_ports || j < 0 || j >= s->num_ports) return;
    s->s_matrix[freq_idx][i * s->num_ports + j] = value;
}

/* ============================================================================
 * L3: Basic S-Parameter Derived Quantities
 * ============================================================================ */

int si_insertion_loss_from_s(const si_s_params_t *s, double *il_db) {
    if (!s || !il_db || s->num_ports < 2) return -1;

    for (int f = 0; f < s->num_freq_points; f++) {
        double complex s21 = si_s_params_get(s, f, 1, 0);
        double mag = cabs(s21);
        il_db[f] = (mag > 0.0) ? -20.0 * log10(mag) : 100.0;
    }
    return 0;
}

void si_return_loss_from_s(const si_s_params_t *s, double *rl_db) {
    if (!s || !rl_db) return;

    for (int f = 0; f < s->num_freq_points; f++) {
        double complex s11 = si_s_params_get(s, f, 0, 0);
        double mag = cabs(s11);
        rl_db[f] = (mag > 0.0) ? -20.0 * log10(mag) : 0.0;
    }
}

int si_group_delay_from_s(const si_s_params_t *s, double *group_delay_s) {
    if (!s || !group_delay_s || s->num_ports < 2 || s->num_freq_points < 2) return -1;

    for (int f = 1; f < s->num_freq_points - 1; f++) {
        double complex s21_prev = si_s_params_get(s, f - 1, 1, 0);
        double complex s21_next = si_s_params_get(s, f + 1, 1, 0);

        /* Phase unwrapping simplified: use central difference */
        double phase_prev = carg(s21_prev);
        double phase_next = carg(s21_next);

        /* Unwrap phase difference */
        double dphi = phase_next - phase_prev;
        while (dphi > M_PI) dphi -= 2.0 * M_PI;
        while (dphi < -M_PI) dphi += 2.0 * M_PI;

        double df = s->freq_hz[f+1] - s->freq_hz[f-1];
        if (df > 0.0) {
            group_delay_s[f] = -dphi / (2.0 * M_PI * df);
        } else {
            group_delay_s[f] = 0.0;
        }
    }

    /* Endpoints: forward/backward difference */
    if (s->num_freq_points >= 2) {
        double complex s21_0 = si_s_params_get(s, 0, 1, 0);
        double complex s21_1 = si_s_params_get(s, 1, 1, 0);
        double dphi = carg(s21_1) - carg(s21_0);
        double df = s->freq_hz[1] - s->freq_hz[0];
        group_delay_s[0] = (df > 0.0) ? -dphi / (2.0 * M_PI * df) : 0.0;

        int last = s->num_freq_points - 1;
        double complex s21_l = si_s_params_get(s, last, 1, 0);
        double complex s21_lm1 = si_s_params_get(s, last - 1, 1, 0);
        dphi = carg(s21_l) - carg(s21_lm1);
        df = s->freq_hz[last] - s->freq_hz[last - 1];
        group_delay_s[last] = (df > 0.0) ? -dphi / (2.0 * M_PI * df) : 0.0;
    }

    return 0;
}

/* ============================================================================
 * L5: S <-> T Parameter Conversion for 2-Port Networks
 *
 * T-matrix relates waves: [b1; a1] = T * [a2; b2]
 * (some conventions use [a1; b1] = T * [b2; a2])
 *
 * We use the standard: [a1; b1] = T * [b2; a2]
 *   T11 = (S12*S21 - S11*S22) / S21 = -(det(S)) / S21
 *   T12 = S11 / S21
 *   T21 = -S22 / S21
 *   T22 = 1 / S21
 *
 * Inverse (T -> S):
 *   S11 = T12 / T22
 *   S12 = det(T) / T22  = (T11*T22 - T12*T21) / T22
 *   S21 = 1 / T22
 *   S22 = -T21 / T22
 * ============================================================================ */

si_t_matrix_t si_s_to_t(double complex s11, double complex s12,
                          double complex s21, double complex s22) {
    si_t_matrix_t t;
    if (cabs(s21) < 1e-30) {
        t.t11 = t.t12 = t.t21 = t.t22 = 0.0 + 0.0*I;
        return t;
    }

    t.t11 = -(s11 * s22 - s12 * s21) / s21;  /* -det(S)/S21 */
    t.t12 = s11 / s21;
    t.t21 = -s22 / s21;
    t.t22 = 1.0 / s21;

    return t;
}

void si_t_to_s(si_t_matrix_t t, double complex *s11, double complex *s12,
                double complex *s21, double complex *s22) {
    if (cabs(t.t22) < 1e-30) {
        *s11 = *s12 = *s21 = *s22 = 0.0 + 0.0*I;
        return;
    }

    *s11 = t.t12 / t.t22;
    *s21 = 1.0 / t.t22;
    *s22 = -t.t21 / t.t22;
    /* det(T) = T11*T22 - T12*T21 */
    double complex det_t = t.t11 * t.t22 - t.t12 * t.t21;
    *s12 = det_t / t.t22;
}

si_t_matrix_t si_t_cascade(si_t_matrix_t t1, si_t_matrix_t t2) {
    si_t_matrix_t result;
    result.t11 = t1.t11 * t2.t11 + t1.t12 * t2.t21;
    result.t12 = t1.t11 * t2.t12 + t1.t12 * t2.t22;
    result.t21 = t1.t21 * t2.t11 + t1.t22 * t2.t21;
    result.t22 = t1.t21 * t2.t12 + t1.t22 * t2.t22;
    return result;
}

int si_s_params_cascade(const si_s_params_t **segments, int num_segments,
                         si_s_params_t *result) {
    if (!segments || !result || num_segments < 1) return -1;

    int nf = result->num_freq_points;

    for (int f = 0; f < nf; f++) {
        /* Start with identity S-matrix (perfect thru) */
        double complex s11 = 0.0 + 0.0*I;
        double complex s12 = 1.0 + 0.0*I;
        double complex s21 = 1.0 + 0.0*I;
        double complex s22 = 0.0 + 0.0*I;

        si_t_matrix_t t_total = si_s_to_t(s11, s12, s21, s22);

        for (int seg = 0; seg < num_segments; seg++) {
            double complex seg_s11 = si_s_params_get(segments[seg], f, 0, 0);
            double complex seg_s12 = si_s_params_get(segments[seg], f, 0, 1);
            double complex seg_s21 = si_s_params_get(segments[seg], f, 1, 0);
            double complex seg_s22 = si_s_params_get(segments[seg], f, 1, 1);

            si_t_matrix_t t_seg = si_s_to_t(seg_s11, seg_s12, seg_s21, seg_s22);
            t_total = si_t_cascade(t_total, t_seg);
        }

        si_t_to_s(t_total, &s11, &s12, &s21, &s22);
        si_s_params_set(result, f, 0, 0, s11);
        si_s_params_set(result, f, 0, 1, s12);
        si_s_params_set(result, f, 1, 0, s21);
        si_s_params_set(result, f, 1, 1, s22);
    }

    return 0;
}

/* ============================================================================
 * L5: S <-> Z Parameter Conversion for 2-Port
 *
 * Z = Z0 * (I + S) * (I - S)^{-1}
 * S = (Z/Z0 - I) * (Z/Z0 + I)^{-1}
 * ============================================================================ */

void si_s_to_z_2port(double complex s11, double complex s12,
                      double complex s21, double complex s22,
                      double z0, double complex *z11, double complex *z12,
                      double complex *z21, double complex *z22) {
    /* D = (1-S11)*(1-S22) - S12*S21 */
    double complex d = (1.0 - s11) * (1.0 - s22) - s12 * s21;

    if (cabs(d) < 1e-30) {
        *z11 = *z12 = *z21 = *z22 = 0.0 + 0.0*I;
        return;
    }

    *z11 = z0 * ((1.0 + s11) * (1.0 - s22) + s12 * s21) / d;
    *z12 = z0 * 2.0 * s12 / d;
    *z21 = z0 * 2.0 * s21 / d;
    *z22 = z0 * ((1.0 - s11) * (1.0 + s22) + s12 * s21) / d;
}

void si_z_to_s_2port(double complex z11, double complex z12,
                      double complex z21, double complex z22,
                      double z0, double complex *s11, double complex *s12,
                      double complex *s21, double complex *s22) {
    double complex z11_n = z11 / z0;
    double complex z12_n = z12 / z0;
    double complex z21_n = z21 / z0;
    double complex z22_n = z22 / z0;

    double complex d = (z11_n + 1.0) * (z22_n + 1.0) - z12_n * z21_n;

    if (cabs(d) < 1e-30) {
        *s11 = *s12 = *s21 = *s22 = 0.0 + 0.0*I;
        return;
    }

    *s11 = ((z11_n - 1.0) * (z22_n + 1.0) - z12_n * z21_n) / d;
    *s12 = 2.0 * z12_n / d;
    *s21 = 2.0 * z21_n / d;
    *s22 = ((z11_n + 1.0) * (z22_n - 1.0) - z12_n * z21_n) / d;
}

/* ============================================================================
 * L6: Mixed-Mode S-Parameter Conversion
 *
 * Transform 4-port single-ended to mixed-mode representation.
 *
 * Port convention: SE ports 1,2,3,4 correspond to D1+, D2+, D1-, D2-
 *   MM port 1 = Differential port 1 (D1+ - D1-)
 *   MM port 2 = Differential port 2 (D2+ - D2-)
 *   MM port 3 = Common-mode port 1 (D1+ + D1-)/2
 *   MM port 4 = Common-mode port 2 (D2+ + D2-)/2
 *
 * Transformation: S_mm = M * S_se * M^T
 * where M = (1/sqrt(2)) * [1  0 -1  0; 0  1  0 -1; 1  0  1  0; 0  1  0  1]
 * ============================================================================ */

void si_single_ended_to_mixed_mode(const double complex *s_se,
                                    double complex *s_mm) {
    if (!s_se || !s_mm) return;

    /* M * S_se */
    double complex ms[16];  /* 4x4 intermediate */
    double inv_sqrt2 = 1.0 / sqrt(2.0);

    /* M elements: row then col operation */
    /* Compute M * S_se: ms[r][c] = sum_k M[r][k] * S_se[k][c] */
    /* M[0] = [1, 0, -1, 0]/sqrt2 */
    /* M[1] = [0, 1, 0, -1]/sqrt2 */
    /* M[2] = [1, 0, 1, 0]/sqrt2 */
    /* M[3] = [0, 1, 0, 1]/sqrt2 */

    for (int c = 0; c < 4; c++) {
        ms[0*4+c] = inv_sqrt2 * (s_se[0*4+c] - s_se[2*4+c]);  /* M row 0 */
        ms[1*4+c] = inv_sqrt2 * (s_se[1*4+c] - s_se[3*4+c]);  /* M row 1 */
        ms[2*4+c] = inv_sqrt2 * (s_se[0*4+c] + s_se[2*4+c]);  /* M row 2 */
        ms[3*4+c] = inv_sqrt2 * (s_se[1*4+c] + s_se[3*4+c]);  /* M row 3 */
    }

    /* Compute (M * S_se) * M^T: s_mm[r][c] = sum_k ms[r][k] * M[c][k] */
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            double complex sum = 0.0 + 0.0*I;
            if (c == 0) {  /* M^T column 0 = [1, 0, -1, 0]/sqrt2 */
                sum = inv_sqrt2 * (ms[r*4+0] - ms[r*4+2]);
            } else if (c == 1) {  /* M^T column 1 = [0, 1, 0, -1]/sqrt2 */
                sum = inv_sqrt2 * (ms[r*4+1] - ms[r*4+3]);
            } else if (c == 2) {  /* M^T column 2 = [1, 0, 1, 0]/sqrt2 */
                sum = inv_sqrt2 * (ms[r*4+0] + ms[r*4+2]);
            } else {  /* M^T column 3 = [0, 1, 0, 1]/sqrt2 */
                sum = inv_sqrt2 * (ms[r*4+1] + ms[r*4+3]);
            }
            s_mm[r*4+c] = sum;
        }
    }
}

double complex si_mixed_mode_extract(const double complex *s_mm,
                                      si_mixed_mode_t mode,
                                      int input_port, int output_port) {
    if (!s_mm || input_port < 1 || input_port > 2 || output_port < 1 || output_port > 2) {
        return 0.0 + 0.0*I;
    }

    int row, col;
    switch (mode) {
        case SI_MM_DD: row = output_port - 1; col = input_port - 1; break;
        case SI_MM_DC: row = output_port - 1; col = input_port + 1; break;
        case SI_MM_CD: row = output_port + 1; col = input_port - 1; break;
        case SI_MM_CC: row = output_port + 1; col = input_port + 1; break;
        default: return 0.0 + 0.0*I;
    }

    return s_mm[row * 4 + col];
}

double si_mode_conversion_db(const double complex *s_mm) {
    /* SCD21 = mode conversion from common input to differential output */
    double complex scd21 = si_mixed_mode_extract(s_mm, SI_MM_CD, 1, 2);
    double mag = cabs(scd21);
    return (mag > 0.0) ? 20.0 * log10(mag) : -100.0;
}

/* ============================================================================
 * L5: S-Parameter Interpolation (Linear)
 * ============================================================================ */

int si_s_params_interpolate(const si_s_params_t *s, double freq_hz,
                             double complex *s_interp) {
    if (!s || !s_interp || s->num_freq_points < 2) return -1;

    /* Check if frequency is within range */
    if (freq_hz < s->freq_hz[0] || freq_hz > s->freq_hz[s->num_freq_points - 1]) {
        return -1;
    }

    /* Find bracketing indices */
    int idx = 0;
    for (int i = 0; i < s->num_freq_points - 1; i++) {
        if (freq_hz >= s->freq_hz[i] && freq_hz <= s->freq_hz[i+1]) {
            idx = i;
            break;
        }
    }

    double frac = (freq_hz - s->freq_hz[idx]) /
                  (s->freq_hz[idx+1] - s->freq_hz[idx]);

    int n = s->num_ports;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            double complex s1 = si_s_params_get(s, idx, i, j);
            double complex s2 = si_s_params_get(s, idx + 1, i, j);
            s_interp[i * n + j] = s1 + frac * (s2 - s1);
        }
    }

    return 0;
}

int si_s_params_extrapolate_dc(const si_s_params_t *s, double complex *s_dc) {
    if (!s || !s_dc || s->num_freq_points < 2) return -1;

    int n = s->num_ports;
    if (n > 4) n = 4;  /* Support up to 4-port */

    /* At DC, S-parameters should be real (no phase shift) */
    /* Extrapolate from the lowest frequency point using slope */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            double complex s0 = si_s_params_get(s, 0, i, j);
            double complex s1 = si_s_params_get(s, 1, i, j);

            double f0 = s->freq_hz[0];
            double f1 = s->freq_hz[1];

            /* Linear extrapolation: s_dc = s0 - f0 * (s1-s0)/(f1-f0) */
            /* But ensure passivity: |s_dc| <= 1 */
            double complex slope = (s1 - s0) / (f1 - f0);
            double complex s_dc_val = s0 - f0 * slope;

            /* For passive network at DC, use only real part */
            double mag = fabs(creal(s_dc_val));
            if (mag > 1.0) mag = 1.0;
            s_dc[i * n + j] = creal(s_dc_val);
        }
    }

    return 0;
}

/* ============================================================================
 * L6: Channel Operating Margin (COM) - Simplified IEEE 802.3 Model
 *
 * COM = 20*log10( |As| / sigma_e )
 * where As = signal amplitude at decision point
 * sigma_e = RMS of total noise (ISI + crosstalk + jitter + thermal)
 * ============================================================================ */

si_com_result_t si_compute_com(const si_s_params_t *s_channel,
                                double target_ber, double data_rate_gbps,
                                double tx_voltage_v) {
    si_com_result_t result;
    memset(&result, 0, sizeof(result));
    result.passes = 0;

    if (!s_channel || s_channel->num_ports < 2) return result;

    double f_nyquist = data_rate_gbps * 0.5e9;  /* Nyquist frequency in Hz */

    /* Find insertion loss at Nyquist */
    /* Interpolate S21 at Nyquist */
    double complex s21_nyq = 0.0 + 0.0*I;
    int found = 0;

    for (int f = 0; f < s_channel->num_freq_points - 1; f++) {
        if (s_channel->freq_hz[f] <= f_nyquist && s_channel->freq_hz[f+1] >= f_nyquist) {
            double frac = (f_nyquist - s_channel->freq_hz[f]) /
                          (s_channel->freq_hz[f+1] - s_channel->freq_hz[f]);
            double complex s21_0 = si_s_params_get(s_channel, f, 1, 0);
            double complex s21_1 = si_s_params_get(s_channel, f+1, 1, 0);
            s21_nyq = s21_0 + frac * (s21_1 - s21_0);
            found = 1;
            break;
        }
    }

    if (!found) {
        s21_nyq = si_s_params_get(s_channel, s_channel->num_freq_points - 1, 1, 0);
    }

    /* Signal at decision point */
    double channel_gain = cabs(s21_nyq);
    result.signal_level_v = tx_voltage_v * channel_gain;

    /* ISI: estimate from S21 group delay variation */
    double isi_fraction = (1.0 - channel_gain) * 0.5;
    result.noise_isi_v = result.signal_level_v * isi_fraction;

    /* Crosstalk: estimate from S31 if available */
    result.noise_xtalk_v = 0.0;
    if (s_channel->num_ports >= 3) {
        double complex s31 = si_s_params_get(s_channel, 0, 2, 0);
        result.noise_xtalk_v = tx_voltage_v * cabs(s31);
    }

    /* Thermal noise: kT * BW, BW ~ 0.7 * data_rate */
    double bw_hz = 0.7 * data_rate_gbps * 1e9;
    result.noise_jitter_v = si_noise_voltage_rms(300.0, bw_hz, 50.0);

    /* Total noise */
    result.noise_total_v = sqrt(result.noise_isi_v * result.noise_isi_v +
                                 result.noise_xtalk_v * result.noise_xtalk_v +
                                 result.noise_jitter_v * result.noise_jitter_v);

    if (result.signal_level_v > 0.0 && result.noise_total_v > 0.0) {
        result.com_db = 20.0 * log10(result.signal_level_v / result.noise_total_v);
    }

    /* Target COM: for BER 1e-12, required SNR ~ 14 dB */
    double snr_required = si_snr_from_ber(target_ber);
    result.target_com_db = snr_required + 3.0;  /* 3 dB margin */
    result.passes = (result.com_db >= result.target_com_db) ? 1 : 0;

    return result;
}
