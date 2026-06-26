/*
 * emi_compliance.c — EMI Regulatory Standards and Compliance (L2-L6)
 *
 * Implementation of CISPR/FCC/MIL-STD emission limits,
 * compliance assessment, and pre-compliance estimation.
 *
 * Reference: Paul (2006) Ch.2
 *            Williams, T. "EMC for Product Designers" (2017)
 *            CISPR 32 / FCC Part 15 / MIL-STD-461 standards
 */
#include "emi_compliance.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ===================================================================
 * L2-L6: Regulatory Emission Limits
 * =================================================================== */

/**
 * CISPR 32 conducted emission limits (quasi-peak detector).
 *
 * Class A (industrial):
 *   0.15-0.5 MHz: 79 dBuV QP, 66 dBuV Avg
 *   0.5-30 MHz:   73 dBuV QP, 60 dBuV Avg
 *
 * Class B (residential):
 *   0.15-0.5 MHz: 66-56 dBuV QP (decreasing with log f)
 *                 56-46 dBuV Avg (decreasing with log f)
 *   0.5-5 MHz:    56 dBuV QP, 46 dBuV Avg
 *   5-30 MHz:     60 dBuV QP, 50 dBuV Avg
 */
emi_amplitude_dbuV_t emi_conducted_limit(emi_freq_t freq_hz,
    emi_standard_family_t standard, emi_emission_class_t class)
{
    if (freq_hz <= 0.0) return 120.0;

    /* Default to CISPR 32-style limits */
    double base_offset = (class == EMI_CLASS_B) ? 0.0 : 10.0;

    /* Handle MIL-STD-461 CE102 — much stricter */
    if (standard == EMI_STANDARD_MIL_STD_461) {
        if (freq_hz >= 10000.0 && freq_hz <= 100000.0) {
            return 94.0;  /* Very strict at low frequencies */
        } else if (freq_hz > 100000.0 && freq_hz <= 10000000.0) {
            /* Decreasing from 94 to 60 dBuV over the range */
            double log_f = log10(freq_hz);
            double log_100k = log10(100000.0);
            double log_10M = log10(10000000.0);
            double slope = (60.0 - 94.0) / (log_10M - log_100k);
            return 94.0 + slope * (log_f - log_100k);
        }
        return 60.0;
    }

    if (freq_hz >= 150000.0 && freq_hz <= 500000.0) {
        /* Linear decrease from 66 to 56 dBuV Class B (or 79 to 73 Class A) */
        double log_f = log10(freq_hz);
        double log_150k = log10(150000.0);
        double log_500k = log10(500000.0);
        double limit_low = 66.0 + base_offset;
        double limit_high = 56.0 + base_offset;
        double slope = (limit_high - limit_low) / (log_500k - log_150k);
        return limit_low + slope * (log_f - log_150k);
    } else if (freq_hz > 500000.0 && freq_hz <= 5000000.0) {
        return 56.0 + base_offset;
    } else if (freq_hz > 5000000.0 && freq_hz <= 30000000.0) {
        return 60.0 + base_offset;
    }

    /* Below 150 kHz: no standard CISPR conducted limit */
    return 120.0;
}

/**
 * CISPR 32 radiated emission limits @ 3m measurement distance.
 *
 * Class A @ 3m:
 *   30-230 MHz:  50 dBuV/m QP
 *   230-1000 MHz: 57 dBuV/m QP
 *
 * Class B @ 3m:
 *   30-230 MHz:  40 dBuV/m QP
 *   230-1000 MHz: 47 dBuV/m QP
 *
 * Above 1 GHz: peak and average limits apply.
 */
emi_amplitude_dbuV_t emi_radiated_limit(emi_freq_t freq_hz,
    emi_standard_family_t standard, emi_emission_class_t class,
    double measurement_distance_m)
{
    if (freq_hz <= 0.0) return 120.0;

    double base_offset = (class == EMI_CLASS_B) ? 0.0 : 10.0;
    double limit_at_3m;

    /* FCC Part 15 has slightly different breakpoints */
    if (standard == EMI_STANDARD_FCC_PART15) {
        if (freq_hz >= 30000000.0 && freq_hz < 88000000.0) {
            limit_at_3m = 40.0 + base_offset;
        } else if (freq_hz >= 88000000.0 && freq_hz < 216000000.0) {
            limit_at_3m = 43.5 + base_offset;
        } else if (freq_hz >= 216000000.0 && freq_hz < 960000000.0) {
            limit_at_3m = 46.0 + base_offset;
        } else if (freq_hz >= 960000000.0) {
            limit_at_3m = 54.0 + base_offset;
        } else {
            return 120.0;
        }
    } else {
        /* CISPR 32-style limits */
        if (freq_hz >= 30000000.0 && freq_hz <= 230000000.0) {
            limit_at_3m = 40.0 + base_offset;
        } else if (freq_hz > 230000000.0 && freq_hz <= 1000000000.0) {
            limit_at_3m = 47.0 + base_offset;
        } else if (freq_hz > 1000000000.0 && freq_hz <= 3000000000.0) {
            limit_at_3m = 54.0 + base_offset;  /* Average detector */
        } else if (freq_hz > 3000000000.0 && freq_hz <= 6000000000.0) {
            limit_at_3m = 54.0 + base_offset;
        } else {
            return 120.0;
        }
    }

    /* Distance extrapolation: E ∝ 1/d in far field
     * E_dBuV/m(d2) = E_dBuV/m(d1) + 20*log10(d1/d2) */
    if (measurement_distance_m > 0.0 && fabs(measurement_distance_m - 3.0) > 0.01) {
        limit_at_3m += 20.0 * log10(3.0 / measurement_distance_m);
    }

    return limit_at_3m;
}

emi_amplitude_dbuV_t emi_regulatory_limit(emi_freq_t freq_hz,
    emi_standard_family_t standard, emi_emission_class_t class,
    emi_emission_type_t emission_type)
{
    if (emission_type == EMI_EMISSION_CONDUCTED) {
        return emi_conducted_limit(freq_hz, standard, class);
    } else {
        return emi_radiated_limit(freq_hz, standard, class, 3.0);
    }
}

/* ===================================================================
 * L2-L5: Compliance Assessment
 * =================================================================== */

int emi_check_compliance_point(emi_amplitude_dbuV_t measured_dBuV,
    emi_amplitude_dbuV_t limit_dBuV)
{
    return (measured_dBuV <= limit_dBuV) ? 1 : 0;
}

double emi_compliance_margin_dB(emi_amplitude_dbuV_t measured_dBuV,
    emi_amplitude_dbuV_t limit_dBuV)
{
    return limit_dBuV - measured_dBuV;
}

int emi_assess_compliance(const emi_emission_spectrum_t *spectrum,
    emi_standard_family_t standard, emi_emission_class_t class,
    double *worst_margin_dB_out,
    emi_freq_t *worst_freq_hz_out)
{
    if (!spectrum || !spectrum->points) return -1;

    int num_violations = 0;
    double worst_margin = 999.0;
    emi_freq_t worst_freq = 0.0;

    for (int i = 0; i < spectrum->num_points; i++) {
        double limit = emi_regulatory_limit(spectrum->points[i].freq_hz,
            standard, class, spectrum->emission_type);
        double margin = emi_compliance_margin_dB(
            spectrum->points[i].amplitude, limit);

        if (margin < 0.0) num_violations++;
        if (margin < worst_margin) {
            worst_margin = margin;
            worst_freq = spectrum->points[i].freq_hz;
        }
    }

    if (worst_margin_dB_out) *worst_margin_dB_out = worst_margin;
    if (worst_freq_hz_out) *worst_freq_hz_out = worst_freq;
    return num_violations;
}

double emi_required_attenuation(const emi_emission_spectrum_t *spectrum,
    emi_standard_family_t standard, emi_emission_class_t class,
    double margin_target_dB)
{
    if (!spectrum || !spectrum->points) return 0.0;

    double max_excess = 0.0;  /* Maximum dB above (limit - margin_target) */

    for (int i = 0; i < spectrum->num_points; i++) {
        double limit = emi_regulatory_limit(spectrum->points[i].freq_hz,
            standard, class, spectrum->emission_type);
        double target = limit - margin_target_dB;
        double excess = spectrum->points[i].amplitude - target;
        if (excess > max_excess) max_excess = excess;
    }

    return (max_excess > 0.0) ? max_excess : 0.0;
}

/* ===================================================================
 * L6: Pre-Compliance Margin Estimation
 * =================================================================== */

double emi_peak_to_quasipeak_estimate(double peak_dBuV,
    double signal_bandwidth_hz, double rbw_hz)
{
    /*
     * QP detector weights impulses based on repetition rate.
     * For broadband noise (signal BW >> RBW), QP is typically
     * 2-6 dB below peak.
     *
     * For narrowband signals (signal BW < RBW), QP ≈ peak.
     *
     * Simplified model:
     *   If signal_BW / RBW > 10: QP ≈ peak - 4 dB
     *   If signal_BW / RBW > 2:  QP ≈ peak - 2 dB
     *   Else: QP ≈ peak
     */
    if (rbw_hz <= 0.0) return peak_dBuV;
    double ratio = signal_bandwidth_hz / rbw_hz;

    if (ratio > 10.0) return peak_dBuV - 4.0;
    else if (ratio > 2.0) return peak_dBuV - 2.0;
    else return peak_dBuV;
}

double emi_apply_correction_factors(double measured_dBuV,
    double antenna_factor_dB, double cable_loss_dB,
    double preamp_gain_dB)
{
    /*
     * Field strength (dBuV/m) = Measured (dBuV) + AF (dB/m) + Cable Loss (dB)
     *                           - Preamp Gain (dB)
     *
     * Antenna factor converts voltage at receiver to field strength.
     * Cable loss increases with frequency.
     * Preamp improves noise figure but its gain must be subtracted.
     */
    return measured_dBuV + antenna_factor_dB + cable_loss_dB - preamp_gain_dB;
}

double emi_distance_extrapolation(double E_dBuV_m_at_d1,
    double d1_m, double d2_m)
{
    /*
     * Far-field extrapolation (valid for d > lambda/(2*pi)):
     *   E(d2) = E(d1) * (d1/d2)   =>  E_dB(d2) = E_dB(d1) + 20*log10(d1/d2)
     *
     * Example: limit @ 10m, measure @ 3m:
     *   E_10m = E_3m + 20*log10(3/10) = E_3m - 10.46 dB
     *
     * This means measuring at 3m gives you ~10 dB of "free" margin
     * when comparing to a 10m limit.
     */
    if (d1_m <= 0.0 || d2_m <= 0.0) return E_dBuV_m_at_d1;
    return E_dBuV_m_at_d1 + 20.0 * log10(d1_m / d2_m);
}

double emi_estimate_emission(double source_level_dBuV,
    double coupling_loss_dB)
{
    return source_level_dBuV - coupling_loss_dB;
}

/* ===================================================================
 * L7: Application — EMC Test Plan Prioritization
 * =================================================================== */

int emi_prioritize_violations(const emi_emission_spectrum_t *spectrum,
    emi_standard_family_t standard, emi_emission_class_t class,
    emi_freq_t *top_freqs_hz_out, double *top_margins_dB_out,
    int max_top_N)
{
    if (!spectrum || !spectrum->points || !top_freqs_hz_out
        || !top_margins_dB_out || max_top_N <= 0)
        return 0;

    /* Compute margins for all points */
    typedef struct { emi_freq_t freq; double margin; } freq_margin_t;
    int N = spectrum->num_points;
    freq_margin_t *data = (freq_margin_t *)malloc((size_t)N * sizeof(freq_margin_t));
    if (!data) return 0;

    for (int i = 0; i < N; i++) {
        double limit = emi_regulatory_limit(spectrum->points[i].freq_hz,
            standard, class, spectrum->emission_type);
        data[i].freq = spectrum->points[i].freq_hz;
        data[i].margin = limit - spectrum->points[i].amplitude;
    }

    /* Simple selection sort for worst margins (most negative first) */
    for (int i = 0; i < N && i < max_top_N; i++) {
        int worst_idx = i;
        for (int j = i + 1; j < N; j++) {
            if (data[j].margin < data[worst_idx].margin) {
                worst_idx = j;
            }
        }
        /* Swap */
        freq_margin_t tmp = data[i];
        data[i] = data[worst_idx];
        data[worst_idx] = tmp;

        top_freqs_hz_out[i] = data[i].freq;
        top_margins_dB_out[i] = data[i].margin;
    }

    int count = (N < max_top_N) ? N : max_top_N;
    free(data);
    return count;
}
