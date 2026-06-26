/*
 * emc_measurement.c - EMC Measurement and Compliance Implementations (L6-L7)
 *
 * Implements EMC measurement and compliance testing functions:
 *   - Spectrum analyzer fundamentals
 *   - Conducted emission limits (FCC/CISPR)
 *   - Radiated emission limits and distance scaling
 *   - CISPR 16 bandwidth and detector requirements
 *   - Pre-compliance correlation
 *   - Immunity test levels (IEC 61000-4-x)
 *
 * Textbook: Paul (2006) Ch.10-11; Ott (2009) Ch.17-18
 *           Williams "EMC for Product Designers" Ch.7-10
 */
#include "emc_measurement.h"
#include <stdlib.h>
#include <math.h>

/* ===================================================================
 * L6: Spectrum Analyzer Functions
 * =================================================================== */

/*
 * Displayed Average Noise Level (DANL) of a spectrum analyzer.
 *
 * Thermal noise power: kTB = -174 dBm/Hz at 290K
 * DANL_dBm = -174 + 10*log10(RBW) + NF + Attenuation
 *
 * Example: RBW=120kHz, NF=25dB, Atten=10dB
 * DANL = -174 + 50.8 + 25 + 10 = -88.2 dBm
 *
 * A signal must be above DANL by the required SNR to be detected.
 *
 * Paul (2006) ?10.2.1
 */
emc_db_t emc_sa_noise_floor(emc_frequency_t rbw_hz,
                              double noise_figure_db,
                              double attenuation_db)
{
    if (rbw_hz <= 0.0) return -174.0;  /* Thermal noise floor per Hz */
    return -174.0 + 10.0 * log10(rbw_hz) + noise_figure_db + attenuation_db;
}

/*
 * Convert SA reading to conducted emission level.
 *
 * The SA measures power in dBm across its 50-ohm input.
 * To convert to dBuV (voltage across 50 ohm):
 *
 * P(dBm) = V^2/(R) ? V = sqrt(P*R)
 * V(dBuV) = 20*log10(V/1e-6)
 *         = 20*log10(sqrt(P_dBm_linear * 50) / 1e-6)
 *         = 20*log10(sqrt(0.001*10^(P_dBm/10)*50) / 1e-6)
 *         = P_dBm + 10*log10(50*1000) - 90
 *         = P_dBm + 47 + 30 - 90
 *         = P_dBm + 107
 *
 * So: V_dBuV = SA_reading_dBm + 107
 *
 * Then add cable loss and LISN correction for the complete chain.
 *
 * Paul (2006) ?10.3.1
 */
emc_db_t emc_sa_to_conducted_emission(emc_db_t sa_reading_dbm,
                                        emc_db_t cable_loss_db,
                                        emc_db_t lisn_correction_db)
{
    /* 0 dBm into 50 Ohm = 107 dBuV */
    return sa_reading_dbm + 107.0 + cable_loss_db + lisn_correction_db;
}

/*
 * Required preamplifier gain.
 *
 * Weak signals near the noise floor need a preamp to bring them
 * above the measurement uncertainty region.
 *
 * G_preamp = Signal_level - Noise_floor - SNR_required
 *
 * Too much gain causes SA overload.
 * Too little gain leaves signal in noise.
 *
 * Typical required SNR for accurate measurement:
 * - Amplitude accuracy ?1 dB: SNR > 20 dB
 * - Amplitude accuracy ?2 dB: SNR > 10 dB
 * - Detection only: SNR > 6 dB
 */
emc_db_t emc_required_preamp_gain(emc_db_t signal_level_dbuv,
                                    emc_db_t sa_noise_floor_dbuv,
                                    emc_db_t snr_required_db)
{
    double gain = signal_level_dbuv - sa_noise_floor_dbuv - snr_required_db;
    return (gain > 0.0) ? gain : 0.0;  /* No preamp needed */
}

/*
 * Minimum sweep time.
 *
 * For a swept (analog) SA:
 * Sweep_time = k * Span / (RBW^2)  where k ~ 1-3 depending on detector
 *
 * For an FFT-based SA:
 * Sweep_time = k * Span / RBW  (much faster for narrow RBW)
 *
 * Narrow RBW measurements can take MINUTES on a swept SA!
 * Example: Span=30MHz, RBW=9kHz (CISPR conducted):
 * Swept: ~3*30e6/81e6 ? 1.1 seconds per sweep
 * FFT: ~3*30e6/9e3 ? 10 seconds (but captures entire span per FFT!)
 * Actually FFT is faster for narrow RBW.
 *
 * Paul (2006) ?10.2.2
 */
double emc_sa_sweep_time(emc_frequency_t span_hz,
                          emc_frequency_t rbw_hz,
                          int is_fft_based)
{
    if (rbw_hz <= 0.0 || span_hz <= 0.0) return 0.0;
    if (is_fft_based) {
        return 2.5 * span_hz / rbw_hz;  /* FFT: faster */
    } else {
        return 2.5 * span_hz / (rbw_hz * rbw_hz);  /* Swept: proportional to 1/RBW^2 */
    }
}

/* ===================================================================
 * L6: Conducted Emission Limits
 * =================================================================== */

/*
 * FCC Part 15 / CISPR 22 conducted emission limits.
 *
 * FCC Part 15 Class B (residential, 150 kHz - 30 MHz):
 *
 * Frequency Band      | QP Limit (dBuV) | AVG Limit (dBuV)
 * ------------------- | ---------------- | ----------------
 * 150 kHz - 500 kHz   | 66 to 56*       | 56 to 46*
 * 500 kHz - 5 MHz     | 56              | 46
 * 5 MHz - 30 MHz      | 60              | 50
 *
 * *Linear interpolation with log frequency:
 *  QP: 66 dBuV at 150 kHz decreasing to 56 dBuV at 500 kHz
 *  AVG: 56 dBuV at 150 kHz decreasing to 46 dBuV at 500 kHz
 *
 * Class A (commercial/industrial): limits are 10 dB higher.
 *
 * CISPR 22 Class B is similar to FCC Class B.
 * CISPR 32 replaces CISPR 22 for multimedia equipment (2017+).
 *
 * Paul (2006) ?11.2.1; FCC Part 15 ?15.107
 */
emc_db_t emc_conducted_emission_limit(emc_limit_standard_t standard,
                                        emc_frequency_t freq_hz,
                                        emc_detector_type_t detector)
{
    int is_class_a, is_fcc;
    double limit_qp, limit_avg;
    double f_khz = freq_hz / 1000.0;

    /* Determine if Class A (commercial) or Class B (residential) */
    is_class_a = (standard == EMC_LIMIT_FCC_PART15_CLASS_A ||
                  standard == EMC_LIMIT_CISPR22_CLASS_A ||
                  standard == EMC_LIMIT_CISPR32_CLASS_A);
    is_fcc = (standard == EMC_LIMIT_FCC_PART15_CLASS_A ||
              standard == EMC_LIMIT_FCC_PART15_CLASS_B);

    if (f_khz < 150.0) return 200.0;  /* No limit defined below 150 kHz (FCC) */

    /* FCC Part 15 limits */
    if (f_khz <= 500.0) {
        /* Linear interpolation with log frequency */
        double log_f_ratio = log10(f_khz / 150.0) / log10(500.0 / 150.0);
        limit_qp = 66.0 - 10.0 * log_f_ratio;
        limit_avg = 56.0 - 10.0 * log_f_ratio;
    } else if (f_khz <= 5000.0) {
        limit_qp = 56.0;
        limit_avg = 46.0;
    } else if (f_khz <= 30000.0) {
        limit_qp = 60.0;
        limit_avg = 50.0;
    } else {
        return 200.0;  /* Above 30 MHz is radiated domain */
    }

    /* Class A: +10 dB for conducted, some standards +10 for QP only */
    if (is_class_a) {
        if (is_fcc) {
            limit_qp += 10.0;  /* FCC Class A: 10 dB relaxation */
            limit_avg += 10.0;
        } else {
            /* CISPR Class A: different limits
             * 150-500k: 79 QP/66 AVG
             * 500k-30M: 73 QP/60 AVG */
            if (f_khz <= 500.0) {
                limit_qp = 79.0;
                limit_avg = 66.0;
            } else {
                limit_qp = 73.0;
                limit_avg = 60.0;
            }
        }
    }

    /* MIL-STD-461 (different limits) */
    if (standard == EMC_LIMIT_MIL_STD_461) {
        /* CE102: 10 kHz - 10 MHz
         * Limit varies from 94 dBuV (10 kHz) to lower values */
        if (f_khz < 10.0) return 200.0;
        limit_qp = 94.0 - 20.0 * log10(f_khz / 10.0);
        if (limit_qp < 60.0) limit_qp = 60.0;
        limit_avg = limit_qp;
        if (f_khz > 10000.0) return 200.0;  /* CE102 upper limit */
    }

    switch (detector) {
    case EMC_DETECTOR_QUASI_PEAK: return limit_qp;
    case EMC_DETECTOR_AVERAGE:   return limit_avg;
    case EMC_DETECTOR_PEAK:      return limit_qp + 10.0;  /* Peak ? QP + 6-13 dB */
    case EMC_DETECTOR_RMS:       return limit_avg + 3.0;
    default: return limit_qp;
    }
}

emc_db_t emc_conducted_margin(emc_limit_standard_t standard,
                                emc_frequency_t freq_hz,
                                emc_db_t measured_dbuv,
                                emc_detector_type_t detector)
{
    double limit = emc_conducted_emission_limit(standard, freq_hz, detector);
    return limit - measured_dbuv;
}

/* ===================================================================
 * L6: Radiated Emission Limits and Measurements
 * =================================================================== */

emc_db_t emc_radiated_field_strength_db(emc_db_t measured_dbuv,
                                          emc_db_t antenna_factor_db,
                                          emc_db_t cable_loss_db,
                                          emc_db_t preamp_gain_db)
{
    return measured_dbuv + antenna_factor_db + cable_loss_db - preamp_gain_db;
}

/*
 * FCC Part 15 / CISPR 22 radiated emission limits.
 *
 * FCC Part 15 Class B (3m distance):
 * 30-88 MHz:       40.0 dBuV/m (100 uV/m) ? QP
 * 88-216 MHz:      43.5 dBuV/m (150 uV/m) ? QP
 * 216-960 MHz:     46.0 dBuV/m (200 uV/m) ? QP
 * 960-1000 MHz:    54.0 dBuV/m (500 uV/m) ? QP
 * Above 1 GHz:     54.0 dBuV/m (Avg) / 74.0 dBuV/m (Peak)
 *
 * Class A: 10 dB higher below 1 GHz, same above 1 GHz.
 *
 * Distance scaling: If measured at d1 but limit is at d2:
 * For far-field: E2/E1 = d1/d2 ? E2_dB = E1_dB + 20*log10(d1/d2)
 * Moving from 3m to 10m: correction = 20*log10(3/10) = -10.46 dB
 * (Limit at 10m is ~10.5 dB lower than at 3m)
 *
 * Paul (2006) ?11.2.2; FCC Part 15 ?15.109
 */
emc_db_t emc_radiated_emission_limit(emc_limit_standard_t standard,
                                       emc_frequency_t freq_hz,
                                       double distance_m,
                                       emc_detector_type_t detector)
{
    int is_class_a, is_fcc;
    double limit_qp, limit_avg, limit_peak;
    double f_mhz = freq_hz / 1e6;
    double dist_correction;

    is_class_a = (standard == EMC_LIMIT_FCC_PART15_CLASS_A ||
                  standard == EMC_LIMIT_CISPR22_CLASS_A ||
                  standard == EMC_LIMIT_CISPR32_CLASS_A);
    is_fcc = (standard == EMC_LIMIT_FCC_PART15_CLASS_A ||
              standard == EMC_LIMIT_FCC_PART15_CLASS_B);

    /* Base limits at 3m (FCC) */
    if (f_mhz < 30.0) return 200.0;  /* Below 30 MHz: conducted limits */

    if (f_mhz <= 88.0) {
        limit_qp = 40.0;
    } else if (f_mhz <= 216.0) {
        limit_qp = 43.5;
    } else if (f_mhz <= 960.0) {
        limit_qp = 46.0;
    } else {
        /* Above 1 GHz: CISPR/FCC use average and peak */
        limit_qp = 100.0;  /* QP not used above 1 GHz */
    }

    /* Above 1 GHz */
    if (f_mhz > 1000.0) {
        limit_avg = 54.0;
        limit_peak = 74.0;
    } else {
        limit_avg = limit_qp - 10.0;  /* Below 1 GHz: AVG not required */
        limit_peak = limit_qp + 10.0;
    }

    /* Class A: +10 dB below 1 GHz */
    if (is_class_a && f_mhz <= 1000.0) {
        limit_qp += 10.0;
        limit_avg += 10.0;
        limit_peak += 10.0;
    }

    /* CISPR 22/32 Class B at 10m has different breakpoints */
    if (!is_fcc && distance_m > 5.0) {
        /* CISPR base limits at 10m are different */
        if (f_mhz <= 230.0) {
            limit_qp = 30.0;
        } else if (f_mhz <= 1000.0) {
            limit_qp = 37.0;
        }
    }

    /* MIL-STD-461 RE102 */
    if (standard == EMC_LIMIT_MIL_STD_461) {
        /* Varies by platform (surface ship, submarine, aircraft, ground) */
        /* Simplified: typical limit 24-69 dBuV/m depending on frequency */
        limit_qp = 24.0 + 20.0 * log10(f_mhz);
        if (limit_qp > 69.0) limit_qp = 69.0;
        limit_avg = limit_qp;
        limit_peak = limit_qp + 6.0;
    }

    /* Automotive CISPR 25 Class 5 */
    if (standard == EMC_LIMIT_CISPR25_CLASS_5) {
        /* Simplified: 0.15-2.5 GHz, various bandwidths */
        if (f_mhz < 150.0) {
            limit_avg = 30.0 - 20.0 * log10(f_mhz/150.0);
            if (limit_avg < 6.0) limit_avg = 6.0;
        } else {
            limit_avg = 30.0;
        }
        limit_peak = limit_avg + 20.0;
        limit_qp = limit_avg + 10.0;
    }

    /* Distance correction: limits are at 3m (FCC) or 10m (CISPR) */
    dist_correction = 0.0;
    if (distance_m > 0.0 && f_mhz <= 1000.0) {
        double ref_distance = is_fcc ? 3.0 : 10.0;
        dist_correction = 20.0 * log10(ref_distance / distance_m);
    }

    limit_qp += dist_correction;
    limit_avg += dist_correction;
    limit_peak += dist_correction;

    switch (detector) {
    case EMC_DETECTOR_QUASI_PEAK:
        return (f_mhz > 1000.0) ? limit_peak : limit_qp;
    case EMC_DETECTOR_AVERAGE:
        return limit_avg;
    case EMC_DETECTOR_PEAK:
        return limit_peak;
    case EMC_DETECTOR_RMS:
        return limit_avg + 2.0;
    default:
        return limit_qp;
    }
}

emc_db_t emc_radiated_margin(emc_limit_standard_t standard,
                               emc_frequency_t freq_hz,
                               emc_db_t measured_dbuv_m,
                               double distance_m,
                               emc_detector_type_t detector)
{
    double limit = emc_radiated_emission_limit(standard, freq_hz,
                                                distance_m, detector);
    return limit - measured_dbuv_m;
}

/*
 * Radiated emission distance scaling.
 *
 * For far-field measurements, E ? 1/d:
 * E2_dB = E1_dB + 20*log10(d1/d2)
 *
 * For near-field, the relationship is more complex and this function
 * uses a conservative approximation (assumes worst-case 1/r^2 or 1/r^3 decay).
 *
 * This is for estimation only ? compliance testing must be performed
 * at the specified distance.
 */
emc_db_t emc_radiated_distance_scale(emc_db_t measured_dbuv_m,
                                       double d1_m, double d2_m,
                                       emc_frequency_t freq_hz)
{
    double r_rn;
    if (d1_m <= 0.0 || d2_m <= 0.0) return measured_dbuv_m;

    /* Check if d1 is in near field */
    r_rn = emc_reactive_near_field_boundary(freq_hz);

    if (d1_m < r_rn) {
        /* Near field: use conservative 1/r^3 scaling (magnetic dipole) */
        return measured_dbuv_m + 60.0 * log10(d1_m / d2_m);
    } else {
        /* Far field: standard 1/r scaling */
        return measured_dbuv_m + 20.0 * log10(d1_m / d2_m);
    }
}

/* ===================================================================
 * L6: CISPR 16 Measurement Parameters
 * =================================================================== */

/*
 * CISPR 16-1-1 resolution bandwidth requirements.
 *
 * Band A: 9 kHz - 150 kHz  ? RBW = 200 Hz (conducted)
 * Band B: 150 kHz - 30 MHz ? RBW = 9 kHz (conducted)
 * Band C: 30 MHz - 300 MHz ? RBW = 120 kHz (radiated)
 * Band D: 300 MHz - 1 GHz ? RBW = 120 kHz (radiated, also 1 MHz for some)
 * Band E: 1 GHz - 18 GHz  ? RBW = 1 MHz (radiated)
 */
emc_frequency_t emc_cispr_rbw(emc_frequency_t freq_hz)
{
    double f_mhz = freq_hz / 1e6;
    double f_khz = freq_hz / 1e3;

    if (f_khz < 150.0) return 200.0;      /* Band A */
    if (f_mhz < 30.0)  return 9000.0;     /* Band B */
    if (f_mhz < 1000.0) return 120000.0;  /* Band C/D */
    return 1000000.0;                      /* Band E */
}

/*
 * Required detector per CISPR 16.
 *
 * Below 30 MHz (conducted): QP is primary, AVG is secondary
 * 30-1000 MHz (radiated): QP is primary
 * Above 1 GHz (radiated): PEAK and AVG, no QP
 */
emc_detector_type_t emc_cispr_detector(emc_frequency_t freq_hz,
                                         emc_emission_mode_t emission_mode)
{
    if (emission_mode == EMC_EMISSION_CONDUCTED && freq_hz <= 30e6) {
        return EMC_DETECTOR_QUASI_PEAK;
    }
    if (freq_hz <= 1e9) {
        return EMC_DETECTOR_QUASI_PEAK;
    }
    return EMC_DETECTOR_PEAK;  /* Above 1 GHz: peak + average */
}

/* ===================================================================
 * L7: Pre-Compliance Testing
 * =================================================================== */

/*
 * Approximate far-field emission from near-field probe measurement.
 *
 * For electric field probe in reactive near field of an electric source:
 * E_far / E_near ? (k*r_near)^2 * (r_near / r_far)
 *
 * For magnetic field probe in reactive near field of a magnetic source:
 * H_far / H_near ? (k*r_near)^3 * (r_near / r_far)
 *
 * where k = 2*pi/lambda.
 *
 * These are rough estimates (?10-20 dB uncertainty!)
 * They should only be used for pre-compliance trending.
 */
emc_db_t emc_near_field_to_far_field_estimate(emc_db_t e_near_dbuv_m,
                                                double r_near_m,
                                                double r_far_m,
                                                emc_frequency_t freq_hz)
{
    double lambda, k, kr_near, ratio_linear;

    if (r_near_m <= 0.0 || r_far_m <= 0.0 || freq_hz <= 0.0)
        return e_near_dbuv_m;

    lambda = EMC_SPEED_OF_LIGHT / freq_hz;
    k = 2.0 * M_PI / lambda;
    kr_near = k * r_near_m;

    /* For reactive near field (kr < 1): field decays as 1/r^3
     * For radiating near field (1 < kr < far): field decays as 1/r^2
     * For far field (kr >> 1): field decays as 1/r */
    if (kr_near < 0.5) {
        /* Deep reactive near field: conservative 1/r^3 decay */
        ratio_linear = (r_near_m / r_far_m) * (r_near_m / r_far_m) * (r_near_m / r_far_m);
    } else if (kr_near < 2.0) {
        /* Transition region: use 1/r^2 decay */
        ratio_linear = (r_near_m / r_far_m) * (r_near_m / r_far_m);
    } else {
        /* Far field: 1/r decay */
        ratio_linear = r_near_m / r_far_m;
    }

    if (ratio_linear <= 0.0) return e_near_dbuv_m;
    return e_near_dbuv_m + 20.0 * log10(ratio_linear);
}

/*
 * Pre-compliance worst-case estimate.
 *
 * Pre-compliance measurements have larger uncertainty than full compliance:
 * - LISN tolerance: ?2 dB
 * - Cable position: ?2-3 dB
 * - Ambient noise: +0-5 dB
 * - Receiver accuracy: ?1 dB
 * - Mains voltage variation: ?1 dB
 *
 * Total RSS uncertainty: ~6 dB typical
 *
 * To pass with 6 dB margin in pre-compliance ? high confidence of
 * passing full compliance.
 */
emc_db_t emc_precompliance_worst_case(emc_db_t measured_dbuv,
                                        emc_db_t uncertainty_db)
{
    return measured_dbuv + uncertainty_db;
}

/* ===================================================================
 * L7: Immunity Test Levels (IEC 61000-4-x)
 * =================================================================== */

/*
 * ESD test voltages per IEC 61000-4-2.
 *
 * Level | Contact discharge | Air discharge
 * ------|-------------------|---------------
 *   1   | ?2 kV            | ?2 kV
 *   2   | ?4 kV            | ?4 kV
 *   3   | ?6 kV            | ?8 kV
 *   4   | ?8 kV            | ?15 kV
 *   X   | Special          | Special
 */
double emc_esd_test_voltage(int test_level, int is_contact)
{
    if (is_contact) {
        switch (test_level) {
        case 1: return 2.0;
        case 2: return 4.0;
        case 3: return 6.0;
        case 4: return 8.0;
        default: return (double)test_level;  /* Special level */
        }
    } else {
        switch (test_level) {
        case 1: return 2.0;
        case 2: return 4.0;
        case 3: return 8.0;
        case 4: return 15.0;
        default: return (double)test_level;
        }
    }
}

/*
 * Radiated immunity field strengths per IEC 61000-4-3.
 *
 * Level 1: 1 V/m (residential, low EM ambient)
 * Level 2: 3 V/m (commercial, moderate EM ambient)
 * Level 3: 10 V/m (industrial, high EM ambient)
 * Level 4: 30 V/m (automotive, critical equipment)
 *
 * Frequency range: 80 MHz - 6 GHz (varies by product standard)
 * Modulation: 1 kHz AM 80% (simulates analog radio)
 */
emc_field_e_t emc_radiated_immunity_level(int test_level)
{
    switch (test_level) {
    case 1: return 1.0;
    case 2: return 3.0;
    case 3: return 10.0;
    case 4: return 30.0;
    default: return 10.0;  /* Level 3 default */
    }
}

/*
 * EFT/Burst test voltages per IEC 61000-4-4.
 *
 * EFT (Electrical Fast Transient) simulates switching transients
 * from inductive loads, relay contact bounce, etc.
 *
 * Level | Power line | Signal/control line
 * ------|------------|--------------------
 *   1   | ?0.5 kV    | ?0.25 kV
 *   2   | ?1.0 kV    | ?0.5 kV
 *   3   | ?2.0 kV    | ?1.0 kV
 *   4   | ?4.0 kV    | ?2.0 kV
 *
 * Burst: 5 kHz or 100 kHz repetition rate
 * Duration: 15 ms every 300 ms
 */
double emc_eft_test_voltage(int test_level, int is_power_line)
{
    double v;
    switch (test_level) {
    case 1: v = 0.5; break;
    case 2: v = 1.0; break;
    case 3: v = 2.0; break;
    case 4: v = 4.0; break;
    default: v = (double)test_level; break;
    }
    return is_power_line ? v : v / 2.0;
}