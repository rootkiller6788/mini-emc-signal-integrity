/**
 * @file emc_immunity.c
 * @brief EMC Immunity / Susceptibility — ESD, EFT, Surge, RF Immunity Models
 *
 * Implements:
 *   - L1: IEC 61000-4-2 ESD waveform modeling (double-exponential)
 *   - L1: IEC 61000-4-4 EFT/Burst parameters
 *   - L1: IEC 61000-4-5 Surge parameters (1.2/50 us, 8/20 us)
 *   - L2: RF immunity induced voltage calculation
 *   - L4: Protection device energy handling
 *   - L7: Immunity margin analysis
 *
 * References:
 *   - IEC 61000-4-2 Edition 2.0 (2008): ESD Immunity
 *   - IEC 61000-4-4 Edition 3.0 (2012): EFT/Burst
 *   - IEC 61000-4-5 Edition 3.0 (2014): Surge
 *   - IEC 61000-4-3 Edition 4.0 (2020): Radiated RF Immunity
 *   - IEC 61000-4-6 Edition 4.0 (2013): Conducted RF Immunity
 */

#include "emc_immunity.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L1: ESD Waveform (IEC 61000-4-2)
 * ============================================================================
 *
 * The IEC 61000-4-2 ESD current waveform is specified as:
 *
 * Contact Discharge, Level 4 (8 kV):
 *   - First peak: 30 A (±15%)
 *   - Rise time tr: 0.7 - 1.0 ns
 *   - Current at 30 ns: 16 A (±30%)
 *   - Current at 60 ns: 8 A (±30%)
 *
 * The waveform is modeled as a double-exponential:
 *   I(t) = I_peak * k * (exp(-t/tau1) - exp(-t/tau2))
 *
 * For the standard ESD gun (150 pF / 330 ohm), the time constants are:
 *   tau1 ≈ 0.8 ns  (rise)
 *   tau2 ≈ 60 ns   (decay)
 *
 * Human Body Model (HBM, ANSI/ESDA/JEDEC JS-001):
 *   C = 100 pF, R = 1500 ohm
 *   tau ≈ R*C = 150 ns
 *
 * Charged Device Model (CDM, ANSI/ESDA/JEDEC JS-002):
 *   Very fast: tr < 0.4 ns, peak current 5-15 A (device dependent)
 *
 * The energy stored: E = 0.5 * C * V^2
 *
 * For IEC 8 kV contact, 150 pF: E = 0.5 * 150e-12 * (8000)^2 = 4.8 mJ
 */

void emc_esd_get_params(emc_esd_level_t level, int is_contact,
                         emc_esd_params_t *params_out)
{
    if (!params_out) return;
    memset(params_out, 0, sizeof(*params_out));

    /* IEC 61000-4-2 levels for contact discharge */
    double voltage_levels[] = {2.0, 4.0, 6.0, 8.0, 15.0};
    double peak_currents[] = {7.5, 15.0, 22.5, 30.0, 45.0};

    /* Air discharge has higher voltages */
    double air_voltages[] = {2.0, 4.0, 8.0, 15.0, 25.0};

    int idx = (level <= EMC_ESD_LEVEL_AUTO) ? (int)level : (int)EMC_ESD_LEVEL_4;

    params_out->capacitance_pf = 150.0;
    params_out->resistance_ohm = 330.0;

    if (is_contact) {
        params_out->voltage_kv = voltage_levels[idx];
    } else {
        params_out->voltage_kv = air_voltages[idx];
    }

    params_out->peak_current_a = peak_currents[idx];
    params_out->rise_time_ns = 0.8;  /* 0.7-1.0 ns per IEC spec */
    params_out->tau1_ns = 0.8;       /* Fast (rise) time constant */
    params_out->tau2_ns = 60.0;      /* Slow (decay) time constant */
}

double emc_esd_current_waveform(const emc_esd_params_t *params, double t_ns)
{
    if (!params || t_ns < 0.0) return 0.0;
    if (params->peak_current_a <= 0.0) return 0.0;

    /* I(t) = I_peak * k * (exp(-t/tau1) - exp(-t/tau2))
     *
     * The normalization factor k ensures that the peak of the
     * expression equals 1.0:
     *
     * Find t_peak where dI/dt = 0:
     *   t_peak = ln(tau2/tau1) * (tau1*tau2)/(tau2 - tau1)
     *
     * k = 1 / (exp(-t_peak/tau1) - exp(-t_peak/tau2))
     */

    double tau1 = params->tau1_ns;
    double tau2 = params->tau2_ns;

    /* Compute normalization peak */
    double t_peak;
    if (fabs(tau2 - tau1) > 1e-12) {
        t_peak = log(tau2 / tau1) * (tau1 * tau2) / (tau2 - tau1);
    } else {
        t_peak = tau1;  /* Degenerate case */
    }

    double peak_val = exp(-t_peak / tau1) - exp(-t_peak / tau2);
    double k = 1.0;
    if (fabs(peak_val) > 1e-15) {
        k = 1.0 / peak_val;
    }

    double i_val = params->peak_current_a * k *
                   (exp(-t_ns / tau1) - exp(-t_ns / tau2));

    return (i_val > 0.0) ? i_val : 0.0;
}

double emc_esd_peak_current(const emc_esd_params_t *params)
{
    if (!params) return 0.0;
    return params->peak_current_a;
}

double emc_esd_discharge_energy(const emc_esd_params_t *params)
{
    if (!params) return 0.0;
    /* E = 1/2 * C * V^2 */
    return 0.5 * params->capacitance_pf * 1e-12 *
           (params->voltage_kv * 1e3) * (params->voltage_kv * 1e3);
}

/* ============================================================================
 * L1: EFT/Burst Parameters (IEC 61000-4-4)
 * ============================================================================
 *
 * Electrical Fast Transient (EFT) / Burst:
 *
 * Individual pulse:
 *   - Rise time: 5 ns (±30%)
 *   - Duration (50%): 50 ns (±30%)
 *   - Source impedance: 50 ohm
 *
 * Burst:
 *   - Burst duration: 15 ms at 5 kHz rep rate (75 pulses)
 *   - Burst period: 300 ms
 *   - Test duration: 2 minutes minimum per coupling path
 *
 * The burst has a total of 75 pulses per 15 ms, with a 285 ms
 * quiet interval between bursts.
 */

void emc_eft_get_params(emc_eft_level_t level, emc_eft_params_t *params_out)
{
    if (!params_out) return;
    memset(params_out, 0, sizeof(*params_out));

    switch (level) {
        case EMC_EFT_LEVEL_1:
            params_out->voltage_kv = 0.5;
            params_out->repetition_khz = 5.0;
            break;
        case EMC_EFT_LEVEL_2:
            params_out->voltage_kv = 1.0;
            params_out->repetition_khz = 5.0;
            break;
        case EMC_EFT_LEVEL_3:
            params_out->voltage_kv = 2.0;
            params_out->repetition_khz = 5.0;
            break;
        case EMC_EFT_LEVEL_4:
            params_out->voltage_kv = 4.0;
            params_out->repetition_khz = 2.5;
            break;
        default:
            params_out->voltage_kv = 0.0;
            params_out->repetition_khz = 0.0;
            break;
    }

    params_out->rise_time_ns = 5.0;
    params_out->pulse_width_ns = 50.0;    /* 50% width */
    params_out->burst_duration_ms = 15.0;
    params_out->burst_period_ms = 300.0;
}

/* ============================================================================
 * L1: Surge Parameters (IEC 61000-4-5)
 * ============================================================================
 *
 * Combination Wave Generator (CWG):
 *
 * Open-circuit voltage waveform: 1.2/50 us
 *   - Front time T1 = 1.2 us (±30%)
 *   - Time to half-value T2 = 50 us (±20%)
 *
 * Short-circuit current waveform: 8/20 us
 *   - Front time T1 = 8 us (±20%)
 *   - Time to half-value T2 = 20 us (±20%)
 *
 * Source impedance:
 *   - Line-to-line coupling: 2 ohm (effective)
 *   - Line-to-ground coupling: 12 ohm (effective for CWG)
 *   - For 1.2/50-8/20 CWG: effective impedance ≈ 2 ohm
 *
 * Surge energy:
 *   E = 0.5 * C_generator * V_charge^2
 *   Typical C_generator = 10-20 uF for CWG
 *
 * Test levels (IEC 61000-4-5):
 *   Level 1:  0.5 kV
 *   Level 2:  1.0 kV
 *   Level 3:  2.0 kV
 *   Level 4:  4.0 kV
 *   Level X:  Special (user-defined)
 *
 * For line-to-ground in power systems, the combination wave
 * generator typically uses higher voltage levels.
 */

void emc_surge_get_params(emc_surge_level_t level, int line_to_ground,
                           emc_surge_params_t *params_out)
{
    if (!params_out) return;
    memset(params_out, 0, sizeof(*params_out));

    double voltages[] = {0.5, 1.0, 2.0, 4.0};

    int idx = (level <= EMC_SURGE_LEVEL_4) ? (int)level : 0;

    params_out->voltage_kv = voltages[idx];

    /* Line-to-ground uses 2 ohm source for CWG; 12 ohm for telecom */
    if (line_to_ground) {
        params_out->source_impedance_ohm = 2.0;
    } else {
        params_out->source_impedance_ohm = 2.0;
    }

    params_out->open_circuit_rise_us = 1.2;
    params_out->open_circuit_duration_us = 50.0;
    params_out->short_circuit_rise_us = 8.0;
    params_out->short_circuit_duration_us = 20.0;

    /* Peak short-circuit current ≈ V_open / Z_effective */
    params_out->peak_current_ka = params_out->voltage_kv /
                                   params_out->source_impedance_ohm;
}

/* ============================================================================
 * L4: Protection Device Energy Handling
 * ============================================================================
 *
 * Protection devices (TVS diodes, MOVs, GDTs) must safely dissipate
 * the energy from ESD, EFT, and surge events.
 *
 * For a surge pulse, the energy can be approximated as:
 *   E ≈ V_clamp * I_peak * T_equiv
 *
 * where T_equiv is the equivalent rectangular pulse duration.
 *
 * For a 1.2/50 us open-circuit surge:
 *   T_equiv ≈ 50 us / 0.7 ≈ 70 us (for energy calculation)
 *
 * For the 8/20 us short-circuit current:
 *   T_equiv ≈ 20 us / 0.7 ≈ 28 us
 *
 * TVS diodes are rated by:
 *   - Peak pulse power P_pp (e.g., 600 W, 1500 W for 10/1000 us)
 *   - Breakdown voltage V_BR
 *   - Maximum clamping voltage V_C at I_pp
 *
 * For ESD: TVS must handle 30 A peak with < 1 ns rise time.
 * For surge: Higher energy but slower (us vs ns).
 */

double emc_protection_energy_surge(double clamp_voltage_v,
                                    double peak_current_a, double duration_s)
{
    /* E ≈ 0.5 * V_clamp * I_peak * duration (triangular waveform approx) */
    return 0.5 * clamp_voltage_v * peak_current_a * duration_s;
}

double emc_tvs_peak_power_esd(double clamp_voltage_v,
                               const emc_esd_params_t *esd_params)
{
    if (!esd_params || clamp_voltage_v <= 0.0) return 0.0;

    /* P_peak = V_clamp * I_peak */
    return clamp_voltage_v * esd_params->peak_current_a;
}

/* ============================================================================
 * L2: RF Immunity — Induced Voltage from Radiated Field
 * ============================================================================
 *
 * IEC 61000-4-3 (Radiated RF Immunity):
 *
 * When a device is exposed to a radiated RF field, the field induces
 * voltages on cables and PCB traces.
 *
 * For a resonant half-wave dipole aligned with the E-field:
 *   V_ind = E * lambda / pi  (open-circuit voltage)
 *
 * For a small loop (magnetic field coupling):
 *   V_ind = 2*pi*f * B * A  (where B = μ0*H = E / Z0 in far field)
 *
 * More generally, using the antenna effective length:
 *   V_ind = E * h_eff
 *
 * where h_eff = effective height of the receiving structure.
 * For a half-wave dipole: h_eff = lambda / pi
 *
 * Induced power:
 *   P_ind = (E * lambda / pi)^2 / (4 * R_rad)
 *
 * For IEC 61000-4-3 test level 3 (10 V/m) at 900 MHz:
 *   lambda = 0.333 m
 *   V_ind = 10 * 0.333 / pi = 1.06 V (open-circuit dipole)
 *
 * For a PCB trace (much smaller than lambda):
 *   V_ind ≈ E * L_eff (where L_eff = effective electrical length)
 */

double emc_rf_immunity_induced_voltage(double e_field_vpm, double freq_hz,
                                        double antenna_gain_dbi)
{
    if (e_field_vpm <= 0.0 || freq_hz <= 0.0) return 0.0;

    double lambda = EMC_C0_MPS / freq_hz;

    /* For a receiving antenna with gain G:
     * A_eff = (lambda^2 / (4*pi)) * G
     * P_rx = (E^2 * A_eff) / Z0
     * V_oc = 2 * sqrt(P_rx * R_rad)  (open-circuit, matched antenna)
     *
     * For a half-wave dipole (G ≈ 2.15 dBi, R_rad = 73Ω):
     * V_oc ≈ E * lambda / pi
     *
     * Using the general formula with the effective height:
     * h_eff = sqrt(A_eff * R_load / Z0) = lambda/pi * sqrt(G/1.64)
     * V_oc = E * h_eff * 2  (factor of 2 for open-circuit)
     */

    double g_linear = pow(10.0, antenna_gain_dbi / 10.0);
    double a_eff = (lambda * lambda / (4.0 * M_PI)) * g_linear;
    double h_eff = sqrt(a_eff * 50.0 / EMC_Z0_OHMS);

    /* Open-circuit voltage (factor of 2 for unmatched open circuit) */
    return e_field_vpm * h_eff * 2.0;
}
