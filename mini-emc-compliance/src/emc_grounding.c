/**
 * @file emc_grounding.c
 * @brief Grounding and Bonding for EMC — Single-Point, Multi-Point, Hybrid
 *
 * Implements:
 *   - L1: Grounding scheme definitions (single-point, multi-point, hybrid)
 *   - L2: Ground loop analysis and ground impedance
 *   - L4: Ground conductor inductance and impedance vs frequency
 *   - L6: Safety ground vs signal ground separation
 *   - L7: Equipment grounding for EMC (IEC 61000-5-2)
 *
 * References:
 *   - Ott, H.W. "EMC Engineering" Ch.4 (2009)
 *   - Morrison, R. "Grounding and Shielding" 5th Ed (2007)
 *   - IEC 61000-5-2: EMC — Installation and mitigation guidelines —
 *     Earthing and cabling
 *   - MIL-STD-461G: Grounding requirements
 *   - IEEE 1100 (Emerald Book): Powering and Grounding Electronic Equipment
 */

#include "emc_compliance.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L1: Grounding Scheme Definitions
 * ============================================================================
 *
 * Three fundamental grounding topologies:
 *
 * 1. Single-Point Ground (Series or Parallel):
 *    - All ground connections meet at one physical point
 *    - Prevents ground loops at low frequencies
 *    - Problem at high frequencies: long leads → high inductance
 *    - Used in: audio systems, low-frequency analog
 *
 * 2. Multi-Point Ground:
 *    - Ground connections made at many points to a ground plane
 *    - Minimizes inductance at high frequencies
 *    - Problem at low frequencies: ground loops
 *    - Used in: high-speed digital, RF circuits
 *
 * 3. Hybrid Ground:
 *    - Single-point at low frequencies, multi-point at high frequencies
 *    - Achieved by: capacitors to ground plane, ferrite beads
 *    - Used in: mixed-signal systems (analog + digital)
 *
 * Ground loop:
 *   A ground loop occurs when two grounded points have different
 *   ground potentials, causing current to flow in the ground system.
 *   V_loop = I_loop * Z_ground → noise coupled into signal circuits.
 */

/**
 * @brief Grounding topology enumeration
 */
typedef enum {
    EMC_GROUND_SINGLE_POINT_SERIES = 0,
    EMC_GROUND_SINGLE_POINT_PARALLEL = 1,
    EMC_GROUND_MULTI_POINT = 2,
    EMC_GROUND_HYBRID = 3
} emc_grounding_topology_t;

/* ============================================================================
 * L4: Ground Conductor Impedance
 * ============================================================================
 *
 * At low frequencies, a ground conductor''s impedance is its DC resistance:
 *   R_dc = rho * L / A   [ohm]
 *   rho_Cu = 1.72e-8 ohm-m
 *
 * At high frequencies, skin effect increases the AC resistance:
 *   R_ac ≈ R_dc * (a / (2*delta))   for a >> delta
 *   where a = wire radius
 *         delta = skin depth
 *
 * The inductance of a round wire over a ground plane:
 *   L ≈ 2e-7 * L * ln(2*h/a)   [H]
 *   where L = wire length [m], h = height above plane [m], a = radius [m]
 *
 * For a flat ground strap:
 *   L ≈ 2e-7 * L * ln(2*L/(w+t) + 0.5)   [H]
 *   where w = width [m], t = thickness [m]
 *
 * At 10 MHz, a 10 cm ground wire (AWG 22) has:
 *   R_dc ≈ 5 mΩ
 *   L ≈ 100 nH → Z_L = 2*pi*f*L ≈ 6.3 Ω
 *   The inductive reactance dominates by >1000x over DC resistance!
 */

/**
 * @brief Compute DC resistance of a round wire
 *
 * R_dc = rho * L / (pi * a^2)
 *
 * @param length_m         Wire length [m]
 * @param radius_m         Wire radius [m]
 * @param resistivity_ohm_m Resistivity [ohm-m] (Cu: 1.72e-8)
 * @return DC resistance [ohm]
 */
double emc_wire_dc_resistance(double length_m, double radius_m,
                               double resistivity_ohm_m)
{
    if (radius_m <= 0.0 || length_m <= 0.0) return 0.0;
    double area = M_PI * radius_m * radius_m;
    return resistivity_ohm_m * length_m / area;
}

/**
 * @brief Compute AC resistance accounting for skin effect
 *
 * R_ac = R_dc * (a / (2*delta))   for a >> delta
 *
 * For a ≥ delta: current flows only in annular ring of thickness delta.
 *
 * @param length_m          Wire length [m]
 * @param radius_m          Wire radius [m]
 * @param resistivity_ohm_m Resistivity [ohm-m]
 * @param freq_hz           Frequency [Hz]
 * @param mu_r              Relative permeability (1 for Cu)
 * @return AC resistance [ohm]
 */
double emc_wire_ac_resistance(double length_m, double radius_m,
                               double resistivity_ohm_m,
                               double freq_hz, double mu_r)
{
    double R_dc = emc_wire_dc_resistance(length_m, radius_m, resistivity_ohm_m);
    if (R_dc <= 0.0 || freq_hz <= 0.0) return R_dc;

    double sigma = 1.0 / resistivity_ohm_m;
    double delta = 1.0 / sqrt(M_PI * freq_hz * EMC_MU0_HPM * mu_r * sigma);

    double a = radius_m;

    if (a > 3.0 * delta) {
        /* Deep skin effect: R_ac ≈ R_dc * a / (2*delta) */
        return R_dc * a / (2.0 * delta);
    } else if (a > delta) {
        /* Transition region: interpolation */
        return R_dc * (1.0 + (a / delta - 1.0) * 0.5);
    } else {
        /* a < delta: negligible skin effect */
        return R_dc;
    }
}

/**
 * @brief Compute self-inductance of a round wire over a ground plane
 *
 * L = (mu0 / (2*pi)) * L_wire * ln(2*h / a)   [H]
 *
 * This is the partial inductance of the wire + its image in the
 * ground plane. At high frequencies, the return current flows
 * directly under the wire, so this formula is valid.
 *
 * @param length_m          Wire length [m]
 * @param height_above_plane_m  Height above ground plane [m]
 * @param radius_m          Wire radius [m]
 * @return Inductance [H]
 */
double emc_wire_inductance_over_plane(double length_m,
                                       double height_above_plane_m,
                                       double radius_m)
{
    if (length_m <= 0.0 || radius_m <= 0.0 || height_above_plane_m <= 0.0) {
        return 0.0;
    }

    if (2.0 * height_above_plane_m <= radius_m) return 0.0;

    return (EMC_MU0_HPM / (2.0 * M_PI)) * length_m *
           log(2.0 * height_above_plane_m / radius_m);
}

/**
 * @brief Compute ground conductor impedance at a given frequency
 *
 * Z_ground = R_ac + j*w*L
 * |Z_ground| = sqrt(R_ac^2 + (w*L)^2)
 *
 * @param length_m            Wire length [m]
 * @param radius_m            Wire radius [m]
 * @param height_above_plane_m Height above ground plane [m]
 * @param resistivity_ohm_m   Resistivity [ohm-m]
 * @param freq_hz             Frequency [Hz]
 * @param mu_r                Relative permeability
 * @param z_mag               [out] Impedance magnitude [ohm]
 * @param z_phase_deg         [out] Phase angle [degrees]
 */
void emc_ground_impedance(double length_m, double radius_m,
                           double height_above_plane_m,
                           double resistivity_ohm_m,
                           double freq_hz, double mu_r,
                           double *z_mag, double *z_phase_deg)
{
    double R_ac = emc_wire_ac_resistance(length_m, radius_m,
                                          resistivity_ohm_m, freq_hz, mu_r);
    double L = emc_wire_inductance_over_plane(length_m,
                                               height_above_plane_m, radius_m);

    double omega = 2.0 * M_PI * freq_hz;
    double X_L = omega * L;

    if (z_mag) *z_mag = sqrt(R_ac * R_ac + X_L * X_L);
    if (z_phase_deg) {
        if (z_mag && *z_mag > 0.0) {
            *z_phase_deg = atan2(X_L, R_ac) * 180.0 / M_PI;
        } else {
            *z_phase_deg = 0.0;
        }
    }
}

/* ============================================================================
 * L2: Ground Loop Analysis
 * ============================================================================
 *
 * A ground loop forms when two grounded devices are connected by a
 * signal cable, and the ground potentials at each end differ.
 *
 * V_ground_difference induces a current I_loop through the signal
 * cable shield + ground path:
 *
 *   I_loop = V_ground_diff / (Z_shield + Z_ground_path)
 *
 * This current causes a noise voltage across the signal input:
 *   V_noise = I_loop * Z_shield_transfer
 *
 * where Z_shield_transfer is the transfer impedance of the cable shield.
 *
 * For a braided shield:
 *   Z_T = R_DC + j*w*M    at low frequency
 *   Z_T increases with frequency due to leakage inductance
 *
 * Ground loop mitigation:
 *   - Break the loop: transformer, opto-isolator, differential signaling
 *   - Reduce loop area: route signal + return close together
 *   - Use common-mode choke on the signal cable
 *   - Equalize ground potentials: heavy ground strap between chassis
 */

/**
 * @brief Compute ground loop current
 *
 * @param voltage_diff_v    Ground potential difference [V]
 * @param loop_resistance_ohm  Total loop resistance [ohm]
 * @param loop_inductance_h   Total loop inductance [H]
 * @param freq_hz           Frequency [Hz]
 * @return Loop current [A]
 */
double emc_ground_loop_current(double voltage_diff_v,
                                double loop_resistance_ohm,
                                double loop_inductance_h,
                                double freq_hz)
{
    if (freq_hz <= 0.0) {
        if (loop_resistance_ohm <= 0.0) return INFINITY;
        return voltage_diff_v / loop_resistance_ohm;
    }

    double omega = 2.0 * M_PI * freq_hz;
    double Z_mag = sqrt(loop_resistance_ohm * loop_resistance_ohm +
                         omega * omega * loop_inductance_h * loop_inductance_h);

    if (Z_mag <= 0.0) return INFINITY;
    return voltage_diff_v / Z_mag;
}

/**
 * @brief Compute cable shield transfer impedance magnitude
 *
 * For a single-layer braided shield:
 *   |Z_T| ≈ R_DC / (sinh(t/delta))   (simplified tube model)
 *
 * For a solid tube shield:
 *   |Z_T| ≈ R_DC * t / (delta * sinh(t/delta))   [ohm/m]
 *
 * Simplified for practical EMC:
 *   |Z_T_dB| ≈ 20*log10(R_DC) - A_shield(f)
 *
 * We provide a simplified empirical model.
 *
 * @param shield_resistance_dc  Shield DC resistance per meter [ohm/m]
 * @param shield_thickness_m    Shield thickness [m]
 * @param freq_hz               Frequency [Hz]
 * @param sigma_r               Relative conductivity (Cu = 1.0)
 * @return Transfer impedance magnitude [ohm/m]
 */
double emc_shield_transfer_impedance(double shield_resistance_dc,
                                      double shield_thickness_m,
                                      double freq_hz, double sigma_r)
{
    if (shield_thickness_m <= 0.0) return shield_resistance_dc;

    double sigma_copper = 5.8e7;
    double sigma = sigma_copper * sigma_r;
    double delta = 1.0 / sqrt(M_PI * freq_hz * EMC_MU0_HPM * sigma);

    double arg = shield_thickness_m / delta;

    if (arg < 0.1) {
        /* Below skin-depth cutoff: Z_T ≈ R_DC */
        return shield_resistance_dc;
    } else {
        /* Above cutoff: Z_T ≈ R_DC * exp(-t/delta) */
        return shield_resistance_dc * exp(-arg);
    }
}

/* ============================================================================
 * L6: Safety Ground vs Signal Ground
 * ============================================================================
 *
 * Safety Ground (Protective Earth, PE):
 *   - Connected to earth via building wiring (green/yellow wire)
 *   - Purpose: protect humans from electric shock
 *   - Must handle fault currents (10-50A) without excessive voltage drop
 *   - Impedance must be < 1 ohm to trip breaker
 *
 * Signal Ground (Reference Ground):
 *   - Reference potential for electronic circuits
 *   - May or may not be connected to earth
 *   - Must be low-impedance at signal frequencies
 *   - Connection to safety ground at ONE point only (star ground)
 *
 * The connection between signal and safety ground is called the
 * "single-point bond" and is critical for both safety and EMC.
 *
 * NEC/NFPA 70: Grounding conductor sizing:
 *   - Up to 15A breaker: 14 AWG (2.08 mm^2)
 *   - 20A: 12 AWG (3.31 mm^2)
 *   - 30A: 10 AWG (5.26 mm^2)
 */

/**
 * @brief Compute minimum safety ground conductor size
 *
 * Per IEC 60204-1 / NEC, the protective conductor must handle
 * the full fault current without overheating.
 *
 * For copper at 30°C ambient, 150°C short-term limit:
 *   A_min_mm2 = I_fault * sqrt(t_fault) / k
 *
 * where k_Cu = 143 (IEC) or 176 (NEC) depending on insulation
 *
 * @param fault_current_a  Prospective fault current [A]
 * @param fault_duration_s Fault clearing time [s]
 * @param k_factor         Material constant (143 for Cu/PVC, 176 for Cu/XLPE)
 * @return Minimum conductor cross-section [mm^2]
 */
double emc_safety_ground_area(double fault_current_a,
                               double fault_duration_s, double k_factor)
{
    if (k_factor <= 0.0) return INFINITY;
    return fault_current_a * sqrt(fault_duration_s) / k_factor;
}

/**
 * @brief Compute ground potential rise during a fault
 *
 * V_rise = I_fault * R_ground
 *
 * For safety, V_rise must typically be < 50 V (touch voltage limit)
 * per IEC 60364-4-41.
 *
 * @param fault_current_a    Fault current [A]
 * @param ground_resistance_ohm  Ground system resistance [ohm]
 * @return Ground potential rise [V]
 */
double emc_ground_potential_rise(double fault_current_a,
                                  double ground_resistance_ohm)
{
    return fault_current_a * ground_resistance_ohm;
}

/* ============================================================================
 * L7: Application — Equipment Grounding for EMC
 * ============================================================================
 *
 * IEC 61000-5-2 provides guidelines for earthing and cabling:
 *
 * 1. Bond all metal enclosures to a common reference plane
 *    (single-point for LF, multi-point for HF)
 *
 * 2. Use braided ground straps (not round wires) for bonding
 *    - Braid: lower inductance than round wire due to larger surface area
 *    - Length-to-width ratio ≤ 5:1 for RF effectiveness
 *
 * 3. Cable shield grounding:
 *    - Low frequency (< 1 MHz): ground at one end only (avoid ground loop)
 *    - High frequency (> 10 MHz): ground at both ends (360° connector)
 *    - Transition region: hybrid (capacitor at one end for HF)
 *
 * 4. Rack grounding:
 *    - Each equipment chassis bonded to rack with minimum inductance
 *    - Multiple short straps better than one long strap
 *    - Paint/anodizing must be removed at bonding points
 */

/**
 * @brief Compute flat ground strap inductance
 *
 * For a rectangular strap of width w, thickness t, length L:
 *   L ≈ 2e-7 * L * (ln(2*L/(w+t)) + 0.5)   [H]
 *
 * This has much lower inductance than a round wire of equivalent
 * cross-sectional area because the larger width reduces the
 * effective loop area.
 *
 * @param length_m  Strap length [m]
 * @param width_m   Strap width [m]
 * @param thickness_m Strap thickness [m]
 * @return Inductance [H]
 */
double emc_flat_strap_inductance(double length_m, double width_m,
                                  double thickness_m)
{
    if (length_m <= 0.0 || width_m <= 0.0) return 0.0;

    double w_plus_t = width_m + thickness_m;
    if (w_plus_t <= 0.0) return 0.0;

    return 2.0e-7 * length_m * (log(2.0 * length_m / w_plus_t) + 0.5);
}

/**
 * @brief Compare round wire vs flat strap inductance
 *
 * @param length_m     Length [m]
 * @param wire_radius_m Round wire radius [m]
 * @param strap_width_m Flat strap width [m]
 * @param strap_thickness_m Flat strap thickness [m]
 * @return Inductance ratio (L_round / L_flat), >1 means flat is better
 */
double emc_ground_strap_comparison(double length_m,
                                    double wire_radius_m,
                                    double strap_width_m,
                                    double strap_thickness_m)
{
    double h = 0.01;  /* Assume 1 cm above reference plane */
    double L_round = emc_wire_inductance_over_plane(length_m, h, wire_radius_m);
    double L_flat  = emc_flat_strap_inductance(length_m, strap_width_m,
                                                strap_thickness_m);

    if (L_flat <= 0.0) return INFINITY;
    return L_round / L_flat;
}

/**
 * @brief Bonding strap impedance at frequency
 *
 * @param length_m     Strap length [m]
 * @param width_m      Strap width [m]
 * @param thickness_m  Strap thickness [m]
 * @param freq_hz      Frequency [Hz]
 * @param resistivity_ohm_m Resistivity [ohm-m]
 * @return Impedance magnitude [ohm]
 */
double emc_bonding_strap_impedance(double length_m, double width_m,
                                    double thickness_m, double freq_hz,
                                    double resistivity_ohm_m)
{
    if (width_m <= 0.0 || thickness_m <= 0.0) return INFINITY;

    double area = width_m * thickness_m;
    double R_dc = resistivity_ohm_m * length_m / area;
    double L = emc_flat_strap_inductance(length_m, width_m, thickness_m);

    double omega = 2.0 * M_PI * freq_hz;
    return sqrt(R_dc * R_dc + omega * omega * L * L);
}
