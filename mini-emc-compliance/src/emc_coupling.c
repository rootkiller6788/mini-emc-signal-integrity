/**
 * @file emc_coupling.c
 * @brief EMI Coupling Mechanisms — Conductive, Capacitive, Inductive, Radiative
 *
 * Implements:
 *   - L1: Four coupling mechanism models
 *   - L3: Mutual C/M calculation (geometric formulas)
 *   - L3: Mutual inductance (parallel wires, coplanar loops)
 *   - L4: NEXT/FEXT crosstalk (coupled transmission-line theory)
 *   - L5: Separation/Shielding/Twisted-pair coupling reduction
 *
 * References:
 *   - Paul, C.R. "Introduction to EMC" Ch.5-6 (2006)
 *   - Ott, H.W. "EMC Engineering" Ch.2-3 (2009)
 *   - Paul, C.R. "Analysis of Multiconductor Transmission Lines" (2nd Ed, 2008)
 */

#include "emc_coupling.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L3: Conductive (Common Impedance) Coupling
 * ============================================================================
 *
 * The simplest coupling mechanism: two circuits share a conductor.
 * Ohm's Law applies: V_noise = I_aggressor * Z_common
 *
 * If Z_common is purely resistive (e.g., a ground bus):
 *   V_noise = I_aggressor * R_common
 *
 * If Z_common is inductive (e.g., a PCB trace at high frequency):
 *   V_noise = I_aggressor * j*omega*L_common
 *
 * The victim circuit sees this noise superimposed on its signal.
 * The coupling transfer ratio tells how much of the aggressor''s
 * current-driven voltage appears across the victim load:
 *
 *   H_c = |Z_common| / |Z_victim|
 */

double emc_conductive_coupling_noise(const emc_conductive_coupling_t *params)
{
    if (!params || params->aggressor_current_a <= 0.0) return 0.0;

    double z_common_mag = sqrt(params->z_common_real * params->z_common_real +
                                params->z_common_imag * params->z_common_imag);

    return params->aggressor_current_a * z_common_mag;
}

double emc_conductive_transfer_ratio(const emc_conductive_coupling_t *params)
{
    if (!params) return 0.0;

    double z_common_mag = sqrt(params->z_common_real * params->z_common_real +
                                params->z_common_imag * params->z_common_imag);
    double z_victim_mag = sqrt(params->z_victim_real * params->z_victim_real +
                                params->z_victim_imag * params->z_victim_imag);

    if (z_victim_mag <= 0.0) return INFINITY;
    return z_common_mag / z_victim_mag;
}

/* ============================================================================
 * L3+L4: Capacitive (Electric-Field) Coupling
 * ============================================================================
 *
 * Mutual capacitance between two parallel conductors:
 *
 * For wires in free space (no ground plane):
 *   C_m = (pi * epsilon * L) / ln(d/a)  [F]
 *
 * Derivation (simplified):
 *   Two parallel cylindrical conductors of radius a, separated by
 *   center-to-center distance d, length L (L >> d >> a).
 *
 *   Potential difference: V = (q / (2*pi*epsilon*L)) * ln(d/a)
 *   Per-unit-length capacitance: C'' = (pi*epsilon) / ln(d/a)
 *   Total: C_m = C'' * L
 *
 * For conductor over ground plane:
 *   The ground plane creates an image charge, effectively doubling
 *   the capacitance (method of images).
 *   C_m_gnd ≈ (2*pi*epsilon*L) / ln(2h/a)
 *
 * Induced noise voltage (capacitive voltage divider):
 *   V_noise = V_source * |Z_c| / |Z_c + Z_load|
 *
 * where Z_c = 1/(j*omega*C_m) is the coupling impedance,
 * and Z_load is the victim''s load impedance.
 *
 * At low frequencies (omega*C_m*R_load << 1):
 *   V_noise ≈ V_source * omega*C_m*R_load  [6 dB/octave with frequency]
 *
 * At high frequencies (omega*C_m*R_load >> 1):
 *   V_noise ≈ V_source * C_m / (C_m + C_self)  [constant, capacitive divider]
 */

double emc_mutual_capacitance_wires(const emc_capacitive_coupling_t *params)
{
    if (!params || params->conductor_length_m <= 0.0 ||
        params->separation_m <= 0.0 || params->conductor_radius_m <= 0.0) {
        return 0.0;
    }

    double epsilon = EMC_EPSILON0_FPM * params->epsilon_r;
    double L = params->conductor_length_m;
    double d = params->separation_m;
    double a = params->conductor_radius_m;

    /* Guard: d must be > a for the formula to be valid */
    if (d <= a) return 0.0;

    return (M_PI * epsilon * L) / log(d / a);
}

double emc_mutual_capacitance_to_plane(const emc_capacitive_coupling_t *params)
{
    if (!params || params->conductor_length_m <= 0.0 ||
        params->height_above_ground_m <= 0.0 ||
        params->conductor_radius_m <= 0.0) {
        return 0.0;
    }

    double epsilon = EMC_EPSILON0_FPM * params->epsilon_r;
    double L = params->conductor_length_m;
    double h = params->height_above_ground_m;
    double a = params->conductor_radius_m;

    if (2.0 * h <= a) return 0.0;

    /* C ≈ (2*pi*epsilon*L) / ln(2h/a) */
    return (2.0 * M_PI * epsilon * L) / log(2.0 * h / a);
}

double emc_capacitive_coupling_noise(const emc_capacitive_coupling_t *params,
                                      double freq_hz)
{
    if (!params || params->source_voltage_v <= 0.0 || freq_hz <= 0.0) {
        return 0.0;
    }

    double c_m = emc_mutual_capacitance_wires(params);
    if (c_m <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * freq_hz;
    double z_c_mag = 1.0 / (omega * c_m);  /* |Z_Cm| */
    double r_load = params->victim_load_ohm;

    /* V_noise = V_source * R_load / |R_load + 1/(j*w*C_m)|
     *         = V_source * R_load / sqrt(R_load^2 + (1/(w*C_m))^2) */
    double denominator = sqrt(r_load * r_load + z_c_mag * z_c_mag);
    if (denominator <= 0.0) return params->source_voltage_v;

    return params->source_voltage_v * r_load / denominator;
}

double emc_capacitive_crosstalk_db(const emc_capacitive_coupling_t *params,
                                    double freq_hz)
{
    if (!params || params->source_voltage_v <= 0.0) return -DBL_MAX;

    double v_noise = emc_capacitive_coupling_noise(params, freq_hz);
    if (v_noise <= 0.0) return -DBL_MAX;

    return 20.0 * log10(v_noise / params->source_voltage_v);
}

/* ============================================================================
 * L3+L4: Inductive (Magnetic-Field) Coupling
 * ============================================================================
 *
 * Mutual inductance between two parallel wires:
 *
 *   M = (mu0*mu_r*L)/(2*pi) * ln(1 + (2h/d)^2)
 *
 * This formula comes from the flux linkage between two parallel
 * current filaments above a ground plane.
 *
 * For two coplanar circular loops (far from each other):
 *   M = (mu0*mu_r*A1*A2) / (2*pi*r^3)   [far-field approx]
 *
 * For coaxial loops on the same axis:
 *   M = (mu0*mu_r*A1*A2_equiv) / (2*pi*r^3)
 *
 * Induced open-circuit voltage:
 *   V_oc = j*omega*M*I_source
 *   |V_oc| = 2*pi*f * M * I_source
 *
 * Loaded voltage (voltage divider with load):
 *   V_load = V_oc * R_load / sqrt(R_load^2 + (omega*L_victim)^2)
 *
 * Reference: Paul Ch.6; Ott Ch.3
 */

double emc_mutual_inductance_wires(const emc_inductive_coupling_t *params)
{
    if (!params || params->conductor_length_m <= 0.0 ||
        params->separation_m <= 0.0) {
        return 0.0;
    }

    double L     = params->conductor_length_m;
    double d     = params->separation_m;
    double h     = params->height_above_ground_m;
    double mu    = EMC_MU0_HPM * params->mu_r;

    /* For two parallel wires in free space (without ground plane):
     * M = (mu*L/(2*pi)) * ln(1 + (2h/d)^2)
     *
     * With ground plane, the image currents modify the flux.
     * For EMC, the simplified formula gives adequate results.
     */
    double arg = 1.0 + (2.0 * h / d) * (2.0 * h / d);

    return (mu * L / (2.0 * M_PI)) * log(arg);
}

double emc_mutual_inductance_loops(const emc_inductive_loop_coupling_t *params)
{
    if (!params || params->separation_m <= 0.0) return 0.0;

    double mu = EMC_MU0_HPM * params->mu_r;
    double A1 = params->loop1_area_m2;
    double A2 = params->loop2_area_m2;
    double r  = params->separation_m;

    /* Far-field approximation: M = (mu*A1*A2)/(2*pi*r^3) */
    return (mu * A1 * A2) / (2.0 * M_PI * r * r * r);
}

double emc_inductive_coupling_noise(const emc_inductive_coupling_t *params,
                                     double freq_hz)
{
    if (!params || params->source_current_a <= 0.0 || freq_hz <= 0.0) {
        return 0.0;
    }

    double M = emc_mutual_inductance_wires(params);
    if (M <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * freq_hz;

    /* Open-circuit voltage from transformer action */
    double v_oc = omega * M * params->source_current_a;

    /* Loaded voltage: V_load = V_oc * R_load / sqrt(R_load^2 + (omega*L_v)^2)
     * For simplicity (no victim inductance parameter), assume
     * resistive load dominates: V_load ≈ V_oc (if R_load >> omega*L_victim) */
    double r_load = params->victim_load_ohm;
    if (r_load <= 0.0) return v_oc;

    /* Approximate: treat victim as purely resistive */
    return v_oc;
}

double emc_inductive_crosstalk_db(const emc_inductive_coupling_t *params,
                                   double freq_hz)
{
    if (!params || params->source_current_a <= 0.0) return -DBL_MAX;

    double v_noise = emc_inductive_coupling_noise(params, freq_hz);

    /* Reference: voltage across source''s own load */
    double v_ref = params->source_current_a * params->victim_load_ohm;
    if (v_ref <= 0.0) return -DBL_MAX;

    return 20.0 * log10(v_noise / v_ref);
}

/* ============================================================================
 * L4+L6: NEXT/FEXT — Near-End / Far-End Crosstalk
 * ============================================================================
 *
 * In coupled transmission lines, crosstalk has two components:
 *
 * NEXT (Near-End Crosstalk):
 *   - Measured at the near end of the victim line (same end as source)
 *   - For weakly-coupled, matched lines:
 *     NEXT_coeff = (1/4) * (L_m/L_self + C_m/C_self)
 *   - Bandwidth-limited by signal rise time
 *   - Saturation length: L_sat = tr / (2 * T_prop)
 *     where T_prop = sqrt(L_self*C_self) per unit length
 *
 * FEXT (Far-End Crosstalk):
 *   - Measured at the far end of the victim line
 *   - For TEM transmission (stripline, homogeneous dielectric):
 *     FEXT_coeff = 0 (perfect cancellation of inductive and capacitive)
 *   - For non-TEM (microstrip, inhomogeneous):
 *     FEXT_coeff = (length/(2*tr*v)) * (L_m/L_self - C_m/C_self)
 *   - Increases linearly with line length
 *
 * The difference L_m/L_self - C_m/C_self is the
 * "inhomogeneity factor" — zero for homogeneous media.
 *
 * Reference: Paul, "Analysis of Multiconductor Transmission Lines" Ch.7
 */

double emc_next_coefficient(const emc_crosstalk_params_t *params)
{
    if (!params || params->self_inductance_hm <= 0.0 ||
        params->self_capacitance_fm <= 0.0) {
        return 0.0;
    }

    double L_m_ratio = params->mutual_inductance_hm / params->self_inductance_hm;
    double C_m_ratio = params->mutual_capacitance_fm / params->self_capacitance_fm;

    /* NEXT = (1/4) * (L_m/L_self + C_m/C_self) */
    return 0.25 * (L_m_ratio + C_m_ratio);
}

double emc_fext_coefficient(const emc_crosstalk_params_t *params)
{
    if (!params || params->line_length_m <= 0.0 ||
        params->rise_time_s <= 0.0 ||
        params->self_inductance_hm <= 0.0 ||
        params->self_capacitance_fm <= 0.0) {
        return 0.0;
    }

    /* Propagation velocity: v = 1 / sqrt(L_self * C_self) */
    double v = 1.0 / sqrt(params->self_inductance_hm *
                           params->self_capacitance_fm);

    double L_m = params->mutual_inductance_hm / params->self_inductance_hm;
    double C_m = params->mutual_capacitance_fm / params->self_capacitance_fm;

    /* Inhomogeneity factor */
    double k_fext = L_m - C_m;

    /* FEXT = (length / (2 * tr * v)) * k_fext */
    return (params->line_length_m / (2.0 * params->rise_time_s * v)) * k_fext;
}

double emc_next_db(const emc_crosstalk_params_t *params)
{
    double coeff = emc_next_coefficient(params);
    if (coeff <= 0.0) return -DBL_MAX;
    return 20.0 * log10(coeff);
}

double emc_fext_db(const emc_crosstalk_params_t *params)
{
    double coeff = emc_fext_coefficient(params);
    /* FEXT can be positive or negative, but for dB we use magnitude */
    double abs_coeff = fabs(coeff);
    if (abs_coeff <= 1e-15) return -DBL_MAX;
    return 20.0 * log10(abs_coeff);
}

/* ============================================================================
 * L5: Coupling Reduction Strategies
 * ============================================================================
 *
 * Separation effectiveness depends on the coupling type:
 *   - Capacitive:   C_m ∝ 1/d  → -6 dB per doubling of d
 *   - Inductive:    M   ∝ 1/d^2 (near-field) → -12 dB per doubling
 *   - Radiative:    E   ∝ 1/d  (far-field) → -6 dB per doubling
 *
 * Shield effectiveness against magnetic fields:
 *   A shield must be terminated to allow induced shield current to
 *   create an opposing magnetic field.
 *
 *   Shield cutoff frequency:
 *     f_c = R_shield / (2*pi*L_shield)
 *
 *   Above f_c, the shield current effectively cancels the incident
 *   magnetic flux. Below f_c, the shield provides minimal magnetic
 *   shielding (the shield''s resistance dominates over inductance).
 *
 * Twisted pair:
 *   Twisting reverses the loop area periodically. Each half-twist
 *   creates a 180° phase reversal in the induced voltage from a
 *   uniform magnetic field. For N twists per meter:
 *
 *   Reduction ≈ N (each twist pair cancels)
 *
 *   In dB: Reduction ≈ 20*log10(N_twists_per_m * 0.5)
 *
 *   At higher frequencies where wavelength approaches twist pitch,
 *   effectiveness degrades.
 */

double emc_separation_improvement_db(emc_coupling_type_t coupling_type,
                                      double d_original_m, double d_new_m)
{
    if (d_original_m <= 0.0 || d_new_m <= 0.0) return 0.0;

    double ratio = d_new_m / d_original_m;

    /* Reduction factor depends on coupling mechanism:
     * The E or H field falls as 1/r^n, so improvement = 20*n*log10(ratio)
     */
    double n;
    switch (coupling_type) {
        case EMC_COUPLING_CAPACITIVE:
            n = 1.0;   /* E ∝ 1/r (monopole near field); C_m ∝ 1/d */
            break;
        case EMC_COUPLING_INDUCTIVE:
            n = 2.0;   /* H ∝ 1/r^2 (dipole near field) */
            break;
        case EMC_COUPLING_RADIATIVE:
            n = 1.0;   /* E, H ∝ 1/r (far field) */
            break;
        case EMC_COUPLING_CONDUCTIVE:
            /* Conductive coupling reduction depends on trace impedance,
             * which is proportional to length. Increasing separation
             * doesn't directly help — use separate return paths. */
            return 0.0;
        default:
            n = 1.0;
            break;
    }

    return 20.0 * n * log10(ratio);
}

double emc_shield_cutoff_frequency(double shield_resistance_ohm,
                                    double shield_inductance_h)
{
    if (shield_inductance_h <= 0.0) return INFINITY;
    return shield_resistance_ohm / (2.0 * M_PI * shield_inductance_h);
}

double emc_twisted_pair_reduction_db(double twists_per_m, double freq_hz)
{
    if (twists_per_m <= 0.0) return 0.0;

    /* Basic frequency-independent reduction:
     * N half-twists give approximately N:1 reduction in induced voltage
     * for uniform magnetic field coupling.
     *
     * More accurately, the residual coupling is:
     *   V_residual = V_unshielded * |sin(pi * L / pitch) / (pi * L / pitch)|
     *
     * For EMC estimation, the simplified formula is:
     *   Reduction_dB ≈ 20*log10(twists_per_m * 0.5)
     *
     * At very high frequencies where the twist pitch approaches
     * lambda/4, the effectiveness drops. We apply a smooth roll-off.
     */
    double pitch_m = 1.0 / twists_per_m;
    double lambda  = EMC_C0_MPS / freq_hz;

    if (pitch_m > lambda / 4.0) {
        /* Twisting loses effectiveness when pitch exceeds lambda/4 */
        return 0.0;
    }

    double base_reduction = 20.0 * log10(twists_per_m * 0.5);
    if (base_reduction < 0.0) base_reduction = 0.0;

    return base_reduction;
}
