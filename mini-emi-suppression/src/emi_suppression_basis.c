/*
 * emi_suppression_basis.c — EMI Suppression Core Implementation (L1-L2)
 *
 * Implementation of fundamental EMI types, unit conversions,
 * physical calculations, noise mode separation, and impedance analysis.
 *
 * Reference: Paul (2006) Ch.1-4
 *            Ott (2009) Ch.1-3, Ch.11
 */
#include "emi_suppression_basis.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Speed of light: 299792458 m/s (exact, 1983 definition of meter) */
#define C0 299792458.0

/* Vacuum permeability: mu_0 = 4*pi*1e-7 H/m */
#define MU0 1.2566370614359173e-6

/* ===================================================================
 * L1: EMI Unit Conversion Functions
 * Reference: Paul (2006) Ch.1.6, signal amplitude representations
 * =================================================================== */

/**
 * Convert dBuV to linear volts.
 * 0 dBuV = 1 microvolt (1e-6 V)
 * V = 10^(dBuV/20) * 1e-6
 * Equivalently: V = pow(10.0, (dBuV - 120.0) / 20.0)
 */
emi_voltage_t emi_dBuV_to_volts(emi_amplitude_dbuV_t dbuV)
{
    return pow(10.0, (dbuV - 120.0) / 20.0);
}

/**
 * Convert linear volts to dBuV.
 * dBuV = 20 * log10(V / 1e-6) = 20 * log10(V) + 120
 * Returns -999.0 for non-positive input (guard against log domain error).
 */
emi_amplitude_dbuV_t emi_volts_to_dBuV(emi_voltage_t V)
{
    if (V <= 0.0) return -999.0;
    return 20.0 * log10(V) + 120.0;
}

/**
 * Convert watts to dBm.
 * dBm = 10 * log10(P / 0.001 W)
 * 0 dBm = 1 milliwatt
 */
double emi_watts_to_dBm(emi_power_t P)
{
    if (P <= 0.0) return -999.0;
    return 10.0 * log10(P / 0.001);
}

/**
 * Convert dBm to watts.
 * P = 10^(dBm/10) * 0.001
 */
emi_power_t emi_dBm_to_watts(double dBm)
{
    return pow(10.0, dBm / 10.0) * 0.001;
}

/**
 * Convert field strength from dBuV/m to V/m.
 * E(V/m) = 10^((dBuV/m - 120) / 20)
 */
double emi_dBuVm_to_Vm(double dBuVm)
{
    return pow(10.0, (dBuVm - 120.0) / 20.0);
}

/**
 * Convert voltage across known impedance to dBm.
 * P_dBm = 10 * log10(Vrms^2 / (R * 0.001))
 *
 * Assumes input voltage is RMS (for sinusoidal: Vrms = Vpeak / sqrt(2)).
 * For a 50-ohm system, 0 dBm corresponds to 223.6 mVrms.
 */
double emi_voltage_to_dBm(emi_voltage_t V, emi_resistance_t R_ohm)
{
    if (V <= 0.0 || R_ohm <= 0.0) return -999.0;
    double P = (V * V) / R_ohm;
    return 10.0 * log10(P / 0.001);
}

/**
 * Convert Vrms to dBm (convenience wrapper).
 * P_dBm = 10 * log10(Vrms^2 / (R * 0.001))
 */
double emi_Vrms_to_dBm(emi_voltage_t V_rms, emi_resistance_t R_ohm)
{
    return emi_voltage_to_dBm(V_rms, R_ohm);
}

/* ===================================================================
 * L1: Basic Physical EMI Calculations
 * =================================================================== */

/**
 * Free-space wavelength: lambda = c0 / f
 * Example: f = 100 MHz => lambda = 3.0 m
 *          f = 1 GHz   => lambda = 0.3 m
 *          f = 2.4 GHz => lambda = 0.125 m
 */
double emi_wavelength(emi_freq_t freq_hz)
{
    if (freq_hz <= 0.0) return 0.0;
    return C0 / freq_hz;
}

/**
 * Near-field / far-field boundary distance.
 * d = lambda / (2 * pi)
 *
 * For d < lambda/(2*pi): reactive near-field region
 *   E-field falls as 1/r^3, H-field falls as 1/r^3
 * For d > lambda/(2*pi): radiating far-field region
 *   Both E and H fall as 1/r
 *
 * Example: f = 30 MHz => lambda = 10 m, boundary = 1.59 m
 *          f = 100 MHz => lambda = 3 m, boundary = 0.477 m
 *          f = 1 GHz => lambda = 0.3 m, boundary = 4.77 cm
 *
 * This determines whether you are measuring near-field or far-field
 * emissions, which affects which antenna/technique to use.
 */
double emi_near_field_boundary(emi_freq_t freq_hz)
{
    double lambda = emi_wavelength(freq_hz);
    if (lambda <= 0.0) return 0.0;
    return lambda / (2.0 * M_PI);
}

/**
 * Free-space wave impedance.
 * eta_0 = sqrt(mu_0 / epsilon_0) ≈ 377 ohms
 *
 * In the far field, |E| / |H| = eta_0.
 * In the near field, the wave impedance depends on the source type:
 *   High-impedance source (electric dipole): |E|/|H| > 377 ohm
 *   Low-impedance source (magnetic loop): |E|/|H| < 377 ohm
 */
double emi_free_space_impedance(void)
{
    return 120.0 * M_PI;  /* Exact: 376.99... = sqrt(mu_0/epsilon_0) */
}

/**
 * Skin depth in a conductor.
 * delta = sqrt(rho / (pi * f * mu_0 * mu_r))
 *
 * where:
 *   rho = resistivity (ohm-m). Copper: 1.68e-8 ohm-m at 20 C
 *   mu_r = relative permeability (copper: ~1, steel: 100-1000)
 *
 * Skin depth decreases with increasing frequency.
 * At frequencies where skin depth << conductor thickness,
 * current flows only on the surface — increasing effective resistance.
 *
 * Examples:
 *   Copper at 60 Hz:   delta = 8.5 mm
 *   Copper at 1 MHz:   delta = 66 um
 *   Copper at 100 MHz: delta = 6.6 um
 *   Copper at 1 GHz:   delta = 2.1 um
 *
 * This is critical for shielding effectiveness and conductor losses.
 * Reference: Paul (2006) Ch.4.4
 */
double emi_skin_depth(emi_freq_t freq_hz, double resistivity_ohm_m, double mu_r)
{
    if (freq_hz <= 0.0 || resistivity_ohm_m <= 0.0 || mu_r <= 0.0) return 0.0;
    return sqrt(resistivity_ohm_m / (M_PI * freq_hz * MU0 * mu_r));
}

/**
 * Decibel ratio for voltages: dB = 20 * log10(V1 / V2)
 * Used for comparing signal amplitudes (e.g., emission vs. limit).
 */
double emi_dB_voltage_ratio(emi_voltage_t V1, emi_voltage_t V2)
{
    if (V1 <= 0.0 || V2 <= 0.0) return -999.0;
    return 20.0 * log10(V1 / V2);
}

/**
 * Decibel ratio for powers: dB = 10 * log10(P1 / P2)
 * The factor of 10 (not 20) is because power is proportional to V^2.
 */
double emi_dB_power_ratio(emi_power_t P1, emi_power_t P2)
{
    if (P1 <= 0.0 || P2 <= 0.0) return -999.0;
    return 10.0 * log10(P1 / P2);
}

/* ===================================================================
 * L2: Noise Mode Separation (Paul Ch.3.2)
 *
 * DM/CM separation is THE critical first step in any EMI
 * suppression design. The choice between DM filter components
 * (inductors, X-caps) and CM components (CM choke, Y-caps)
 * depends entirely on which mode dominates.
 * =================================================================== */

/**
 * Separate differential-mode and common-mode currents
 * from measurements on two conductors.
 *
 * Physics: the net current on a wire pair can be decomposed into:
 *   DM current: flows in opposite directions (I1 = -I2 for pure DM)
 *              carries the desired signal/differential power
 *   CM current: flows in same direction (I1 = I2 for pure CM)
 *              returns through ground — primary cause of radiated EMI
 *
 * I_DM = (I_L - I_N) / 2    (half the difference)
 * I_CM = (I_L + I_N) / 2    (half the sum, i.e., the average)
 *
 * Verification: I_L = I_DM + I_CM, I_N = -I_DM + I_CM
 *               Sum: I_L + I_N = 2*I_CM  ✓
 *               Diff: I_L - I_N = 2*I_DM ✓
 */
void emi_separate_dm_cm_from_currents(
    emi_current_t I_line_A, emi_current_t I_line_B,
    emi_current_t *I_dm_out, emi_current_t *I_cm_out)
{
    if (!I_dm_out || !I_cm_out) return;
    *I_dm_out = (I_line_A - I_line_B) / 2.0;
    *I_cm_out = (I_line_A + I_line_B) / 2.0;
}

/**
 * Separate DM and CM voltages from line-to-ground measurements.
 *
 * V_DM = V_L - V_N    (voltage BETWEEN the two lines)
 * V_CM = (V_L + V_N) / 2  (average voltage to ground)
 *
 * For a balanced system: V_N = -V_L, so V_DM = 2*V_L, V_CM = 0.
 * For unbalanced/CM noise: V_N = V_L, so V_DM = 0, V_CM = V_L.
 *
 * Real systems have both components.
 */
void emi_separate_dm_cm_from_voltages(
    emi_voltage_t V_line_to_gnd, emi_voltage_t V_neutral_to_gnd,
    emi_voltage_t *V_dm_out, emi_voltage_t *V_cm_out)
{
    if (!V_dm_out || !V_cm_out) return;
    *V_dm_out = V_line_to_gnd - V_neutral_to_gnd;
    *V_cm_out = (V_line_to_gnd + V_neutral_to_gnd) / 2.0;
}

/**
 * Common-Mode Rejection Ratio in dB.
 * CMRR = 20 * log10(|A_dm| / |A_cm|)
 *
 * High CMRR means the circuit strongly amplifies differential signals
 * while rejecting common-mode noise. Ideal differential amplifier: CMRR → infinity.
 *
 * Practical CMRR values:
 *   Simple resistor divider: ~20-40 dB
 *   Good differential amplifier: 80-100 dB
 *   Instrumentation amplifier: 100-140 dB
 *
 * For EMI suppression: higher CMRR means less CM→DM conversion,
 * which means less noise getting through to sensitive circuits.
 */
double emi_cmrr_dB(double A_differential_gain, double A_common_gain)
{
    if (A_common_gain <= 0.0 || A_differential_gain <= 0.0) return 0.0;
    return 20.0 * log10(A_differential_gain / A_common_gain);
}

/**
 * DM/CM current ratio for diagnosing dominant noise mode.
 * ratio = I_cm / I_dm
 *
 * ratio > 1: CM dominant => use CM choke + Y-caps
 * ratio < 1: DM dominant => use DM inductor + X-caps
 * ratio ≈ 1: mixed mode => use combo suppression
 */
double emi_dm_cm_current_ratio(emi_current_t I_dm, emi_current_t I_cm)
{
    if (fabs(I_dm) < 1e-15) {
        /* Effectively pure CM (or zero signal) */
        return (fabs(I_cm) > 1e-15) ? INFINITY : 1.0;
    }
    return fabs(I_cm / I_dm);
}

/* ===================================================================
 * L2: Impedance and Frequency Response Calculations
 * =================================================================== */

/**
 * Capacitive reactance magnitude.
 * |Xc| = 1 / (2 * pi * f * C)
 *
 * Key design insight: as frequency increases, capacitive reactance
 * DECREASES. A capacitor is a short circuit at high frequencies —
 * this is why shunt capacitors work as EMI filters.
 *
 * Example: C = 100 nF at f = 1 MHz => |Xc| = 1.59 ohm
 *          C = 100 nF at f = 100 kHz => |Xc| = 15.9 ohm
 */
double emi_reactance_capacitor(emi_freq_t freq_hz, emi_capacitance_t C_F)
{
    if (freq_hz <= 0.0 || C_F <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * freq_hz * C_F);
}

/**
 * Inductive reactance.
 * Xl = 2 * pi * f * L
 *
 * Key design insight: as frequency increases, inductive reactance
 * INCREASES. An inductor is an open circuit at high frequencies —
 * this is why series inductors work as EMI filters.
 *
 * Example: L = 10 uH at f = 1 MHz => Xl = 62.8 ohm
 *          L = 10 uH at f = 100 MHz => Xl = 6283 ohm
 */
double emi_reactance_inductor(emi_freq_t freq_hz, emi_inductance_t L_H)
{
    return 2.0 * M_PI * freq_hz * L_H;
}

/**
 * Parallel combination of two impedances.
 * Z_parallel = (Z1 * Z2) / (Z1 + Z2)
 *
 * Key property: the parallel impedance is ALWAYS less than
 * the smaller of the two individual impedances.
 * Z_parallel <= min(|Z1|, |Z2|)
 *
 * Important for ferrite bead analysis: Z_bead || C_parasitic
 * limits the maximum effective impedance.
 */
double emi_impedance_parallel(double Z1, double Z2)
{
    double sum = Z1 + Z2;
    if (fabs(sum) < 1e-15) return 0.0;
    return (Z1 * Z2) / sum;
}

/**
 * Series combination of two impedances.
 * Z_series = Z1 + Z2
 */
double emi_impedance_series(double Z1, double Z2)
{
    return Z1 + Z2;
}

/**
 * Magnitude of complex impedance.
 * |Z| = sqrt(R^2 + X^2)
 *
 * For a pure resistor: |Z| = R
 * For a pure capacitor: |Z| = |Xc|
 * For a pure inductor: |Z| = Xl
 * For a real component: |Z| = sqrt(R_ESR^2 + X^2)
 */
double emi_impedance_magnitude(double R_ohm, double X_ohm)
{
    return sqrt(R_ohm * R_ohm + X_ohm * X_ohm);
}

/**
 * Impedance phase angle in degrees.
 * phi = atan2(X, R) * 180 / pi
 *
 * phi = 0: pure resistance
 * phi > 0: inductive (voltage leads current)
 * phi < 0: capacitive (current leads voltage)
 *
 * The phase tells you whether a component is behaving inductively
 * or capacitively at a given frequency — critical for understanding
 * ferrite bead behavior and filter resonance.
 */
double emi_impedance_phase_deg(double R_ohm, double X_ohm)
{
    return atan2(X_ohm, R_ohm) * 180.0 / M_PI;
}

/**
 * Quality factor of a reactive component.
 * Q = |X| / R = (energy stored per cycle) / (energy dissipated per cycle)
 *
 * High Q (> 10): low-loss component, sharp resonance
 *   Good for: resonant circuits, narrowband filters
 * Low Q (< 1): lossy component
 *   Good for: broadband EMI suppression (ferrite beads want low Q!)
 *
 * For EMI filters: Q should be controlled (typically < 2) to avoid
 * ringing at the filter's resonant frequency.
 */
double emi_quality_factor(double R_ohm, double X_ohm)
{
    if (R_ohm <= 0.0) return INFINITY;  /* Ideal (lossless) component */
    return fabs(X_ohm) / R_ohm;
}

/**
 * Dissipation factor: D = 1/Q = R/|X|
 *
 * Important for capacitor selection in EMI filters:
 *   D = tan(delta), where delta is the "loss angle"
 *   NP0/C0G: D < 0.001 (ultra-low loss)
 *   X7R: D ≈ 0.01-0.025
 *   Y5V: D ≈ 0.05-0.1
 *   Electrolytic: D ≈ 0.1-0.3
 *
 * Higher D means more loss/heat at high ripple currents.
 */
double emi_dissipation_factor(double R_ohm, double X_ohm)
{
    if (fabs(X_ohm) < 1e-15) return INFINITY;
    return R_ohm / fabs(X_ohm);
}

/**
 * Self-resonant frequency of a reactive component.
 * SRF = 1 / (2 * pi * sqrt(L_parasitic * C_parasitic))
 *
 * Every real component has a self-resonant frequency beyond which
 * it stops behaving as intended:
 *
 * Capacitor below SRF: capacitive (Z decreases with f)
 * Capacitor at SRF: purely resistive (Z = ESR, minimum impedance)
 * Capacitor above SRF: INDUCTIVE (Z increases with f) — useless as bypass!
 *
 * Inductor below SRF: inductive (Z increases with f)
 * Inductor at SRF: purely resistive (Z = maximum, at parallel resonance)
 * Inductor above SRF: CAPACITIVE (Z decreases with f) — useless as choke!
 *
 * Rule of thumb: use components at f < SRF/3 for reliable behavior.
 */
double emi_self_resonant_freq(double L_H, double C_F)
{
    if (L_H <= 0.0 || C_F <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * sqrt(L_H * C_F));
}

/**
 * Ferrite bead self-resonant frequency.
 * SRF = 1 / (2 * pi * sqrt(L_parasitic * C_parasitic))
 *
 * Above SRF, the bead's impedance drops because the parasitic
 * capacitance shunts the inductive/resistive impedance.
 * For effective EMI suppression, the noise frequency should be
 * BELOW the ferrite SRF.
 */
double emi_ferrite_SRF(const emi_ferrite_bead_t *bead)
{
    if (!bead) return 0.0;
    return emi_self_resonant_freq(bead->L_parasitic_H, bead->C_parasitic_F);
}
