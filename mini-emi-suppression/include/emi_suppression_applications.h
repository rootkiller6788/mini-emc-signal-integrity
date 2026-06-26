/*
 * emi_suppression_applications.h - EMI Suppression Application Scenarios (L6-L8)
 *
 * Real-world EMI suppression design patterns:
 *   - USB 3.0/HDMI common-mode choke design
 *   - Automotive (CISPR 25) DC-DC converter EMI filter
 *   - Medical equipment ultra-low leakage EMI design
 *   - Industrial motor drive EMI suppression
 *   - Spread-spectrum clocking for EMI reduction (L8)
 *   - Active EMI filtering concepts (L8)
 *
 * Reference: Ott (2009) Ch.19 (System Design for EMC)
 *            Williams (2017) Ch.12-15 (Applications)
 *            Industry application notes (TI, Analog Devices, TDK)
 *
 * Course: Michigan EECS 411 / Georgia Tech ECE 6350
 *         TU Munich Automotive EMC / ETH 227-0455 EM
 */
#ifndef EMI_SUPPRESSION_APPLICATIONS_H
#define EMI_SUPPRESSION_APPLICATIONS_H

#include "emi_suppression_basis.h"
#include "emi_filter_core.h"
#include "emi_component_models.h"
#include "emi_compliance.h"
#include "emi_noise_analysis.h"

/* ===================================================================
 * L6: USB 3.0 SuperSpeed EMI Suppression
 *
 * USB 3.0 operates at 5 Gbps with fundamental frequency 2.5 GHz.
 * Common-mode chokes are used on the differential data pairs to
 * suppress CM noise without affecting the 100-ohm differential
 * signal integrity.
 *
 * Reference: USB-IF compliance specification
 *            TDK/Wurth common-mode choke application notes
 * =================================================================== */

/**
 * Design a common-mode choke for USB 3.0 SuperSpeed data lines.
 *
 * Requirements:
 *   - Differential impedance: 100 ohm +/- 10%
 *   - CM attenuation at 2.5 GHz: > 10 dB
 *   - -3 dB differential bandwidth: > 6 GHz (for 5 Gbps)
 *   - DC resistance: < 200 mohm per line
 *
 * Returns recommended CM choke parameters.
 */
emi_cm_choke_t emi_design_usb3_cm_choke(double target_cm_attenuation_dB);

/**
 * Verify that a CM choke meets USB 3.0 signal integrity requirements.
 * Checks: differential bandwidth, impedance matching, eye diagram margins.
 *
 * Returns 1 if compliant, 0 if violation found.
 */
int emi_verify_usb3_choke_si(const emi_cm_choke_t *choke);

/* ===================================================================
 * L7: Automotive EMI Suppression (CISPR 25)
 *
 * Automotive electronics face unique EMC challenges:
 *   - Wide temperature range (-40 to +125 C)
 *   - Battery voltage transients (load dump: up to 40V)
 *   - Multiple noise sources in close proximity
 *   - Long wiring harnesses acting as antennas
 *
 * Reference: CISPR 25 (Vehicles, boats and internal combustion engines)
 *            ISO 7637 (Electrical transients)
 * =================================================================== */

/**
 * Design an automotive DC-DC converter input EMI filter.
 *
 * Requirements (CISPR 25 Class 5, conducted emissions):
 *   - 150 kHz - 108 MHz frequency range
 *   - Limits as low as 20 dBuV in FM band (76-108 MHz)
 *   - Must handle 12V/24V battery with load dump transients
 *
 * This designs a multi-stage filter (DM LC filter + CM choke + ferrite)
 * to meet the particularly strict automotive limits.
 */
int emi_design_automotive_emi_filter(
    double Vin_nominal_V, double Pout_W,
    double freq_sw_Hz, double rise_time_s,
    emi_suppression_system_t *system_out);

/**
 * Compute the conducted emission margins for an automotive design
 * against CISPR 25 limits (all bands: LW, MW, SW, FM, TV, mobile).
 */
int emi_assess_automotive_compliance(const emi_emission_spectrum_t *spectrum,
    double *worst_margin_dB_out, int *worst_band_out);

/* ===================================================================
 * L7: Medical Equipment EMI Suppression
 *
 * Medical equipment has additional constraints:
 *   - Ultra-low leakage current (< 100 uA for patient-connected)
 *   - IEC 60601-1-2 EMC requirements
 *   - Must operate near sensitive diagnostic equipment
 *   - MRI compatibility constraints
 *
 * The challenge: Y-capacitors provide CM filtering but their
 * value is limited by leakage current requirements.
 * Y-cap leakage: I = 2*pi*f*C*V_line (must be < 100 uA for BF/CF)
 * =================================================================== */

/**
 * Design EMI suppression for medical-grade power supply (IEC 60601).
 *
 * Constraints:
 *   - Earth leakage current < 500 uA (Class I) or < 100 uA (Class II)
 *   - Patient leakage current < 100 uA (BF) or < 10 uA (CF)
 *   - Must pass IEC 61000-4-x immunity tests
 *
 * This function limits Y-cap values to meet leakage requirements
 * and compensates with additional CM choke inductance.
 */
int emi_design_medical_emi_filter(
    double Vin_VAC, double Pout_W,
    double max_leakage_current_uA,
    emi_suppression_system_t *system_out);

/* ===================================================================
 * L6: Industrial Motor Drive EMI Suppression
 *
 * PWM motor drives generate severe EMI due to:
 *   - High dv/dt (up to 10 kV/us with IGBTs)
 *   - High currents (10-100A+)
 *   - Long motor cables (10-100m) acting as antennas
 *   - Bearing currents caused by CM voltage
 *
 * Reference: ABB / Siemens technical guides
 *            IEC 61800-3 (EMC for adjustable speed drives)
 * =================================================================== */

/**
 * Design output dv/dt filter for motor drive.
 *
 * Limits the voltage slew rate at the motor terminals to
 * reduce bearing currents and cable reflections.
 *
 * dv/dt_filter: series L with parallel R-C damping
 * L_filter = V_dc / (target_dvdt * C_cable)
 * Reference: von Jouanne et al., IEEE Trans. IA, 1996
 */
int emi_design_motor_dvdt_filter(double V_dc_link_V, double I_motor_A,
    double cable_length_m, double target_dvdt_V_per_us,
    emi_filter_values_t *filter_out);

/**
 * Estimate motor drive conducted EMI based on PWM parameters.
 * The spectrum depends on: modulation index, carrier frequency,
 * dv/dt, and motor cable characteristics.
 */
void emi_estimate_motor_drive_emi(double V_dc_V, double I_rms_A,
    double f_carrier_Hz, double f_fundamental_Hz,
    double dvdt_V_per_us, double cable_length_m,
    emi_emission_spectrum_t *spectrum_out);

/* ===================================================================
 * L8: Spread-Spectrum Clocking for EMI Reduction
 *
 * Spread-spectrum clocking (SSC) deliberately modulates the clock
 * frequency to spread the spectral energy over a wider bandwidth,
 * reducing peak emissions by 5-15 dB without additional components.
 *
 * Common modulation profiles:
 *   - Linear (triangle): simplest, 5-8 dB reduction
 *   - Hershey-kiss: optimized for flat spectrum, 7-15 dB reduction
 *   - Sinusoidal: simple analog implementation, 2-5 dB reduction
 *
 * Reference: Hardin et al., "Spread Spectrum Clock Generation"
 *            IEEE Trans. EMC, 1994
 * =================================================================== */

/**
 * Compute the peak EMI reduction from spread-spectrum clocking.
 *
 * Reduction_dB = 10 * log10(delta_f / RBW)
 * where delta_f = spread bandwidth (e.g., +/- 0.5% of f_clk)
 * and RBW = resolution bandwidth of EMI receiver
 *
 * Typical: 0.5% spread at 100 MHz, RBW=120 kHz => ~6 dB reduction
 */
double emi_ssc_reduction_dB(double center_freq_Hz, double spread_percent,
    double receiver_RBW_Hz);

/**
 * Generate Hershey-kiss modulation profile samples.
 * This profile produces the flattest possible spectrum for a given
 * spread width, maximizing peak EMI reduction.
 *
 * f(t) = f_center * (1 + delta/100 * hk_profile(t/T_mod))
 *
 * Populates freq_samples[] with n_samples of instantaneous frequency.
 */
void emi_ssc_hershey_kiss_profile(int n_samples,
    double spread_percent, double *freq_samples_out);

/* ===================================================================
 * L8: Active EMI Filtering
 *
 * Active EMI filters use op-amp circuits to sense noise and inject
 * a cancellation signal, achieving higher attenuation in smaller
 * volume than passive filters. Particularly useful at low frequencies
 * (150 kHz - 1 MHz) where passive components become large.
 *
 * Reference: Wang et al., "Active EMI Filter for Switching Power"
 *            IEEE Trans. Power Electronics, 2014
 * =================================================================== */

/**
 * Estimate the effective inductance of an active EMI filter.
 *
 * An active filter with op-amp gain G can multiply the apparent
 * inductance by (1 + G), enabling mH-level filtering with uH components.
 *
 * L_effective = L_physical * (1 + G_opamp)
 */
double emi_active_filter_effective_L(double L_physical_H,
    double opamp_gain_V_per_V);

/**
 * Estimate the bandwidth limitation of an active EMI filter.
 *
 * Bandwidth is limited by the op-amp gain-bandwidth product:
 * f_max = GBWP / G_target
 * At frequencies above f_max, the active filter is ineffective.
 */
double emi_active_filter_bandwidth(double opamp_GBWP_Hz,
    double target_gain_V_per_V);

#endif /* EMI_SUPPRESSION_APPLICATIONS_H */
