/**
 * @file si_core.h
 * @brief High-Speed Signal Integrity — Core Definitions and Data Types
 *
 * Reference: Howard Johnson & Martin Graham, "High-Speed Digital Design: A Handbook of Black Magic" (1993)
 * Reference: Eric Bogatin, "Signal and Power Integrity — Simplified" (3rd Ed, 2018)
 * Reference: Clayton R. Paul, "Introduction to Electromagnetic Compatibility" (2nd Ed, 2006)
 * Reference: Stephen H. Hall & Howard L. Heck, "Advanced Signal Integrity for High-Speed Digital Designs" (2009)
 *
 * Knowledge Coverage:
 *   L1: Characteristic impedance, S-parameters, eye diagrams, jitter, BER, rise/fall time
 *   L2: Transmission line theory, impedance matching, reflection, termination strategies
 *   L4: Shannon-Hartley, Nyquist ISI criterion, reflection coefficient formula
 */

#ifndef SI_CORE_H
#define SI_CORE_H

#include <stdint.h>
#include <stddef.h>
#include <complex.h>
#include <math.h>

/* C11 standard does not define M_PI; define it explicitly */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L1 Definitions — Physical Constants & Material Parameters
 * ============================================================================ */

#define SI_SPEED_OF_LIGHT_MPS    2.99792458e8
#define SI_VACUUM_PERMITTIVITY   8.8541878128e-12
#define SI_VACUUM_PERMEABILITY   1.25663706212e-6
#define SI_BOLTZMANN_JPERK       1.380649e-23
#define SI_ELECTRON_CHARGE_C     1.602176634e-19

/* ============================================================================
 * L1: Material Dielectric Properties
 *
 * Knowledge point: Dielectric constant (er) and loss tangent (tan d) determine
 * signal propagation velocity and attenuation.
 * ============================================================================ */

typedef enum {
    SI_MAT_FR4_STANDARD = 0,
    SI_MAT_FR4_LOW_LOSS,
    SI_MAT_ISOLA_370HR,
    SI_MAT_MEGTRON_6,
    SI_MAT_ROGERS_4350B,
    SI_MAT_ROGERS_4003C,
    SI_MAT_TEFLON,
    SI_MAT_CUSTOM
} si_material_type_t;

typedef struct {
    si_material_type_t type;
    const char *name;
    double epsilon_r;
    double loss_tangent;
    double glass_transition_temp;
    double dk_per_celsius;
} si_dielectric_t;

const si_dielectric_t *si_dielectric_lookup(si_material_type_t type);

typedef enum {
    SI_CONDUCTOR_COPPER = 0,
    SI_CONDUCTOR_SILVER,
    SI_CONDUCTOR_GOLD,
    SI_CONDUCTOR_ALUMINUM,
    SI_CONDUCTOR_TIN,
    SI_CONDUCTOR_NICKEL
} si_conductor_type_t;

typedef struct {
    si_conductor_type_t type;
    const char *name;
    double conductivity_s_per_m;
    double permeability_relative;
    double temp_coefficient_per_k;
    double density_kg_per_m3;
} si_conductor_t;

const si_conductor_t *si_conductor_lookup(si_conductor_type_t type);

/**
 * Compute skin depth for a conductor at given frequency.
 * d = 1/sqrt(pi*f*mu0*mur*sigma)
 */
double si_skin_depth(const si_conductor_t *cond, double freq_hz);

/**
 * Compute AC resistance of a rectangular trace due to skin effect.
 */
double si_trace_ac_resistance(const si_conductor_t *cond,
                               double width_m, double thickness_m,
                               double length_m, double freq_hz);

/* ============================================================================
 * L1: Signal Timing Parameters
 *
 * BW_3dB ~ 0.35 / tr
 * f_knee ~ 0.5 / tr (Howard Johnson formula)
 * ============================================================================ */

typedef struct {
    double rise_time_ps;
    double fall_time_ps;
    double pulse_width_ps;
    double period_ps;
    double voltage_swing_v;
    double dc_offset_v;
    double data_rate_gbps;
    int    is_nrz;
} si_signal_timing_t;

double si_bandwidth_from_rise_time(double tr_ps);
double si_rise_time_from_bandwidth(double bw_ghz);
double si_knee_frequency(double tr_ps);
double si_critical_length(double tr_ps, double delay_per_meter);

/* ============================================================================
 * L1: Bit Error Rate & Jitter Fundamentals
 *
 * BER = Q(sqrt(2*Eb/N0))
 * Q(x) = (1/sqrt(2*pi)) * integral_x^inf exp(-t^2/2) dt
 * ============================================================================ */

double si_q_function(double x);
double si_q_inverse(double y);
double si_ber_from_snr(double snr_db);
double si_snr_from_ber(double ber);
double si_thermal_noise_power(double temp_k, double bw_hz);
double si_noise_voltage_rms(double temp_k, double bw_hz, double resistance_ohm);

/* ============================================================================
 * L1: Jitter Types — Comprehensive Classification
 *
 * TJ = DJ + RJ
 * DJ = DDJ + BUJ + PJ
 * TJ(BER=1e-12) ~ 14*sigma_RJ + DJ(pp)
 * ============================================================================ */

typedef enum {
    SI_JITTER_RJ = 0,
    SI_JITTER_DJ,
    SI_JITTER_PJ,
    SI_JITTER_DDJ,
    SI_JITTER_BUJ,
    SI_JITTER_DCD,
    SI_JITTER_TJ
} si_jitter_type_t;

typedef struct {
    si_jitter_type_t type;
    double rms_ps;
    double peak_to_peak_ps;
    double freq_hz;
    double phase_rad;
} si_jitter_component_t;

typedef struct {
    double rj_rms_ps;
    double dj_pp_ps;
    double dcd_ps;
    double pj_amplitude_ps;
    double pj_freq_mhz;
    double tj_at_ber_1e12_ps;
    double tj_at_ber_1e15_ps;
    double unit_interval_ps;
} si_jitter_budget_t;

/**
 * Compute total jitter using Dual-Dirac model.
 * TJ(BER) = 2*Qinv(BER/2)*sigma_RJ + DJ_pp
 */
double si_tj_at_ber(double rj_rms_ps, double dj_pp_ps, double ber);
double si_unit_interval(double data_rate_gbps);
double si_eye_width(double ui_ps, double tj_pp_ps);

/* ============================================================================
 * L1: Signal Integrity Figure-of-Merit
 * ============================================================================ */

typedef struct {
    double insertion_loss_at_nyquist_db;
    double return_loss_db;
    double crosstalk_isolation_db;
    double impedance_tolerance_percent;
    double skew_ps;
    double eye_height_mv;
    double eye_width_ps;
} si_channel_fom_t;

/* ============================================================================
 * L2: Voltage Transfer Functions & Signal Propagation
 *
 * G = (ZL - Z0) / (ZL + Z0)
 * VSWR = (1+|G|)/(1-|G|)
 * RL = -20*log10(|G|)
 * ============================================================================ */

typedef struct {
    double complex incident;
    double complex reflected;
    double complex total;
    double complex reflection_coeff;
    double vswr;
    double return_loss_db;
    double mismatch_loss_db;
    double power_delivered_w;
    double power_reflected_w;
} si_tl_transfer_t;

double complex si_reflection_coefficient(double zl_real, double zl_imag, double z0);
double si_vswr_from_gamma(double gamma_mag);
double si_return_loss_from_gamma(double gamma_mag);
double si_delivered_power(double complex gamma, double power_incident);

/* ============================================================================
 * L2: Termination Strategies
 *
 * 1. Series: Rs = Z0 - Rdriver
 * 2. Parallel to Vtt: Rt = Z0
 * 3. Thevenin: R1||R2 = Z0, VDD*R2/(R1+R2) = VTT
 * 4. AC: series R-C to ground
 * ============================================================================ */

typedef enum {
    SI_TERM_NONE = 0,
    SI_TERM_SERIES,
    SI_TERM_PARALLEL_TO_VTT,
    SI_TERM_PARALLEL_TO_GND,
    SI_TERM_THEVENIN,
    SI_TERM_AC,
    SI_TERM_DIODE_CLAMP
} si_termination_type_t;

typedef struct {
    si_termination_type_t type;
    double series_resistance_ohm;
    double parallel_resistance_ohm;
    double thevenin_r1_ohm;
    double thevenin_r2_ohm;
    double ac_capacitance_pf;
    double vtt_voltage_v;
    double vdd_v;
} si_termination_network_t;

double si_series_termination_resistor(double z0, double r_driver);
void si_thevenin_termination(double z0, double vdd, double vtt,
                              double *r1_out, double *r2_out);
void si_thevenin_equivalent(double r1, double r2, double vdd,
                             double *zth_out, double *vth_out);
int si_is_electrically_long(double length_m, double delay_per_meter, double tr_ps);

#endif /* SI_CORE_H */
