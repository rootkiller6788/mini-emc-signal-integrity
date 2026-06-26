/*
 * emc_basics.h - Core EMC Definitions and Fundamental Concepts (L1-L2)
 *
 * Fundamental building blocks of Electromagnetic Compatibility:
 *   - EMC/EMI/EMS terminology and classification
 *   - Decibel mathematics (dB, dBm, dBuV, dBuA, dBW)
 *   - Frequency spectrum of digital signals (trapezoidal waveforms)
 *   - Near-field / far-field boundary conditions
 *   - Wave impedance in near and far fields
 *   - Bandwidth estimation rules (0.35/tr, knee frequency)
 *   - Emission and susceptibility concepts
 *
 * Course: MIT 6.630 EM Waves / Stanford EE247 / Illinois ECE 451
 *         TU Munich High-Frequency Engineering / ETH 227-0455
 * Textbook: Paul (2006) "Introduction to EMC" Ch.1-3;
 *           Ott (2009) "Electromagnetic Compatibility Engineering" Ch.1-2
 */
#ifndef EMC_BASICS_H
#define EMC_BASICS_H

#include <stddef.h>
#include <stdint.h>
#include <math.h>

/* Ensure M_PI is defined (C11 does not guarantee it) */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ===================================================================
 * L1: Fundamental Type Aliases for EMC quantities
 * =================================================================== */
typedef double emc_frequency_t;   /* Hz */
typedef double emc_voltage_t;     /* V */
typedef double emc_current_t;     /* A */
typedef double emc_impedance_t;   /* Omega */
typedef double emc_power_t;       /* W */
typedef double emc_length_t;      /* m */
typedef double emc_db_t;          /* dB */
typedef double emc_time_t;        /* s */
typedef double emc_field_e_t;     /* V/m */
typedef double emc_field_h_t;     /* A/m */
typedef double emc_flux_density_b_t; /* T */

/* ===================================================================
 * L1: EMC Classifications (enums)
 * =================================================================== */

/** Type of electromagnetic interference coupling path */
typedef enum {
    EMC_COUPLING_CONDUCTIVE     = 0,
    EMC_COUPLING_CAPACITIVE     = 1,
    EMC_COUPLING_INDUCTIVE      = 2,
    EMC_COUPLING_RADIATIVE      = 3,
    EMC_COUPLING_COMMON_IMPEDANCE = 4
} emc_coupling_type_t;

/** Emission classification: conducted vs radiated */
typedef enum {
    EMC_EMISSION_CONDUCTED = 0,
    EMC_EMISSION_RADIATED  = 1
} emc_emission_mode_t;

/** Source-victim relationship */
typedef enum {
    EMC_ROLE_SOURCE  = 0,
    EMC_ROLE_VICTIM  = 1,
    EMC_ROLE_PATH    = 2
} emc_role_t;

/** Interference severity levels */
typedef enum {
    EMC_SEVERITY_NEGLIGIBLE = 0,
    EMC_SEVERITY_MARGINAL   = 1,
    EMC_SEVERITY_CRITICAL   = 2,
    EMC_SEVERITY_CATASTROPHIC = 3
} emc_severity_t;

/** Field region classification */
typedef enum {
    EMC_FIELD_REGION_REACTIVE_NEAR = 0,
    EMC_FIELD_REGION_RADIATING_NEAR = 1,
    EMC_FIELD_REGION_FAR = 2
} emc_field_region_t;

/** Digital signal edge type for spectrum analysis */
typedef enum {
    EMC_EDGE_TRAPEZOIDAL = 0,
    EMC_EDGE_GAUSSIAN    = 1
} emc_edge_model_t;

/** Shielding material classification */
typedef enum {
    EMC_MATERIAL_COPPER      = 0,
    EMC_MATERIAL_ALUMINUM    = 1,
    EMC_MATERIAL_STEEL       = 2,
    EMC_MATERIAL_MU_METAL    = 3,
    EMC_MATERIAL_CONDUCTIVE_PLASTIC = 4
} emc_shielding_material_t;

/* ===================================================================
 * L1: Core EMC Data Structures
 * =================================================================== */

/** EMC Source-Victim-Path model */
typedef struct {
    emc_role_t        role;
    emc_coupling_type_t coupling_type;
    emc_emission_mode_t emission_mode;
    emc_severity_t    severity;
    emc_frequency_t   freq_start;
    emc_frequency_t   freq_end;
    emc_voltage_t     source_level;
    emc_impedance_t   source_impedance;
    emc_impedance_t   victim_impedance;
} emc_source_victim_path_t;

/** Frequency spectrum point for emission analysis */
typedef struct {
    emc_frequency_t frequency;
    emc_db_t        amplitude;
    emc_db_t        limit;
} emc_spectrum_point_t;

/** Complete emission spectrum */
typedef struct {
    emc_spectrum_point_t *points;
    size_t                num_points;
    emc_emission_mode_t   mode;
    emc_frequency_t       f_start;
    emc_frequency_t       f_stop;
    emc_frequency_t       resolution_bw;
} emc_emission_spectrum_t;

/** Digital signal parameters for spectrum prediction */
typedef struct {
    emc_frequency_t clock_freq;
    emc_voltage_t   amplitude;
    emc_time_t      rise_time;
    emc_time_t      fall_time;
    emc_time_t      pulse_width;
    double          duty_cycle;
    emc_edge_model_t edge_model;
} emc_digital_signal_t;

/** Material properties for EMC analysis */
typedef struct {
    double conductivity;
    double relative_permeability;
    double relative_permittivity;
    double thickness;
    emc_shielding_material_t material_type;
} emc_material_properties_t;

/** EMC problem descriptor */
typedef struct {
    emc_frequency_t   freq_low;
    emc_frequency_t   freq_high;
    emc_length_t      distance;
    emc_impedance_t   system_impedance;
    emc_digital_signal_t signal;
    emc_material_properties_t material;
    emc_field_region_t field_region;
    int               n_harmonics;
} emc_problem_t;

/* ===================================================================
 * L1: Decibel Mathematics
 * =================================================================== */

emc_db_t emc_db_power_ratio(double p1, double p2);
emc_db_t emc_db_amplitude_ratio(double a1, double a2);
double emc_db_to_linear_power(emc_db_t db);
double emc_db_to_linear_amplitude(emc_db_t db);
emc_db_t emc_watts_to_dbm(emc_power_t p_watts);
emc_power_t emc_dbm_to_watts(emc_db_t dbm);
emc_db_t emc_voltage_to_dbuv(emc_voltage_t v);
emc_voltage_t emc_dbuv_to_voltage(emc_db_t dbuv);
emc_db_t emc_current_to_dbua(emc_current_t i);
emc_current_t emc_dbua_to_current(emc_db_t dbua);
emc_db_t emc_field_to_dbuv_per_m(emc_field_e_t e);
emc_field_e_t emc_dbuv_per_m_to_field(emc_db_t dbuv_m);
emc_db_t emc_dbm_to_dbuv(emc_db_t dbm, emc_impedance_t z);
emc_db_t emc_dbuv_to_dbm(emc_db_t dbuv, emc_impedance_t z);

/* ===================================================================
 * L1: Free-space constants
 * =================================================================== */

#define EMC_ETA_0 376.730313668
#define EMC_SPEED_OF_LIGHT 299792458.0
#define EMC_MU_0 1.2566370614e-6
#define EMC_EPSILON_0 8.8541878128e-12

emc_length_t emc_wavelength(emc_frequency_t f);
emc_frequency_t emc_frequency_from_wavelength(emc_length_t lambda);

/* ===================================================================
 * L1: Near-field / Far-field boundary
 * =================================================================== */

emc_length_t emc_reactive_near_field_boundary(emc_frequency_t f);
emc_length_t emc_far_field_boundary(emc_frequency_t f, emc_length_t d_max);
emc_field_region_t emc_determine_field_region(emc_frequency_t f,
                                               emc_length_t r,
                                               emc_length_t d_max);
emc_impedance_t emc_wave_impedance_near_field(emc_frequency_t f,
                                               emc_length_t r,
                                               int is_electric);

/* ===================================================================
 * L2: Bandwidth Estimation for Digital Signals
 * =================================================================== */

emc_frequency_t emc_bandwidth_from_rise_time_035(emc_time_t tr);
emc_frequency_t emc_bandwidth_from_rise_time_05(emc_time_t tr);
emc_frequency_t emc_knee_frequency(emc_time_t tr);
int emc_max_harmonic_index(emc_frequency_t f_clock, emc_frequency_t f_knee);

/* ===================================================================
 * L2: Fourier Spectrum of Digital Signals
 * =================================================================== */

void emc_trapezoidal_harmonic(const emc_digital_signal_t *sig,
                               int n,
                               double *cn_mag,
                               double *cn_phase);
double emc_trapezoidal_spectral_envelope(const emc_digital_signal_t *sig,
                                          emc_frequency_t freq);
emc_db_t emc_spectral_envelope_dbuv(const emc_digital_signal_t *sig,
                                     emc_frequency_t freq);

/* ===================================================================
 * L1-L2: Memory Management
 * =================================================================== */

emc_emission_spectrum_t *emc_spectrum_alloc(size_t num_points);
void emc_spectrum_free(emc_emission_spectrum_t *s);
emc_digital_signal_t *emc_digital_signal_create(emc_frequency_t fclk,
                                                  emc_voltage_t amp,
                                                  emc_time_t tr,
                                                  emc_time_t duty);
void emc_digital_signal_free(emc_digital_signal_t *s);

/* ===================================================================
 * L2: Common Impedance Coupling Analysis
 * =================================================================== */

emc_voltage_t emc_common_impedance_noise(emc_current_t i_interferer,
                                          emc_impedance_t z_common);
emc_current_t emc_ground_loop_current(emc_voltage_t v_diff,
                                       emc_impedance_t z_source,
                                       emc_impedance_t z_load,
                                       emc_impedance_t z_ground);
emc_impedance_t emc_transfer_impedance(emc_voltage_t v_inner,
                                        emc_current_t i_outer);

/* ===================================================================
 * L2: Antenna Factor and Field Strength Conversion
 * =================================================================== */

emc_db_t emc_antenna_factor_db(emc_frequency_t f_mhz, double gain_dbi);

/* ===================================================================
 * L2: Signal Integrity - Crosstalk Basics
 * =================================================================== */

double emc_capacitive_crosstalk_coeff(double c_mutual, double c_self);
double emc_inductive_crosstalk_coeff(double l_mutual, double l_self);
emc_voltage_t emc_next_voltage(double k_c, double k_l, emc_voltage_t v_source);
emc_voltage_t emc_fext_voltage(double k_c, double k_l,
                                emc_voltage_t v_source,
                                emc_length_t length,
                                emc_time_t tr,
                                double v_prop);

#endif /* EMC_BASICS_H */