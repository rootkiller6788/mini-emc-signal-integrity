/*
 * emi_suppression_basis.h - EMI Suppression Core Types and Definitions (L1)
 *
 * Fundamental building blocks of EMI suppression theory:
 *   - EMI coupling paths: conducted (CE) and radiated (RE) emission
 *   - Differential-mode (DM) and Common-mode (CM) noise definitions
 *   - EMI suppression component types and their parameters
 *   - Frequency-domain impedance and insertion loss
 *   - Regulatory emission limits (CISPR, FCC, MIL-STD)
 *
 * Reference: Paul, C.R. "Introduction to Electromagnetic Compatibility" (2006)
 *            Ch.1-3: EMC fundamentals, signal spectra, emissions
 *            Ott, H.W. "Electromagnetic Compatibility Engineering" (2009)
 *            Ch.1-2: EMC requirements, Ch.11-13: components and filtering
 *
 * Course: MIT 6.630 EM Waves / Stanford EE247 Optical & EM / Berkeley EE117 EM
 *         Illinois ECE 451 EM / Michigan EECS 411 Microwave
 *         Georgia Tech ECE 6350 EM / TU Munich HF Engineering / ETH 227-0455 EM
 */
#ifndef EMI_SUPPRESSION_BASIS_H
#define EMI_SUPPRESSION_BASIS_H

#include <stddef.h>
#include <stdint.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ===================================================================
 * L1: Fundamental Type Aliases for EMI Analysis
 * =================================================================== */

typedef double emi_freq_t;           /* Frequency in Hz */
typedef double emi_impedance_t;      /* Impedance in ohms */
typedef double emi_loss_db_t;        /* Insertion/return loss in dB */
typedef double emi_amplitude_dbuV_t; /* Amplitude in dBuV */
typedef double emi_voltage_t;        /* Voltage in volts */
typedef double emi_current_t;        /* Current in amperes */
typedef double emi_power_t;          /* Power in watts */
typedef double emi_capacitance_t;    /* Capacitance in farads */
typedef double emi_inductance_t;     /* Inductance in henries */
typedef double emi_resistance_t;     /* Resistance in ohms */

/* ===================================================================
 * L1: EMI Classification Enumerations
 * Reference: Paul (2006) Ch.2, EMC Requirements
 * =================================================================== */

typedef enum {
    EMI_EMISSION_CONDUCTED = 0,
    EMI_EMISSION_RADIATED  = 1,
    EMI_EMISSION_NEARFIELD = 2
} emi_emission_type_t;

typedef enum {
    EMI_MODE_DIFFERENTIAL = 0,
    EMI_MODE_COMMON       = 1,
    EMI_MODE_MIXED        = 2
} emi_noise_mode_t;

typedef enum {
    EMI_COMP_FERRITE_BEAD     = 0,
    EMI_COMP_COMMON_CHOKE     = 1,
    EMI_COMP_CAPACITOR_X      = 2,
    EMI_COMP_CAPACITOR_Y      = 3,
    EMI_COMP_INDUCTOR_DM      = 4,
    EMI_COMP_RESISTOR_SNUBBER = 5,
    EMI_COMP_TVS_DIODE        = 6,
    EMI_COMP_LC_FILTER        = 7,
    EMI_COMP_PI_FILTER        = 8,
    EMI_COMP_T_FILTER         = 9
} emi_component_type_t;

typedef enum {
    EMI_TOPOLOGY_SINGLE_L     = 0,
    EMI_TOPOLOGY_SINGLE_C     = 1,
    EMI_TOPOLOGY_LC           = 2,
    EMI_TOPOLOGY_CL           = 3,
    EMI_TOPOLOGY_PI           = 4,
    EMI_TOPOLOGY_T            = 5,
    EMI_TOPOLOGY_MULTISTAGE   = 6
} emi_filter_topology_t;

typedef enum {
    EMI_STANDARD_CISPR11      = 0,
    EMI_STANDARD_CISPR22      = 1,
    EMI_STANDARD_CISPR32      = 2,
    EMI_STANDARD_FCC_PART15   = 3,
    EMI_STANDARD_MIL_STD_461  = 4,
    EMI_STANDARD_CISPR25      = 5,
    EMI_STANDARD_IEC_61000    = 6
} emi_standard_family_t;

typedef enum {
    EMI_CLASS_A = 0,
    EMI_CLASS_B = 1
} emi_emission_class_t;

typedef enum {
    EMI_FERRITE_MN_ZN = 0,
    EMI_FERRITE_NI_ZN = 1
} emi_ferrite_material_t;

typedef enum {
    EMI_DIELECTRIC_X7R = 0,
    EMI_DIELECTRIC_NP0 = 1,
    EMI_DIELECTRIC_Y5V = 2,
    EMI_DIELECTRIC_FILM = 3
} emi_dielectric_type_t;

/* ===================================================================
 * L1: EMI Analysis Parameter Structures
 * =================================================================== */

typedef struct {
    emi_freq_t          freq_hz;
    emi_amplitude_dbuV_t amplitude;
    emi_noise_mode_t    mode;
    double              phase_deg;
} emi_measurement_point_t;

typedef struct {
    emi_filter_topology_t topology;
    double                fc_hz;
    double                insertion_loss_db;
    emi_freq_t            target_freq_hz;
    emi_impedance_t       source_z_ohm;
    emi_impedance_t       load_z_ohm;
    int                   order;
    double                ripple_db;
} emi_filter_params_t;

typedef struct {
    emi_inductance_t  L_series_1_H;
    emi_inductance_t  L_series_2_H;
    emi_capacitance_t C_shunt_1_F;
    emi_capacitance_t C_shunt_2_F;
    emi_resistance_t  R_damping_ohm;
} emi_filter_values_t;

typedef struct {
    emi_impedance_t   Z_at_100MHz_ohm;
    emi_resistance_t  R_dc_ohm;
    emi_current_t     I_rated_A;
    double            Z_cross_freq_hz;
    emi_inductance_t  L_parasitic_H;
    emi_capacitance_t C_parasitic_F;
    emi_ferrite_material_t material;
} emi_ferrite_bead_t;

typedef struct {
    emi_inductance_t  L_cm_H;
    emi_inductance_t  L_leakage_H;
    emi_resistance_t  R_winding_ohm;
    emi_capacitance_t C_interwinding_F;
    emi_current_t     I_rated_A;
    double            SRF_hz;
} emi_cm_choke_t;

typedef struct {
    emi_inductance_t  L_lisn_H;
    emi_capacitance_t C_coupling_F;
    emi_resistance_t  R_measure_ohm;
    emi_resistance_t  R_discharge_ohm;
    int               num_phase_lines;
} emi_lisn_params_t;

typedef struct {
    emi_ferrite_bead_t    ferrite;
    emi_cm_choke_t        cm_choke;
    emi_filter_params_t   filter_params;
    emi_filter_values_t   filter_values;
    double                total_insertion_loss_db;
    emi_standard_family_t target_standard;
    emi_emission_class_t  target_class;
} emi_suppression_system_t;

typedef struct {
    emi_measurement_point_t *points;
    int                      num_points;
    emi_freq_t               f_start_hz;
    emi_freq_t               f_stop_hz;
    double                   f_step_hz;
    emi_emission_type_t      emission_type;
} emi_emission_spectrum_t;

typedef struct {
    emi_freq_t      *freqs_hz;
    emi_impedance_t *Z_mag_ohm;
    double          *Z_phase_deg;
    int              num_points;
    double           SRF_hz;
    double           Z_min_ohm;
} emi_impedance_curve_t;

/* ===================================================================
 * L1: Fundamental EMI Unit Conversion Functions (Paul Ch.1.6)
 * =================================================================== */

/** V = 10^((dBuV - 120) / 20) */
emi_voltage_t emi_dBuV_to_volts(emi_amplitude_dbuV_t dbuV);

/** dBuV = 20 * log10(V / 1e-6) */
emi_amplitude_dbuV_t emi_volts_to_dBuV(emi_voltage_t V);

/** dBm = 10 * log10(P / 0.001) */
double emi_watts_to_dBm(emi_power_t P);

/** P = 0.001 * 10^(dBm/10) */
emi_power_t emi_dBm_to_watts(double dBm);

/** E(V/m) = 10^((dBuVm - 120) / 20) */
double emi_dBuVm_to_Vm(double dBuVm);

/** P_dBm = 10*log10(V^2/(R*0.001)) */
double emi_voltage_to_dBm(emi_voltage_t V, emi_resistance_t R_ohm);

/* ===================================================================
 * L1-L2: Basic Physical EMI Calculations
 * =================================================================== */

/** lambda = c/f, c = 299792458 m/s */
double emi_wavelength(emi_freq_t freq_hz);

/** d = lambda / (2*pi) — near-field / far-field boundary */
double emi_near_field_boundary(emi_freq_t freq_hz);

/** eta_0 = 377 ohms — intrinsic impedance of free space */
double emi_free_space_impedance(void);

/** delta = sqrt(rho / (pi * f * mu_0 * mu_r)) — skin depth */
double emi_skin_depth(emi_freq_t freq_hz, double resistivity_ohm_m, double mu_r);

/** dB = 20 * log10(V1/V2) */
double emi_dB_voltage_ratio(emi_voltage_t V1, emi_voltage_t V2);

/** dB = 10 * log10(P1/P2) */
double emi_dB_power_ratio(emi_power_t P1, emi_power_t P2);

/** P_dBm = 10*log10(Vrms^2 / (R * 0.001)) */
double emi_Vrms_to_dBm(emi_voltage_t V_rms, emi_resistance_t R_ohm);

/* ===================================================================
 * L2: Noise Mode Separation (Paul Ch.3.2)
 * =================================================================== */

/** I_DM = (I_A - I_B)/2, I_CM = (I_A + I_B)/2 */
void emi_separate_dm_cm_from_currents(
    emi_current_t I_line_A, emi_current_t I_line_B,
    emi_current_t *I_dm_out, emi_current_t *I_cm_out);

/** V_DM = V_L - V_N, V_CM = (V_L + V_N)/2 */
void emi_separate_dm_cm_from_voltages(
    emi_voltage_t V_line_to_gnd, emi_voltage_t V_neutral_to_gnd,
    emi_voltage_t *V_dm_out, emi_voltage_t *V_cm_out);

/** CMRR = 20 * log10(|A_dm| / |A_cm|) */
double emi_cmrr_dB(double A_differential_gain, double A_common_gain);

/** DM/CM current ratio = I_cm / I_dm */
double emi_dm_cm_current_ratio(emi_current_t I_dm, emi_current_t I_cm);

/* ===================================================================
 * L2: Impedance and Frequency Response Calculations
 * =================================================================== */

/** Xc = -1/(2*pi*f*C), returns magnitude */
double emi_reactance_capacitor(emi_freq_t freq_hz, emi_capacitance_t C_F);

/** Xl = 2*pi*f*L */
double emi_reactance_inductor(emi_freq_t freq_hz, emi_inductance_t L_H);

/** Z_parallel = (Z1*Z2) / (Z1+Z2) */
double emi_impedance_parallel(double Z1, double Z2);

/** Z_series = Z1 + Z2 */
double emi_impedance_series(double Z1, double Z2);

/** |Z| = sqrt(R^2 + X^2) */
double emi_impedance_magnitude(double R_ohm, double X_ohm);

/** phi = atan2(X, R) * 180/pi */
double emi_impedance_phase_deg(double R_ohm, double X_ohm);

/** Q = |X| / R */
double emi_quality_factor(double R_ohm, double X_ohm);

/** D = 1/Q = R/|X| */
double emi_dissipation_factor(double R_ohm, double X_ohm);

/** SRF = 1/(2*pi*sqrt(L*C)) */
double emi_self_resonant_freq(double L_H, double C_F);

/** Ferrite bead SRF from its parasitic L and C */
double emi_ferrite_SRF(const emi_ferrite_bead_t *bead);

#endif /* EMI_SUPPRESSION_BASIS_H */
