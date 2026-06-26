/**
 * @file si_differential.h
 * @brief Differential Signaling Analysis for High-Speed Links
 *
 * Reference: Stephen H. Hall, "Advanced Signal Integrity" (2009) — Chapters 9-10
 * Reference: Howard Johnson, "High-Speed Signal Propagation" (2003) — Chapter 6
 *
 * L1: Differential impedance, common-mode, odd/even mode
 * L2: Differential pair routing rules, skew management
 * L3: Mixed-mode S-parameters, mode conversion
 * L6: LVDS, CML, LVPECL signaling standards
 * L7: PCIe, USB 3.x, HDMI differential link analysis
 */

#ifndef SI_DIFFERENTIAL_H
#define SI_DIFFERENTIAL_H

#include <complex.h>
#include "si_transmission.h"

/* ============================================================================
 * L1: Differential Pair Coupling Parameters
 *
 * Knowledge point: A differential pair has two coupled transmission lines.
 * The coupling is characterized by:
 *   - Odd-mode impedance Z_odd: impedance of each line when driven differentially
 *   - Even-mode impedance Z_even: impedance when driven in common-mode
 *   - Differential impedance Z_diff = 2 * Z_odd
 *   - Common-mode impedance Z_comm = Z_even / 2
 *   - Coupling coefficient k = (Z_even - Z_odd) / (Z_even + Z_odd)
 * ============================================================================ */

typedef struct {
    double z_diff_ohm;             /**< Differential impedance (Ohms) */
    double z_comm_ohm;             /**< Common-mode impedance (Ohms) */
    double z_odd_ohm;              /**< Odd-mode impedance (Ohms) */
    double z_even_ohm;             /**< Even-mode impedance (Ohms) */
    double coupling_coefficient;   /**< Coupling coefficient k */
    double differential_delay_ps;  /**< Differential propagation delay (ps) */
    double common_mode_delay_ps;   /**< Common-mode propagation delay (ps) */
    double phase_velocity_odd_mps; /**< Odd-mode phase velocity (m/s) */
    double phase_velocity_even_mps;/**< Even-mode phase velocity (m/s) */
} si_diff_pair_params_t;

/**
 * Compute differential pair parameters from coupled line geometry.
 * Uses edge-coupled microstrip or stripline formulas.
 *
 * @param w Width (um)
 * @param s Edge-to-edge spacing (um)
 * @param h Dielectric height (um)
 * @param t Copper thickness (um)
 * @param er Dielectric constant
 * @param tl_type SI_TL_EDGE_COUPLED_MICROSTRIP or _STRIPLINE
 * @param params Output diff pair parameters
 * @return 0 on success
 */
int si_diff_pair_compute(double w, double s, double h, double t,
                          double er, si_tl_type_t tl_type,
                          si_diff_pair_params_t *params);

/* ============================================================================
 * L2: Differential Pair Skew
 *
 * Knowledge point: Intra-pair skew is the arrival time difference between
 * the P and N signals of a differential pair. Skew converts differential
 * signal to common-mode noise, increasing EMI.
 *
 * For a skew of t_skew and edge rate tr:
 *   V_common_peak ~ V_diff * (t_skew / tr) * 0.5
 *
 * Standards specify max intra-pair skew:
 *   PCIe 5.0: < 8 ps (TX package), < 6 ps (RX package)
 *   USB 3.2: < 15 ps
 *   HDMI 2.1: < 0.4 * UI at max rate (~5 ps for 48 Gbps)
 * ============================================================================ */

typedef struct {
    double intra_pair_skew_ps;     /**< Intra-pair skew (ps) */
    double inter_pair_skew_ps;     /**< Inter-pair skew (ps) */
    double differential_to_common_mv; /**< CM voltage due to skew (mV) */
    double signal_loss_percent;    /**< Signal degradation due to skew (%) */
    int    in_compliance;          /**< 1 if meets standard spec */
} si_skew_analysis_t;

/**
 * Analyze the impact of intra-pair skew on signal quality.
 * V_CM = V_diff * skew/tr * 0.5
 * Signal_loss% = (1 - cos(pi * skew / UI)) * 100
 *
 * @param skew_ps Intra-pair skew (ps)
 * @param rise_time_ps Rise time (ps)
 * @param v_diff_swing Differential voltage swing (V)
 * @param ui_ps Unit interval (ps)
 * @return Skew analysis results
 */
si_skew_analysis_t si_analyze_skew(double skew_ps, double rise_time_ps,
                                    double v_diff_swing, double ui_ps);

/* ============================================================================
 * L6: Differential Signaling Standards
 *
 * Knowledge point: Common differential signaling standards and their
 * electrical specifications.
 * ============================================================================ */

typedef enum {
    SI_DIFF_STD_LVDS = 0,          /**< TIA/EIA-644 LVDS */
    SI_DIFF_STD_CML,               /**< Current Mode Logic */
    SI_DIFF_STD_LVPECL,            /**< Low-Voltage PECL */
    SI_DIFF_STD_HCSL,              /**< High-speed Current Steering Logic */
    SI_DIFF_STD_RSDS,              /**< Reduced Swing Differential Signaling */
    SI_DIFF_STD_MLVDS,             /**< Multipoint LVDS (TIA/EIA-899) */
    SI_DIFF_STD_SUBLVDS,           /**< Sub-LVDS (< 200mV swing) */
    SI_DIFF_STD_PCIe,              /**< PCI Express (Gen1-5) */
    SI_DIFF_STD_USB3,              /**< USB 3.x SuperSpeed */
    SI_DIFF_STD_XAUI               /**< 10 Gigabit Attachment Unit Interface */
} si_diff_standard_t;

typedef struct {
    si_diff_standard_t standard;
    double v_od_typical_mv;        /**< Typical differential output voltage (mV) */
    double v_od_min_mv;            /**< Minimum V_OD (mV) */
    double v_od_max_mv;            /**< Maximum V_OD (mV) */
    double v_ocm_v;                /**< Output common-mode voltage (V) */
    double z_diff_ohm;             /**< Differential impedance (Ohms) */
    double termination_ohm;        /**< Recommended termination (Ohms) */
    double max_data_rate_gbps;     /**< Maximum data rate (Gbps) */
    double max_skew_ps;            /**< Max allowed intra-pair skew (ps) */
    const char *description;
} si_diff_standard_spec_t;

/**
 * Get the specifications for a differential signaling standard.
 * @param std Standard identifier
 * @return Pointer to constant specification structure
 */
const si_diff_standard_spec_t *si_diff_standard_lookup(si_diff_standard_t std);

/* ============================================================================
 * L6: LVDS Driver and Receiver Analysis
 *
 * LVDS: 3.5 mA current source, 100 Ohm termination => 350 mV swing
 * Common mode: 1.2V typical
 * ============================================================================ */

typedef struct {
    double driver_current_ma;      /**< Driver current source (mA) */
    double termination_resistance_ohm; /**< Termination resistor (Ohms) */
    double differential_voltage_mv;  /**< Resulting V_OD (mV) */
    double common_mode_voltage_v;    /**< Common mode voltage (V) */
    double power_consumption_mw;     /**< DC power consumption (mW) */
    double noise_margin_mv;          /**< Receiver noise margin (mV) */
} si_lvds_link_t;

/**
 * Compute LVDS link electrical parameters.
 * V_OD = I_driver * R_term
 * P = Vdd * I_driver (for both P and N paths)
 *
 * @param driver_current_ma Driver current (mA)
 * @param r_term Termination resistance (Ohms)
 * @param vdd Supply voltage (V)
 * @param receiver_threshold_mv Receiver sensitivity (mV)
 * @return LVDS link analysis
 */
si_lvds_link_t si_lvds_analyze(double driver_current_ma, double r_term,
                                double vdd, double receiver_threshold_mv);

/* ============================================================================
 * L6: Differential Channel Attenuation Budget
 *
 * Knowledge point: At high data rates, the differential channel has
 * frequency-dependent loss that must be budgeted against the available
 * link margin. Key loss components:
 *   - Dielectric loss (proportional to frequency)
 *   - Conductor loss (proportional to sqrt(frequency))
 *   - Connector/via loss
 *   - Package loss
 * ============================================================================ */

typedef struct {
    double freq_hz;                /**< Frequency (Hz) */
    double total_loss_db;          /**< Total insertion loss (dB) */
    double dielectric_loss_db;     /**< Dielectric loss component (dB) */
    double conductor_loss_db;      /**< Conductor loss component (dB) */
    double connector_loss_db;      /**< Connector/via loss (dB) */
    double reflection_loss_db;     /**< Loss due to impedance mismatch (dB) */
    double crosstalk_noise_db;     /**< Crosstalk as equivalent loss (dB) */
    double available_budget_db;    /**< Link budget remaining (dB) */
} si_link_budget_t;

/**
 * Compute a differential link loss budget.
 * Total loss = dielectric + conductor + connector + reflection
 * Available budget = TX swing - RX sensitivity - total loss
 *
 * @param geom TL geometry
 * @param length_m Trace length (m)
 * @param freq_hz Frequency of interest (Hz)
 * @param connector_loss_db Connector loss (dB)
 * @param tx_swing_dbm Transmitter power (dBm into Zo)
 * @param rx_sensitivity_dbm Receiver sensitivity (dBm)
 * @return Link budget analysis
 */
si_link_budget_t si_differential_link_budget(const si_tl_geometry_t *geom,
                                              double length_m, double freq_hz,
                                              double connector_loss_db,
                                              double tx_swing_dbm,
                                              double rx_sensitivity_dbm);

/* ============================================================================
 * L3: Differential Time-Domain Reflection (TDR)
 *
 * Knowledge point: Differential TDR sends complementary steps on the P
 * and N lines. The differential impedance profile is obtained from the
 * differential reflected voltage.
 * ============================================================================ */

/**
 * Compute differential TDR impedance from reflected waveforms.
 * Z_diff(t) = 2*Z0 * (V_inc_diff + V_ref_diff(t)) / (V_inc_diff - V_ref_diff(t))
 *
 * @param v_ref_p Reflected voltage on P line (V)
 * @param v_ref_n Reflected voltage on N line (V)
 * @param v_inc_p Incident voltage on P line (V)
 * @param v_inc_n Incident voltage on N line (V)
 * @param z0 Single-ended reference impedance (Ohms)
 * @param n Number of time samples
 * @param z_diff Output differential impedance profile (Ohms)
 */
void si_differential_tdr(const double *v_ref_p, const double *v_ref_n,
                          double v_inc_p, double v_inc_n,
                          double z0, int n, double *z_diff);

/**
 * Detect differential impedance violations.
 * Returns positions where Z_diff deviates beyond tolerance from target.
 *
 * @param z_diff Differential impedance profile (Ohms)
 * @param time_ps Time axis (ps)
 * @param n Number of samples
 * @param z_target Target diff impedance (Ohms)
 * @param tolerance_percent Allowed tolerance (%)
 * @param violation_positions_ps Output violation positions (ps)
 * @param max_violations Max violations to report
 * @return Number of violations found
 */
int si_differential_impedance_check(const double *z_diff,
                                     const double *time_ps, int n,
                                     double z_target, double tolerance_percent,
                                     double *violation_positions_ps,
                                     int max_violations);

/* ============================================================================
 * L8: Differential Via Optimization
 *
 * Knowledge point: Vias in differential pairs create impedance
 * discontinuities and mode conversion. Key design parameters:
 *   - Anti-pad diameter: larger = less capacitance
 *   - Via barrel diameter
 *   - Via stub length (back-drilling removes stubs)
 *   - Ground via placement (return path continuity)
 * ============================================================================ */

typedef struct {
    double via_diameter_mm;        /**< Finished via barrel diameter (mm) */
    double via_pad_diameter_mm;    /**< Via capture pad diameter (mm) */
    double antipad_diameter_mm;    /**< Anti-pad clearance diameter (mm) */
    double pair_pitch_mm;          /**< P-to-N via center spacing (mm) */
    double stub_length_mm;         /**< Via stub length (mm, 0 if back-drilled) */
    double total_length_mm;        /**< Total via length (mm) */
    int    num_ground_vias;        /**< Number of adjacent ground return vias */
    double ground_via_distance_mm; /**< Distance to nearest ground via (mm) */
} si_diff_via_params_t;

/**
 * Estimate differential via impedance and stub resonance.
 *
 * @param params Via parameters
 * @param er Dielectric constant of PCB
 * @param z_diff_out Output: estimated differential impedance (Ohms)
 * @param stub_freq_ghz_out Output: stub quarter-wave resonance freq (GHz)
 */
void si_diff_via_analyze(const si_diff_via_params_t *params, double er,
                          double *z_diff_out, double *stub_freq_ghz_out);

#endif /* SI_DIFFERENTIAL_H */
