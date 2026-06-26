/**
 * @file si_equalization.c
 * @brief Equalization Techniques for High-Speed Serial Links
 *
 * Implements: FFE (Feed-Forward Equalizer), CTLE (Continuous-Time Linear
 *   Equalizer), DFE (Decision-Feedback Equalizer), Zero-Forcing design,
 *   LMS adaptation, combined FFE+DFE MMSE optimization, PAM4 equalization.
 */

#include "si_equalization.h"
#include "si_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * L5: FFE (FIR Filter) Implementation
 * ============================================================================ */

si_ffe_t *si_ffe_create(int num_taps, int pre_cursor_count) {
    if (num_taps < 2 || pre_cursor_count < 0 || pre_cursor_count >= num_taps) return NULL;

    si_ffe_t *ffe = (si_ffe_t *)malloc(sizeof(si_ffe_t));
    if (!ffe) return NULL;

    ffe->num_taps = num_taps;
    ffe->pre_cursor_count = pre_cursor_count;
    ffe->post_cursor_count = num_taps - pre_cursor_count - 1;
    ffe->main_cursor_index = pre_cursor_count;
    ffe->output_swing_v = 1.0;
    ffe->is_adaptive = 0;

    ffe->coefficients = (double *)calloc(num_taps, sizeof(double));
    ffe->tap_delay_registers = (double *)calloc(num_taps, sizeof(double));

    if (!ffe->coefficients || !ffe->tap_delay_registers) {
        free(ffe->coefficients);
        free(ffe->tap_delay_registers);
        free(ffe);
        return NULL;
    }

    /* Default: main tap = 1.0, others = 0 */
    ffe->coefficients[pre_cursor_count] = 1.0;

    return ffe;
}

void si_ffe_free(si_ffe_t *ffe) {
    if (!ffe) return;
    free(ffe->coefficients);
    free(ffe->tap_delay_registers);
    free(ffe);
}

double si_ffe_process(si_ffe_t *ffe, double input) {
    if (!ffe) return input;

    /* Shift delay line (right shift) */
    for (int i = ffe->num_taps - 1; i > 0; i--) {
        ffe->tap_delay_registers[i] = ffe->tap_delay_registers[i-1];
    }
    ffe->tap_delay_registers[0] = input;

    /* FIR convolution */
    double output = 0.0;
    for (int i = 0; i < ffe->num_taps; i++) {
        output += ffe->coefficients[i] * ffe->tap_delay_registers[i];
    }

    return output;
}

void si_ffe_set_coefficients(si_ffe_t *ffe, const double *coef) {
    if (!ffe || !coef) return;

    /* Normalize to unit sum of absolute values for output swing constraint */
    double sum_abs = 0.0;
    for (int i = 0; i < ffe->num_taps; i++) sum_abs += fabs(coef[i]);

    if (sum_abs > 0.0) {
        for (int i = 0; i < ffe->num_taps; i++) {
            ffe->coefficients[i] = coef[i] / sum_abs;
        }
    }
}

void si_ffe_deemphasis_coefficients(double de_emphasis_db,
                                     double pre_cursor_ratio,
                                     double post_cursor_ratio,
                                     double *coef) {
    if (!coef) return;

    /* De-emphasis: main cursor level reduced relative to full swing.
       For 3-tap FFE: c[-1] = pre * alpha, c[0] = 1 - alpha*(|pre|+|post|), c[1] = post * alpha
       where alpha is computed from de_emphasis_db */

    double de_emphasis_ratio = pow(10.0, -de_emphasis_db / 20.0);

    /* Main cursor = de_emphasis_ratio, pre/post cursor split remaining swing */
    double main_cursor = de_emphasis_ratio;
    double remaining = 1.0 - main_cursor;
    double pre_mag = fabs(pre_cursor_ratio);
    double post_mag = fabs(post_cursor_ratio);
    double total_mag = pre_mag + post_mag;

    if (total_mag > 0.0) {
        coef[0] = pre_cursor_ratio * remaining / total_mag;  /* pre-cursor */
        coef[1] = main_cursor;                                /* main cursor */
        coef[2] = post_cursor_ratio * remaining / total_mag;  /* post-cursor */
    } else {
        coef[0] = 0.0;
        coef[1] = 1.0;
        coef[2] = 0.0;
    }
}

/* ============================================================================
 * L5: CTLE Design and Analysis
 *
 * First-order CTLE: H(s) = (1 + s/w_z) / (1 + s/w_p)  where w_z < w_p
 *
 * DC gain: |H(0)| = 1 (0 dB)
 * HF gain: |H(inf)| = w_p / w_z = G_boost
 * Peak frequency: f_peak = sqrt(f_z * f_p) = f_z * sqrt(G_boost)
 *
 * Given desired G_boost and f_peak:
 *   f_z = f_peak / sqrt(G_boost)
 *   f_p = f_peak * sqrt(G_boost)
 *
 * For N stages in cascade: |H(f)|^N, boost multiplies.
 * ============================================================================ */

si_ctle_t si_ctle_design(double dc_gain_db, double peak_gain_db,
                          double f_peak_hz, int num_stages) {
    si_ctle_t ctle;
    memset(&ctle, 0, sizeof(ctle));

    ctle.dc_gain_db = dc_gain_db;
    ctle.num_stages = (num_stages > 0) ? num_stages : 1;

    /* Per-stage boost */
    double g_boost_per_stage = pow(10.0, (peak_gain_db - dc_gain_db) / 20.0 / ctle.num_stages);

    ctle.peak_gain_db = dc_gain_db + 20.0 * log10(g_boost_per_stage) * ctle.num_stages;

    /* f_z = f_peak / sqrt(G_boost_per_stage) */
    ctle.f_zero_hz = f_peak_hz / sqrt(g_boost_per_stage);
    /* f_p = f_peak * sqrt(G_boost_per_stage) */
    ctle.f_pole_hz = f_peak_hz * sqrt(g_boost_per_stage);
    ctle.f_peak_hz = f_peak_hz;

    return ctle;
}

double complex si_ctle_transfer_function(const si_ctle_t *ctle, double freq_hz) {
    if (!ctle) return 1.0 + 0.0*I;

    double w = 2.0 * M_PI * freq_hz;
    double w_z = 2.0 * M_PI * ctle->f_zero_hz;
    double w_p = 2.0 * M_PI * ctle->f_pole_hz;

    if (w_z <= 0.0 || w_p <= 0.0) return 1.0 + 0.0*I;

    /* H(s) = (1 + s/w_z) / (1 + s/w_p) */
    double complex h = (1.0 + I * w / w_z) / (1.0 + I * w / w_p);

    /* Raise to number of stages */
    double complex h_total = h;
    for (int i = 1; i < ctle->num_stages; i++) {
        h_total *= h;
    }

    return h_total;
}

double si_ctle_gain_db(const si_ctle_t *ctle, double freq_hz) {
    double complex h = si_ctle_transfer_function(ctle, freq_hz);
    double mag = cabs(h);
    return (mag > 0.0) ? 20.0 * log10(mag) : -100.0;
}

double si_ctle_required_boost(double channel_loss_at_nyquist_db,
                               double margin_db) {
    /* Required boost = magnitude of channel loss plus margin */
    /* channel_loss is negative, so boost = -loss + margin */
    return -channel_loss_at_nyquist_db + margin_db;
}

/* ============================================================================
 * L5: DFE Implementation
 *
 * DFE feeds back previous decisions to cancel post-cursor ISI.
 * Uses a circular buffer for decision history.
 * ============================================================================ */

si_dfe_t *si_dfe_create(int num_taps) {
    if (num_taps < 1) return NULL;

    si_dfe_t *dfe = (si_dfe_t *)malloc(sizeof(si_dfe_t));
    if (!dfe) return NULL;

    dfe->num_taps = num_taps;
    dfe->coefficients = (double *)calloc(num_taps, sizeof(double));
    dfe->decision_history = (double *)calloc(num_taps, sizeof(double));
    dfe->decision_threshold = 0.0;
    dfe->history_index = 0;

    if (!dfe->coefficients || !dfe->decision_history) {
        free(dfe->coefficients);
        free(dfe->decision_history);
        free(dfe);
        return NULL;
    }

    return dfe;
}

void si_dfe_free(si_dfe_t *dfe) {
    if (!dfe) return;
    free(dfe->coefficients);
    free(dfe->decision_history);
    free(dfe);
}

double si_dfe_decide(si_dfe_t *dfe, double input) {
    if (!dfe) return (input > 0.0) ? 1.0 : -1.0;

    /* Subtract ISI from previous decisions */
    double y = input;
    int idx = dfe->history_index;

    for (int k = 0; k < dfe->num_taps; k++) {
        /* d[n-k-1]: decision from k+1 cycles ago */
        int hist_idx = (idx - 1 - k + dfe->num_taps) % dfe->num_taps;
        y -= dfe->coefficients[k] * dfe->decision_history[hist_idx];
    }

    /* Make decision: slicer */
    double decision = (y > dfe->decision_threshold) ? 1.0 : -1.0;

    /* Update history */
    dfe->decision_history[idx] = decision;
    dfe->history_index = (idx + 1) % dfe->num_taps;

    return decision;
}

double si_dfe_error(const si_dfe_t *dfe, double input, double ideal_decision) {
    if (!dfe) return input - ideal_decision;

    /* Compute what the DFE would subtract */
    double isi_subtraction = 0.0;
    int idx = dfe->history_index;

    for (int k = 0; k < dfe->num_taps; k++) {
        int hist_idx = (idx - 1 - k + dfe->num_taps) % dfe->num_taps;
        isi_subtraction += dfe->coefficients[k] * dfe->decision_history[hist_idx];
    }

    double y_clean = input - isi_subtraction;
    return y_clean - ideal_decision;
}

void si_dfe_set_coefficients(si_dfe_t *dfe, const double *coef) {
    if (!dfe || !coef) return;
    memcpy(dfe->coefficients, coef, dfe->num_taps * sizeof(double));
}

/* ============================================================================
 * L5: Zero-Forcing (ZF) Equalizer Design
 *
 * Solves the Toeplitz system H * c = e_main for the equalizer coefficients c.
 *
 * H is a (num_taps x num_taps) Toeplitz matrix formed from the pulse response.
 * e_main is a vector with 1 at the main cursor position, 0 elsewhere.
 *
 * We solve using Gaussian elimination with partial pivoting.
 * ============================================================================ */

si_zf_equalizer_t *si_zf_design(const double *pulse_response,
                                 int pulse_length, int main_cursor,
                                 int num_taps, int pre_cursor) {
    if (!pulse_response || pulse_length < num_taps || num_taps < 2) return NULL;
    if (main_cursor < 0 || main_cursor >= pulse_length) return NULL;

    si_zf_equalizer_t *zf = (si_zf_equalizer_t *)malloc(sizeof(si_zf_equalizer_t));
    if (!zf) return NULL;

    zf->num_taps = num_taps;
    zf->pre_cursor = pre_cursor;
    zf->post_cursor = num_taps - pre_cursor - 1;
    zf->pulse_response = (double *)pulse_response;
    zf->pulse_length = pulse_length;
    zf->main_cursor_index = main_cursor;
    zf->residual_isi = 0.0;
    zf->is_invertible = 1;

    zf->zfe_coefficients = (double *)calloc(num_taps, sizeof(double));
    if (!zf->zfe_coefficients) {
        free(zf);
        return NULL;
    }

    /* Build Toeplitz matrix H */
    int n = num_taps;
    double *H = (double *)malloc(n * n * sizeof(double));
    double *b = (double *)calloc(n, sizeof(double));
    if (!H || !b) {
        free(H); free(b); free(zf->zfe_coefficients); free(zf);
        return NULL;
    }

    /* Fill Toeplitz matrix:
       H[i][j] = h[main_cursor + i - j] if index in range, else 0 */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            int h_idx = main_cursor + i - j;
            if (h_idx >= 0 && h_idx < pulse_length) {
                H[i * n + j] = pulse_response[h_idx];
            } else {
                H[i * n + j] = 0.0;
            }
        }
        /* RHS: desired response = 1 at main cursor tap, 0 elsewhere */
        b[i] = (i == pre_cursor) ? 1.0 : 0.0;
    }

    /* Gaussian elimination with partial pivoting */
    for (int col = 0; col < n; col++) {
        /* Find pivot */
        int max_row = col;
        double max_val = fabs(H[col * n + col]);
        for (int row = col + 1; row < n; row++) {
            double val = fabs(H[row * n + col]);
            if (val > max_val) {
                max_val = val;
                max_row = row;
            }
        }

        if (max_val < 1e-12) {
            zf->is_invertible = 0;
            break;
        }

        /* Swap rows */
        if (max_row != col) {
            for (int j = col; j < n; j++) {
                double tmp = H[col * n + j];
                H[col * n + j] = H[max_row * n + j];
                H[max_row * n + j] = tmp;
            }
            double tmp = b[col];
            b[col] = b[max_row];
            b[max_row] = tmp;
        }

        /* Eliminate below */
        for (int row = col + 1; row < n; row++) {
            double factor = H[row * n + col] / H[col * n + col];
            for (int j = col; j < n; j++) {
                H[row * n + j] -= factor * H[col * n + j];
            }
            b[row] -= factor * b[col];
        }
    }

    /* Back substitution */
    if (zf->is_invertible) {
        for (int i = n - 1; i >= 0; i--) {
            double sum = b[i];
            for (int j = i + 1; j < n; j++) {
                sum -= H[i * n + j] * zf->zfe_coefficients[j];
            }
            zf->zfe_coefficients[i] = sum / H[i * n + i];
        }
    }

    /* Compute residual ISI */
    for (int k = -pre_cursor; k <= zf->post_cursor; k++) {
        double y_k = 0.0;
        for (int i = 0; i < n; i++) {
            int h_idx = main_cursor + k - (i - pre_cursor);
            if (h_idx >= 0 && h_idx < pulse_length) {
                y_k += zf->zfe_coefficients[i] * pulse_response[h_idx];
            }
        }
        if (k != 0) {
            zf->residual_isi += fabs(y_k);
        }
    }

    free(H);
    free(b);

    return zf;
}

void si_zf_free(si_zf_equalizer_t *zf) {
    if (!zf) return;
    free(zf->zfe_coefficients);
    free(zf);
}

void si_zf_apply(const si_zf_equalizer_t *zf,
                  const double *pulse_response, int pulse_length,
                  double *output, int output_length) {
    if (!zf || !pulse_response || !output) return;

    for (int k = 0; k < output_length; k++) {
        double y = 0.0;
        for (int i = 0; i < zf->num_taps; i++) {
            int h_idx = k - (i - zf->pre_cursor);
            if (h_idx >= 0 && h_idx < pulse_length) {
                y += zf->zfe_coefficients[i] * pulse_response[h_idx];
            }
        }
        output[k] = y;
    }
}

/* ============================================================================
 * L5: LMS Adaptive Equalizer
 *
 * w[n+1] = w[n] + mu * e[n] * x[n]
 *
 * For complex signals, use the conjugate form.
 * We implement the real-valued version.
 * ============================================================================ */

si_lms_equalizer_t *si_lms_create(int num_taps, double mu) {
    if (num_taps < 1 || mu <= 0.0) return NULL;

    si_lms_equalizer_t *lms = (si_lms_equalizer_t *)malloc(sizeof(si_lms_equalizer_t));
    if (!lms) return NULL;

    lms->num_taps = num_taps;
    lms->mu = mu;
    lms->leakage_factor = 1.0;
    lms->iterations = 0;
    lms->mse = 0.0;
    lms->converged = 0;

    lms->weights = (double *)calloc(num_taps, sizeof(double));
    lms->regressor = (double *)calloc(num_taps, sizeof(double));

    if (!lms->weights || !lms->regressor) {
        free(lms->weights);
        free(lms->regressor);
        free(lms);
        return NULL;
    }

    /* Initialize main tap weight to 1 */
    lms->weights[0] = 1.0;

    return lms;
}

void si_lms_free(si_lms_equalizer_t *lms) {
    if (!lms) return;
    free(lms->weights);
    free(lms->regressor);
    free(lms);
}

double si_lms_iterate(si_lms_equalizer_t *lms, double input, double desired) {
    if (!lms) return input;

    /* Shift regressor */
    for (int i = lms->num_taps - 1; i > 0; i--) {
        lms->regressor[i] = lms->regressor[i-1];
    }
    lms->regressor[0] = input;

    /* Compute output */
    double output = 0.0;
    for (int i = 0; i < lms->num_taps; i++) {
        output += lms->weights[i] * lms->regressor[i];
    }

    /* Error */
    double error = desired - output;

    /* Update weights: w[k] += mu * error * x[n-k] */
    for (int i = 0; i < lms->num_taps; i++) {
        double update = lms->mu * error * lms->regressor[i];
        lms->weights[i] = lms->leakage_factor * lms->weights[i] + update;
    }

    /* Track MSE */
    double alpha_mse = 0.99;
    lms->mse = alpha_mse * lms->mse + (1.0 - alpha_mse) * error * error;
    lms->iterations++;

    return output;
}

void si_lms_reset(si_lms_equalizer_t *lms) {
    if (!lms) return;
    memset(lms->weights, 0, lms->num_taps * sizeof(double));
    memset(lms->regressor, 0, lms->num_taps * sizeof(double));
    lms->weights[0] = 1.0;
    lms->iterations = 0;
    lms->mse = 0.0;
    lms->converged = 0;
}

int si_lms_check_convergence(const si_lms_equalizer_t *lms,
                              double mse_threshold, int mse_window) {
    if (!lms) return 0;
    /* Simple check: iterations > window and MSE below threshold */
    return (lms->iterations > mse_window && lms->mse < mse_threshold) ? 1 : 0;
}

/* ============================================================================
 * L5: Combined FFE + DFE (MMSE Optimization)
 *
 * Given channel pulse response h[k] and noise sigma^2:
 *   Optimal DFE taps = post-cursor ISI after FFE
 *   FFE taps chosen via Wiener-Hopf equations.
 *
 * Simplified approach: FFE does Zero-Forcing on pre-cursor + main,
 * DFE cancels remaining post-cursor ISI.
 * ============================================================================ */

si_ffe_dfe_t *si_ffe_dfe_create(int ffe_taps, int dfe_taps, int pre_cursor) {
    si_ffe_dfe_t *eq = (si_ffe_dfe_t *)malloc(sizeof(si_ffe_dfe_t));
    if (!eq) return NULL;

    eq->ffe = si_ffe_create(ffe_taps, pre_cursor);
    eq->dfe = si_dfe_create(dfe_taps);
    eq->decision_delay = (double)pre_cursor;
    eq->snr_at_decision = 0.0;
    eq->ber_estimate = 0.5;

    if (!eq->ffe || !eq->dfe) {
        si_ffe_free(eq->ffe);
        si_dfe_free(eq->dfe);
        free(eq);
        return NULL;
    }

    return eq;
}

void si_ffe_dfe_free(si_ffe_dfe_t *eq) {
    if (!eq) return;
    si_ffe_free(eq->ffe);
    si_dfe_free(eq->dfe);
    free(eq);
}

double si_ffe_dfe_process(si_ffe_dfe_t *eq, double input) {
    if (!eq) return (input > 0.0) ? 1.0 : -1.0;

    /* First through FFE */
    double y_ffe = si_ffe_process(eq->ffe, input);

    /* Then through DFE */
    double decision = si_dfe_decide(eq->dfe, y_ffe);

    return decision;
}

int si_ffe_dfe_optimize_mmse(si_ffe_dfe_t *eq,
                              const double *pulse_response,
                              int pulse_length, int main_cursor,
                              double noise_sigma) {
    if (!eq || !pulse_response || pulse_length < 1) return -1;

    /* Simple approach: set DFE taps = post-cursor ISI samples */
    int dfe_taps = eq->dfe->num_taps;
    double dfe_coef[dfe_taps];

    for (int k = 0; k < dfe_taps; k++) {
        int idx = main_cursor + k + 1;
        dfe_coef[k] = (idx < pulse_length) ? pulse_response[idx] : 0.0;
    }
    si_dfe_set_coefficients(eq->dfe, dfe_coef);

    /* Signal level after DFE cancellation = main cursor */
    double signal_level = pulse_response[main_cursor];
    double isi_residual = 0.0;

    /* Residual ISI (pre-cursor + imperfect DFE cancellation) */
    for (int k = 0; k < pulse_length; k++) {
        if (k == main_cursor) continue;
        if (k < main_cursor) {
            /* Pre-cursor ISI (before main cursor) */
            isi_residual += fabs(pulse_response[k]);
        }
    }

    /* SNR at decision point */
    eq->snr_at_decision = 20.0 * log10(signal_level / (isi_residual + noise_sigma + 1e-12));
    eq->ber_estimate = si_q_function(sqrt(2.0 * pow(10.0, eq->snr_at_decision / 10.0)));

    return 0;
}

double si_ffe_dfe_estimate_ber(const si_ffe_dfe_t *eq, double snr_db) {
    if (!eq) return 0.5;
    return si_ber_from_snr(snr_db);
}

/* ============================================================================
 * L8: PAM4 Equalization
 *
 * PAM4 uses 4 levels: -3, -1, +1, +3 (normalized) or -1, -1/3, +1/3, +1.
 * Three decision thresholds: -2/3, 0, +2/3 (for normalized).
 * ============================================================================ */

void si_pam4_thresholds(double full_scale_v, double *thresholds) {
    if (!thresholds) return;
    double third = full_scale_v / 3.0;
    thresholds[0] = -third;
    thresholds[1] = 0.0;
    thresholds[2] = third;
}

double si_pam4_ber(double snr_db) {
    /* PAM4 BER approximation:
       For equally spaced levels with Gray coding:
       BER_PAM4 ~ (3/4) * Q(sqrt(4*SNR/5))
       The factor 4/5 accounts for the reduced eye height (1/3 of full scale). */
    double snr_lin = pow(10.0, snr_db / 10.0);
    double effective_snr = 4.0 * snr_lin / 5.0;
    return 0.75 * si_q_function(sqrt(effective_snr));
}

double si_pam4_snr_penalty(double target_ber) {
    /* SNR required for PAM4 at same BER vs NRZ */
    (void)target_ber;  /* explicit BER used for SNR baseline computation */
    /* For PAM4: needs ~9.5 dB more SNR */
    return 9.54 + 20.0 * log10(3.0);  /* ~ 20*log10(3) = 9.54 dB */
}

double si_pam4_dfe_adapt(si_dfe_t *dfe, double input, double target_level,
                          double mu_step) {
    if (!dfe) return 0.0;

    /* Determine which of 4 levels the input should be */
    double thresholds[3];
    si_pam4_thresholds(1.0, thresholds);  /* normalized */

    /* Make decision without DFE */
    double y = input;
    int idx = dfe->history_index;

    for (int k = 0; k < dfe->num_taps; k++) {
        int hist_idx = (idx - 1 - k + dfe->num_taps) % dfe->num_taps;
        y -= dfe->coefficients[k] * dfe->decision_history[hist_idx];
    }

    /* Quantize to nearest PAM4 level */
    double levels[] = {-1.0, -1.0/3.0, 1.0/3.0, 1.0};
    int best_level = 0;
    double min_dist = fabs(y - levels[0]);
    for (int l = 1; l < 4; l++) {
        double dist = fabs(y - levels[l]);
        if (dist < min_dist) {
            min_dist = dist;
            best_level = l;
        }
    }

    double decision = levels[best_level];

    /* LMS update: error = target - y */
    double error = target_level - y;
    for (int k = 0; k < dfe->num_taps; k++) {
        int hist_idx = (idx - 1 - k + dfe->num_taps) % dfe->num_taps;
        dfe->coefficients[k] += mu_step * error * dfe->decision_history[hist_idx];
    }

    /* Update history */
    dfe->decision_history[idx] = decision;
    dfe->history_index = (idx + 1) % dfe->num_taps;

    return decision;
}
