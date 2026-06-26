/**
 * @file emc_pcb.c
 * @brief PCB-Level EMC Design Rules and Analysis
 *
 * Implements:
 *   - L2: High-speed PCB layout rules (20H rule, 3W rule)
 *   - L4: Decoupling capacitor selection (target impedance method)
 *   - L5: Power distribution network (PDN) analysis
 *   - L7: PCB stackup optimization for EMC
 *
 * References:
 *   - Ott, H.W. "EMC Engineering" Ch.16 (2009)
 *   - Bogatin, E. "Signal and Power Integrity — Simplified" 2nd Ed (2010)
 *   - Johnson, H. "High-Speed Digital Design" (1993)
 *   - IPC-2141A (Controlled Impedance)
 */

#include "emc_compliance.h"
#include "emc_emission.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L2: The 20H Rule
 * ============================================================================
 *
 * The "20H Rule" states that the ground plane should extend beyond
 * the power plane edge by at least 20 times the dielectric height
 * between them. This reduces fringing field radiation from the
 * power-ground plane pair acting as a patch antenna.
 *
 * Radiation reduction at the board edge:
 *   At 20H: ~70% reduction in fringing (≈10 dB)
 *   At 50H: ~80% reduction
 *   At 100H: ~90% reduction (~20 dB)
 *
 * Critical frequency: f_critical = c/(20*H*sqrt(epsilon_r))
 * Above this frequency, the 20H rule provides diminishing returns.
 */

/**
 * @brief Compute minimum ground plane oversize for 20H rule
 *
 * @param dielectric_height_mm  Height between power and ground planes [mm]
 * @return Minimum ground plane extension beyond power plane [mm]
 */
double emc_pcb_20h_rule(double dielectric_height_mm)
{
    return 20.0 * dielectric_height_mm;
}

/**
 * @brief Compute fringing field suppression from oversize ratio
 *
 * Suppression_dB ≈ 10 * log10(1 + 0.035 * N_H)
 * where N_H is the multiple of H (e.g., 20 for 20H)
 *
 * @param oversize_mm       Actual ground oversize beyond power plane [mm]
 * @param dielectric_height_mm  Height between planes [mm]
 * @return Estimated fringing suppression [dB]
 */
double emc_pcb_fringing_suppression(double oversize_mm,
                                     double dielectric_height_mm)
{
    if (dielectric_height_mm <= 0.0) return 0.0;
    double N_H = oversize_mm / dielectric_height_mm;
    /* Empirical fit to full-wave simulation data */
    return 10.0 * log10(1.0 + 0.035 * N_H);
}

/**
 * @brief Compute board-edge radiation critical frequency
 *
 * f_c = c / (20 * H * sqrt(epsilon_r))
 *
 * Above this frequency, the board edge radiates significantly.
 *
 * @param dielectric_height_m  Height between planes [m]
 * @param epsilon_r            Relative permittivity
 * @return Critical frequency [Hz]
 */
double emc_pcb_edge_critical_freq(double dielectric_height_m, double epsilon_r)
{
    if (dielectric_height_m <= 0.0 || epsilon_r <= 0.0) return INFINITY;
    return EMC_C0_MPS / (20.0 * dielectric_height_m * sqrt(epsilon_r));
}

/* ============================================================================
 * L2: The 3W Rule for Trace Spacing
 * ============================================================================
 *
 * To minimize crosstalk between parallel PCB traces, the
 * center-to-center spacing should be at least 3 times the trace width.
 *
 * At 3W spacing:
 *   - Capacitive crosstalk: ≈ -23 dB  (for 50Ω microstrip, FR4)
 *   - Inductive crosstalk: ≈ -20 dB  (for same conditions)
 *
 * At 10W spacing:
 *   - Crosstalk drops below -40 dB
 *
 * This is a rule-of-thumb; exact crosstalk depends on:
 *   - Trace geometry (width, height above plane, copper thickness)
 *   - Dielectric constant
 *   - Signal rise time
 */

/**
 * @brief Estimate crosstalk from trace spacing
 *
 * Based on 3W rule extrapolation:
 *   Xtalk_dB(s) = Xtalk_dB(3W) - 20*log10(s/(3*w))
 *               ≈ -20 - 20*log10(s/(3*w))
 *
 * @param center_spacing_mm  Center-to-center spacing [mm]
 * @param trace_width_mm     Trace width [mm]
 * @return Estimated crosstalk [dB]
 */
double emc_pcb_3w_xtalk_estimate(double center_spacing_mm,
                                  double trace_width_mm)
{
    if (trace_width_mm <= 0.0 || center_spacing_mm <= 0.0) return -DBL_MAX;
    double ratio = center_spacing_mm / (3.0 * trace_width_mm);
    if (ratio <= 0.0) return 0.0;  /* Touching */
    return -20.0 - 20.0 * log10(ratio);
}

/* ============================================================================
 * L4: Decoupling Capacitor Selection — Target Impedance Method
 * ============================================================================
 *
 * The target impedance concept (Larry Smith):
 *
 *   Z_target = (Vdd * ripple%) / I_transient
 *
 * For a 3.3V supply with 5% ripple and 1A transient:
 *   Z_target = (3.3 * 0.05) / 1.0 = 0.165 ohm
 *
 * The PDN must present impedance ≤ Z_target across the entire
 * frequency range of interest (DC to f_max of the IC).
 *
 * Decoupling capacitors are placed in parallel to reduce PDN impedance.
 * Each capacitor has a characteristic:
 *   - C: capacitance [F]
 *   - ESL: equivalent series inductance [H] (dominates at high freq)
 *   - ESR: equivalent series resistance [ohm] (dominates at resonance)
 *
 * The impedance of N identical capacitors in parallel:
 *   |Z_N| = |ESR/N + j*(w*ESL/N - 1/(w*C*N))|
 *
 * For a broadband decoupling network, capacitors of different values
 * are placed in parallel to cover different frequency ranges:
 *   - Bulk capacitors (10-100 uF, electrolytic): DC to ~100 kHz
 *   - Ceramic capacitors (0.1-1 uF, MLCC): 100 kHz to 10 MHz
 *   - Small MLCC (1-10 nF): 10 MHz to 100 MHz
 *   - On-die capacitance: >100 MHz
 *
 * Selection algorithm:
 *   1. Choose bulk capacitance: C_bulk = I_max * dt / dV
 *   2. Choose MLCC for mid-frequency: C_mlcc such that f_srf > f_target
 *   3. Choose high-freq MLCC: C_hf such that f_srf > f_max
 */

/**
 * @brief Compute target impedance for PDN design
 *
 * Z_target = Vdd * ripple / I_max  [ohm]
 *
 * @param vdd_v         Supply voltage [V]
 * @param ripple_percent Ripple tolerance [%]
 * @param i_max_a       Maximum transient current [A]
 * @return Target impedance [ohm]
 */
double emc_pdn_target_impedance(double vdd_v, double ripple_percent,
                                 double i_max_a)
{
    if (i_max_a <= 0.0 || vdd_v <= 0.0) return INFINITY;
    return vdd_v * (ripple_percent / 100.0) / i_max_a;
}

/**
 * @brief Compute minimum bulk decoupling capacitance
 *
 * C_min = I_max * dt / dV_max
 *
 * where dt is the time the capacitor must hold the voltage
 * until the regulator can respond (typically 1-10 us for switchers,
 * 0.1-1 us for LDOs).
 *
 * @param i_max_a      Maximum transient current [A]
 * @param dt_s         Regulator response time [s]
 * @param dv_max_v     Maximum allowable voltage droop [V]
 * @return Minimum bulk capacitance [F]
 */
double emc_pdn_bulk_capacitance(double i_max_a, double dt_s, double dv_max_v)
{
    if (dv_max_v <= 0.0 || dt_s <= 0.0) return INFINITY;
    return i_max_a * dt_s / dv_max_v;
}

/**
 * @brief Decoupling capacitor impedance vs frequency
 *
 * Z_cap(f) = ESR + j*(2*pi*f*ESL - 1/(2*pi*f*C))
 *
 * @param capacitance_f  Capacitance [F]
 * @param esl_h          ESL [H]
 * @param esr_ohm        ESR [ohm]
 * @param freq_hz        Frequency [Hz]
 * @return Impedance magnitude [ohm]
 */
double emc_pdn_cap_impedance(double capacitance_f, double esl_h,
                              double esr_ohm, double freq_hz)
{
    double omega = 2.0 * M_PI * freq_hz;
    double X_L = omega * esl_h;
    double X_C = -1.0 / (omega * capacitance_f);
    double X = X_L + X_C;
    return sqrt(esr_ohm * esr_ohm + X * X);
}

/**
 * @brief Calculate number of decoupling capacitors needed
 *
 * N = Z_cap(f_peak) / Z_target
 *
 * At the parallel resonance frequency of the capacitor array:
 *   f_peak = 1/(2*pi*sqrt(ESL*C))
 *   Z_min = ESR
 *
 * @param capacitance_f   Per-capacitor capacitance [F]
 * @param esl_h           Per-capacitor ESL [H]
 * @param esr_ohm         Per-capacitor ESR [ohm]
 * @param z_target_ohm    Target impedance [ohm]
 * @return Number of capacitors needed
 */
int emc_pdn_capacitor_count(double capacitance_f, double esl_h,
                              double esr_ohm, double z_target_ohm)
{
    double f_srf = 1.0 / (2.0 * M_PI * sqrt(esl_h * capacitance_f));
    double z_at_srf = emc_pdn_cap_impedance(capacitance_f, esl_h,
                                             esr_ohm, f_srf);

    if (z_at_srf <= 0.0 || z_target_ohm <= 0.0) return 1;

    /* N in parallel: Z_effective = Z/N */
    int N = (int)ceil(z_at_srf / z_target_ohm);
    return (N > 0) ? N : 1;
}

/* ============================================================================
 * L5: PDN Impedance Profile Analysis
 * ============================================================================
 *
 * A complete PDN impedance profile shows:
 *   1. VRM impedance (DC to ~1 kHz): very low impedance
 *   2. VRM loop inductance dominating (~1 kHz to ~100 kHz): Z = j*w*L
 *   3. Bulk capacitor resonance (10-100 kHz): Z dip at f_srf
 *   4. MLCC capacitor array resonance (1-10 MHz): Z dip, then rise
 *   5. Plane capacitance (PCB planes): typically small
 *   6. Package/Die capacitance: >100 MHz domain
 *
 * Flat impedance design:
 *   Choose capacitors so that Z does not exceed Z_target at any
 *   frequency from DC to f_max of the IC.
 */

/**
 * @brief PDN decoupling network parameters
 */
typedef struct {
    double vrm_resistance_ohm;
    double vrm_inductance_h;
    double bulk_capacitance_f;
    double bulk_esr_ohm;
    double bulk_esl_h;
    double mlcc_capacitance_f;
    double mlcc_esr_ohm;
    double mlcc_esl_h;
    double mlcc_count;
    double plane_capacitance_f;
} emc_pdn_network_t;

/**
 * @brief Compute PDN impedance at a given frequency
 *
 * Simplified model: all elements in parallel.
 *
 * @param pdn      PDN network parameters
 * @param freq_hz  Frequency [Hz]
 * @return PDN impedance magnitude [ohm]
 */
double emc_pdn_impedance(const emc_pdn_network_t *pdn, double freq_hz)
{
    if (!pdn || freq_hz <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * freq_hz;

    /* VRM impedance */
    double z_vrm_real = pdn->vrm_resistance_ohm;
    double z_vrm_imag = omega * pdn->vrm_inductance_h;
    double z_vrm_mag = sqrt(z_vrm_real * z_vrm_real +
                             z_vrm_imag * z_vrm_imag);

    /* Bulk capacitor impedance */
    double z_bulk_mag = emc_pdn_cap_impedance(pdn->bulk_capacitance_f,
                                               pdn->bulk_esl_h,
                                               pdn->bulk_esr_ohm, freq_hz);

    /* MLCC array (N in parallel) */
    double z_mlcc_mag = emc_pdn_cap_impedance(
        pdn->mlcc_capacitance_f * pdn->mlcc_count,
        pdn->mlcc_esl_h / pdn->mlcc_count,
        pdn->mlcc_esr_ohm / pdn->mlcc_count, freq_hz);

    /* Plane capacitance */
    double z_plane_mag;
    if (pdn->plane_capacitance_f > 0.0) {
        z_plane_mag = 1.0 / (omega * pdn->plane_capacitance_f);
    } else {
        z_plane_mag = INFINITY;
    }

    /* All elements in parallel: Z_total = 1 / (sum_i 1/Z_i)
     * For simplicity, only exact at resonance where Z is real.
     * Broadband estimate: parallel combination of magnitudes. */
    double admit_vrm  = (z_vrm_mag > 0.0)  ? 1.0 / z_vrm_mag  : 0.0;
    double admit_bulk = (z_bulk_mag > 0.0) ? 1.0 / z_bulk_mag : 0.0;
    double admit_mlcc = (z_mlcc_mag > 0.0) ? 1.0 / z_mlcc_mag : 0.0;
    double admit_plane = (z_plane_mag > 0.0 && z_plane_mag < INFINITY)
                         ? 1.0 / z_plane_mag : 0.0;

    double admit_total = admit_vrm + admit_bulk + admit_mlcc + admit_plane;
    if (admit_total <= 0.0) return INFINITY;

    return 1.0 / admit_total;
}

/* ============================================================================
 * L7: Application — PCB Stackup Optimization for EMC
 * ============================================================================
 *
 * A well-designed PCB stackup is the foundation of EMC.
 *
 * Key stackup rules:
 *   1. Always have adjacent solid ground and power planes
 *   2. Place high-speed signals on layers adjacent to solid planes
 *   3. Avoid splits in return planes under critical signals
 *   4. Minimize layer-to-layer transition vias (each via = stub antenna)
 *   5. Use buried capacitance (thin laminate between PWR-GND) for PDN
 *
 * For a 4-layer board (classic stackup):
 *   Layer 1 (Top):    High-speed signals, components
 *   Layer 2:          Ground plane (solid, unbroken)
 *   Layer 3:          Power plane (solid)
 *   Layer 4 (Bottom): Low-speed signals, components
 *
 * For a 6-layer board:
 *   Layer 1:  Signals (high-speed, routed to adjacent plane)
 *   Layer 2:  Ground plane
 *   Layer 3:  Signals (high-speed, stripline)
 *   Layer 4:  Signals (high-speed, stripline, orthogonal routing)
 *   Layer 5:  Power plane
 *   Layer 6:  Signals (low-speed)
 */

/**
 * @brief PCB layer stackup structure
 */
typedef struct {
    int     num_layers;
    double  total_thickness_mm;
    double  layer_thickness_mm[16];
    double  dielectric_thickness_mm[16];
    double  dielectric_constant[16];
    int     layer_type[16];     /* 0=signal, 1=ground, 2=power */
} emc_pcb_stackup_t;

/**
 * @brief Compute plane capacitance for power-ground plane pair
 *
 * C_plane = epsilon0 * epsilon_r * A / d
 *
 * For typical FR4 (εr=4.3) at 2 mil (50 um) separation
 * and 100 cm^2 area:
 *   C_plane ≈ 0.76 nF
 *
 * This provides high-frequency decoupling above ~100 MHz
 * when discrete capacitors are inductive.
 *
 * @param area_m2              Plane overlap area [m^2]
 * @param separation_m         Dielectric thickness between planes [m]
 * @param epsilon_r            Dielectric constant
 * @return Plane capacitance [F]
 */
double emc_pcb_plane_capacitance(double area_m2, double separation_m,
                                  double epsilon_r)
{
    if (separation_m <= 0.0 || area_m2 <= 0.0) return 0.0;
    return EMC_EPSILON0_FPM * epsilon_r * area_m2 / separation_m;
}

/**
 * @brief Compute microstrip trace impedance (approximate)
 *
 * For a microstrip on FR4 (εr=4.3):
 *   Z0 ≈ 87 / sqrt(εr+1.41) * ln(5.98*h/(0.8*w+t))
 *
 * where h = height above plane, w = trace width, t = copper thickness
 *
 * @param height_m              Dielectric height above ground plane [m]
 * @param trace_width_m         Trace width [m]
 * @param copper_thickness_m    Copper thickness [m]
 * @param epsilon_r             Dielectric constant
 * @return Characteristic impedance [ohm]
 */
double emc_microstrip_impedance(double height_m, double trace_width_m,
                                 double copper_thickness_m, double epsilon_r)
{
    if (height_m <= 0.0 || trace_width_m <= 0.0) return 0.0;

    /* IPC-2141A formula for microstrip */
    double w_eff = trace_width_m + copper_thickness_m * 1.25 / M_PI *
                   (1.0 + log(4.0 * M_PI * trace_width_m / copper_thickness_m));

    /* Handle the case where copper_thickness = 0 */
    if (copper_thickness_m <= 0.0) w_eff = trace_width_m;

    double h_eff = height_m;

    if (w_eff / h_eff <= 1.0) {
        /* Narrow trace */
        double term = 8.0 * h_eff / w_eff + w_eff / (4.0 * h_eff);
        return 60.0 / sqrt(0.475 * epsilon_r + 0.67) * log(term);
    } else {
        /* Wide trace */
        double term = w_eff / h_eff + 2.42 - 0.44 * h_eff / w_eff +
                      pow(1.0 - h_eff / w_eff, 6.0);
        return 120.0 * M_PI / (sqrt(epsilon_r) * term);
    }
}

/**
 * @brief Compute stripline trace impedance (approximate)
 *
 * For a symmetric stripline (offset = 0, centered between two planes):
 *   Z0 ≈ 60/sqrt(εr) * ln(4*h/(0.67*π*(0.8*w+t)))
 *
 * @param height_m              Half the total separation between planes [m]
 * @param trace_width_m         Trace width [m]
 * @param copper_thickness_m    Copper thickness [m]
 * @param epsilon_r             Dielectric constant
 * @return Characteristic impedance [ohm]
 */
double emc_stripline_impedance(double height_m, double trace_width_m,
                                double copper_thickness_m, double epsilon_r)
{
    if (height_m <= 0.0 || trace_width_m <= 0.0 || epsilon_r <= 0.0) return 0.0;

    double w_eff = trace_width_m;
    if (copper_thickness_m > 0.0) {
        w_eff = trace_width_m + copper_thickness_m / M_PI *
                log(2.0 * height_m / copper_thickness_m);
    }

    double term = 4.0 * height_m / (0.67 * M_PI * (0.8 * w_eff));

    return 60.0 / sqrt(epsilon_r) * log(term);
}

/**
 * @brief Critical trace length for transmission-line effects
 *
 * A trace should be treated as a transmission line when its length
 * exceeds:
 *   L_crit = tr / (2 * T_pd)
 *
 * where tr = signal rise time, T_pd = propagation delay per unit length.
 *
 * For FR4 microstrip: T_pd ≈ 5.7 ns/m (≈ 140-180 ps/inch)
 *
 * If L_trace > L_crit, termination may be needed to prevent
 * reflections and ringing — both of which increase EMI.
 *
 * @param rise_time_s          Signal rise time [s]
 * @param prop_delay_s_per_m   Propagation delay per meter [s/m]
 * @return Critical length [m]
 */
double emc_critical_trace_length(double rise_time_s,
                                  double prop_delay_s_per_m)
{
    if (prop_delay_s_per_m <= 0.0 || rise_time_s <= 0.0) return 0.0;
    return rise_time_s / (2.0 * prop_delay_s_per_m);
}

/**
 * @brief Estimate FR4 microstrip propagation delay
 *
 * T_pd = sqrt(ε_eff) / c  [s/m]
 * ε_eff ≈ 0.475 * ε_r + 0.67  (Schneider empirical)
 *
 * @param epsilon_r  Dielectric constant
 * @return Propagation delay [s/m]
 */
double emc_fr4_propagation_delay(double epsilon_r)
{
    if (epsilon_r <= 0.0) return 0.0;
    double epsilon_eff = 0.475 * epsilon_r + 0.67;
    return sqrt(epsilon_eff) / EMC_C0_MPS;
}
