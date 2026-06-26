/**
 * @file si_jitter.c
 * @brief Jitter Measurement, Decomposition, and BER Extrapolation
 *
 * Implements: TIE computation, bathtub curve, tail-fit decomposition,
 *   spectral PJ detection, DDJ extraction, clock jitter analysis,
 *   phase noise integration.
 */

#include "si_jitter.h"
#include "si_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * L1: TIE (Time Interval Error) from Edge Timestamps
 * ============================================================================ */

void si_tie_from_edges(const double *edges_ps, int num_edges,
                        double ui_ps, si_tie_measurement_t *tie) {
    if (!edges_ps || !tie || ui_ps <= 0.0) return;

    tie->num_samples = num_edges;
    tie->unit_interval_ps = ui_ps;
    tie->data_rate_gbps = 1000.0 / ui_ps;
    tie->is_clock = 0;

    for (int i = 0; i < num_edges; i++) {
        tie->time_ps[i] = edges_ps[i];
        tie->tie_ps[i] = edges_ps[i] - (double)i * ui_ps;
    }
}

/* ============================================================================
 * L1: TIE Basic Statistics
 *
 * Computes mean, RMS, std dev, min, max, peak-to-peak, and median
 * of the TIE array. Uses qsort for median computation.
 * ============================================================================ */

static int compare_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

void si_tie_statistics_compute(const si_tie_measurement_t *tie,
                                si_tie_statistics_t *stats) {
    if (!tie || !stats || tie->num_samples <= 0) {
        if (stats) memset(stats, 0, sizeof(*stats));
        return;
    }

    int n = tie->num_samples;
    double sum = 0.0, sum_sq = 0.0;
    double min_val = tie->tie_ps[0];
    double max_val = tie->tie_ps[0];

    for (int i = 0; i < n; i++) {
        double val = tie->tie_ps[i];
        sum += val;
        sum_sq += val * val;
        if (val < min_val) min_val = val;
        if (val > max_val) max_val = val;
    }

    stats->mean_ps = sum / n;
    double mean_sq = sum_sq / n;
    double variance = mean_sq - stats->mean_ps * stats->mean_ps;
    stats->rms_ps = sqrt(mean_sq);
    stats->std_dev_ps = (variance > 0.0) ? sqrt(variance) : 0.0;
    stats->min_ps = min_val;
    stats->max_ps = max_val;
    stats->peak_to_peak_ps = max_val - min_val;

    /* Median */
    double *sorted = (double *)malloc(n * sizeof(double));
    if (sorted) {
        memcpy(sorted, tie->tie_ps, n * sizeof(double));
        qsort(sorted, n, sizeof(double), compare_double);
        if (n % 2 == 0) {
            stats->median_ps = (sorted[n/2 - 1] + sorted[n/2]) / 2.0;
        } else {
            stats->median_ps = sorted[n/2];
        }
        free(sorted);
    } else {
        stats->median_ps = stats->mean_ps;
    }
}

/* ============================================================================
 * L3: Jitter PDF — Dual-Dirac Model
 *
 * PDF_TJ(t) = 0.5 * N(DJ/2, sigma^2) + 0.5 * N(-DJ/2, sigma^2)
 * where N(mu, sigma^2) is Gaussian PDF.
 * ============================================================================ */

double si_jitter_pdf_dual_dirac(double t_ps, double rj_sigma_ps,
                                 double dj_pp_ps) {
    if (rj_sigma_ps <= 0.0) {
        /* Pure DJ: two delta functions */
        return (fabs(fabs(t_ps) - dj_pp_ps/2.0) < 1e-9) ? 1.0 : 0.0;
    }

    double sigma = rj_sigma_ps;
    double half_dj = dj_pp_ps / 2.0;

    double gauss1 = exp(-0.5 * (t_ps - half_dj) * (t_ps - half_dj) / (sigma * sigma));
    double gauss2 = exp(-0.5 * (t_ps + half_dj) * (t_ps + half_dj) / (sigma * sigma));

    return 0.5 * (gauss1 + gauss2) / (sigma * sqrt(2.0 * M_PI));
}

double si_jitter_cdf_dual_dirac(double t_ps, double rj_sigma_ps,
                                 double dj_pp_ps) {
    if (rj_sigma_ps <= 0.0) {
        if (t_ps < -dj_pp_ps/2.0) return 0.0;
        if (t_ps < dj_pp_ps/2.0) return 0.5;
        return 1.0;
    }

    double half_dj = dj_pp_ps / 2.0;
    /* CDF_TJ(t) = 0.5*Phi((t-DJ/2)/sigma) + 0.5*Phi((t+DJ/2)/sigma) */
    double z1 = (t_ps - half_dj) / rj_sigma_ps;
    double z2 = (t_ps + half_dj) / rj_sigma_ps;

    /* Phi(z) = 1 - Q(z) = 1 - si_q_function(z) */
    double phi1 = 1.0 - si_q_function(z1);
    double phi2 = 1.0 - si_q_function(z2);

    return 0.5 * phi1 + 0.5 * phi2;
}

/* ============================================================================
 * L5: Bathtub Curve Generation
 *
 * BER(t) = 0.5 * [erfc((t + DJ/2)/(sigma*sqrt(2))) + erfc((DJ/2 - t)/(sigma*sqrt(2)))]
 * where t is the sampling offset from the center of the eye, 0 = center.
 *
 * At t = 0 (center): BER is minimum (bottom of bathtub)
 * At t = UI/2 (edge): BER approaches 0.5
 * ============================================================================ */

void si_bathtub_curve_generate(double rj_sigma_ps, double dj_pp_ps,
                                double ui_ps, int num_points,
                                si_bathtub_curve_t *curve) {
    if (!curve || num_points < 2) return;

    curve->num_points = num_points;
    curve->ui_ps = ui_ps;
    curve->rj_sigma_ps = rj_sigma_ps;
    curve->dj_pp_ps = dj_pp_ps;

    double half_ui = ui_ps / 2.0;
    double half_dj = dj_pp_ps / 2.0;
    double sigma = rj_sigma_ps;

    for (int i = 0; i < num_points; i++) {
        /* Sample from -half_ui to +half_ui */
        double t = -half_ui + 2.0 * half_ui * i / (num_points - 1);
        curve->sampling_offset_ps[i] = t;

        /* BER(t) = 0.5 * (Q((half_DJ - t)/sigma) + Q((t + half_DJ)/sigma)) */
        double q1 = si_q_function((half_dj - t) / (sigma + 1e-30));
        double q2 = si_q_function((t + half_dj) / (sigma + 1e-30));
        curve->ber[i] = 0.5 * (q1 + q2);

        /* Clamp BER */
        if (curve->ber[i] > 0.5) curve->ber[i] = 0.5;
        if (curve->ber[i] < 1e-30) curve->ber[i] = 1e-30;
    }
}

double si_bathtub_extract_eye_width(const si_bathtub_curve_t *curve,
                                     double target_ber) {
    if (!curve || curve->num_points < 2) return 0.0;

    /* Find the crossing points where BER > target_ber */
    double left_cross = -curve->ui_ps / 2.0;
    double right_cross = curve->ui_ps / 2.0;
    int found_left = 0, found_right = 0;

    /* Scan from center outward */
    int center = curve->num_points / 2;

    /* Left side */
    for (int i = center; i >= 1; i--) {
        if (curve->ber[i] > target_ber && curve->ber[i-1] <= target_ber) {
            /* Linear interpolation */
            double frac = (target_ber - curve->ber[i-1]) / (curve->ber[i] - curve->ber[i-1] + 1e-30);
            left_cross = curve->sampling_offset_ps[i-1] + frac *
                         (curve->sampling_offset_ps[i] - curve->sampling_offset_ps[i-1]);
            found_left = 1;
            break;
        }
    }

    /* Right side */
    for (int i = center; i < curve->num_points - 1; i++) {
        if (curve->ber[i] > target_ber && curve->ber[i+1] <= target_ber) {
            double frac = (target_ber - curve->ber[i+1]) / (curve->ber[i] - curve->ber[i+1] + 1e-30);
            right_cross = curve->sampling_offset_ps[i+1] + frac *
                          (curve->sampling_offset_ps[i] - curve->sampling_offset_ps[i+1]);
            found_right = 1;
            break;
        }
    }

    if (found_left && found_right) {
        return right_cross - left_cross;
    }
    return 0.0;
}

/* ============================================================================
 * L5: Spectral PJ Detection
 *
 * Detect periodic jitter components by analyzing the TIE spectrum.
 * Uses a simple periodogram approach (FFT-like through DFT).
 *
 * Algorithm:
 *   1. Subtract mean from TIE data
 *   2. Compute magnitude spectrum via DFT at low frequencies
 *   3. Detect peaks above noise floor + threshold
 * ============================================================================ */

int si_jitter_detect_pj(const si_tie_measurement_t *tie,
                         si_pj_spur_t *spurs, int max_spurs,
                         double threshold_ps) {
    if (!tie || !spurs || max_spurs <= 0 || tie->num_samples < 10) return 0;

    int n = tie->num_samples;
    if (n > 10000) n = 10000;  /* Limit for performance */

    /* Compute mean and subtract */
    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += tie->tie_ps[i];
    mean /= n;

    double *detrended = (double *)malloc(n * sizeof(double));
    if (!detrended) return 0;

    for (int i = 0; i < n; i++) detrended[i] = tie->tie_ps[i] - mean;

    /* Compute DFT at frequencies up to Nyquist/2 */
    double dt = tie->unit_interval_ps * 1e-12;  /* seconds */
    if (dt <= 0.0) { free(detrended); return 0; }

    /* Focus on PJ frequencies typically 1-100 MHz */
    double f_nyquist = 0.5 / dt;
    int n_freq = n / 2;
    if (n_freq > 1000) n_freq = 1000;

    double *spectrum = (double *)calloc(n_freq, sizeof(double));
    if (!spectrum) { free(detrended); return 0; }

    /* Coarse DFT for low frequencies (where PJ usually lives) */
    for (int k = 0; k < n_freq; k++) {
        double freq = (k + 1) * f_nyquist / n_freq;
        double sum_re = 0.0, sum_im = 0.0;
        /* Decimated DFT for speed */
        int step = (n > 1000) ? n / 1000 : 1;
        for (int i = 0; i < n; i += step) {
            double phase = 2.0 * M_PI * freq * i * dt;
            sum_re += detrended[i] * cos(phase);
            sum_im += detrended[i] * sin(phase);
        }
        spectrum[k] = 2.0 * sqrt(sum_re * sum_re + sum_im * sum_im) / (n / step);
    }

    /* Find noise floor (median of spectrum) */
    double *spec_sorted = (double *)malloc(n_freq * sizeof(double));
    if (spec_sorted) {
        memcpy(spec_sorted, spectrum, n_freq * sizeof(double));
        qsort(spec_sorted, n_freq, sizeof(double), compare_double);
        double noise_floor = spec_sorted[n_freq / 2];
        free(spec_sorted);

        /* Detect peaks above noise_floor + threshold */
        int found = 0;
        for (int k = 1; k < n_freq - 1 && found < max_spurs; k++) {
            if (spectrum[k] > spectrum[k-1] && spectrum[k] > spectrum[k+1]) {
                double peak = spectrum[k];
                if (peak > noise_floor * 5.0 && peak > threshold_ps) {
                    spurs[found].freq_mhz = (k + 1) * f_nyquist / n_freq * 1e-6;
                    spurs[found].amplitude_ps = peak;
                    spurs[found].phase_rad = 0.0;  /* Phase not extracted in simplified version */
                    found++;
                }
            }
        }
        free(spectrum);
        free(detrended);
        return found;
    }

    free(spectrum);
    free(detrended);
    return 0;
}

/* ============================================================================
 * L5: Tail-Fit Jitter Decomposition
 *
 * Algorithm:
 *   1. Build TIE histogram
 *   2. Find the left and right peaks (DJ center points)
 *   3. Fit Gaussian to the outer tails of each peak
 *   4. sigma_RJ = (sigma_left + sigma_right) / 2
 *   5. DJ_pp = |mu_right - mu_left|
 *
 * Tail fitting is done by linear regression on log(histogram) in the tail
 * regions, since Gaussian tail => log(count) ~ quadratic in (x - mu)^2.
 * Or equivalently, fit Q^-1(tail_fraction) scale.
 * ============================================================================ */

int si_jitter_decompose_tailfit(const si_tie_measurement_t *tie,
                                 int num_histogram_bins,
                                 double tail_fraction,
                                 si_jitter_decomposition_t *decomp) {
    if (!tie || !decomp || tie->num_samples < 100 || num_histogram_bins < 20) return -1;

    int n = tie->num_samples;

    /* Find min/max for histogram range */
    double t_min = tie->tie_ps[0], t_max = tie->tie_ps[0];
    for (int i = 1; i < n; i++) {
        if (tie->tie_ps[i] < t_min) t_min = tie->tie_ps[i];
        if (tie->tie_ps[i] > t_max) t_max = tie->tie_ps[i];
    }
    double range = t_max - t_min;
    if (range <= 0.0) { decomp->converged = 0; return -1; }

    /* Expand range slightly */
    double margin = range * 0.1;
    t_min -= margin;
    t_max += margin;
    range = t_max - t_min;

    decomp->num_bins = num_histogram_bins;
    decomp->bin_width_ps = range / num_histogram_bins;
    decomp->histogram = (int *)calloc(num_histogram_bins, sizeof(int));
    if (!decomp->histogram) return -1;

    /* Fill histogram */
    for (int i = 0; i < n; i++) {
        int bin = (int)((tie->tie_ps[i] - t_min) / decomp->bin_width_ps);
        if (bin < 0) bin = 0;
        if (bin >= num_histogram_bins) bin = num_histogram_bins - 1;
        decomp->histogram[bin]++;
    }

    /* Find left and right mask edges via cumulative distribution */
    int *cum = (int *)malloc(num_histogram_bins * sizeof(int));
    if (!cum) return -1;

    cum[0] = decomp->histogram[0];
    for (int i = 1; i < num_histogram_bins; i++) {
        cum[i] = cum[i-1] + decomp->histogram[i];
    }
    int total = cum[num_histogram_bins - 1];
    if (total < 10) { free(cum); decomp->converged = 0; return -1; }

    /* Left population: take bins containing tail_fraction * total */
    int left_thresh = (int)(tail_fraction * total);
    int left_edge = 0;
    for (int i = 0; i < num_histogram_bins; i++) {
        if (cum[i] >= left_thresh) { left_edge = i; break; }
    }

    /* Right population */
    int right_thresh = (int)((1.0 - tail_fraction) * total);
    int right_edge = num_histogram_bins - 1;
    for (int i = num_histogram_bins - 1; i >= 0; i--) {
        if (cum[i] <= right_thresh) { right_edge = i; break; }
    }

    /* Fit Gaussian to left tail using method of moments on tail samples */
    double left_sum = 0.0, left_sq = 0.0;
    int left_count = 0;
    for (int i = 0; i < num_histogram_bins; i++) {
        if (decomp->histogram[i] > 0 && i <= left_edge) {
            double x = t_min + (i + 0.5) * decomp->bin_width_ps;
            for (int j = 0; j < decomp->histogram[i]; j++) {
                left_sum += x;
                left_sq += x * x;
                left_count++;
            }
        }
    }

    if (left_count > 10) {
        decomp->mu_left_ps = left_sum / left_count;
        double var = left_sq / left_count - decomp->mu_left_ps * decomp->mu_left_ps;
        decomp->sigma_left_ps = (var > 0.0) ? sqrt(var) : 0.0;
    }

    /* Fit Gaussian to right tail */
    double right_sum = 0.0, right_sq = 0.0;
    int right_count = 0;
    for (int i = num_histogram_bins - 1; i >= 0; i--) {
        if (decomp->histogram[i] > 0 && i >= right_edge) {
            double x = t_min + (i + 0.5) * decomp->bin_width_ps;
            for (int j = 0; j < decomp->histogram[i]; j++) {
                right_sum += x;
                right_sq += x * x;
                right_count++;
            }
        }
    }

    if (right_count > 10) {
        decomp->mu_right_ps = right_sum / right_count;
        double var = right_sq / right_count - decomp->mu_right_ps * decomp->mu_right_ps;
        decomp->sigma_right_ps = (var > 0.0) ? sqrt(var) : 0.0;
    }

    if (left_count > 10 && right_count > 10) {
        decomp->rj_sigma_ps = (decomp->sigma_left_ps + decomp->sigma_right_ps) / 2.0;
        decomp->dj_pp_ps = fabs(decomp->mu_right_ps - decomp->mu_left_ps);
        decomp->converged = 1;
    } else {
        decomp->rj_sigma_ps = 0.0;
        decomp->dj_pp_ps = 0.0;
        decomp->converged = 0;
    }

    free(cum);
    return decomp->converged ? 0 : -1;
}

void si_jitter_decomposition_free(si_jitter_decomposition_t *decomp) {
    if (decomp && decomp->histogram) {
        free(decomp->histogram);
        decomp->histogram = NULL;
    }
}

/* ============================================================================
 * L5: DDJ Extraction by Conditional Averaging
 *
 * For each possible predecessor bit pattern, compute the mean TIE
 * of the following edge transition. This isolates the ISI contribution.
 *
 * DDJ_pp = max(mean_TIE) - min(mean_TIE) over all patterns
 * ============================================================================ */

void si_jitter_extract_ddj(const si_tie_measurement_t *tie,
                            const int *bits, int num_bits,
                            int pattern_length,
                            si_ddj_pattern_t *patterns) {
    if (!tie || !bits || !patterns || pattern_length < 1) return;

    int num_patterns = 1 << pattern_length;
    /* Initialize patterns */
    for (int p = 0; p < num_patterns; p++) {
        patterns[p].pattern_length = pattern_length;
        patterns[p].mean_tie_ps = 0.0;
        patterns[p].sigma_tie_ps = 0.0;
        patterns[p].count = 0;
    }

    /* Scan through bits and associate TIE with predecessor pattern */
    for (int i = pattern_length; i < num_bits - 1 && i < tie->num_samples; i++) {
        /* Extract predecessor pattern */
        int pattern = 0;
        for (int k = 0; k < pattern_length; k++) {
            pattern = (pattern << 1) | (bits[i - pattern_length + k] & 1);
        }

        patterns[pattern].count++;
        patterns[pattern].mean_tie_ps += tie->tie_ps[i];
        patterns[pattern].sigma_tie_ps += tie->tie_ps[i] * tie->tie_ps[i];
    }

    /* Compute mean/sigma per pattern */
    for (int p = 0; p < num_patterns; p++) {
        if (patterns[p].count > 0) {
            double n = (double)patterns[p].count;
            patterns[p].mean_tie_ps /= n;
            double mean_sq = patterns[p].sigma_tie_ps / n;
            double var = mean_sq - patterns[p].mean_tie_ps * patterns[p].mean_tie_ps;
            patterns[p].sigma_tie_ps = (var > 0.0) ? sqrt(var) : 0.0;
        }
    }
}

double si_ddj_peak_to_peak(const si_ddj_pattern_t *patterns,
                            int num_patterns) {
    if (!patterns || num_patterns < 1) return 0.0;

    double min_mean = patterns[0].mean_tie_ps;
    double max_mean = patterns[0].mean_tie_ps;

    for (int i = 1; i < num_patterns; i++) {
        if (patterns[i].count > 0) {
            if (patterns[i].mean_tie_ps < min_mean) min_mean = patterns[i].mean_tie_ps;
            if (patterns[i].mean_tie_ps > max_mean) max_mean = patterns[i].mean_tie_ps;
        }
    }

    return max_mean - min_mean;
}

/* ============================================================================
 * L5: Clock Jitter Analysis
 *
 * From measured clock periods T[0..N-1]:
 *   Period jitter: J_per[n] = T[n] - T_avg
 *   Cycle-to-cycle: J_cc[n] = T[n+1] - T[n]
 *   N-cycle: J_N[n] = sum_{k=0}^{N-1} T[n+k] - N*T_avg
 *   Phase jitter (accumulated): J_phase[n] = sum_{k=0}^{n} (T[k] - T_avg)
 * ============================================================================ */

int si_clock_jitter_analyze(const double *periods_ps, int num_cycles,
                             int n_cycles, si_clock_jitter_t *cj) {
    if (!periods_ps || !cj || num_cycles < 2 || n_cycles < 1) return -1;

    cj->num_cycles = num_cycles;
    cj->n_cycles = n_cycles;
    cj->avg_period_ps = 0.0;

    for (int i = 0; i < num_cycles; i++) {
        cj->avg_period_ps += periods_ps[i];
    }
    cj->avg_period_ps /= num_cycles;

    double sum_per_sq = 0.0, sum_cc_sq = 0.0;

    for (int i = 0; i < num_cycles; i++) {
        cj->period_jitter_ps[i] = periods_ps[i] - cj->avg_period_ps;
        sum_per_sq += cj->period_jitter_ps[i] * cj->period_jitter_ps[i];

        if (i < num_cycles - 1) {
            cj->cycle_to_cycle_ps[i] = periods_ps[i+1] - periods_ps[i];
            sum_cc_sq += cj->cycle_to_cycle_ps[i] * cj->cycle_to_cycle_ps[i];
        }
    }

    cj->period_jitter_rms_ps = sqrt(sum_per_sq / num_cycles);
    cj->cycle_to_cycle_rms_ps = sqrt(sum_cc_sq / (num_cycles - 1));

    /* N-cycle jitter */
    for (int i = 0; i < num_cycles - n_cycles + 1; i++) {
        double sum_periods = 0.0;
        for (int k = 0; k < n_cycles; k++) {
            sum_periods += periods_ps[i + k];
        }
        cj->n_cycle_jitter_ps[i] = sum_periods - n_cycles * cj->avg_period_ps;
    }

    /* Phase jitter (accumulated) */
    cj->phase_jitter_ps[0] = cj->period_jitter_ps[0];
    double sum_n_cycle = 0.0;
    for (int i = 1; i < num_cycles; i++) {
        cj->phase_jitter_ps[i] = cj->phase_jitter_ps[i-1] + cj->period_jitter_ps[i];
    }

    for (int i = 0; i < num_cycles - n_cycles + 1 && i < num_cycles; i++) {
        sum_n_cycle += cj->n_cycle_jitter_ps[i] * cj->n_cycle_jitter_ps[i];
    }
    int n_valid = num_cycles - n_cycles + 1;
    cj->n_cycle_rms_ps = (n_valid > 0) ? sqrt(sum_n_cycle / n_valid) : 0.0;

    return 0;
}

void si_clock_jitter_free(si_clock_jitter_t *cj) {
    /* Caller is responsible for freeing arrays if dynamically allocated */
    (void)cj;
}

/* ============================================================================
 * L5: Phase Noise to Jitter Integration
 *
 * Jitter_RMS = (1/(2*pi*fc)) * sqrt(2 * integral_{f1}^{f2} 10^{L(f)/10} df)
 *
 * Integration uses trapezoidal rule with log-spaced phase noise data.
 * ============================================================================ */

double si_phase_noise_to_jitter(const double *offset_freq_hz,
                                 const double *phase_noise_dbc_hz,
                                 int num_points, double carrier_freq_hz,
                                 double f_min_hz, double f_max_hz) {
    if (!offset_freq_hz || !phase_noise_dbc_hz || num_points < 2 || carrier_freq_hz <= 0.0) {
        return 0.0;
    }

    double integral = 0.0;

    for (int i = 0; i < num_points - 1; i++) {
        double f1 = offset_freq_hz[i];
        double f2 = offset_freq_hz[i+1];

        /* Skip segments completely outside the integration range */
        if (f2 < f_min_hz || f1 > f_max_hz) continue;

        /* Clamp to integration range */
        if (f1 < f_min_hz) f1 = f_min_hz;
        if (f2 > f_max_hz) f2 = f_max_hz;

        /* Linear interpolation of phase noise at f1 and f2 */
        double f_frac1 = (f1 - offset_freq_hz[i]) / (offset_freq_hz[i+1] - offset_freq_hz[i]);
        double f_frac2 = (f2 - offset_freq_hz[i]) / (offset_freq_hz[i+1] - offset_freq_hz[i]);

        double pn1 = phase_noise_dbc_hz[i] + f_frac1 * (phase_noise_dbc_hz[i+1] - phase_noise_dbc_hz[i]);
        double pn2 = phase_noise_dbc_hz[i] + f_frac2 * (phase_noise_dbc_hz[i+1] - phase_noise_dbc_hz[i]);

        /* Trapezoidal integration of 10^{L(f)/10} */
        double val1 = pow(10.0, pn1 / 10.0);
        double val2 = pow(10.0, pn2 / 10.0);
        integral += 0.5 * (val1 + val2) * (f2 - f1);
    }

    /* Jitter = sqrt(2 * integral) / (2*pi*fc) */
    double jitter_s = sqrt(2.0 * integral) / (2.0 * M_PI * carrier_freq_hz);
    return jitter_s;
}

double si_jitter_to_phase_noise(double jitter_rms_s, double carrier_freq_hz,
                                 double offset_freq_hz) {
    if (carrier_freq_hz <= 0.0 || offset_freq_hz <= 0.0) return 0.0;

    /* For a single offset, approximate: L(f) = 10*log10( (2*pi*fc*J)^2 / (2*f_offset) ) */
    double phi2 = (2.0 * M_PI * carrier_freq_hz * jitter_rms_s);
    phi2 = phi2 * phi2;
    double l_f = 10.0 * log10(phi2 / (2.0 * offset_freq_hz));
    return l_f;
}
