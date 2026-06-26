/*
 * emi_filter_core.h - EMI Filter Design and Analysis (L2-L5)
 *
 * Comprehensive EMI filter theory:
 *   - Transfer functions for all standard topologies (L, C, LC, CL, PI, T)
 *   - ABCD matrix cascade analysis (Paul Appendix A)
 *   - Insertion loss computation from arbitrary source/load impedance
 *   - Filter component value synthesis algorithms
 *   - Damping strategies and practical design constraints
 *
 * Reference: Paul (2006) Ch.5, Passive Filters for EMI Suppression
 *            Ott (2009) Ch.13, EMI Filters
 *            Erickson & Maksimovic (2001) Ch.18, Input Filter Design
 *
 * Course: MIT 6.003 Ch.7 (Filters) / Berkeley EE105 Analog Filters
 *         Michigan EECS 411 Microwave Circuits / TU Munich HF Engineering
 */
#ifndef EMI_FILTER_CORE_H
#define EMI_FILTER_CORE_H

#include "emi_suppression_basis.h"

/* ===================================================================
 * L2: Filter Transfer Functions — |H(f)| = |Vout/Vin|
 *
 * These compute voltage transfer function magnitude for each
 * filter topology. They form the mathematical foundation for
 * insertion loss prediction.
 * Reference: Paul (2006) section 5.2
 * =================================================================== */

/** Series-L filter: |H| = R_load / sqrt(R_load^2 + (2*pi*f*L)^2) */
double emi_filter_L_transfer_mag(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_impedance_t R_load_ohm);

/** Shunt-C filter: |H| = 1 / sqrt(1 + (2*pi*f*R_source*C)^2) */
double emi_filter_C_transfer_mag(emi_freq_t f_hz, emi_capacitance_t C_F,
    emi_impedance_t R_source_ohm);

/** LC filter (L series, C shunt): 2nd order, -40 dB/decade rolloff
 *  |H| = 1 / sqrt((1 - (f/fc)^2)^2 + (f/(fc*Q))^2) */
double emi_filter_LC_transfer_mag(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C_F, emi_impedance_t R_load_ohm);

/** CL filter (C shunt then L series): equivalent 2nd order topology */
double emi_filter_CL_transfer_mag(emi_freq_t f_hz, emi_capacitance_t C_F,
    emi_inductance_t L_H, emi_impedance_t R_load_ohm);

/** PI filter (C1-L-C2): 3rd order, -60 dB/decade rolloff
 *  Best for high-impedance source and load environments */
double emi_filter_PI_transfer_mag(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C1_F, emi_capacitance_t C2_F,
    emi_impedance_t R_load_ohm);

/** T filter (L1-C-L2): 3rd order, -60 dB/decade rolloff
 *  Best for low-impedance source and load environments */
double emi_filter_T_transfer_mag(emi_freq_t f_hz, emi_inductance_t L1_H,
    emi_inductance_t L2_H, emi_capacitance_t C_F,
    emi_impedance_t R_load_ohm);

/** Generic dispatcher: compute |H(f)| for any topology */
double emi_filter_transfer_mag(emi_freq_t f_hz, emi_filter_topology_t topology,
    const emi_filter_values_t *values, emi_impedance_t R_load_ohm);

/* ===================================================================
 * L3: ABCD Matrix Operations for Two-Port Network Analysis
 *
 * The ABCD (transmission/chain) matrix is the standard tool for
 * cascaded filter analysis in EMC. Cascading = matrix multiply.
 *
 * [V1]   [A  B] [ V2]
 * [I1] = [C  D] [-I2]
 *
 * Reference: Paul (2006) Appendix A, Two-Port Parameters
 * =================================================================== */

typedef struct {
    double A;  /* Dimensionless — open-circuit reverse voltage ratio */
    double B;  /* Transimpedance (ohms) — short-circuit transfer */
    double C;  /* Transadmittance (siemens) — open-circuit transfer */
    double D;  /* Dimensionless — short-circuit reverse current ratio */
} emi_abcd_matrix_t;

/** Series impedance Z: [1 Z; 0 1] */
emi_abcd_matrix_t emi_abcd_series(emi_impedance_t Z_ohm);

/** Shunt impedance Z: [1 0; 1/Z 1] */
emi_abcd_matrix_t emi_abcd_shunt(emi_impedance_t Z_ohm);

/** Cascade two networks: M_total = M1 * M2 */
emi_abcd_matrix_t emi_abcd_multiply(const emi_abcd_matrix_t *M1,
    const emi_abcd_matrix_t *M2);

/** S21 magnitude from ABCD: |S21| = 2/|A + B/Z0 + C*Z0 + D| */
double emi_abcd_to_S21_mag(const emi_abcd_matrix_t *M, emi_impedance_t Z0_ohm);

/* ===================================================================
 * L3-L4: Insertion Loss Calculations
 *
 * IL = 20 * log10(|V_without_filter| / |V_with_filter|)
 *
 * This is THE fundamental metric of EMI filter effectiveness.
 * The IL depends on BOTH source and load impedance — a filter that
 * performs well in a 50-ohm system may perform poorly with a
 * switching power supply's actual impedance.
 *
 * Reference: Paul (2006) Ch.5.3, Eq. 5.15
 * =================================================================== */

/** LC filter insertion loss from source/load impedance */
double emi_insertion_loss_LC(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C_F, emi_impedance_t Z_source_ohm,
    emi_impedance_t Z_load_ohm);

/** PI filter insertion loss */
double emi_insertion_loss_PI(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C1_F, emi_capacitance_t C2_F,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm);

/** T filter insertion loss */
double emi_insertion_loss_T(emi_freq_t f_hz, emi_inductance_t L1_H,
    emi_inductance_t L2_H, emi_capacitance_t C_F,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm);

/** Most general insertion loss: from ABCD parameters with arbitrary Z_source, Z_load */
double emi_insertion_loss_from_abcd(const emi_abcd_matrix_t *M,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm);

/** Generic insertion loss dispatcher for any topology */
double emi_insertion_loss(emi_freq_t f_hz, emi_filter_topology_t topology,
    const emi_filter_values_t *values,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm);

/**
 * Worst-case insertion loss across an impedance range.
 * Finds the minimum IL across [Z_source_min, Z_source_max]
 * and [Z_load_min, Z_load_max].
 * A filter must meet its target IL for ALL expected impedance values.
 */
double emi_worst_case_insertion_loss(const emi_filter_params_t *params,
    const emi_filter_values_t *values,
    emi_impedance_t Z_source_min, emi_impedance_t Z_source_max,
    emi_impedance_t Z_load_min, emi_impedance_t Z_load_max);

/* ===================================================================
 * L5: Filter Component Synthesis Algorithms
 *
 * Given target insertion loss at a specific frequency, compute
 * the required L and C values for each topology.
 *
 * Reference: Ott (2009) Ch.13.5, Paul (2006) Ch.5.4
 * =================================================================== */

/**
 * Synthesize LC filter values for target attenuation.
 *
 * Algorithm:
 *   atten_ratio = 10^(target_IL_dB / 20)
 *   fc = f_target / sqrt(atten_ratio)     (for 2nd order)
 *   L = R_load / (2*pi*fc)
 *   C = 1 / (2*pi*fc*R_load)
 *
 * Returns 0 on success, -1 if target is physically impossible.
 */
int emi_synthesize_LC_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out);

/**
 * Synthesize PI filter (C-L-C, 3rd order).
 * fc = f_target / cbrt(atten_ratio)
 * L = R_load / (2*pi*fc)
 * C1 = C2 = 1 / (4*pi*fc*R_load)
 */
int emi_synthesize_PI_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out);

/**
 * Synthesize T filter (L-C-L, 3rd order).
 * fc = f_target / cbrt(atten_ratio)
 * L1 = L2 = R_load / (4*pi*fc)
 * C = 1 / (2*pi*fc*R_load)
 */
int emi_synthesize_T_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out);

/** Generic synthesizer dispatcher */
int emi_synthesize_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out);

/* ===================================================================
 * L2-L5: Filter Design Utilities
 * =================================================================== */

/**
 * Damped Q factor for LC filter with parallel damping resistor.
 * Q_damped = Q0 / (1 + R_load / R_damping)
 * where Q0 = R_load * sqrt(C/L)
 * Target: Q_damped < 1 for no output overshoot.
 */
double emi_filter_damped_Q(emi_inductance_t L_H, emi_capacitance_t C_F,
    emi_resistance_t R_load_ohm, emi_resistance_t R_damping_ohm);

/** Optimal damping resistor: R_damp = sqrt(L/C) / (2*eta) */
double emi_optimal_damping_resistor(emi_inductance_t L_H,
    emi_capacitance_t C_F, double target_zeta);

/** LC resonant frequency: f_res = 1 / (2*pi*sqrt(L*C)) */
double emi_resonant_frequency(emi_inductance_t L_H, emi_capacitance_t C_F);

/** Characteristic impedance: Z0 = sqrt(L/C) */
double emi_filter_characteristic_impedance(emi_inductance_t L_H,
    emi_capacitance_t C_F);

/** Frequency sweep of insertion loss */
void emi_filter_il_sweep(emi_freq_t f_start_hz, emi_freq_t f_stop_hz,
    int n_points, const emi_filter_params_t *params,
    const emi_filter_values_t *values,
    emi_freq_t *freqs_out, emi_loss_db_t *il_out);

/** Check if filter design meets regulatory limits across all measurements */
int emi_filter_meets_limit(const emi_measurement_point_t *measurements,
    int num_measurements,
    const emi_filter_params_t *params,
    const emi_filter_values_t *values,
    emi_standard_family_t standard,
    emi_emission_class_t class);

/** Compliance margin: positive = compliant, negative = violation */
double emi_compliance_margin(emi_amplitude_dbuV_t noise_dBuV,
    emi_loss_db_t filter_IL_dB, emi_amplitude_dbuV_t limit_dBuV);

/**
 * Regulatory emission limit for conducted/radiated emissions.
 *
 * CISPR 22 Class B conducted (150 kHz - 30 MHz):
 *   150-500 kHz: 66-56 dBuV (decreasing with log f)
 *   0.5-5 MHz:   56 dBuV
 *   5-30 MHz:    60 dBuV
 *
 * CISPR 22 Class B radiated (30 MHz - 1 GHz):
 *   30-230 MHz: 30 dBuV/m @ 10m
 *   230-1000 MHz: 37 dBuV/m @ 10m
 *
 * Class A limits are ~10 dB higher (less strict).
 */
emi_amplitude_dbuV_t emi_regulatory_limit(emi_freq_t freq_hz,
    emi_standard_family_t standard, emi_emission_class_t class,
    emi_emission_type_t emission_type);

#endif /* EMI_FILTER_CORE_H */
