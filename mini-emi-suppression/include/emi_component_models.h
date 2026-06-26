/*
 * emi_component_models.h - EMI Suppression Component Models (L2-L5)
 *
 * Physics-based models for all EMI suppression components:
 *   - Ferrite bead: frequency-dependent R+jX model with saturation
 *   - Common-mode choke: CM/DM inductance split, leakage, inter-winding C
 *   - X and Y safety capacitors: voltage ratings, failure modes
 *   - DM inductors: saturation current, core loss models
 *   - Component parasitics and self-resonance
 *   - Component selection algorithms based on target frequency
 *
 * Reference: Ott (2009) Ch.11 (Ferrite Beads), Ch.13 (Capacitors, Inductors)
 *            Paul (2006) Ch.5.6, Ch.8.5
 *            TDK / Murata / Wurth Elektronik application notes
 *
 * Course: MIT 6.630 EM Waves / Berkeley EE117 EM
 *         Illinois ECE 451 EM / Michigan EECS 411 Microwave
 */
#ifndef EMI_COMPONENT_MODELS_H
#define EMI_COMPONENT_MODELS_H

#include "emi_suppression_basis.h"

/* ===================================================================
 * L2-L3: Ferrite Bead Impedance Model (Ott Ch.11)
 *
 * Ferrite beads are lossy inductors: at low frequency they are
 * inductive (Z proportional to f), at high frequency they become
 * resistive (Z approaches constant), and above SRF they become
 * capacitive.
 *
 * The impedance magnitude model:
 *   |Z(f)| = |R(f) + j*X(f)|
 * where R(f) dominates above the crossover frequency.
 * =================================================================== */

/**
 * Compute ferrite bead impedance magnitude at given frequency.
 *
 * Simplified model: |Z(f)| = |Z_100M| * sqrt(f/100MHz) for f < f_cross
 *                          = |Z_100M| for f_cross < f < SRF
 *                          = |Z_100M| * (SRF/f)^2 for f > SRF
 *
 * More accurate small-signal model including parasitics:
 *   Z_total = (R_dc + jwL_par) || (1/(jwC_par))
 */
double emi_ferrite_impedance_at_freq(const emi_ferrite_bead_t *bead,
    emi_freq_t f_hz);

/**
 * Compute ferrite bead impedance at multiple frequencies.
 * Populates an impedance curve structure.
 */
int emi_ferrite_impedance_sweep(const emi_ferrite_bead_t *bead,
    emi_freq_t f_start_hz, emi_freq_t f_stop_hz, int n_points,
    emi_impedance_curve_t *curve_out);

/**
 * Estimate insertion loss provided by a ferrite bead on a line
 * with given source and load impedance.
 *
 * IL = 20 * log10(1 + Z_bead / (Z_source + Z_load))
 *
 * This is the fundamental equation for ferrite bead effectiveness.
 * A ferrite bead is most effective when Z_source + Z_load is small
 * (i.e., low-impedance circuits).
 */
double emi_ferrite_insertion_loss(const emi_ferrite_bead_t *bead,
    emi_freq_t f_hz, emi_impedance_t Z_source_ohm,
    emi_impedance_t Z_load_ohm);

/**
 * Select optimal ferrite bead for target noise frequency.
 *
 * Selection criteria:
 *   1. Z_bead @ f_target must exceed Z_target_ohm
 *   2. I_rated must exceed I_operating
 *   3. f_target should be below SRF for maximum effectiveness
 *   4. Ni-Zn preferred for > 10 MHz, Mn-Zn for < 10 MHz
 *
 * Returns material recommendation and target impedance.
 */
emi_ferrite_material_t emi_ferrite_select_material(emi_freq_t f_noise_hz);

/**
 * Estimate required ferrite bead impedance for target attenuation.
 * |Z_bead| >= (10^(IL_target/20) - 1) * (Z_source + Z_load)
 * Reference: Ott (2009) Ch.11, Eq. 11.1
 */
double emi_ferrite_required_Z(emi_loss_db_t IL_target_dB,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm);

/* ===================================================================
 * L2-L3: Common-Mode Choke Model (Ott Ch.11.5)
 *
 * A CM choke provides high impedance for common-mode currents
 * (windings in same direction) while presenting low impedance
 * to differential-mode currents (magnetic flux cancellation).
 *
 * Key parameters:
 *   L_cm: CM inductance (typically 0.1-100 mH)
 *   L_leakage: DM inductance, approx 0.5-2% of L_cm
 *   C_interwinding: limits HF performance (SRF)
 * =================================================================== */

/**
 * CM choke impedance for common-mode signal at frequency f.
 * Z_cm(f) = jwL_cm || R_winding  (simplified, before SRF)
 * Above SRF, the inter-winding capacitance dominates.
 */
double emi_cm_choke_Z_cm(const emi_cm_choke_t *choke, emi_freq_t f_hz);

/**
 * CM choke impedance for differential-mode signal.
 * Z_dm(f) = jwL_leakage (much lower than Z_cm)
 * This low DM impedance is what makes CM chokes practical —
 * the desired signal passes through with minimal attenuation.
 */
double emi_cm_choke_Z_dm(const emi_cm_choke_t *choke, emi_freq_t f_hz);

/**
 * CM insertion loss provided by a CM choke.
 * IL_cm = 20 * log10(1 + Z_cm / (Z_source_cm + Z_load_cm))
 *
 * CM impedance of source/load is typically the stray capacitance
 * to ground, which is high-impedance (kohm range). This means
 * the CM choke must have very high impedance (typically > 1 kohm)
 * to be effective.
 */
double emi_cm_choke_IL_cm(const emi_cm_choke_t *choke, emi_freq_t f_hz,
    emi_impedance_t Z_source_cm_ohm, emi_impedance_t Z_load_cm_ohm);

/**
 * DM insertion loss from leakage inductance.
 * IL_dm = 20 * log10(1 + Z_dm / (Z_source_dm + Z_load_dm))
 * This is usually an undesirable side effect — we want the DM signal
 * to pass through unattenuated.
 */
double emi_cm_choke_IL_dm(const emi_cm_choke_t *choke, emi_freq_t f_hz,
    emi_impedance_t Z_source_dm_ohm, emi_impedance_t Z_load_dm_ohm);

/**
 * Estimate required CM inductance for target CM attenuation at f_target.
 * L_cm_min = (Z_source_cm + Z_load_cm) * (10^(IL_target_dB/20) - 1) / (2*pi*f_target)
 */
double emi_cm_choke_required_L(emi_loss_db_t IL_target_dB, emi_freq_t f_target_hz,
    emi_impedance_t Z_source_cm_ohm, emi_impedance_t Z_load_cm_ohm);

/* ===================================================================
 * L2-L3: Capacitor Models for EMI Filtering (Ott Ch.13)
 *
 * Real capacitors have parasitic inductance (ESL) and resistance (ESR).
 * The self-resonant frequency (SRF) is where |Xc| = |Xl| —
 * above SRF, the capacitor behaves as an inductor.
 * =================================================================== */

/**
 * Compute effective impedance of a real capacitor at frequency f.
 * Z_cap = ESR + j*(2*pi*f*ESL - 1/(2*pi*f*C))
 *
 * At f < SRF: capacitive (negative reactance dominates)
 * At f = SRF: purely resistive (Z = ESR, minimum impedance)
 * At f > SRF: inductive (positive reactance dominates)
 */
double emi_capacitor_impedance(emi_freq_t f_hz, emi_capacitance_t C_F,
    double ESR_ohm, double ESL_H);

/**
 * Compute the SRF of a real capacitor.
 * SRF = 1 / (2*pi*sqrt(ESL * C))
 */
double emi_capacitor_SRF(emi_capacitance_t C_F, double ESL_H);

/**
 * Maximum effective frequency for a capacitor used as EMI filter.
 * Rule of thumb: f_max = SRF / 3
 * Beyond this, the capacitor's ESL makes it ineffective.
 */
double emi_capacitor_max_effective_freq(emi_capacitance_t C_F, double ESL_H);

/**
 * Estimate ESL from capacitor package type.
 * Typical values:
 *   0402: ~0.4 nH,  0603: ~0.6 nH,  0805: ~0.8 nH
 *   1206: ~1.0 nH,  1210: ~1.2 nH,  Through-hole: ~2-5 nH
 */
double emi_capacitor_ESL_estimate(int package_code);

/**
 * Estimate ESR from capacitor dielectric type and capacitance.
 */
double emi_capacitor_ESR_estimate(emi_capacitance_t C_F,
    emi_dielectric_type_t dielectric);

/**
 * X-capacitor selection: across the line, must fail open.
 * Rated for 250-275 VAC, withstanding 2.5-4 kV impulse.
 * Typical values: 0.1-2.2 uF for EMI filtering.
 */
int emi_x_capacitor_validate(emi_capacitance_t C_F, emi_voltage_t V_line_VAC);

/**
 * Y-capacitor selection: line to ground, must fail short-safe.
 * Limited by leakage current: I_leak = 2*pi*f*C*V_line.
 * Safety limit: I_leak < 0.5 mA for Class I, < 0.25 mA for Class II.
 * Typical Y-cap values: 1-4.7 nF (Class Y2), 4.7-22 nF (Class Y1).
 */
int emi_y_capacitor_validate(emi_capacitance_t C_F, emi_voltage_t V_line_VAC,
    double *leakage_current_mA_out);

/* ===================================================================
 * L5: Component Selection Algorithms
 * =================================================================== */

/**
 * Select the most appropriate EMI suppression topology based on:
 *   1. Noise mode (DM vs CM dominant)
 *   2. Source/load impedance ratios
 *   3. Required attenuation
 *   4. Frequency range
 *
 * Decision matrix:
 *   High Z_source, High Z_load => PI filter (C-L-C)
 *   Low Z_source, Low Z_load  => T filter (L-C-L)
 *   Mixed Z_source/load       => LC filter + ferrite bead
 *   CM dominant               => CM choke + Y-caps
 */
emi_filter_topology_t emi_select_topology(emi_noise_mode_t dominant_mode,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm,
    emi_freq_t f_noise_hz);

/**
 * Design complete EMI suppression system for given requirements.
 * Populates all suppression element parameters and component values.
 *
 * This is the top-level design function that integrates:
 *   - Noise mode analysis => CM choke selection
 *   - Frequency analysis => ferrite bead selection
 *   - Attenuation requirements => filter synthesis
 *   - Safety validation => X/Y capacitor verification
 *
 * Returns 0 on success, negative on failure.
 */
int emi_design_suppression_system(const emi_emission_spectrum_t *noise,
    emi_loss_db_t target_attenuation_dB,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm,
    emi_suppression_system_t *system_out);

/**
 * Estimate total insertion loss of a complete suppression system.
 * Cascaded IL (dB) is approximately additive:
 *   IL_total = IL_ferrite + IL_cm_choke + IL_filter
 * (Simplified — in practice, source/load interactions modify this.)
 */
double emi_system_total_IL(const emi_suppression_system_t *system,
    emi_freq_t f_hz, emi_impedance_t Z_source_ohm,
    emi_impedance_t Z_load_ohm);

#endif /* EMI_COMPONENT_MODELS_H */
