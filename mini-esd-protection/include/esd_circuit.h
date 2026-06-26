#ifndef ESD_CIRCUIT_H
#define ESD_CIRCUIT_H
#include "esd_protection.h"
#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * ESD Protection Circuit Design & Analysis
 * Reference: Paul (2006) Ch. 15, Ott (2009) Ch. 15, IEC 61000-4-2
 * ========================================================================= */

/* =========================================================================
 * L2: Protection Circuit Topologies
 * ========================================================================= */

/**
 * @brief Compute the transfer impedance of a single-stage TVS clamp
 *
 * Z_transfer(f) = R_dyn || (1/(jωC_j))  in breakdown region
 * Above V_BR: R_dyn dominates. Below V_BR: C_j dominates.
 *
 * This determines how much ESD energy passes through to the protected circuit.
 *
 * @param frequency    Frequency (Hz)
 * @param r_dynamic    Dynamic resistance (ohm)
 * @param c_junction   Junction capacitance (F)
 * @return             Magnitude of transfer impedance (ohm)
 */
double esd_transfer_impedance(double frequency, double r_dynamic,
                               double c_junction);

/**
 * @brief Voltage division in ESD protection path
 *
 * V_protected = V_esd * Z_protection / (Z_source + Z_protection)
 * Z_protection = R_dyn at ESD frequencies for TVS in breakdown
 *
 * @param v_esd            ESD source voltage (V)
 * @param z_source         Source impedance magnitude (ohm)
 * @param z_protection     Protection impedance magnitude (ohm)
 * @return                 Voltage at protected node (V)
 */
double esd_voltage_division(double v_esd, double z_source, double z_protection);

/* =========================================================================
 * L2: Two-Stage Protection
 * ========================================================================= */

/**
 * @brief Compute optimal decoupling impedance for two-stage protection
 *
 * The decoupling element (R or L or ferrite bead) provides isolation between
 * primary (coarse) and secondary (fine) protection stages.
 *
 * Required: Z_decoup @ f_esd >> R_dyn_secondary
 *
 * For R decoupling: R_decoup = V_primary_clamp / I_pp_secondary
 * For L decoupling: L_decoup = R_decoup / (2π * f_esd)
 *
 * f_esd = 0.35 / t_rise
 *
 * @param v_primary_clamp    Primary stage clamp voltage (V)
 * @param i_pp_secondary     Secondary stage peak current rating (A)
 * @param t_rise             ESD rise time (s)
 * @param r_decoup           Output: recommended decoupling resistance (ohm)
 * @param l_decoup           Output: recommended decoupling inductance (H)
 * @return                   0 on success, -1 if infeasible
 */
int esd_two_stage_decoupling(double v_primary_clamp, double i_pp_secondary,
                              double t_rise, double *r_decoup, double *l_decoup);

/**
 * @brief Compute residual energy after two-stage protection
 *
 * E_residual ≈ ½ * C_j_secondary * V_sec_clamp²
 * This should be well below the ESD failure threshold of the protected IC.
 *
 * @param c_j_secondary      Secondary stage capacitance (F)
 * @param v_sec_clamp        Secondary clamp voltage (V)
 * @param ic_esd_threshold   IC ESD withstand voltage (V)
 * @param ic_input_cap       IC input capacitance (F)
 * @return                   Residual energy at IC input (J)
 */
double esd_two_stage_residual_energy(double c_j_secondary, double v_sec_clamp,
                                      double ic_esd_threshold, double ic_input_cap);

/* =========================================================================
 * L3: Pi-Filter ESD Protection
 * ========================================================================= */

/**
 * @brief Design pi-filter ESD protection (C-L-C)
 *
 * Input C: absorbs initial ESD charge (primary TVS)
 * Middle L: limits current slew rate dI/dt
 * Output C: provides secondary clamping (secondary TVS + IC parasitic)
 *
 * f_cutoff = 1 / (2π * √(L * C_total))
 * Choose f_cutoff between f_signal_max and f_esd_min
 *
 * @param f_signal_max    Maximum signal frequency (Hz)
 * @param z_line          Line impedance (ohm)
 * @param c_primary       Output: primary capacitor value (F)
 * @param l_series        Output: series inductor value (H)
 * @param c_secondary     Output: secondary capacitor value (F)
 * @return                0 on success
 */
int esd_pi_filter_design(double f_signal_max, double z_line,
                          double *c_primary, double *l_series,
                          double *c_secondary);

/**
 * @brief Compute pi-filter insertion loss at ESD frequencies
 *
 * IL(f) = 20 * log10(|V_with_filter| / |V_without_filter|)
 *
 * @param frequency        Frequency (Hz)
 * @param c_primary        Primary capacitance (F)
 * @param l_series         Series inductance (H)
 * @param c_secondary      Secondary capacitance (F)
 * @param z_source         Source impedance (ohm)
 * @param z_load           Load impedance (ohm)
 * @return                 Insertion loss (dB, negative = attenuation)
 */
double esd_pi_filter_insertion_loss(double frequency, double c_primary,
                                     double l_series, double c_secondary,
                                     double z_source, double z_load);

/* =========================================================================
 * L4: Kirchhoff Analysis of ESD Network
 * ========================================================================= */

/**
 * @brief Solve node voltages for an ESD protection network using
 * Modified Nodal Analysis (MNA)
 *
 * [G + C/dt] * V^{n+1} = I_source^{n+1} + [C/dt] * V^n
 *
 * For a 3-node network (source - primary - secondary - IC):
 *   [G11 G12 0  ] [V1]   [I_esd]
 *   [G21 G22 G23] [V2] = [0    ]
 *   [0   G32 G33] [V3]   [0    ]
 *
 * @param g_matrix       Conductance matrix (n x n), row-major (S)
 * @param c_matrix       Capacitance matrix (n x n), row-major (F)
 * @param i_source       Current source vector (A), length n
 * @param v_prev         Previous time-step voltages (V), length n
 * @param dt             Time step (s)
 * @param n              Number of nodes
 * @param v_new          Output: new node voltages (V), length n
 * @return               0 on success
 */
int esd_mna_solve_step(const double *g_matrix, const double *c_matrix,
                        const double *i_source, const double *v_prev,
                        double dt, size_t n, double *v_new);

/**
 * @brief Compute the required TVS power rating for a given ESD threat
 *
 * P_rating ≥ (V_clamp * I_peak * t_pulse) / (t_pulse + τ_thermal)
 *
 * For HBM: P_rating ≈ 1-10 W (peak) → 0.2-0.5 W continuous capable
 * For IEC 4 kV: P_rating ≈ 300 W peak for 60 ns
 *
 * @param v_clamp        Clamping voltage (V)
 * @param i_peak         Peak pulse current (A)
 * @param t_pulse        Effective pulse width (s)
 * @param tau_thermal    Thermal time constant (s, typically ~1 ms for SMD)
 * @return               Required peak power rating (W)
 */
double esd_tvs_power_rating(double v_clamp, double i_peak,
                             double t_pulse, double tau_thermal);

/* =========================================================================
 * L5: Rail Clamp Design
 * ========================================================================= */

/**
 * @brief Design a VDD-VSS active rail clamp
 *
 * Rail clamps provide ESD protection for the entire IC power grid.
 * Trigger: RC-triggered MOSFET clamp.
 *
 * RC time constant determines trigger speed:
 *   τ = R * C  (typically 0.1-1 μs, longer than ESD rise time)
 *
 * @param v_dd              Supply voltage (V)
 * @param v_trigger_target  Target trigger voltage (V)
 * @param clamp_width       Clamp MOSFET total width (m)
 * @param r_rc              Output: RC resistor value (ohm)
 * @param c_rc              Output: RC capacitor value (F)
 * @return                  0 on success
 */
int esd_rail_clamp_design(double v_dd, double v_trigger_target,
                           double clamp_width, double *r_rc, double *c_rc);

/**
 * @brief Compute rail clamp on-resistance
 *
 * R_on = 1 / (μ_n * C_ox * (W/L) * (V_gs - V_th))
 *
 * @param mobility          Electron mobility (cm²/V·s)
 * @param cox               Gate oxide capacitance per area (F/cm²)
 * @param w_over_l          Width/Length ratio
 * @param v_gs              Gate-source voltage (V)
 * @param v_th              Threshold voltage (V)
 * @return                  On-resistance (ohm)
 */
double esd_rail_clamp_on_resistance(double mobility, double cox,
                                     double w_over_l, double v_gs, double v_th);

/**
 * @brief Compute ESD current sharing in multi-finger layout
 *
 * Not all fingers turn on simultaneously due to parasitic ballasting.
 * I_uniform = I_total / N_fingers
 * I_actual = I_total / N_effective  where N_effective < N_fingers
 *
 * Ballasting resistance improves current sharing.
 *
 * @param i_total           Total current (A)
 * @param n_fingers         Total number of fingers
 * @param r_ballast         Ballast resistance per finger (ohm)
 * @param v_th_variation    V_th mismatch between fingers (V)
 * @return                  Effective number of conducting fingers
 */
double esd_current_sharing_fingers(double i_total, int n_fingers,
                                    double r_ballast, double v_th_variation);

/* =========================================================================
 * L6: Complete Interface Protection Design
 * ========================================================================= */

/**
 * @brief Design complete ESD protection for a generic I/O interface
 *
 * Combines:
 *   1. TVS selection for clamping voltage
 *   2. Series impedance for current limiting
 *   3. Parasitic capacitance check for signal integrity
 *   4. PCB layout guidelines
 *
 * @param v_signal_max    Maximum signal voltage (V)
 * @param v_ic_max        IC maximum voltage (V)
 * @param data_rate       Data rate (bps)
 * @param esd_model       ESD threat model
 * @param esd_level       ESD test level (V)
 * @param z_line          Line impedance (ohm)
 * @param device          Output: recommended device
 * @param r_series        Output: recommended series R (ohm)
 * @return                0 if feasible, -1 if no solution
 */
int esd_complete_io_protection(double v_signal_max, double v_ic_max,
                                double data_rate, esd_model_t esd_model,
                                double esd_level, double z_line,
                                esd_device_params_t *device, double *r_series);

/**
 * @brief Compute the maximum data rate with given ESD protection
 *
 * The ESD protection capacitance + trace capacitance forms a low-pass filter.
 * Max data rate (NRZ): R_max ≈ 0.5 / t_rise_min
 * t_rise_min ≈ 2.2 * Z0 * C_total
 *
 * @param c_device        Protection device capacitance (F)
 * @param c_trace         PCB trace capacitance (F)
 * @param z_line          Line impedance (ohm)
 * @return                Maximum data rate (bps)
 */
double esd_max_data_rate(double c_device, double c_trace, double z_line);

#ifdef __cplusplus
}
#endif
#endif /* ESD_CIRCUIT_H */
