/*
 * emc_measurement.h - EMC Measurement Methods and Compliance (L6-L7)
 *
 * EMC test and measurement techniques:
 *   - Spectrum analyzer fundamentals
 *   - Line Impedance Stabilization Network (LISN)
 *   - Conducted emission measurement setup and limits
 *   - Radiated emission measurement (OATS, anechoic chamber)
 *   - FCC Part 15 and CISPR 22/32 emission limits
 *   - Antenna factor and field strength calculation
 *   - Pre-compliance measurement methods
 *   - Near-field probing techniques
 *   - Immunity/susceptibility testing (IEC 61000-4-x)
 *
 * Course: TU Munich / Georgia Tech ECE 6350
 * Textbook: Paul (2006) Ch.10-11; Ott (2009) Ch.17-18;
 *           Williams "EMC for Product Designers" Ch.7-10
 */
#ifndef EMC_MEASUREMENT_H
#define EMC_MEASUREMENT_H

#include "emc_basics.h"

/* ===================================================================
 * L1: Measurement Equipment Parameters
 * =================================================================== */

typedef enum {
    EMC_DETECTOR_PEAK      = 0,
    EMC_DETECTOR_QUASI_PEAK = 1,
    EMC_DETECTOR_AVERAGE   = 2,
    EMC_DETECTOR_RMS       = 3
} emc_detector_type_t;

typedef enum {
    EMC_LIMIT_FCC_PART15_CLASS_A = 0,
    EMC_LIMIT_FCC_PART15_CLASS_B = 1,
    EMC_LIMIT_CISPR22_CLASS_A    = 2,
    EMC_LIMIT_CISPR22_CLASS_B    = 3,
    EMC_LIMIT_CISPR32_CLASS_A    = 4,
    EMC_LIMIT_CISPR32_CLASS_B    = 5,
    EMC_LIMIT_MIL_STD_461        = 6,
    EMC_LIMIT_CISPR25_CLASS_5   = 7  /* Automotive */
} emc_limit_standard_t;

typedef struct {
    emc_frequency_t  start_freq;
    emc_frequency_t  stop_freq;
    emc_frequency_t  rbw;    /* Resolution bandwidth */
    emc_frequency_t  vbw;    /* Video bandwidth (typ RBW/10 for CW, RBW for noise) */
    double           sweep_time;  /* seconds */
    emc_detector_type_t detector;
    double           reference_level_dbm;  /* Top of display */
    double           input_attenuation_db; /* Input attenuator setting */
    double           preamp_gain_db;       /* Internal preamp gain */
} emc_spectrum_analyzer_config_t;

/** Conducted emission test setup using LISN */
typedef struct {
    emc_impedance_t  lisn_impedance;       /* 50 Ohm (standard) */
    double           lisn_inductance;      /* 50 uH (standard) */
    double           lisn_capacitance;     /* 0.1 uF (standard CISPR 16) */
    double           insertion_loss_db;    /* LISN insertion loss correction */
    emc_voltage_t    mains_voltage;        /* V */
    emc_frequency_t  mains_frequency;       /* 50 or 60 Hz */
} emc_lisn_config_t;

/** Radiated emission test setup */
typedef struct {
    double           measurement_distance; /* 3m or 10m standard */
    double           antenna_height_min;   /* 1m (CISPR) */
    double           antenna_height_max;   /* 4m (CISPR) */
    emc_frequency_t  frequency_range_start;
    emc_frequency_t  frequency_range_stop;
    double           ground_plane_size;     /* m^2 */
    int              use_anechoic_chamber;  /* 0 = OATS, 1 = chamber */
} emc_radiated_test_setup_t;

/* ===================================================================
 * L6: Spectrum Analyzer Measurement Functions
 * =================================================================== */

/**
 * Compute the displayed noise floor of a spectrum analyzer.
 * Noise_floor_dBm = -174 + 10*log10(RBW) + NF + attenuation
 *
 * where -174 dBm/Hz is thermal noise at 290K
 *
 * @param rbw_hz          resolution bandwidth (Hz)
 * @param noise_figure_db spectrum analyzer noise figure (dB), typ 20-30
 * @param attenuation_db  input attenuation (dB)
 * @return  displayed average noise level (dBm)
 */
emc_db_t emc_sa_noise_floor(emc_frequency_t rbw_hz,
                              double noise_figure_db,
                              double attenuation_db);

/**
 * Convert spectrum analyzer reading to conducted emission level.
 * V_emission (dBuV) = SA_reading (dBm) + 107 + cable_loss + LISN_correction
 *
 * The conversion: 0 dBm into 50 Ohm = 107 dBuV
 *
 * @param sa_reading_dbm    spectrum analyzer reading (dBm)
 * @param cable_loss_db     cable and connector loss at measurement freq (dB)
 * @param lisn_correction_db LISN voltage division factor correction (dB)
 * @return  conducted emission level (dBuV)
 */
emc_db_t emc_sa_to_conducted_emission(emc_db_t sa_reading_dbm,
                                        emc_db_t cable_loss_db,
                                        emc_db_t lisn_correction_db);

/**
 * Compute required preamplifier gain for measuring weak signals.
 * G_preamp_dB = signal_level_dBuV - SA_noise_floor_dBuV - SNR_required_dB
 *
 * @param signal_level_dbuv   expected signal level (dBuV)
 * @param sa_noise_floor_dbuv SA noise floor (dBuV), from emc_sa_noise_floor + 107
 * @param snr_required_db     required SNR for accurate measurement (dB), typ 10-20
 * @return  required preamp gain (dB), 0 if not needed
 */
emc_db_t emc_required_preamp_gain(emc_db_t signal_level_dbuv,
                                    emc_db_t sa_noise_floor_dbuv,
                                    emc_db_t snr_required_db);

/**
 * Compute sweep time for a given span and RBW.
 * Sweep_time ? k * span / (RBW^2) for analog SA
 * Sweep_time ? k * span / (RBW) for FFT-based SA
 *
 * @param span_hz          frequency span (Hz)
 * @param rbw_hz           resolution bandwidth (Hz)
 * @param is_fft_based     1 for FFT-based (modern SA), 0 for swept
 * @return  minimum sweep time (s)
 */
double emc_sa_sweep_time(emc_frequency_t span_hz,
                          emc_frequency_t rbw_hz,
                          int is_fft_based);

/* ===================================================================
 * L6: Conducted Emission Measurement and Limits
 * =================================================================== */

/**
 * Get FCC Part 15 / CISPR 22 conducted emission limit at a given frequency.
 *
 * FCC Part 15 Class B (residential):
 *   150 kHz - 500 kHz: 66 dBuV (QP) / 56 dBuV (Avg)
 *   500 kHz - 5 MHz:   56 dBuV (QP) / 46 dBuV (Avg)
 *   5 MHz - 30 MHz:    60 dBuV (QP) / 50 dBuV (Avg)
 *
 * CISPR 22 Class B (similar, slightly different breakpoints):
 *   150 kHz - 500 kHz: 66-56 dBuV (QP, decreasing with log f)
 *   500 kHz - 5 MHz:   56 dBuV (QP)
 *   5 MHz - 30 MHz:    60 dBuV (QP)
 *
 * @param standard   applicable standard
 * @param freq_hz    frequency (Hz)
 * @param detector   detector type (QP or AVG)
 * @return  limit (dBuV)
 */
emc_db_t emc_conducted_emission_limit(emc_limit_standard_t standard,
                                        emc_frequency_t freq_hz,
                                        emc_detector_type_t detector);

/**
 * Compute margin to conducted emission limit.
 * Margin_dB = Limit_dBuV - Measured_dBuV
 * Negative margin = FAIL
 *
 * @param standard     applicable standard
 * @param freq_hz      frequency (Hz)
 * @param measured_dbuv measured emission level (dBuV)
 * @param detector     detector type
 * @return  margin (dB), positive = pass, negative = fail
 */
emc_db_t emc_conducted_margin(emc_limit_standard_t standard,
                                emc_frequency_t freq_hz,
                                emc_db_t measured_dbuv,
                                emc_detector_type_t detector);

/* ===================================================================
 * L6: Radiated Emission Measurement and Limits
 * =================================================================== */

/**
 * Compute the field strength from a radiated emission measurement.
 * E_dBuV_per_m = V_measured_dBuV + AF_dB_per_m + cable_loss_dB
 *
 * where AF = antenna factor.
 *
 * @param measured_dbuv      voltage at receiver (dBuV)
 * @param antenna_factor_db   antenna factor at frequency (dB(1/m))
 * @param cable_loss_db       cable loss at frequency (dB)
 * @param preamp_gain_db      preamplifier gain (dB), subtract this
 * @return  field strength (dBuV/m)
 */
emc_db_t emc_radiated_field_strength_db(emc_db_t measured_dbuv,
                                          emc_db_t antenna_factor_db,
                                          emc_db_t cable_loss_db,
                                          emc_db_t preamp_gain_db);

/**
 * Get FCC Part 15 / CISPR 22 radiated emission limit at a given frequency
 * for a specified measurement distance.
 *
 * FCC Part 15 Class B (3m distance):
 *   30 MHz - 88 MHz:   40 dBuV/m (100 uV/m)
 *   88 MHz - 216 MHz:  43.5 dBuV/m (150 uV/m)
 *   216 MHz - 960 MHz: 46 dBuV/m (200 uV/m)
 *   960 MHz - 1 GHz:   54 dBuV/m (500 uV/m)
 *   > 1 GHz:           54 dBuV/m (Avg) / 74 dBuV/m (Peak)
 *
 * Distance scaling: E_2 = E_1 + 20*log10(d1/d2) (for far field)
 *
 * @param standard      applicable standard
 * @param freq_hz       frequency (Hz)
 * @param distance_m    measurement distance (m), typically 3 or 10
 * @param detector      detector type
 * @return  limit (dBuV/m)
 */
emc_db_t emc_radiated_emission_limit(emc_limit_standard_t standard,
                                       emc_frequency_t freq_hz,
                                       double distance_m,
                                       emc_detector_type_t detector);

/**
 * Compute margin to radiated emission limit.
 * Margin_dB = Limit_dBuV_per_m - Measured_dBuV_per_m
 * Negative margin = FAIL
 *
 * @param standard         applicable standard
 * @param freq_hz          frequency (Hz)
 * @param measured_dbuv_m  measured field strength (dBuV/m)
 * @param distance_m       measurement distance (m)
 * @param detector         detector type
 * @return  margin (dB)
 */
emc_db_t emc_radiated_margin(emc_limit_standard_t standard,
                               emc_frequency_t freq_hz,
                               emc_db_t measured_dbuv_m,
                               double distance_m,
                               emc_detector_type_t detector);

/**
 * Scale a radiated emission measurement from one distance to another.
 * For far field: limit_d2 = limit_d1 + 20*log10(d1/d2)
 * For near field, scaling is more complex and conservative.
 *
 * @param measured_dbuv_m   measured level at distance d1 (dBuV/m)
 * @param d1_m              measurement distance (m)
 * @param d2_m              target distance (m)
 * @param freq_hz           frequency (Hz), for near/far field determination
 * @return  estimated level at distance d2 (dBuV/m)
 */
emc_db_t emc_radiated_distance_scale(emc_db_t measured_dbuv_m,
                                       double d1_m, double d2_m,
                                       emc_frequency_t freq_hz);

/* ===================================================================
 * L6: CISPR 16 Resolution Bandwidth Requirements
 * =================================================================== */

/**
 * Get the required CISPR 16 resolution bandwidth for a frequency band.
 * CISPR Band A (9-150 kHz):   RBW = 200 Hz
 * CISPR Band B (150k-30MHz):  RBW = 9 kHz
 * CISPR Band C (30-300 MHz):  RBW = 120 kHz
 * CISPR Band D (300M-1GHz):   RBW = 120 kHz
 * CISPR Band E (1-18 GHz):    RBW = 1 MHz
 *
 * @param freq_hz   center frequency (Hz)
 * @return  required RBW (Hz)
 */
emc_frequency_t emc_cispr_rbw(emc_frequency_t freq_hz);

/**
 * Get the required CISPR 16 detector type for a frequency band.
 * Below 30 MHz conducted: QP and AVG
 * 30 MHz - 1 GHz radiated: QP
 * Above 1 GHz radiated: PEAK and AVG
 *
 * @param freq_hz   frequency (Hz)
 * @param emission_mode  conducted or radiated
 * @return  primary detector type required
 */
emc_detector_type_t emc_cispr_detector(emc_frequency_t freq_hz,
                                         emc_emission_mode_t emission_mode);

/* ===================================================================
 * L7: Pre-Compliance Testing Methods
 * =================================================================== */

/**
 * Near-field probe: estimate far-field emission from near-field measurement.
 *
 * For an electric field probe (monopole):
 * E_far(V/m) ? E_near(V/m) * (r_near / r_far) * (lambda / (2*pi*r_near))^2
 * (for r_near < lambda/(2*pi), i.e., reactive near field)
 *
 * This is an approximation - full compliance testing requires far-field measurement.
 *
 * @param e_near_dbuv_m   measured near-field strength (dBuV/m)
 * @param r_near_m        probe distance (m)
 * @param r_far_m         target far-field distance (m), typ 3 or 10
 * @param freq_hz         frequency (Hz)
 * @return  estimated far-field strength (dBuV/m)
 */
emc_db_t emc_near_field_to_far_field_estimate(emc_db_t e_near_dbuv_m,
                                                double r_near_m,
                                                double r_far_m,
                                                emc_frequency_t freq_hz);

/**
 * Pre-compliance conducted emission correlator.
 * Compare simple LISN measurement with full compliance expectation.
 *
 * Pre-compliance typically adds 6-10 dB margin for uncertainties:
 *   - LISN impedance tolerance (?20%)
 *   - Cable positioning variation
 *   - Ambient noise floor
 *
 * @param measured_dbuv   measured emission (dBuV)
 * @param uncertainty_db  estimated measurement uncertainty (dB), typ 6
 * @return  worst-case estimate for full compliance test (dBuV)
 */
emc_db_t emc_precompliance_worst_case(emc_db_t measured_dbuv,
                                        emc_db_t uncertainty_db);

/* ===================================================================
 * L7: Immunity / Susceptibility Testing Overview
 * =================================================================== */

typedef enum {
    EMC_IMMUNITY_TEST_ESD        = 0,  /* IEC 61000-4-2 */
    EMC_IMMUNITY_TEST_RADIATED   = 1,  /* IEC 61000-4-3 */
    EMC_IMMUNITY_TEST_EFT_BURST  = 2,  /* IEC 61000-4-4 */
    EMC_IMMUNITY_TEST_SURGE      = 3,  /* IEC 61000-4-5 */
    EMC_IMMUNITY_TEST_CONDUCTED  = 4,  /* IEC 61000-4-6 */
    EMC_IMMUNITY_TEST_MAGNETIC   = 5,  /* IEC 61000-4-8 */
    EMC_IMMUNITY_TEST_VOLTAGE_DIP = 6 /* IEC 61000-4-11 */
} emc_immunity_test_t;

/** Immunity test level specification */
typedef struct {
    emc_immunity_test_t test_type;
    int                 test_level;     /* 1-4 (or X for special) */
    double              test_voltage;   /* V or kV */
    double              test_field;     /* V/m */
    emc_frequency_t     freq_min;
    emc_frequency_t     freq_max;
    int                 num_pulses;
    double              pulse_repetition_rate;  /* Hz */
} emc_immunity_spec_t;

/**
 * Get ESD test voltage for a given IEC 61000-4-2 level.
 * Level 1: ?2 kV contact / ?2 kV air
 * Level 2: ?4 kV contact / ?4 kV air
 * Level 3: ?6 kV contact / ?8 kV air
 * Level 4: ?8 kV contact / ?15 kV air
 *
 * @param test_level  1-4
 * @param is_contact  1 for contact discharge, 0 for air discharge
 * @return  test voltage (kV)
 */
double emc_esd_test_voltage(int test_level, int is_contact);

/**
 * Get radiated immunity field strength for IEC 61000-4-3 levels.
 * Level 1: 1 V/m
 * Level 2: 3 V/m
 * Level 3: 10 V/m
 * Level 4: 30 V/m (automotive, military)
 *
 * @param test_level  1-4
 * @return  field strength (V/m)
 */
emc_field_e_t emc_radiated_immunity_level(int test_level);

/**
 * Get EFT/Burst test voltage for IEC 61000-4-4 levels.
 * Level 1: ?0.5 kV
 * Level 2: ?1.0 kV
 * Level 3: ?2.0 kV
 * Level 4: ?4.0 kV
 *
 * @param test_level  1-4
 * @param is_power_line  1 for power line, 0 for signal line (different limits apply)
 * @return  test voltage (kV)
 */
double emc_eft_test_voltage(int test_level, int is_power_line);

#endif /* EMC_MEASUREMENT_H */