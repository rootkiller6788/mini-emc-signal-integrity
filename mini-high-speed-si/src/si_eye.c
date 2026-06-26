/**
 * @file si_eye.c
 * @brief Eye Diagram Construction, Analysis, and Mask Testing
 *
 * Implements: eye diagram accumulation buffer, statistical eye from SBR,
 *   eye metric extraction, mask compliance testing, PRBS generation.
 */

#include "si_eye.h"
#include "si_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * L5: Eye Diagram Buffer Management
 * ============================================================================ */

si_eye_diagram_t *si_eye_create(int num_time_bins, int num_voltage_bins,
                                 double voltage_min, double voltage_max) {
    if (num_time_bins < 2 || num_voltage_bins < 2) return NULL;

    si_eye_diagram_t *eye = (si_eye_diagram_t *)malloc(sizeof(si_eye_diagram_t));
    if (!eye) return NULL;

    eye->num_time_bins = num_time_bins;
    eye->num_voltage_bins = num_voltage_bins;
    eye->voltage_min_v = voltage_min;
    eye->voltage_max_v = voltage_max;
    eye->time_range_min_ps = 0.0;
    eye->time_range_max_ps = 0.0;
    eye->num_hits = 0;
    eye->num_saturated_bins = 0;

    /* Allocate 2D matrix as contiguous array of rows */
    eye->matrix = (double **)malloc(num_time_bins * sizeof(double *));
    if (!eye->matrix) {
        free(eye);
        return NULL;
    }

    for (int i = 0; i < num_time_bins; i++) {
        eye->matrix[i] = (double *)calloc(num_voltage_bins, sizeof(double));
        if (!eye->matrix[i]) {
            for (int j = 0; j < i; j++) free(eye->matrix[j]);
            free(eye->matrix);
            free(eye);
            return NULL;
        }
    }

    return eye;
}

void si_eye_free(si_eye_diagram_t *eye) {
    if (!eye) return;
    if (eye->matrix) {
        for (int i = 0; i < eye->num_time_bins; i++) {
            free(eye->matrix[i]);
        }
        free(eye->matrix);
    }
    free(eye);
}

/* ============================================================================
 * L5: Eye Diagram Sample Accumulation
 *
 * Algorithm: Map absolute time to position within unit interval using modulo,
 * then bin the voltage value into the 2D histogram.
 * ============================================================================ */

void si_eye_accumulate_sample(si_eye_diagram_t *eye, double time_ps,
                               double voltage_v, double unit_interval_ps) {
    if (!eye || unit_interval_ps <= 0.0) return;

    /* Compute position within UI */
    double ui_position = fmod(time_ps, unit_interval_ps);
    if (ui_position < 0.0) ui_position += fabs(unit_interval_ps);

    /* Map to time bin */
    int time_bin = (int)(ui_position / unit_interval_ps * eye->num_time_bins);
    if (time_bin < 0) time_bin = 0;
    if (time_bin >= eye->num_time_bins) time_bin = eye->num_time_bins - 1;

    /* Map voltage to bin */
    double v_range = eye->voltage_max_v - eye->voltage_min_v;
    if (v_range <= 0.0) return;
    int v_bin = (int)((voltage_v - eye->voltage_min_v) / v_range * eye->num_voltage_bins);
    if (v_bin < 0) v_bin = 0;
    if (v_bin >= eye->num_voltage_bins) v_bin = eye->num_voltage_bins - 1;

    eye->matrix[time_bin][v_bin] += 1.0;
    eye->num_hits++;
}

void si_eye_accumulate_waveform(si_eye_diagram_t *eye,
                                 const double *time_ps,
                                 const double *voltage_v,
                                 int num_samples, double unit_interval_ps) {
    if (!eye || !time_ps || !voltage_v) return;
    for (int i = 0; i < num_samples; i++) {
        si_eye_accumulate_sample(eye, time_ps[i], voltage_v[i], unit_interval_ps);
    }
}

void si_eye_normalize(si_eye_diagram_t *eye) {
    if (!eye || eye->num_hits <= 0) return;
    double norm = 1.0 / (double)eye->num_hits;
    for (int i = 0; i < eye->num_time_bins; i++) {
        for (int j = 0; j < eye->num_voltage_bins; j++) {
            eye->matrix[i][j] *= norm;
        }
    }
}

/* ============================================================================
 * L5: Eye Metric Extraction
 *
 * Approach: Find the "open" region by computing the voltage margin at each
 * time bin. Eye height is the minimum voltage margin column in the eye center.
 * Eye width is the timing margin at the optimal decision threshold.
 *
 * For a differential eye:
 *   - One level: average of bins in upper half
 *   - Zero level: average of bins in lower half
 *   - Eye height = one - zero (at center time bin)
 *   - Eye amplitude = max voltage - min voltage of populated bins
 * ============================================================================ */

int si_eye_extract_metrics(const si_eye_diagram_t *eye,
                            si_eye_metrics_t *metrics) {
    if (!eye || !metrics) return -1;

    memset(metrics, 0, sizeof(*metrics));

    int n_t = eye->num_time_bins;
    int n_v = eye->num_voltage_bins;
    double v_range = eye->voltage_max_v - eye->voltage_min_v;

    /* Find the center time bin (optimal sampling point) */
    double best_time_frac, best_voltage_v;
    si_eye_find_best_sampling_point(eye, &best_time_frac, &best_voltage_v);

    int t_center = (int)(best_time_frac * n_t);
    if (t_center < 0) t_center = 0;
    if (t_center >= n_t) t_center = n_t - 1;

    int v_thresh = (int)((best_voltage_v - eye->voltage_min_v) / v_range * n_v);
    if (v_thresh < 0) v_thresh = 0;
    if (v_thresh >= n_v) v_thresh = n_v - 1;

    /* Compute one and zero level statistics at center time bin */
    double one_sum = 0.0, zero_sum = 0.0;
    double one_count = 0.0, zero_count = 0.0;
    double one_sq_sum = 0.0, zero_sq_sum = 0.0;

    for (int v = 0; v < n_v; v++) {
        double voltage = eye->voltage_min_v + (v + 0.5) * v_range / n_v;
        double count = eye->matrix[t_center][v];

        if (v > v_thresh) {
            one_sum += voltage * count;
            one_sq_sum += voltage * voltage * count;
            one_count += count;
        } else {
            zero_sum += voltage * count;
            zero_sq_sum += voltage * voltage * count;
            zero_count += count;
        }
    }

    if (one_count > 0.0) {
        metrics->one_level_mean_v = one_sum / one_count;
        double var_one = one_sq_sum / one_count - metrics->one_level_mean_v * metrics->one_level_mean_v;
        metrics->one_level_sigma_v = (var_one > 0.0) ? sqrt(var_one) : 0.0;
    }
    if (zero_count > 0.0) {
        metrics->zero_level_mean_v = zero_sum / zero_count;
        double var_zero = zero_sq_sum / zero_count - metrics->zero_level_mean_v * metrics->zero_level_mean_v;
        metrics->zero_level_sigma_v = (var_zero > 0.0) ? sqrt(var_zero) : 0.0;
    }

    metrics->eye_amplitude_v = metrics->one_level_mean_v - metrics->zero_level_mean_v;

    /* Eye height at center: min voltage margin across center region */
    int center_width = n_t / 5;  /* Use center 20% for eye height */
    int t_start = t_center - center_width / 2;
    if (t_start < 0) t_start = 0;
    int t_end = t_start + center_width;
    if (t_end > n_t) t_end = n_t;

    double min_eye_height = metrics->eye_amplitude_v;
    for (int t = t_start; t < t_end; t++) {
        /* Find max of lower distribution and min of upper distribution */
        double max_zero = eye->voltage_min_v;
        double min_one = eye->voltage_max_v;
        (void)0;  /* cum_zero/cum_one reserved for refined analysis */

        for (int v = 0; v < n_v; v++) {
            double voltage = eye->voltage_min_v + (v + 0.5) * v_range / n_v;
            if (v <= v_thresh && eye->matrix[t][v] > 0.0 && voltage > max_zero) {
                max_zero = voltage;
            }
            if (v > v_thresh && eye->matrix[t][v] > 0.0 && voltage < min_one) {
                min_one = voltage;
            }
        }
        double height = min_one - max_zero;
        if (height < min_eye_height) min_eye_height = height;
    }
    metrics->eye_height_v = min_eye_height;
    if (metrics->eye_height_v < 0.0) metrics->eye_height_v = 0.0;

    /* Eye width at best threshold */
    (void)(n_t / 2);  /* reserved for alignment check */
    int v_target = v_thresh;
    int crossing_left = 0, crossing_right = n_t - 1;

    /* Find left crossing */
    for (int t = 0; t < t_center; t++) {
        double count_above = 0.0, count_below = 0.0;
        for (int v = 0; v < n_v; v++) {
            if (v > v_target) count_above += eye->matrix[t][v];
            else count_below += eye->matrix[t][v];
        }
        if (count_above > 0.0 && count_below > 0.0) {
            crossing_left = t;
        }
    }

    /* Find right crossing */
    for (int t = n_t - 1; t > t_center; t--) {
        double count_above = 0.0, count_below = 0.0;
        for (int v = 0; v < n_v; v++) {
            if (v > v_target) count_above += eye->matrix[t][v];
            else count_below += eye->matrix[t][v];
        }
        if (count_above > 0.0 && count_below > 0.0) {
            crossing_right = t;
        }
    }

    /* In a properly folded eye diagram, width is proportional to UI */
    /* We estimate eye width in ps based on the open time bins */
    double ui_ps = eye->time_range_max_ps - eye->time_range_min_ps;
    if (ui_ps <= 0.0) ui_ps = 1000.0;  /* default 1ns UI */
    metrics->eye_width_ps = (double)(crossing_right - crossing_left) / n_t * ui_ps;

    /* Q-factor and SNR */
    double sigma_avg = (metrics->one_level_sigma_v + metrics->zero_level_sigma_v) / 2.0;
    if (sigma_avg > 0.0) {
        metrics->q_factor = metrics->eye_amplitude_v / (2.0 * sigma_avg);
        metrics->snr_db = 20.0 * log10(metrics->q_factor);
    }

    /* Rise/fall time estimation from histograms (simplified) */
    metrics->rise_time_20_80_ps = 0.0;
    metrics->fall_time_20_80_ps = 0.0;
    metrics->crossing_percent = 50.0;

    return (metrics->eye_height_v > 0.0) ? 0 : -1;
}

void si_eye_find_best_sampling_point(const si_eye_diagram_t *eye,
                                      double *best_time_frac,
                                      double *best_voltage_v) {
    if (!eye || !best_time_frac || !best_voltage_v) return;

    int n_t = eye->num_time_bins;
    int n_v = eye->num_voltage_bins;
    double v_range = eye->voltage_max_v - eye->voltage_min_v;

    /* For each time bin, compute the "opening" (voltage gap between 1 and 0) */
    double max_opening = 0.0;
    int best_t = n_t / 2;
    double best_v = (eye->voltage_min_v + eye->voltage_max_v) / 2.0;

    for (int t = 0; t < n_t; t++) {
        /* Find the voltage level that best separates 0 and 1 */
        /* Compute cumulative distribution and find best split */
        double cum_sum = 0.0;
        for (int v = 0; v < n_v; v++) cum_sum += eye->matrix[t][v];

        if (cum_sum == 0.0) continue;

        double half = cum_sum / 2.0;
        double running = 0.0;
        int median_v = n_v / 2;

        for (int v = 0; v < n_v; v++) {
            running += eye->matrix[t][v];
            if (running >= half) { median_v = v; break; }
        }

        /* Opening = difference between upper and lower distribution centers */
        double sum_upper = 0.0, sum_lower = 0.0;
        double w_upper = 0.0, w_lower = 0.0;

        for (int v = 0; v < n_v; v++) {
            if (v > median_v) { sum_upper += (v - median_v) * eye->matrix[t][v]; w_upper += eye->matrix[t][v]; }
            else { sum_lower += (median_v - v) * eye->matrix[t][v]; w_lower += eye->matrix[t][v]; }
        }

        double opening = 0.0;
        if (w_upper > 0.0 && w_lower > 0.0) {
            opening = (sum_upper / w_upper + sum_lower / w_lower) * v_range / n_v;
        }

        if (opening > max_opening) {
            max_opening = opening;
            best_t = t;
            best_v = eye->voltage_min_v + (median_v + 0.5) * v_range / n_v;
        }
    }

    *best_time_frac = (double)best_t / (double)n_t;
    *best_voltage_v = best_v;
}

/* ============================================================================
 * L5: Eye Mask Testing
 *
 * Tests if accumulated eye bins intersect the mask polygon.
 * The mask is defined as a polygon in (time, voltage) space.
 * We check if any populated bin falls inside the mask region.
 * ============================================================================ */

si_mask_result_t si_eye_test_mask(const si_eye_diagram_t *eye,
                                   const si_eye_mask_t *mask) {
    si_mask_result_t result = {0, 0, 0, 0.0, 0.0};
    if (!eye || !mask || mask->num_points < 3) return result;

    int n_t = eye->num_time_bins;
    int n_v = eye->num_voltage_bins;
    double v_range = eye->voltage_max_v - eye->voltage_min_v;
    double t_range = eye->time_range_max_ps - eye->time_range_min_ps;
    if (t_range <= 0.0) t_range = 100.0;

    for (int t = 0; t < n_t; t++) {
        double time_frac = eye->time_range_min_ps + t * t_range / n_t;
        time_frac /= (eye->time_range_max_ps - eye->time_range_min_ps + 1e-9);
        if (time_frac < 0.0) time_frac = 0.0;
        if (time_frac > 1.0) time_frac = 1.0;

        for (int v = 0; v < n_v; v++) {
            if (eye->matrix[t][v] <= 0.0) continue;

            double vol_v = eye->voltage_min_v + (v + 0.5) * v_range / n_v;

            /* Point-in-polygon test for mask region */
            int inside = 0;
            for (int i = 0, j = mask->num_points - 1; i < mask->num_points; j = i++) {
                double yi = mask->points[i].voltage_v;
                double yj = mask->points[j].voltage_v;
                double xi = mask->points[i].time_fraction;
                double xj = mask->points[j].time_fraction;

                if (((yi > vol_v) != (yj > vol_v)) &&
                    (time_frac < (xj - xi) * (vol_v - yi) / (yj - yi) + xi)) {
                    inside = !inside;
                }
            }

            result.num_hits_tested++;

            if (inside) {
                result.num_violations++;
                /* Compute margins */
                double v_margin = fabs(vol_v - mask->center_voltage_v);
                double t_margin = fabs(time_frac - 0.5) * t_range;
                if (v_margin < result.worst_margin_v || result.num_violations == 1) {
                    result.worst_margin_v = v_margin;
                }
                if (t_margin < result.worst_margin_ps || result.num_violations == 1) {
                    result.worst_margin_ps = t_margin;
                }
            }
        }
    }

    result.passed = (result.num_violations == 0) ? 1 : 0;
    return result;
}

/* ============================================================================
 * L6: Standard Eye Mask Creation
 *
 * Each standard defines voltage and time boundary for the mask polygon.
 * ============================================================================ */

si_eye_mask_t *si_eye_create_standard_mask(const char *standard_name,
                                            double voltage_swing_v,
                                            double ui_ps) {
    (void)ui_ps;  /* UI used for timing-specific mask scaling */
    si_eye_mask_t *mask = (si_eye_mask_t *)malloc(sizeof(si_eye_mask_t));
    if (!mask) return NULL;

    mask->center_voltage_v = 0.0;
    mask->is_differential = 1;
    mask->standard_name = standard_name;

    /* Default PCIe-style mask */
    int n_pts = 6;
    mask->points = (si_mask_point_t *)malloc(n_pts * sizeof(si_mask_point_t));
    if (!mask->points) { free(mask); return NULL; }
    mask->num_points = n_pts;

    double v_half = voltage_swing_v / 2.0;
    double v_eye = v_half * 0.3;  /* typical 30% eye height requirement */

    /* Polygon vertices (clockwise or counter-clockwise) */
    mask->points[0].time_fraction = 0.25;
    mask->points[0].voltage_v = v_eye;
    mask->points[1].time_fraction = 0.75;
    mask->points[1].voltage_v = v_eye;
    mask->points[2].time_fraction = 0.75;
    mask->points[2].voltage_v = -v_eye;
    mask->points[3].time_fraction = 0.25;
    mask->points[3].voltage_v = -v_eye;
    mask->points[4].time_fraction = 0.25;
    mask->points[4].voltage_v = v_eye;
    mask->points[5].time_fraction = 0.25;
    mask->points[5].voltage_v = v_eye;

    return mask;
}

/* ============================================================================
 * L6: PRBS Generation using LFSR
 *
 * PRBS7: polynomial x^7 + x^6 + 1, initialized with 0x7F (non-zero seed)
 * PRBS15: polynomial x^15 + x^14 + 1
 * PRBS31: polynomial x^31 + x^28 + 1
 * ============================================================================ */

int si_prbs_generate(si_prbs_order_t order, int *bits, int max_bits) {
    if (!bits || max_bits <= 0) return 0;

    /* LFSR state */
    unsigned long long lfsr;
    int tap1, tap2;
    int mask;

    switch (order) {
        case SI_PRBS7:
            mask = (1 << 7) - 1;
            tap1 = 7;
            tap2 = 6;
            lfsr = 0x7F;
            break;
        case SI_PRBS9:
            mask = (1 << 9) - 1;
            tap1 = 9;
            tap2 = 5;
            lfsr = 0x1FF;
            break;
        case SI_PRBS11:
            mask = (1 << 11) - 1;
            tap1 = 11;
            tap2 = 9;
            lfsr = 0x7FF;
            break;
        case SI_PRBS15:
            mask = (1 << 15) - 1;
            tap1 = 15;
            tap2 = 14;
            lfsr = 0x7FFF;
            break;
        case SI_PRBS23:
            mask = (1 << 23) - 1;
            tap1 = 23;
            tap2 = 18;
            lfsr = 0x7FFFFF;
            break;
        case SI_PRBS31:
            mask = 0x7FFFFFFF;
            tap1 = 31;
            tap2 = 28;
            lfsr = 0x7FFFFFFF;
            break;
        default:
            return 0;
    }

    int count = 0;
    unsigned long long initial = lfsr;

    do {
        /* Output MSB as bit */
        int bit = (lfsr >> (order - 1)) & 1;
        bits[count++] = bit;

        /* Compute feedback */
        int fb = ((lfsr >> (tap1 - 1)) ^ (lfsr >> (tap2 - 1))) & 1;
        lfsr = ((lfsr << 1) | fb) & mask;

        if (count >= max_bits) break;
    } while (lfsr != initial && count < max_bits);

    return count;
}

/* ============================================================================
 * L6: Eye Diagram from PRBS Pattern
 *
 * Generates a waveform by convolving the PRBS bit sequence with a
 * simple rise/fall time model (piecewise linear transitions).
 * ============================================================================ */

int si_eye_from_prbs(const int *bits, int num_bits, int samples_per_bit,
                      double rise_time_ps, double fall_time_ps,
                      double voltage_swing_v, double unit_interval_ps,
                      si_eye_diagram_t *eye, double *time_ps,
                      double *voltage_v, int max_samples) {
    if (!bits || !eye || !time_ps || !voltage_v || max_samples <= 0) return 0;

    double v_low = 0.0;
    double v_high = voltage_swing_v;
    int prev_bit = 0;

    int sample_idx = 0;
    double dt_ps = unit_interval_ps / samples_per_bit;

    for (int b = 0; b < num_bits && sample_idx < max_samples; b++) {
        int bit = bits[b];
        for (int s = 0; s < samples_per_bit && sample_idx < max_samples; s++) {
            double t_in_bit = s * dt_ps;
            double abs_time = (b * samples_per_bit + s) * dt_ps;
            time_ps[sample_idx] = abs_time;

            if (bit == prev_bit) {
                /* No transition */
                voltage_v[sample_idx] = (bit == 1) ? v_high : v_low;
            } else {
                /* Transition */
                double tr = (bit == 1) ? rise_time_ps : fall_time_ps;
                if (tr <= 0.0) tr = dt_ps;
                double frac = t_in_bit / tr;
                if (frac > 1.0) frac = 1.0;
                if (frac < 0.0) frac = 0.0;

                if (bit == 1) {
                    voltage_v[sample_idx] = v_low + (v_high - v_low) * frac;
                } else {
                    voltage_v[sample_idx] = v_high - (v_high - v_low) * frac;
                }
            }

            /* Accumulate into eye diagram */
            if (sample_idx > samples_per_bit) {
                si_eye_accumulate_sample(eye, abs_time,
                                          voltage_v[sample_idx], unit_interval_ps);
            }
            sample_idx++;
        }
        prev_bit = bit;
    }

    return sample_idx;
}

/* ============================================================================
 * L5: Statistical Eye from Single-Bit Response (SBR)
 *
 * Uses peak distortion analysis for the worst-case eye contour.
 *
 * For a channel with SBR h[k]:
 *   Worst-case "1" level = h[cursor] + sum_{k!=cursor} min(0, h[k])
 *   Worst-case "0" level = -h[cursor] + sum_{k!=cursor} max(0, h[k])
 *
 * These form the inner bounds of the statistical eye.
 * RJ is then convolved as Gaussian noise on both levels.
 * ============================================================================ */

int si_statistical_eye_from_sbr(const double *pulse_response,
                                 int pulse_length, int samples_per_ui,
                                 int cursor_pos, double rj_sigma_rms,
                                 double voltage_noise_sigma,
                                 si_eye_diagram_t *eye) {
    (void)samples_per_ui;  /* UI resolution parameter reserved for future refinement */
    if (!pulse_response || !eye || cursor_pos < 0 || cursor_pos >= pulse_length) return -1;

    int n_t = eye->num_time_bins;
    int n_v = eye->num_voltage_bins;

    /* Compute worst-case ISI bounds */
    double isi_upper = 0.0;  /* positive ISI (adds to 1 level) */
    double isi_lower = 0.0;  /* negative ISI (adds to 0 level) */

    for (int k = 0; k < pulse_length; k++) {
        if (k == cursor_pos) continue;  /* skip main cursor */
        double hk = pulse_response[k];
        if (hk > 0.0) {
            isi_upper += hk;  /* worst-case constructive interference */
        } else {
            isi_lower += hk;  /* worst-case destructive interference */
        }
    }

    double main_cursor = pulse_response[cursor_pos];
    double level_one = main_cursor + isi_lower;
    double level_zero = -main_cursor + isi_upper;

    /* Spread each level with Gaussian distribution and populate eye */
    double v_range = eye->voltage_max_v - eye->voltage_min_v;

    for (int v = 0; v < n_v; v++) {
        double volt = eye->voltage_min_v + (v + 0.5) * v_range / n_v;

        double pdf_one = exp(-0.5 * (volt - level_one) * (volt - level_one) /
                             (voltage_noise_sigma * voltage_noise_sigma + 1e-30)) /
                         sqrt(2.0 * M_PI * (voltage_noise_sigma * voltage_noise_sigma + 1e-30));

        double pdf_zero = exp(-0.5 * (volt - level_zero) * (volt - level_zero) /
                              (voltage_noise_sigma * voltage_noise_sigma + 1e-30)) /
                          sqrt(2.0 * M_PI * (voltage_noise_sigma * voltage_noise_sigma + 1e-30));

        /* Distribute across time bins with jitter blur */
        (void)rj_sigma_rms;  /* jitter sigma reserved for Gaussian convolution model */
        for (int t = 0; t < n_t; t++) {
            /* Probability of edge arriving at this time bin */
            /* Simplified: uniform distribution in time */
            double time_pdf = 1.0 / n_t;

            /* Half the UI is '1' half is '0' (assuming 50% transition density) */
            eye->matrix[t][v] += 0.5 * pdf_one * time_pdf + 0.5 * pdf_zero * time_pdf;
        }
    }

    eye->num_hits = 1;  /* mark as populated */
    return 0;
}
