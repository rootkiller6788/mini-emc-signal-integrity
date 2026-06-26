/**
 * @file emc_emission.h
 * @brief EMI Emission Modeling — Conducted and Radiated Emissions
 *
 * References:
 *   - Paul, C.R. "Introduction to EMC" Ch.3-4 (2006)
 *   - Ott, H.W. "EMC Engineering" Ch.11-12 (2009)
 *   - CISPR 16-2-1/16-2-3 (Emission measurement methods)
 *
 * Knowledge Levels:
 *   L1: Differential-mode / common-mode emission definitions
 *   L3: Fourier analysis of periodic emissions; transmission line radiation
 *   L4: Maximum radiation from PCB traces (Ott equations)
 *   L5: Emission prediction algorithms
 *   L6: Pre-compliance emission scanning
 */

#ifndef EMC_EMISSION_H
#define EMC_EMISSION_H

#include "emc_compliance.h"

/**
 * @brief Differential-mode radiation from a small loop (magnetic dipole)
 *
 * For a current loop area A at distance r:
 *   |E|_DM ≈ 1.316e-14 * (f^2 * I_dm * A) / r     [V/m]
 *
 * Reference: Ott Eq. 11-16, Paul Eq. 3-21
 */
double emc_dm_radiation_loop(double current_dm_A, double loop_area_m2,
                              double freq_hz, double distance_m);

/**
 * @brief Common-mode radiation from a cable/lead (electric monopole)
 *
 * For a cable length L carrying CM current:
 *   |E|_CM ≈ 1.257e-6 * (f * I_cm * L) / r       [V/m]
 *
 * Reference: Ott Eq. 11-27, Paul Eq. 3-28
 */
double emc_cm_radiation_cable(double current_cm_A, double cable_length_m,
                               double freq_hz, double distance_m);

/**
 * @brief Trapezoidal clock waveform parameters
 */
typedef struct {
    double amplitude_v;
    double fundamental_hz;
    double duty_cycle;
    double rise_time_s;
    double fall_time_s;
} emc_clock_params_t;

/**
 * @brief Single harmonic amplitude prediction (Fourier coefficient)
 *
 * |C_n| = 2*A*(tau/T)*|sinc(pi*n*tau/T)|*|sinc(pi*n*tr/T)|
 */
double emc_clock_harmonic_amplitude(const emc_clock_params_t *params, int n);

/**
 * @brief Harmonic amplitude in dBuV
 */
double emc_clock_harmonic_dbuv(const emc_clock_params_t *params, int n);

/**
 * @brief Find maximum harmonic amplitude (envelope peak)
 */
double emc_clock_peak_harmonic(const emc_clock_params_t *params,
                                int nmax, int *n_peak);

/**
 * @brief First breakpoint frequency (pulse-width corner)
 *
 * f1 = 1 / (pi * tau) where tau = duty_cycle / f_fund
 */
double emc_clock_f1_corner(const emc_clock_params_t *params);

/**
 * @brief Second breakpoint frequency (rise-time corner)
 *
 * f2 = 1 / (pi * tr)
 */
double emc_clock_f2_corner(const emc_clock_params_t *params);

/**
 * @brief Spectral envelope at arbitrary continuous frequency
 *
 * S(f) = 2*A * |sinc(pi*f*tau)| * |sinc(pi*f*tr)|
 */
double emc_clock_spectral_envelope(const emc_clock_params_t *params,
                                    double freq_hz);

/**
 * @brief Microstrip PCB trace geometry
 */
typedef struct {
    double trace_length_m;
    double trace_width_m;
    double height_above_plane_m;
    double dielectric_constant;
    double trace_spacing_m;
} emc_pcb_trace_t;

/**
 * @brief Effective loop area for a microstrip trace
 *
 * A_eff ≈ trace_length * height_above_plane
 */
double emc_trace_loop_area(const emc_pcb_trace_t *trace);

/**
 * @brief Predict radiated emission from a microstrip trace
 */
double emc_trace_radiation(const emc_pcb_trace_t *trace,
                            double current_dm_A, double freq_hz,
                            double distance_m);

/**
 * @brief Estimate maximum allowed current for compliance
 */
double emc_trace_max_current(const emc_pcb_trace_t *trace, double freq_hz,
                              double distance_m, double limit_vpm);

/**
 * @brief Single-frequency pre-compliance scan result
 */
typedef struct {
    double  freq_hz;
    double  measured_dbuv_per_m;
    double  limit_dbuv_per_m;
    double  margin_db;
    int     is_marginal;
    int     is_over_limit;
} emc_precomp_scan_point_t;

/**
 * @brief Pre-compliance radiated emission scan
 */
void emc_precomp_scan_trace(const emc_pcb_trace_t *trace,
                             double current_dm_A,
                             double f_start_hz, double f_end_hz,
                             int num_points,
                             emc_emission_class_t eclass,
                             double distance_m,
                             emc_precomp_scan_point_t *results_out);

/**
 * @brief Find worst-case emission frequencies from a scan
 */
int emc_precomp_find_worst(const emc_precomp_scan_point_t *results,
                            int num_points,
                            double *worst_margin, double *worst_freq);

/**
 * @brief Count marginal and failing frequencies
 */
void emc_precomp_count_issues(const emc_precomp_scan_point_t *results,
                               int num_points,
                               double marginal_threshold_db,
                               int *count_marginal, int *count_failing);

/**
 * @brief Pre-compliance report summary
 */
typedef struct {
    char     device_name[64];
    double   f_start_hz;
    double   f_end_hz;
    int      num_points;
    double   worst_margin_db;
    double   worst_freq_hz;
    int      marginal_count;
    int      failing_count;
    int      overall_pass;
    emc_precomp_scan_point_t *scan_points;
    int      scan_point_count;
} emc_precomp_report_t;

/**
 * @brief Generate full pre-compliance scan report for a clock-driven trace
 */
void emc_precomp_clock_trace_report(emc_precomp_report_t *report_out,
                                     const emc_pcb_trace_t *trace,
                                     const emc_clock_params_t *clock,
                                     emc_emission_class_t eclass,
                                     double distance_m,
                                     int max_harmonic,
                                     emc_precomp_scan_point_t *scan_points);

#endif /* EMC_EMISSION_H */
