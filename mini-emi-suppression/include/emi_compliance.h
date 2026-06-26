/*
 * emi_compliance.h - EMI Regulatory Standards and Compliance (L2-L6)
 *
 * Implementation of major international EMC regulations:
 *   - CISPR 11/22/32: Conducted and radiated emission limits
 *   - FCC Part 15: US regulatory limits
 *   - MIL-STD-461: US military EMC standards (CE102, RE102)
 *   - CISPR 25: Automotive component EMC
 *   - IEC 61000-4-x: Immunity test levels
 *
 * Reference: Paul (2006) Ch.2, EMC Requirements
 *            Williams, T. "EMC for Product Designers" (2017) Ch.2
 *            IEC/CISPR standards documents
 *
 * Course: TU Munich HF Engineering / ETH 227-0455 EM
 *         Georgia Tech ECE 6350 EM / Tsinghua EM Compatibility
 */
#ifndef EMI_COMPLIANCE_H
#define EMI_COMPLIANCE_H

#include "emi_suppression_basis.h"

/* ===================================================================
 * L2-L6: Regulatory Emission Limits
 *
 * Each standard defines a limit line (amplitude vs frequency) that
 * the equipment's emissions must not exceed. Limits depend on:
 *   - Equipment class (A = industrial, B = residential)
 *   - Emission type (conducted or radiated)
 *   - Measurement distance (3m, 10m, or 30m for radiated)
 * =================================================================== */

/**
 * Get the conducted emission limit in dBuV at a given frequency.
 *
 * CISPR 32 Class B (150 kHz - 30 MHz, quasi-peak detector):
 *   f = 0.15 - 0.5 MHz: limit decreases linearly from 66 to 56 dBuV
 *   f = 0.5 - 5 MHz:    56 dBuV
 *   f = 5 - 30 MHz:     60 dBuV
 *
 * CISPR 32 Class A: same shape but ~10 dB higher.
 *
 * FCC Part 15 Class B: similar to CISPR 32 Class B.
 *
 * MIL-STD-461 CE102 (10 kHz - 10 MHz):
 *   Much stricter: 94-60 dBuV depending on frequency and platform.
 */
emi_amplitude_dbuV_t emi_conducted_limit(emi_freq_t freq_hz,
    emi_standard_family_t standard, emi_emission_class_t class);

/**
 * Get the radiated emission limit in dBuV/m at a given frequency.
 *
 * CISPR 32 Class B (30 MHz - 6 GHz, @ 3m or 10m):
 *   @ 3m: 30-230 MHz: 40 dBuV/m, 230-1000 MHz: 47 dBuV/m
 *   @ 10m: 30-230 MHz: 30 dBuV/m, 230-1000 MHz: 37 dBuV/m
 *   Above 1 GHz: different limits for peak and average detectors.
 *
 * FCC Part 15 Class B @ 3m:
 *   30-88 MHz: 40 dBuV/m, 88-216 MHz: 43.5 dBuV/m
 *   216-960 MHz: 46 dBuV/m, >960 MHz: 54 dBuV/m (average)
 *
 * MIL-STD-461 RE102 (10 kHz - 18 GHz):
 *   Frequency-dependent, typically 24-69 dBuV/m @ 1m (very strict).
 */
emi_amplitude_dbuV_t emi_radiated_limit(emi_freq_t freq_hz,
    emi_standard_family_t standard, emi_emission_class_t class,
    double measurement_distance_m);

/**
 * Generic dispatcher: get regulatory limit for any emission type.
 */
emi_amplitude_dbuV_t emi_regulatory_limit(emi_freq_t freq_hz,
    emi_standard_family_t standard, emi_emission_class_t class,
    emi_emission_type_t emission_type);

/* ===================================================================
 * L2-L5: Compliance Assessment
 * =================================================================== */

/**
 * Check if a single measurement point is compliant.
 * Returns 1 if amplitude <= limit, 0 if violation.
 */
int emi_check_compliance_point(emi_amplitude_dbuV_t measured_dBuV,
    emi_amplitude_dbuV_t limit_dBuV);

/**
 * Compute compliance margin at a single point.
 * margin_dB = limit_dBuV - measured_dBuV
 * Positive = compliant (below limit, headroom available)
 * Negative = non-compliant (above limit, violation)
 */
double emi_compliance_margin_dB(emi_amplitude_dbuV_t measured_dBuV,
    emi_amplitude_dbuV_t limit_dBuV);

/**
 * Assess compliance of a complete emission spectrum.
 *
 * Scans all measurement points against the applicable standard/class.
 * Returns:
 *   Number of violations found (0 = fully compliant)
 *   Populates worst_margin_dB with the worst-case margin
 *     (most negative value, or smallest positive if all compliant)
 */
int emi_assess_compliance(const emi_emission_spectrum_t *spectrum,
    emi_standard_family_t standard, emi_emission_class_t class,
    double *worst_margin_dB_out,
    emi_freq_t *worst_freq_hz_out);

/**
 * Calculate required attenuation to achieve compliance.
 *
 * For a given noise spectrum and target standard:
 *   required_IL(f) = max(0, measured(f) - limit(f) + margin_target_dB)
 *
 * Returns the maximum required insertion loss across the spectrum.
 */
double emi_required_attenuation(const emi_emission_spectrum_t *spectrum,
    emi_standard_family_t standard, emi_emission_class_t class,
    double margin_target_dB);

/* ===================================================================
 * L6: Pre-Compliance Margin Estimation
 *
 * In real product design, you need to estimate margins before
 * going to the EMC test lab (which costs $1000-3000/day).
 * These functions help predict compliance during the design phase.
 * =================================================================== */

/**
 * Estimate quasi-peak detector reading from spectrum analyzer
 * peak detection. QP is typically 2-6 dB lower than peak for
 * broadband noise, and equal for narrowband.
 *
 * This is important because regulatory limits are specified
 * for quasi-peak (CISPR) detection, but pre-compliance
 * measurements often use peak detection (faster).
 */
double emi_peak_to_quasipeak_estimate(double peak_dBuV,
    double signal_bandwidth_hz, double rbw_hz);

/**
 * Apply standard-specific correction factors.
 *
 * Common corrections:
 *   - Antenna factor (dB/m) for radiated measurements
 *   - Cable loss (dB) vs frequency
 *   - LISN insertion loss (typically < 0.5 dB, often ignored)
 *   - Distance extrapolation: 20*log10(d1/d2) for far field
 */
double emi_apply_correction_factors(double measured_dBuV,
    double antenna_factor_dB, double cable_loss_dB,
    double preamp_gain_dB);

/**
 * Extrapolate field strength to different measurement distance.
 * Far field: E(d2) = E(d1) * (d1/d2)
 * In dB: E_dBuV_m(d2) = E_dBuV_m(d1) + 20*log10(d1/d2)
 *
 * Used when you measure at 3m but the limit is specified at 10m.
 */
double emi_distance_extrapolation(double E_dBuV_m_at_d1,
    double d1_m, double d2_m);

/**
 * Calculate worst-case emission from a known source spectrum
 * and estimated coupling path loss.
 *
 * E_emission(f) = E_source(f) - coupling_loss(f)
 *
 * Used early in design to predict whether suppression is needed.
 */
double emi_estimate_emission(double source_level_dBuV,
    double coupling_loss_dB);

/* ===================================================================
 * L7: Application — EMC Test Plan Generation
 * =================================================================== */

/**
 * Generate a prioritized list of frequencies requiring attention.
 *
 * Given a measured or simulated emission spectrum and target limits,
 * returns the top N frequencies sorted by exceeding margin
 * (most severe violation first).
 *
 * This helps engineers focus suppression efforts on the worst offenders.
 */
int emi_prioritize_violations(const emi_emission_spectrum_t *spectrum,
    emi_standard_family_t standard, emi_emission_class_t class,
    emi_freq_t *top_freqs_hz_out, double *top_margins_dB_out,
    int max_top_N);

#endif /* EMI_COMPLIANCE_H */
