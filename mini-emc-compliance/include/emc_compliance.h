/**
 * @file emc_compliance.h
 * @brief EMC Compliance Core Definitions and Framework
 *
 * References:
 *   - Paul, C.R. "Introduction to Electromagnetic Compatibility" (2nd Ed, 2006)
 *   - Ott, H.W. "Electromagnetic Compatibility Engineering" (2009)
 *   - CISPR 16 / CISPR 22 / CISPR 25 / CISPR 32
 *   - IEC 61000-4-x (Immunity standards)
 *   - FCC Part 15 / EN 55022 / EN 55032
 *
 * Knowledge Levels:
 *   L1: EMC, EMI, EMS definitions; compliance limits; unit conventions
 *   L2: Emission vs immunity; conducted vs radiated; differential vs common mode
 *   L4: Regulatory limit equations (FCC, CISPR)
 */

#ifndef EMC_COMPLIANCE_H
#define EMC_COMPLIANCE_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <complex.h>

/* ============================================================================
 * L1: Core Definitions — EMC/EMI/EMS
 * ============================================================================
 *
 * EMC (Electromagnetic Compatibility): The ability of equipment to function
 * satisfactorily in its electromagnetic environment without introducing
 * intolerable electromagnetic disturbances to other equipment.
 *
 * EMI (Electromagnetic Interference): Degradation of equipment performance
 * caused by an electromagnetic disturbance.
 *
 * EMS (Electromagnetic Susceptibility): The inability of equipment to
 * perform without degradation in the presence of an electromagnetic
 * disturbance.
 */

/* ---------------------------------------------------------------------------
 * Frequency band definitions per CISPR/IEC
 * -------------------------------------------------------------------------*/
#define EMC_BAND_VLF_LOW_HZ     9e3
#define EMC_BAND_VLF_HIGH_HZ    150e3
#define EMC_BAND_LF_HIGH_HZ     300e3
#define EMC_BAND_MF_HIGH_HZ     3e6
#define EMC_BAND_HF_HIGH_HZ     30e6
#define EMC_BAND_VHF_HIGH_HZ    300e6
#define EMC_BAND_UHF_HIGH_HZ    3e9
#define EMC_BAND_SHF_HIGH_HZ    30e9
#define EMC_BAND_EHF_HIGH_HZ    300e9

#define EMC_CONDUCTED_EMISSION_BAND_LOW_HZ   150e3
#define EMC_CONDUCTED_EMISSION_BAND_HIGH_HZ  30e6
#define EMC_RADIATED_EMISSION_BAND_LOW_HZ    30e6
#define EMC_RADIATED_EMISSION_BAND_HIGH_HZ   1e9

#define EMC_Z0_OHMS 376.730313668
#define EMC_C0_MPS 299792458.0
#define EMC_EPSILON0_FPM 8.8541878128e-12
#define EMC_MU0_HPM 1.25663706212e-6

/**
 * @brief EMC limit type enumeration
 */
typedef enum {
    EMC_DETECTOR_PEAK       = 0,
    EMC_DETECTOR_QUASI_PEAK = 1,
    EMC_DETECTOR_AVERAGE    = 2,
    EMC_DETECTOR_RMS        = 3,
    EMC_DETECTOR_RMS_AVG    = 4
} emc_detector_type_t;

/**
 * @brief Emission class per CISPR 22/32
 */
typedef enum {
    EMC_CLASS_A = 0,
    EMC_CLASS_B = 1,
    EMC_CLASS_C = 2,
    EMC_CLASS_D = 3
} emc_emission_class_t;

/**
 * @brief Compliance measurement result
 */
typedef struct {
    double  frequency_hz;
    double  measured_dbuv;
    double  limit_dbuv;
    double  margin_db;
    int     pass;
    emc_detector_type_t detector;
    char    note[128];
} emc_compliance_result_t;

/**
 * @brief Conducted emission limit entry
 */
typedef struct {
    double  freq_start_hz;
    double  freq_end_hz;
    double  limit_low_dbuv;
    double  limit_high_dbuv;
    emc_detector_type_t detector;
    emc_emission_class_t eclass;
    int     is_conducted;
} emc_limit_segment_t;

/**
 * @brief Complete EMC compliance profile for a device
 */
typedef struct {
    char        device_name[64];
    char        standard[64];
    emc_emission_class_t eclass;
    emc_limit_segment_t *ce_limits;
    int                  ce_limit_count;
    emc_limit_segment_t *re_limits;
    int                  re_limit_count;
    emc_compliance_result_t *ce_results;
    int                      ce_result_count;
    emc_compliance_result_t *re_results;
    int                      re_result_count;
    int ce_pass;
    int re_pass;
    int overall_pass;
} emc_device_profile_t;

/* L2: Decibel conversions and unit transforms */
double emc_v_to_dbuv(double v_linear);
double emc_dbuv_to_v(double dbuv);
double emc_w_to_dbm(double p_watts);
double emc_dbm_to_w(double dbm);
double emc_dbuv_to_dbm(double dbuv, double z_ohms);
double emc_dbm_to_dbuv(double dbm, double z_ohms);
double emc_antenna_factor(double freq_hz, double gain_dbi);
double emc_field_to_voltage(double e_dbuv_per_m, double af_db);
double emc_voltage_to_field(double v_dbuv, double af_db);

/* L2: Compliance limit evaluation */
double emc_cispr22_ce_limit(double freq_hz, emc_detector_type_t detector,
                             emc_emission_class_t eclass);
double emc_fcc15_radiated_limit(double freq_hz, emc_emission_class_t eclass,
                                 double distance_m);
double emc_distance_extrapolation(double limit_at_d1, double d1_m,
                                   double d2_m, double freq_hz);
double emc_compliance_margin(double measured_db, double limit_db);
int emc_third_octave_bands(double f_start_hz, double f_end_hz,
                            double *freqs_out, int max_count);
emc_compliance_result_t emc_evaluate_measurement(
    double frequency_hz, double measured_dbuv,
    emc_detector_type_t detector, emc_emission_class_t eclass,
    int is_conducted, double distance_m);

/* L2: Emission type analysis */
double emc_wave_impedance(double r_m, double freq_hz, int is_electric);
double emc_near_far_boundary(double freq_hz);
double emc_wavelength(double freq_hz);

/* L4: Fundamental Laws — Friis for EMI */
double emc_free_space_path_loss(double distance_m, double freq_hz);
double emc_coupled_power_friis(double p_tx_dbm, double g_tx_dbi,
                                double g_rx_dbi, double distance_m,
                                double freq_hz);

/* L4: Fundamental Laws — Shielding Effectiveness */
double emc_shielding_absorption_loss(double thickness_m, double freq_hz,
                                      double mu_r, double sigma_r);
double emc_shielding_reflection_plane(double freq_hz, double mu_r,
                                       double sigma_r);
double emc_shielding_reflection_electric(double freq_hz, double mu_r,
                                          double sigma_r, double distance_m);
double emc_shielding_reflection_magnetic(double freq_hz, double mu_r,
                                          double sigma_r, double distance_m);
double emc_shielding_effectiveness(double thickness_m, double freq_hz,
                                    double mu_r, double sigma_r,
                                    double distance_m, int field_type);
double emc_skin_depth(double freq_hz, double mu_r, double sigma_r);

const char* emc_compliance_version(void);

#endif /* EMC_COMPLIANCE_H */
