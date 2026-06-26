/**
 * @file emc_compliance.c
 * @brief EMC Compliance Core — Unit Conversions, Limit Evaluation, Shielding
 *
 * Implements:
 *   - L1: dB conversions (dBuV, dBm, dBuV/m)
 *   - L2: CISPR/FCC limit evaluation, compliance margin
 *   - L2: Wave impedance, near/far field boundary, wavelength
 *   - L4: Free-space path loss, Friis EMI coupling
 *   - L4: Shielding effectiveness (R, A, B terms), skin depth
 *
 * References:
 *   - Paul, C.R. "Introduction to Electromagnetic Compatibility" (2006)
 *   - Ott, H.W. "Electromagnetic Compatibility Engineering" (2009)
 *   - CISPR 16 / CISPR 22 / CISPR 32
 *   - FCC Part 15 Subpart B
 */

#include "emc_compliance.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L1+L2: Decibel Conversions and Unit Transforms
 * ============================================================================
 *
 * All conversions guard against non-positive inputs by returning
 * -DBL_MAX (approximately -infinity in dB scale).
 */

double emc_v_to_dbuv(double v_linear)
{
    if (v_linear <= 0.0) return -DBL_MAX;
    return 20.0 * log10(v_linear / 1e-6);
}

double emc_dbuv_to_v(double dbuv)
{
    return pow(10.0, dbuv / 20.0) * 1e-6;
}

double emc_w_to_dbm(double p_watts)
{
    if (p_watts <= 0.0) return -DBL_MAX;
    return 10.0 * log10(p_watts / 1e-3);
}

double emc_dbm_to_w(double dbm)
{
    return pow(10.0, dbm / 10.0) * 1e-3;
}

double emc_dbuv_to_dbm(double dbuv, double z_ohms)
{
    /* P = V^2 / R
     * P_dBm = 10*log10(V^2/R * 1000)
     *       = 20*log10(V) - 10*log10(R) + 30
     * V_dBuV = 20*log10(V/1e-6) = 20*log10(V) + 120
     * So 20*log10(V) = V_dBuV - 120
     * P_dBm = V_dBuV - 120 - 10*log10(R) + 30
     *       = V_dBuV - 90 - 10*log10(R)
     *
     * For R = 50Ω: 10*log10(50) ≈ 16.9897 → P_dBm = V_dBuV - 106.99
     * For R = 75Ω: 10*log10(75) ≈ 18.7506 → P_dBm = V_dBuV - 108.75
     */
    if (z_ohms <= 0.0) return -DBL_MAX;
    return dbuv - 90.0 - 10.0 * log10(z_ohms);
}

double emc_dbm_to_dbuv(double dbm, double z_ohms)
{
    if (z_ohms <= 0.0) return -DBL_MAX;
    return dbm + 90.0 + 10.0 * log10(z_ohms);
}

double emc_antenna_factor(double freq_hz, double gain_dbi)
{
    /* AF = 20*log10(f_MHz) - G_dBi - 29.7707
     *
     * Derivation:
     *   For a matched antenna in far field:
     *   P_rx = (E^2 * A_e) / Z0
     *   where A_e = (lambda^2 / (4*pi)) * G (effective aperture)
     *
     *   V_rx = sqrt(P_rx * R_load)   (assuming R_load = 50Ω)
     *
     *   AF = E / V_rx
     *      = sqrt(Z0 / (R_load * A_e))
     *      = sqrt(Z0 * 4*pi / (R_load * lambda^2 * G))
     *
     *   AF_dB = 20*log10(f_MHz) - 10*log10(G) - 29.77
     *
     * where 29.77 = 20*log10(sqrt(Z0 * 4*pi / (R_load * (1e6)^2)))
     *              for Z0=377Ω, R_load=50Ω
     */
    double f_mhz = freq_hz / 1e6;
    if (f_mhz <= 0.0) return -DBL_MAX;
    double g_linear = pow(10.0, gain_dbi / 10.0);
    return 20.0 * log10(f_mhz) - 10.0 * log10(g_linear) - 29.7707;
}

double emc_field_to_voltage(double e_dbuv_per_m, double af_db)
{
    /* V_dBuV = E_dBuV/m - AF_dB */
    return e_dbuv_per_m - af_db;
}

double emc_voltage_to_field(double v_dbuv, double af_db)
{
    /* E_dBuV/m = V_dBuV + AF_dB */
    return v_dbuv + af_db;
}

/* ============================================================================
 * L2: CISPR 22/32 Conducted Emission Limits
 * ============================================================================
 *
 * The CISPR 22 / EN 55022 (and later CISPR 32 / EN 55032) conducted
 * emission limits are piecewise-constant or piecewise-linear functions
 * of frequency on a log-log scale.
 *
 * CISPR 22 Class A (industrial):
 *   0.15 - 0.5 MHz: QP = 79 dBuV, AVG = 66 dBuV
 *   0.5  - 30  MHz: QP = 73 dBuV, AVG = 60 dBuV
 *
 * CISPR 22 Class B (residential):
 *   0.15 - 0.5 MHz: QP = 66→56 dBuV, AVG = 56→46 dBuV (decreasing)
 *   0.5  - 5   MHz: QP = 56 dBuV, AVG = 46 dBuV
 *   5    - 30  MHz: QP = 60 dBuV, AVG = 50 dBuV
 *
 * The decreasing segment: L(f) = L0 + slope*(log10(f) - log10(0.15e6))
 *   where L0 = 66 (QP) or 56 (AVG), slope = (56-66)/log10(0.5/0.15) ≈ -8.32
 */

double emc_cispr22_ce_limit(double freq_hz, emc_detector_type_t detector,
                             emc_emission_class_t eclass)
{
    if (freq_hz < EMC_CONDUCTED_EMISSION_BAND_LOW_HZ ||
        freq_hz > EMC_CONDUCTED_EMISSION_BAND_HIGH_HZ) {
        return -DBL_MAX;  /* Out of standard CE band */
    }

    if (eclass == EMC_CLASS_A) {
        /* Class A — flat limits throughout */
        switch (detector) {
            case EMC_DETECTOR_QUASI_PEAK:
                if (freq_hz <= 500e3) return 79.0;
                else return 73.0;
            case EMC_DETECTOR_AVERAGE:
                if (freq_hz <= 500e3) return 66.0;
                else return 60.0;
            case EMC_DETECTOR_PEAK:
                /* CISPR 16-1-1: peak ≈ QP + 12 dB for Class A */
                return emc_cispr22_ce_limit(freq_hz, EMC_DETECTOR_QUASI_PEAK,
                                             eclass) + 12.0;
            default:
                return emc_cispr22_ce_limit(freq_hz, EMC_DETECTOR_QUASI_PEAK,
                                             eclass);
        }
    } else if (eclass == EMC_CLASS_B) {
        /* Class B — decreasing limit in 150-500 kHz band */
        switch (detector) {
            case EMC_DETECTOR_QUASI_PEAK: {
                if (freq_hz <= 500e3) {
                    /* Linear interpolation on log scale:
                     * L(f) = 66 + (56-66) * log10(f/150kHz) / log10(500/150) */
                    double log150 = log10(150e3);
                    double log500 = log10(500e3);
                    double logf   = log10(freq_hz);
                    double slope  = (56.0 - 66.0) / (log500 - log150);
                    return 66.0 + slope * (logf - log150);
                } else if (freq_hz <= 5e6) {
                    return 56.0;
                } else {
                    return 60.0;
                }
            }
            case EMC_DETECTOR_AVERAGE: {
                if (freq_hz <= 500e3) {
                    /* L(f) = 56 + (46-56) * log10(f/150k) / log10(500/150) */
                    double log150 = log10(150e3);
                    double log500 = log10(500e3);
                    double logf   = log10(freq_hz);
                    double slope  = (46.0 - 56.0) / (log500 - log150);
                    return 56.0 + slope * (logf - log150);
                } else if (freq_hz <= 5e6) {
                    return 46.0;
                } else {
                    return 50.0;
                }
            }
            case EMC_DETECTOR_PEAK:
                /* Peak ≈ QP + 10 dB (typical Class B relationship) */
                return emc_cispr22_ce_limit(freq_hz, EMC_DETECTOR_QUASI_PEAK,
                                             eclass) + 10.0;
            default:
                return emc_cispr22_ce_limit(freq_hz, EMC_DETECTOR_QUASI_PEAK,
                                             eclass);
        }
    }

    return -DBL_MAX;
}

/* ============================================================================
 * L2: FCC Part 15 Radiated Emission Limits
 * ============================================================================
 *
 * FCC Part 15.109 Radiated Emission Limits:
 *
 * Class A (10m measurement distance):
 *   Band A: 30 - 88 MHz   →  39.08 dBuV/m  (90 uV/m)
 *   Band B: 88 - 216 MHz  →  43.52 dBuV/m  (150 uV/m)
 *   Band C: 216 - 960 MHz →  46.44 dBuV/m  (210 uV/m)
 *   Band D: > 960 MHz     →  49.54 dBuV/m  (300 uV/m)
 *
 * Class B (3m measurement distance):
 *   Band A: 30 - 88 MHz   →  40.00 dBuV/m  (100 uV/m)
 *   Band B: 88 - 216 MHz  →  43.52 dBuV/m  (150 uV/m)
 *   Band C: 216 - 960 MHz →  46.02 dBuV/m  (200 uV/m)
 *   Band D: > 960 MHz     →  53.98 dBuV/m  (500 uV/m)
 *
 * Distance extrapolation: 20 dB/decade for far-field (E ∝ 1/r)
 *   From 10m to 3m: +20*log10(10/3) ≈ +10.46 dB
 */

double emc_fcc15_radiated_limit(double freq_hz, emc_emission_class_t eclass,
                                 double distance_m)
{
    if (freq_hz < EMC_RADIATED_EMISSION_BAND_LOW_HZ) {
        return -DBL_MAX;
    }

    double limit_at_ref_dbuvpm;
    double ref_distance_m;

    if (eclass == EMC_CLASS_A) {
        ref_distance_m = 10.0;  /* Class A measured at 10m */
        if (freq_hz < 88e6) {
            limit_at_ref_dbuvpm = 39.08;
        } else if (freq_hz < 216e6) {
            limit_at_ref_dbuvpm = 43.52;
        } else if (freq_hz < 960e6) {
            limit_at_ref_dbuvpm = 46.44;
        } else {
            limit_at_ref_dbuvpm = 49.54;
        }
    } else {
        /* Class B default at 3m */
        ref_distance_m = 3.0;
        if (freq_hz < 88e6) {
            limit_at_ref_dbuvpm = 40.00;
        } else if (freq_hz < 216e6) {
            limit_at_ref_dbuvpm = 43.52;
        } else if (freq_hz < 960e6) {
            limit_at_ref_dbuvpm = 46.02;
        } else {
            limit_at_ref_dbuvpm = 53.98;
        }
    }

    /* Scale to actual measurement distance if different */
    if (fabs(distance_m - ref_distance_m) > 1e-9) {
        return emc_distance_extrapolation(limit_at_ref_dbuvpm,
                                           ref_distance_m, distance_m, freq_hz);
    }
    return limit_at_ref_dbuvpm;
}

/* ============================================================================
 * L2: Distance Extrapolation
 * ============================================================================
 *
 * In the far field (r > lambda/(2*pi)):
 *   E ∝ 1/r  →  E(d1)/E(d2) = d2/d1
 *   In dB: E_dB(d2) = E_dB(d1) + 20*log10(d1/d2)
 *
 * In the near field:
 *   E ∝ 1/r^3 (electric dipole) or 1/r^2 (magnetic dipole)
 *   The standard extrapolation formula in near field is:
 *     1/d^n where n transitions from 3 to 1 between near and far field
 *
 * For simplicity, we use the 1/r relation (far-field assumption) as
 * this is what CISPR 16-2-3 specifies for most cases. When near-field
 * effects are significant, a more complex formula is used.
 */

double emc_distance_extrapolation(double limit_at_d1, double d1_m,
                                   double d2_m, double freq_hz)
{
    if (d1_m <= 0.0 || d2_m <= 0.0) return limit_at_d1;

    double d_near_far = emc_near_far_boundary(freq_hz);
    double d_min = (d1_m < d2_m) ? d1_m : d2_m;

    /* If both distances are in the far field, use 1/r */
    if (d_min > d_near_far) {
        return limit_at_d1 + 20.0 * log10(d1_m / d2_m);
    }

    /* If in near field, use weighted extrapolation
     * n_exponent = 3 for purely near field, transitioning to 1 for far field */
    double n_eff;

    if (d_min < 0.1 * d_near_far) {
        n_eff = 3.0;  /* Deep near field: 1/r^3 */
    } else if (d_min < d_near_far) {
        n_eff = 1.0 + 2.0 * (1.0 - d_min / d_near_far);  /* Transition */
    } else {
        n_eff = 1.0;  /* Far field */
    }

    /* E(d2) = E(d1) * (d1/d2)^n_eff
     * dB: E_dB(d2) = E_dB(d1) + 20*n_eff*log10(d1/d2)/2 = 20*log10((d1/d2)^n_eff)
     *   = E_dB(d1) + n_eff * 20*log10(d1/d2) */
    return limit_at_d1 + n_eff * 20.0 * log10(d1_m / d2_m);
}

double emc_compliance_margin(double measured_db, double limit_db)
{
    return limit_db - measured_db;
}

/* ============================================================================
 * L2: Third-Octave Band Frequencies
 * ============================================================================
 *
 * CISPR 16-1-1 defines preferred frequencies based on third-octave
 * spacing in the ISO R10 series.
 *
 * Base formula: f_n = 10^(n/10) * 1000 Hz   (1 kHz reference)
 *
 * The standard also uses a modified formula:
 *   f_n = floor(10^(n/10) * 1000)  (rounded to nearest integer Hz)
 *
 * For EMC, the important bands start from 100 Hz or 150 kHz.
 */

int emc_third_octave_bands(double f_start_hz, double f_end_hz,
                            double *freqs_out, int max_count)
{
    if (f_start_hz >= f_end_hz || max_count <= 0 || !freqs_out) {
        return 0;
    }

    /* ISO R10 series: center frequencies at 10^(n/10) * 1kHz
     * Standard values: 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, ...
     */
    const int iso_r10_mantissa[] = {
        100, 125, 160, 200, 250, 315, 400, 500, 630, 800
    };
    const int num_per_decade = 10;

    int count = 0;
    double freq = 100.0;  /* Start at 100 Hz */

    /* Scale up through decades */
    while (freq <= f_end_hz && count < max_count) {
        if (freq >= f_start_hz) {
            freqs_out[count++] = freq;
        }
        /* Move to next third-octave within this decade or start next decade */
        int decade_start = (int)(floor(log10(freq)));
        int idx = 0;
        double ref = pow(10.0, decade_start);
        /* Find which mantissa we're at */
        for (int i = 0; i < num_per_decade; i++) {
            double val = iso_r10_mantissa[i] * ref / 100.0;
            if (fabs(val - freq) < 0.01 * freq) {
                idx = i;
                break;
            }
        }
        /* Next value */
        if (idx < num_per_decade - 1) {
            freq = iso_r10_mantissa[idx + 1] * ref / 100.0;
        } else {
            /* Start of next decade */
            ref *= 10.0;
            freq = iso_r10_mantissa[0] * ref / 100.0;
        }
    }

    return count;
}

/* ============================================================================
 * L2: Compliance Measurement Evaluation
 * ============================================================================
 *
 * Evaluate a single measurement against the appropriate limit,
 * filling in a compliance result structure.
 */

emc_compliance_result_t emc_evaluate_measurement(
    double frequency_hz, double measured_dbuv,
    emc_detector_type_t detector, emc_emission_class_t eclass,
    int is_conducted, double distance_m)
{
    emc_compliance_result_t result;
    memset(&result, 0, sizeof(result));

    result.frequency_hz = frequency_hz;
    result.measured_dbuv = measured_dbuv;
    result.detector = detector;

    if (is_conducted) {
        result.limit_dbuv = emc_cispr22_ce_limit(frequency_hz, detector, eclass);
    } else {
        result.limit_dbuv = emc_fcc15_radiated_limit(frequency_hz, eclass, distance_m);
    }

    if (result.limit_dbuv <= -DBL_MAX * 0.5) {
        /* Limit undefined for this frequency — treat as N/A */
        result.margin_db = DBL_MAX;
        result.pass = 1;
        snprintf(result.note, sizeof(result.note),
                 "No applicable limit at %.3f MHz",
                 frequency_hz / 1e6);
    } else {
        result.margin_db = result.limit_dbuv - result.measured_dbuv;
        result.pass = (result.margin_db >= 0.0) ? 1 : 0;
        snprintf(result.note, sizeof(result.note),
                 "Margin = %+.1f dB %s",
                 result.margin_db,
                 result.pass ? "(PASS)" : "(FAIL)");
    }

    return result;
}

/* ============================================================================
 * L2: Wave Impedance and Near/Far Field Analysis
 * ============================================================================
 *
 * The ratio of E to H at distance r from a source determines whether
 * the field is dominated by electric or magnetic energy.
 *
 * In the far field: |Z_w| = E/H = Z0 = 377Ω (plane wave)
 *
 * In the near field:
 *   Electric dipole (Hertzian, high-impedance source):
 *     |Z_w| = Z0 * lambda / (2*pi*r)  = Z0 / (beta*r) [>> Z0]
 *
 *   Magnetic dipole (small loop, low-impedance source):
 *     |Z_w| = Z0 * (2*pi*r) / lambda  = Z0 * beta*r    [<< Z0]
 *
 * where beta = 2*pi/lambda is the wave number.
 *
 * Reference: Paul Eq. 2-27, 2-28
 */

double emc_near_far_boundary(double freq_hz)
{
    if (freq_hz <= 0.0) return DBL_MAX;
    /* r = lambda / (2*pi) = c / (2*pi*f) */
    return EMC_C0_MPS / (2.0 * M_PI * freq_hz);
}

double emc_wavelength(double freq_hz)
{
    if (freq_hz <= 0.0) return DBL_MAX;
    return EMC_C0_MPS / freq_hz;
}

double emc_wave_impedance(double r_m, double freq_hz, int is_electric)
{
    if (r_m <= 0.0 || freq_hz <= 0.0) return EMC_Z0_OHMS;

    double lambda = emc_wavelength(freq_hz);
    double beta_r = 2.0 * M_PI * r_m / lambda;

    if (beta_r > 1.0) {
        /* Far field — plane wave impedance */
        return EMC_Z0_OHMS;
    }

    if (is_electric) {
        /* Near field, high impedance (electric dipole dominant) */
        return EMC_Z0_OHMS / beta_r;
    } else {
        /* Near field, low impedance (magnetic loop dominant) */
        return EMC_Z0_OHMS * beta_r;
    }
}

/* ============================================================================
 * L4: Fundamental Laws — Free-Space Path Loss
 * ============================================================================
 *
 * FSPL derives from the Friis transmission equation:
 *
 *   P_r / P_t = G_t * G_r * (lambda / (4*pi*d))^2
 *
 * Taking 10*log10 of the inverse ratio (for G_t = G_r = 1):
 *   FSPL_dB = -10*log10( (lambda/(4*pi*d))^2 )
 *           = 20*log10(4*pi*d / lambda)
 *           = 20*log10(4*pi*d*f / c)
 *
 * In practical units:
 *   FSPL_dB = 32.44 + 20*log10(d_km) + 20*log10(f_MHz)
 *
 * Reference: Friis, H.T. (1946) "A Note on a Simple Transmission Formula"
 */

double emc_free_space_path_loss(double distance_m, double freq_hz)
{
    if (distance_m <= 0.0 || freq_hz <= 0.0) return DBL_MAX;
    double lambda = EMC_C0_MPS / freq_hz;
    return 20.0 * log10(4.0 * M_PI * distance_m / lambda);
}

double emc_coupled_power_friis(double p_tx_dbm, double g_tx_dbi,
                                double g_rx_dbi, double distance_m,
                                double freq_hz)
{
    double fspl = emc_free_space_path_loss(distance_m, freq_hz);
    if (fspl >= DBL_MAX * 0.5) return -DBL_MAX;
    return p_tx_dbm + g_tx_dbi + g_rx_dbi - fspl;
}

/* ============================================================================
 * L4: Fundamental Laws — Shielding Effectiveness
 * ============================================================================
 *
 * Shielding Effectiveness (SE) quantifies how well a shield attenuates
 * electromagnetic fields. SE is the sum of three mechanisms:
 *
 *   SE_dB = R_dB + A_dB + B_dB
 *
 * where:
 *   R = Reflection loss at shield boundaries (impedance mismatch)
 *   A = Absorption loss as the wave propagates through the shield
 *   B = Multiple-reflection correction (re-reflection between boundaries)
 *
 * The formulation follows Schelkunoff''s transmission-line analogy
 * for shielding, as presented in Paul Ch.5 and Ott Ch.6.
 *
 * Absorption Loss:
 *   For a wave propagating through a lossy medium:
 *   A_dB = 20*log10(e^(t/delta))
 *        = 8.686 * t / delta
 *        = 131.4 * t * sqrt(f_MHz * mu_r * sigma_r)   [t in meters]
 *
 * where delta = skin depth = sqrt(1 / (pi*f*mu*sigma))
 *
 * Skin Depth (Cu): delta = 66.6 / sqrt(f_MHz) [um]
 *
 * Reflection Loss:
 *   At an interface between medium 1 (Z1) and medium 2 (Z2),
 *   the reflection coefficient is: Gamma = (Z2 - Z1) / (Z2 + Z1)
 *
 *   R_dB = 20*log10(|(Z0 + Z_s)^2 / (4*Z0*Z_s)|)
 *
 *   where Z0 = 377Ω (free space), Z_s = intrinsic impedance of shield
 *
 *   Z_s = sqrt(j*omega*mu / (sigma + j*omega*epsilon))
 *        ≈ sqrt(j*omega*mu / sigma)  for good conductors
 *        ≈ (1+j) * sqrt(pi*f*mu/sigma)
 *
 *   |Z_s| = sqrt(2*pi*f*mu/sigma) = 3.69e-7 * sqrt(f*mu_r/sigma_r)
 *
 * For plane wave reflection:
 *   R_plane = 168 - 10*log10(mu_r * f_MHz / sigma_r)
 *
 * For electric fields (near field, high-impedance source):
 *   R_E = 322 - 10*log10(mu_r * f_MHz^3 * r^2 / sigma_r)
 *
 * For magnetic fields (near field, low-impedance source):
 *   R_H = 14.6 + 10*log10(mu_r * f_MHz * r^2 * sigma_r)
 *
 * Multiple Reflection Correction B:
 *   B = 20*log10(|1 - Gamma^2 * exp(-2*gamma*t)|)
 *
 * where gamma = (1+j)/delta is the propagation constant.
 *
 * For A > 10 dB: B ≈ 0 (the re-reflected wave is negligible by then)
 *
 * Reference: Paul Ch.5; Ott Ch.6; Schelkunoff (1943)
 */

double emc_skin_depth(double freq_hz, double mu_r, double sigma_r)
{
    /* δ = 1 / sqrt(pi * f * mu0 * mu_r * sigma_cu * sigma_r)
     *
     * sigma_cu = 5.8e7 S/m (conductivity of copper)
     *
     * δ = 1 / sqrt(pi * f * mu0 * mu_r * 5.8e7 * sigma_r)
     *   = 66.04e-3 / sqrt(f_MHz * mu_r * sigma_r)  [meters? No, mm]
     *
     * Let's compute directly:
     */
    if (freq_hz <= 0.0 || mu_r <= 0.0 || sigma_r <= 0.0) return DBL_MAX;

    double sigma_copper = 5.8e7;  /* S/m */
    double sigma = sigma_copper * sigma_r;
    double mu = EMC_MU0_HPM * mu_r;

    return 1.0 / sqrt(M_PI * freq_hz * mu * sigma);
}

double emc_shielding_absorption_loss(double thickness_m, double freq_hz,
                                      double mu_r, double sigma_r)
{
    if (thickness_m <= 0.0 || freq_hz <= 0.0 || sigma_r <= 0.0) return 0.0;

    /* A_dB = 131.4 * t_mm * sqrt(f_MHz * mu_r * sigma_r)
     * Convert thickness_m to mm (multiply by 1000) */
    double f_mhz = freq_hz / 1e6;
    double thickness_mm = thickness_m * 1000.0;
    return 131.4 * thickness_mm * sqrt(f_mhz * mu_r * sigma_r);
}

double emc_shielding_reflection_plane(double freq_hz, double mu_r,
                                       double sigma_r)
{
    if (freq_hz <= 0.0 || sigma_r <= 0.0) return 0.0;

    double f_mhz = freq_hz / 1e6;
    /* R_plane = 168 - 10*log10(mu_r * f_MHz / sigma_r) */
    double arg = mu_r * f_mhz / sigma_r;
    if (arg <= 0.0) return 0.0;
    return 168.0 - 10.0 * log10(arg);
}

double emc_shielding_reflection_electric(double freq_hz, double mu_r,
                                          double sigma_r, double distance_m)
{
    if (freq_hz <= 0.0 || sigma_r <= 0.0 || distance_m <= 0.0) return 0.0;

    double f_mhz = freq_hz / 1e6;
    /* R_E = 322 - 10*log10(mu_r * f_MHz^3 * r_m^2 / sigma_r) */
    double arg = mu_r * pow(f_mhz, 3.0) * pow(distance_m, 2.0) / sigma_r;
    if (arg <= 0.0) return 0.0;
    return 322.0 - 10.0 * log10(arg);
}

double emc_shielding_reflection_magnetic(double freq_hz, double mu_r,
                                          double sigma_r, double distance_m)
{
    if (freq_hz <= 0.0 || sigma_r <= 0.0 || distance_m <= 0.0) return 0.0;

    double f_mhz = freq_hz / 1e6;
    /* R_H = 14.6 + 10*log10(mu_r * f_MHz * r_m^2 * sigma_r) */
    double arg = mu_r * f_mhz * pow(distance_m, 2.0) * sigma_r;
    if (arg <= 0.0) return 0.0;
    return 14.6 + 10.0 * log10(arg);
}

double emc_shielding_effectiveness(double thickness_m, double freq_hz,
                                    double mu_r, double sigma_r,
                                    double distance_m, int field_type)
{
    /* field_type: 0=plane wave, 1=electric near-field, 2=magnetic near-field */

    double R, A, B = 0.0;

    switch (field_type) {
        case 0:
            R = emc_shielding_reflection_plane(freq_hz, mu_r, sigma_r);
            break;
        case 1:
            R = emc_shielding_reflection_electric(freq_hz, mu_r, sigma_r, distance_m);
            break;
        case 2:
            R = emc_shielding_reflection_magnetic(freq_hz, mu_r, sigma_r, distance_m);
            break;
        default:
            R = 0.0;
            break;
    }

    A = emc_shielding_absorption_loss(thickness_m, freq_hz, mu_r, sigma_r);

    /* Multiple-reflection correction
     *
     * B is significant only when A < 10 dB. When A > 10 dB,
     * the re-reflected wave is attenuated by > 90% and B ≈ 0.
     *
     * When A < 10 dB:
     *   B = 20*log10(|1 - Gamma^2 * exp(-2*gamma*t)|)
     *
     * For a good conductor, |Gamma| ≈ 1 (Z_shield << Z0), so:
     *   B ≈ 20*log10(|1 - exp(-2*t/delta)|)
     *     = 20*log10(|1 - exp(-2 * A/8.686)|)
     *     = 20*log10(1 - exp(-0.23 * A))
     *
     * For A > 3 dB, B rapidly approaches 0.
     */
    if (A < 10.0) {
        double exp_term = exp(-0.23 * A);
        double b_linear = 1.0 - exp_term;
        if (b_linear > 1e-15) {
            B = 20.0 * log10(b_linear);
        } else {
            B = -300.0;  /* Effectively zero */
        }
    }
    /* A > 10 dB: B ≈ 0 */

    return R + A + B;
}

/* ============================================================================
 * API version
 * ===========================================================================*/

const char* emc_compliance_version(void)
{
    return "mini-emc-compliance v1.0.0 — Paul/Ott/CISPR/FCC EMC Compliance";
}
