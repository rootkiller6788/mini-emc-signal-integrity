/*
 * emc_coupling.h - EMC Coupling Mechanisms (L2-L4)
 *
 * Analysis of all four fundamental coupling paths:
 *   - Capacitive (electric field) coupling
 *   - Inductive (magnetic field) coupling
 *   - Conductive (common impedance) coupling
 *   - Radiative (far-field) coupling
 *
 * Also covers:
 *   - Differential-mode vs Common-mode decomposition
 *   - Crosstalk: NEXT/FEXT on PCB traces
 *   - Ground loop analysis with multiple ground points
 *   - Cable coupling models (shielded/unshielded)
 *
 * Course: MIT 6.630 / Stanford EE247 / Illinois ECE 451 / Georgia Tech ECE 6350
 * Textbook: Paul (2006) Ch.4-5, 8; Ott (2009) Ch.3-4
 */
#ifndef EMC_COUPLING_H
#define EMC_COUPLING_H

#include "emc_basics.h"

/* ===================================================================
 * L2: Capacitive (Electric Field) Coupling
 * =================================================================== */

/**
 * Compute mutual capacitance between two parallel conductors.
 * For two cylindrical conductors of radius r, separation d, over ground plane at height h:
 *   Cm = (pi*e0*er) / arccosh(d/(2r))
 *
 * For PCB traces: Cm = 0.07 * er_eff * (t/h) * (w/d) (pF/cm), simplified
 *
 * Paul (2006) ?4.2.1
 *
 * @param length      conductor length (m)
 * @param separation  center-to-center separation (m)
 * @param radius      conductor radius or equivalent (m)
 * @param height      height above ground plane (m)
 * @param er          relative permittivity of medium
 * @return  mutual capacitance (F)
 */
double emc_mutual_capacitance_parallel_wires(emc_length_t length,
                                              emc_length_t separation,
                                              emc_length_t radius,
                                              emc_length_t height,
                                              double er);

/**
 * Compute the capacitively coupled noise voltage.
 * V_noise = V_source * j*omega*Cm*R_load / (1 + j*omega*Cm*R_load)
 *
 * For electrically short lines: V_noise ? V_source * 2*pi*f*Cm*R_load
 *
 * Paul (2006) ?4.2.2
 *
 * @param v_source   source voltage amplitude (V)
 * @param freq       frequency (Hz)
 * @param c_mutual   mutual capacitance (F)
 * @param r_load     victim load impedance (Ohm)
 * @return  coupled noise voltage magnitude (V)
 */
emc_voltage_t emc_capacitive_coupling_voltage(emc_voltage_t v_source,
                                               emc_frequency_t freq,
                                               double c_mutual,
                                               emc_impedance_t r_load);

/**
 * Compute the shielding factor for a capacitively coupled circuit
 * when a grounded shield is interposed between source and victim.
 *
 * S = 1 / (1 + (C_sg / C_m))  where C_sg is shield-to-ground capacitance
 *
 * @param c_mutual           mutual capacitance without shield (F)
 * @param c_shield_to_ground shield-to-ground capacitance (F)
 * @return  voltage reduction factor (0-1, lower = better shielding)
 */
double emc_capacitive_shield_factor(double c_mutual, double c_shield_to_ground);

/* ===================================================================
 * L2: Inductive (Magnetic Field) Coupling
 * =================================================================== */

/**
 * Compute mutual inductance between two parallel wire loops.
 *
 * For two parallel wires of length l, separation d:
 *   M ? (mu0*l/(2*pi)) * [ln(2l/d) - 1 + d/l]
 *
 * Simplified parallel-wire formula (l >> d):
 *   M ? (mu0*l/(2*pi)) * ln(2l/d - 1)
 *
 * Paul (2006) ?4.3.1
 *
 * @param length      wire length (m)
 * @param separation  wire-to-wire separation (m)
 * @return  mutual inductance (H)
 */
double emc_mutual_inductance_parallel_wires(emc_length_t length,
                                              emc_length_t separation);

/**
 * Compute the inductively coupled noise voltage.
 * V_noise = j*omega*M*I_source = 2*pi*f*M*I_source (magnitude)
 *
 * For a victim loop of area A_victim in a magnetic field B:
 * V_noise = omega * B * A_victim = 2*pi*f * B * A_victim
 *
 * Paul (2006) ?4.3.2
 *
 * @param i_source   source current (A)
 * @param freq       frequency (Hz)
 * @param m_mutual   mutual inductance (H)
 * @return  induced noise voltage magnitude (V)
 */
emc_voltage_t emc_inductive_coupling_voltage(emc_current_t i_source,
                                              emc_frequency_t freq,
                                              double m_mutual);

/**
 * Compute magnetically induced voltage in a loop from a time-varying B field.
 * V = A_loop * dB/dt  (Faraday law for small loops)
 * For sinusoidal: V = omega * A_loop * B_peak
 *
 * @param freq       frequency (Hz)
 * @param b_peak     peak magnetic flux density (T)
 * @param area_loop  loop area (m^2)
 * @return  induced voltage magnitude (V)
 */
emc_voltage_t emc_loop_induced_voltage(emc_frequency_t freq,
                                        emc_flux_density_b_t b_peak,
                                        double area_loop);

/**
 * Compute the shielding effectiveness of a non-magnetic conductive shield
 * against magnetic field coupling via eddy-current cancellation.
 *
 * For a cylindrical shield:
 * SE_H = 20*log10(1 + sigma*t*pi*f*mu0*D/2)  where D = diameter
 *
 * @param conductivity   material conductivity (S/m)
 * @param thickness      shield thickness (m)
 * @param freq           frequency (Hz)
 * @param diameter       shield diameter (m)
 * @return  magnetic field shielding effectiveness (dB)
 */
emc_db_t emc_magnetic_shield_effectiveness_eddy(double conductivity,
                                                  double thickness,
                                                  emc_frequency_t freq,
                                                  double diameter);

/* ===================================================================
 * L2: Conductive (Common Impedance) Coupling
 * =================================================================== */

/**
 * Compute the common impedance coupling voltage.
 * V = I1*Z_common + I2*Z_common + ...
 *
 * @param currents    array of currents sharing the impedance (A)
 * @param num_currents number of current sources
 * @param z_common     common impedance magnitude (Ohm)
 * @return  total noise voltage (V)
 */
emc_voltage_t emc_conductive_coupling_voltage(const emc_current_t *currents,
                                               int num_currents,
                                               emc_impedance_t z_common);

/**
 * Compute PCB trace impedance (simplified microstrip model).
 * Z0 = (87 / sqrt(er + 1.41)) * ln(5.98*h / (0.8*w + t))
 *
 * IPC-2141 formula for microstrip.
 *
 * @param er   relative permittivity of substrate (FR4 ? 4.5)
 * @param h    substrate height (mm)
 * @param w    trace width (mm)
 * @param t    trace thickness (mm)
 * @return  characteristic impedance (Ohm)
 */
emc_impedance_t emc_microstrip_impedance(double er, double h, double w, double t);

/**
 * Compute PCB trace resistance (DC + AC skin effect).
 * R_ac = R_dc * (1 + (f / f_skin))  for approximate skin effect
 * f_skin = rho / (pi * mu0 * t^2) ? frequency where skin depth = thickness
 *
 * @param resistivity   conductor resistivity (Ohm-m), Cu = 1.68e-8
 * @param length        trace length (m)
 * @param width         trace width (m)
 * @param thickness     trace thickness (m)
 * @param freq          frequency (Hz)
 * @return  AC resistance (Ohm)
 */
emc_impedance_t emc_trace_ac_resistance(double resistivity,
                                         emc_length_t length,
                                         double width,
                                         double thickness,
                                         emc_frequency_t freq);

/**
 * Compute PCB trace inductance (microstrip).
 * L ? 5.08 * h * ln(2*h/(w+t) + 0.5)  (nH/cm)
 *
 * @param h    substrate height (mm)
 * @param w    trace width (mm)
 * @param t    trace thickness (mm)
 * @param length trace length (cm)
 * @return  inductance (H)
 */
double emc_trace_inductance(double h, double w, double t, double length);

/**
 * Compute ground bounce / simultaneous switching noise (SSN).
 * V_gb = L_eff * N * (dI/dt)
 * where L_eff is effective lead inductance, N is number of simultaneously
 * switching drivers, dI/dt is the current slew rate per driver.
 *
 * @param l_eff       effective inductance (H)
 * @param n_switching number of simultaneously switching outputs
 * @param di_dt       current slew rate per driver (A/s)
 * @return  ground bounce voltage (V)
 */
emc_voltage_t emc_ground_bounce_voltage(double l_eff,
                                         int n_switching,
                                         double di_dt);

/* ===================================================================
 * L2-L3: Differential Mode / Common Mode Decomposition
 * =================================================================== */

/**
 * Decompose two measured currents into differential-mode and common-mode.
 * I_dm = (I1 - I2) / 2
 * I_cm = (I1 + I2) / 2
 *
 * Paul (2006) ?5.2
 *
 * @param i1    current on conductor 1 (A)
 * @param i2    current on conductor 2 (A)
 * @param i_dm  output: differential-mode current (A)
 * @param i_cm  output: common-mode current (A)
 */
void emc_dm_cm_decompose_current(emc_current_t i1, emc_current_t i2,
                                  emc_current_t *i_dm, emc_current_t *i_cm);

/**
 * Decompose two measured voltages into differential-mode and common-mode.
 * V_dm = V1 - V2
 * V_cm = (V1 + V2) / 2
 *
 * @param v1    voltage on conductor 1 (V)
 * @param v2    voltage on conductor 2 (V)
 * @param v_dm  output: differential-mode voltage (V)
 * @param v_cm  output: common-mode voltage (V)
 */
void emc_dm_cm_decompose_voltage(emc_voltage_t v1, emc_voltage_t v2,
                                  emc_voltage_t *v_dm, emc_voltage_t *v_cm);

/**
 * Compute common-mode radiation from a cable of length L.
 * Common-mode current radiates like a monopole/dipole.
 *
 * E_cm_max (V/m) = 1.257e-6 * f_MHz * L_m * I_cm / r
 * (simplified small-dipole far-field formula, Paul ?5.3.1)
 *
 * @param freq_mhz   frequency (MHz)
 * @param length_m   cable length (m)
 * @param i_cm       common-mode current (A)
 * @param distance_m measurement distance (m)
 * @return  far-field electric field strength (V/m)
 */
emc_field_e_t emc_cm_radiation_field(double freq_mhz,
                                      double length_m,
                                      emc_current_t i_cm,
                                      double distance_m);

/**
 * Compute differential-mode radiation from a small loop of area A.
 *
 * E_dm_max (V/m) = 2.632e-14 * f_MHz^2 * A_m2 * I_dm / r
 * (simplified small-loop far-field formula, Paul ?5.3.2)
 *
 * @param freq_mhz   frequency (MHz)
 * @param area_m2    loop area (m^2)
 * @param i_dm       differential-mode current (A)
 * @param distance_m measurement distance (m)
 * @return  far-field electric field strength (V/m)
 */
emc_field_e_t emc_dm_radiation_field(double freq_mhz,
                                      double area_m2,
                                      emc_current_t i_dm,
                                      double distance_m);

/* ===================================================================
 * L3-L4: Crosstalk on Transmission Lines (NEXT/FEXT)
 * =================================================================== */

/**
 * Crosstalk parameters for coupled transmission lines.
 * Weak coupling assumption (valid for most PCB traces).
 */
typedef struct {
    double l_self;       /* Self-inductance per unit length (H/m) */
    double l_mutual;     /* Mutual inductance per unit length (H/m) */
    double c_self;       /* Self-capacitance per unit length (F/m) */
    double c_mutual;     /* Mutual capacitance per unit length (F/m) */
    double z0;           /* Characteristic impedance (Ohm) */
    double velocity;     /* Propagation velocity (m/s) */
    emc_length_t length; /* Coupled length (m) */
} emc_crosstalk_params_t;

/**
 * Compute capacitive coupling coefficient for weak coupling.
 */
double emc_xtalk_capacitive_coefficient(const emc_crosstalk_params_t *p);

/**
 * Compute inductive coupling coefficient for weak coupling.
 */
double emc_xtalk_inductive_coefficient(const emc_crosstalk_params_t *p);

/**
 * Near-End Crosstalk (NEXT) for matched-termination, weak coupling.
 * V_NEXT(f) = V_s * j*omega * (K_L + K_C) * (1 - exp(-2*j*beta*l)) / (4*j*beta)
 *
 * Simplified envelope (worst-case):
 * V_NEXT_max = V_s * (1/4) * |K_L + K_C|
 *
 * @param p        crosstalk parameters
 * @param v_source source voltage amplitude (V)
 * @param freq     frequency (Hz)
 * @return  NEXT voltage magnitude at near end (V)
 */
emc_voltage_t emc_next_voltage_freq(const emc_crosstalk_params_t *p,
                                     emc_voltage_t v_source,
                                     emc_frequency_t freq);

/**
 * Far-End Crosstalk (FEXT) for matched-termination, weak coupling.
 * V_FEXT(f) = V_s * j*omega * (K_C - K_L) * l * exp(-j*beta*l) / (2*v)
 *
 * Simplified envelope:
 * V_FEXT_max = V_s * (1/2) * |K_C - K_L| * (l / v / tr)
 *
 * @param p        crosstalk parameters
 * @param v_source source voltage amplitude (V)
 * @param freq     frequency (Hz)
 * @return  FEXT voltage magnitude at far end (V)
 */
emc_voltage_t emc_fext_voltage_freq(const emc_crosstalk_params_t *p,
                                     emc_voltage_t v_source,
                                     emc_frequency_t freq);

/**
 * Crosstalk in dB relative to source.
 * NEXT_dB = 20*log10(V_NEXT / V_source)
 */
emc_db_t emc_next_db(const emc_crosstalk_params_t *p,
                      emc_voltage_t v_source,
                      emc_frequency_t freq);

/**
 * FEXT in dB relative to source.
 */
emc_db_t emc_fext_db(const emc_crosstalk_params_t *p,
                      emc_voltage_t v_source,
                      emc_frequency_t freq);

/* ===================================================================
 * L4: Radiative Coupling (Friis Transmission Equation)
 * =================================================================== */

/**
 * Free-space path loss (FSPL) between isotropic antennas.
 * FSPL_dB = 20*log10(d) + 20*log10(f_MHz) + 32.44
 *
 * @param distance_m   distance (m)
 * @param freq_mhz     frequency (MHz)
 * @return  path loss (dB)
 */
emc_db_t emc_free_space_path_loss(double distance_m, double freq_mhz);

/**
 * Received power using Friis transmission equation.
 * Pr = Pt * Gt * Gr * (lambda/(4*pi*d))^2
 *
 * @param pt_watts      transmit power (W)
 * @param gt_linear     transmit antenna gain (linear)
 * @param gr_linear     receive antenna gain (linear)
 * @param distance_m    distance (m)
 * @param freq_hz       frequency (Hz)
 * @return  received power (W)
 */
emc_power_t emc_friis_received_power(emc_power_t pt_watts,
                                       double gt_linear,
                                       double gr_linear,
                                       double distance_m,
                                       emc_frequency_t freq_hz);

/**
 * Estimate coupling between two small dipoles in near field.
 * This extends Friis equation into the near-field region using
 * the near-field correction factor.
 *
 * |E| ? (eta0 * I * l) / (2*pi*r^2)  for electric dipole (r < lambda/2pi)
 */
emc_field_e_t emc_near_field_electric_dipole(emc_current_t i,
                                              double dipole_length_m,
                                              double distance_m);

/**
 * Estimate coupling between two small loops in near field.
 * |H| ? (I * A) / (2*pi*r^3)  for magnetic dipole (loop, r < lambda/2pi)
 */
emc_field_h_t emc_near_field_magnetic_loop(emc_current_t i,
                                            double loop_area_m2,
                                            double distance_m);

#endif /* EMC_COUPLING_H */