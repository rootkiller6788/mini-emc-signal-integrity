/**
 * @file emc_filter.c
 * @brief EMI Filter Design -- LC, Pi, T Filters; CM Choke; Mains Filter for SMPS
 *
 * Implements:
 *   - L1: Insertion loss definition and computation
 *   - L2: Filter topology transfer functions (LC, Pi, T)
 *   - L3: s-domain analysis of filter transfer functions
 *   - L5: CM choke design algorithm
 *   - L6: Mains EMI filter design for SMPS
 *   - L5: Parasitic-aware component models
 *
 * References:
 *   - Paul, C.R. "Introduction to EMC" Ch.8 (2006)
 *   - Ozenbaugh, R.L. "EMI Filter Design" 3rd Ed (2012)
 *   - CISPR 17: Methods of measurement of suppression characteristics
 */

#include "emc_filter.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * L3: Filter Transfer Functions (s-domain)
 * ============================================================================
 *
 * For an LC low-pass filter with source impedance Z_s and load Z_l:
 *
 * Single LC (series L, shunt C):
 *   H(s) = (1/(s*C)) || Z_l / (s*L + (1/(s*C)) || Z_l)
 *   where || denotes parallel combination
 *
 * For identical impedances Z_s = Z_l = Z0:
 *   H(s) = Z0 / (s*L + Z0 + s^2*L*C*Z0/(1+s*C*Z0))
 *
 * Simplified for Z_s = Z_l = R (resistive):
 *
 * LC filter:
 *   H(s) = 1 / (1 + s*L/R + s^2*L*C)
 *   This is a 2nd-order low-pass with:
 *   omega_c = 1/sqrt(L*C)
 *   zeta = sqrt(L/C) / (2*R)  (damping factor)
 *
 * Pi filter (C1 - L - C2):
 *   H(s) = 1 / (1 + s*(L/R + R*C1 + R*C2) + s^2*(L*C2 + L*C1) + s^3*L*C1*R*C2)
 *
 * T filter (L1 - C - L2):
 *   H(s) = 1 / (1 + s*(L1+L2)/R + s^2*(L1+L2)*C + s^3*L1*C*L2/R)
 *
 * Insertion Loss:
 *   IL(f) = -20*log10(|H(j*omega)|)
 *         = 20*log10(|V_no_filter|/|V_with_filter|)
 */

/**
 * @brief Compute LC filter transfer function magnitude at a frequency
 *
 * H(s) = 1 / (1 + s*L/R + s^2*L*C)
 * where s = j*omega, R = parallel combination of Z_s and Z_l
 *
 * |H(jw)| = 1 / sqrt( (1 - w^2*L*C)^2 + (w*L/R)^2 )
 */
static double filter_lc_response(double freq_hz, double L_h, double C_f,
                                  double z_source, double z_load)
{
    double omega = 2.0 * M_PI * freq_hz;
    double R_eq;

    /* Source and load in parallel (for transfer function derivation) */
    if (z_source <= 0.0 || z_load <= 0.0) return 0.0;
    R_eq = (z_source * z_load) / (z_source + z_load);

    double wL = omega * L_h;
    double wC = omega * C_f;

    /* Denominator: sqrt( (1 - w^2*L*C)^2 + (w*L/R_eq)^2 ) */
    double re = 1.0 - wL * wC;
    double im = wL / R_eq;
    double mag = sqrt(re * re + im * im);

    if (mag <= 0.0) return 1e-15;
    return 1.0 / mag;
}

/**
 * @brief Compute Pi filter transfer function magnitude
 *
 * H(s) = (1/(s*C2)||R) / (s*L + (1/(s*C1)||(1/(s*C2)||R)))
 *
 * Simplified for Z_s = Z_l = R:
 * |H(jw)| = 1 / sqrt( (1 - w^2*L*(C1+C2))^2 + (w*L/R - w^3*L*C1*R*C2)^2 )
 */
static double filter_pi_response(double freq_hz, double L_h,
                                  double C1_f, double C2_f,
                                  double z_source, double z_load)
{
    double omega = 2.0 * M_PI * freq_hz;

    /* For symmetric Pi filter with Z_s = Z_l = R */
    double R = (z_source + z_load) / 2.0;
    if (R <= 0.0) return 0.0;

    /* Denominator for Pi filter:
     * re = 1 - w^2*L*(C1+C2)
     * im = w*L/R - w^3*L*C1*R*C2
     */
    double w2LCsum = omega * omega * L_h * (C1_f + C2_f);
    double re = 1.0 - w2LCsum;

    double w3LCRC = omega * omega * omega * L_h * C1_f * R * C2_f;
    double im = (omega * L_h) / R - w3LCRC;

    double mag = sqrt(re * re + im * im);
    if (mag <= 0.0) return 1e-15;
    return 1.0 / mag;
}

/**
 * @brief Compute multi-stage (two LC) filter response
 *
 * Two cascaded LC sections:
 * H_total(s) = H_LC1(s) * H_LC2(s)
 *
 * Approximation: assume stages are isolated (Z_load of stage 1
 * equals Z_source of stage 2, giving proper termination).
 */
static double filter_two_stage_response(double freq_hz,
                                         double L1_h, double C1_f,
                                         double L2_h, double C2_f,
                                         double z_source, double z_load)
{
    double h1 = filter_lc_response(freq_hz, L1_h, C1_f, z_source, z_load);
    double h2 = filter_lc_response(freq_hz, L2_h, C2_f, z_source, z_load);
    return h1 * h2;
}

/* ============================================================================
 * L2: Filter Component Calculation
 * ============================================================================
 *
 * Given a target cutoff frequency and impedance, calculate L and C.
 *
 * For an LC filter:
 *   f_c = 1 / (2*pi*sqrt(L*C))
 *   Z0  = sqrt(L/C)  (characteristic impedance)
 *
 * Optimal power transfer: Z0 = sqrt(Z_source * Z_load)
 *
 * Solving:
 *   C = 1 / (2*pi*f_c * Z0)
 *   L = Z0 / (2*pi*f_c)
 *
 * For a Pi filter:
 *   Each C is C/2 (two capacitors in parallel equivalent)
 *   Or more commonly: C1 = C2 = C/2
 *
 * For a T filter:
 *   Each L is L/2
 */

void emc_filter_calculate_lc(const emc_filter_design_params_t *params,
                              emc_filter_values_t *values_out)
{
    if (!params || !values_out) return;
    memset(values_out, 0, sizeof(*values_out));

    double Z0 = sqrt(params->source_impedance_ohm *
                     params->load_impedance_ohm);
    double fc = params->cutoff_freq_hz;
    double omega_c = 2.0 * M_PI * fc;

    if (fc <= 0.0 || Z0 <= 0.0) return;

    switch (params->topology) {
        case EMC_FILTER_L_SERIES:
            /* Series L, shunt C */
            values_out->l1_h = Z0 / omega_c;
            values_out->c1_f = 1.0 / (omega_c * Z0);
            break;

        case EMC_FILTER_PI:
            /* Pi: C1 - L - C2
             * Each C = C/2 for equivalent cutoff */
            values_out->c1_f = 0.5 / (omega_c * Z0);
            values_out->l1_h = Z0 / omega_c;
            values_out->c2_f = 0.5 / (omega_c * Z0);
            break;

        case EMC_FILTER_T:
            /* T: L1 - C - L2
             * Each L = L/2 for equivalent cutoff */
            values_out->l1_h = 0.5 * Z0 / omega_c;
            values_out->c1_f = 1.0 / (omega_c * Z0);
            values_out->l2_h = 0.5 * Z0 / omega_c;
            break;

        case EMC_FILTER_SINGLE_C:
            /* Shunt C only: f_c = 1/(2*pi*R*C) */
            values_out->c1_f = 1.0 / (2.0 * M_PI * fc *
                (params->source_impedance_ohm * params->load_impedance_ohm /
                 (params->source_impedance_ohm + params->load_impedance_ohm)));
            break;

        case EMC_FILTER_SINGLE_L:
            /* Series L only: f_c = R/(2*pi*L) */
            values_out->l1_h = (params->source_impedance_ohm +
                                params->load_impedance_ohm) / omega_c;
            break;

        case EMC_FILTER_LC_CL:
            /* C-L (capacitor-input): swap L and C */
            values_out->c1_f = 1.0 / (omega_c * Z0);
            values_out->l1_h = Z0 / omega_c;
            break;

        case EMC_FILTER_TWO_STAGE:
            /* Two cascaded LC sections */
            values_out->l1_h = Z0 / omega_c;
            values_out->c1_f = 1.0 / (omega_c * Z0);
            values_out->l2_h = Z0 / omega_c;
            values_out->c2_f = 1.0 / (omega_c * Z0);
            break;

        default:
            break;
    }

    if (params->is_common_mode) {
        values_out->cm_choke_h = values_out->l1_h;
        values_out->leakage_inductance_h = values_out->l1_h * 0.01;
    }
}

/* ============================================================================
 * L2: Insertion Loss Computation
 * ============================================================================
 *
 * IL(f) = -20*log10(|H(f)|)
 *       = 20*log10(|V_without_filter| / |V_with_filter|)
 *
 * We compute the filter transfer function for each topology and
 * convert to insertion loss.
 */

double emc_filter_insertion_loss(const emc_filter_values_t *values,
                                  emc_filter_topology_t topology,
                                  double freq_hz,
                                  double z_source, double z_load)
{
    if (!values || freq_hz <= 0.0) return 0.0;

    double mag_H;

    switch (topology) {
        case EMC_FILTER_L_SERIES:
        case EMC_FILTER_LC_CL:
            mag_H = filter_lc_response(freq_hz, values->l1_h, values->c1_f,
                                        z_source, z_load);
            break;

        case EMC_FILTER_PI:
            mag_H = filter_pi_response(freq_hz, values->l1_h,
                                        values->c1_f, values->c2_f,
                                        z_source, z_load);
            break;

        case EMC_FILTER_T:
            /* T filter can be approximated as Pi-equivalent */
            mag_H = filter_lc_response(freq_hz,
                                        values->l1_h + values->l2_h,
                                        values->c1_f,
                                        z_source, z_load);
            break;

        case EMC_FILTER_SINGLE_C:
            {
                double omega = 2.0 * M_PI * freq_hz;
                double R_eq = (z_source * z_load) / (z_source + z_load);
                double wRC = omega * R_eq * values->c1_f;
                mag_H = 1.0 / sqrt(1.0 + wRC * wRC);
            }
            break;

        case EMC_FILTER_SINGLE_L:
            {
                double omega = 2.0 * M_PI * freq_hz;
                double R_total = z_source + z_load;
                double wL_over_R = omega * values->l1_h / R_total;
                mag_H = 1.0 / sqrt(1.0 + wL_over_R * wL_over_R);
            }
            break;

        case EMC_FILTER_TWO_STAGE:
            mag_H = filter_two_stage_response(freq_hz,
                                               values->l1_h, values->c1_f,
                                               values->l2_h, values->c2_f,
                                               z_source, z_load);
            break;

        default:
            mag_H = 1.0;
            break;
    }

    if (mag_H <= 1e-15) return 300.0;  /* Very large attenuation */
    return -20.0 * log10(mag_H);
}

/**
 * @brief Find frequency where filter achieves required attenuation
 *
 * Uses iterative search (binary search on log scale) since the
 * frequency response is monotonic for low-pass filters.
 */
double emc_filter_attenuation_frequency(const emc_filter_values_t *values,
                                         emc_filter_topology_t topology,
                                         double z_source, double z_load,
                                         double required_attn_db)
{
    if (!values || required_attn_db <= 0.0) return INFINITY;

    /* Binary search on log10(f) */
    double f_low = 1e3;    /* 1 kHz */
    double f_high = 1e9;   /* 1 GHz */
    double il_low = emc_filter_insertion_loss(values, topology, f_low,
                                               z_source, z_load);
    double il_high = emc_filter_insertion_loss(values, topology, f_high,
                                                z_source, z_load);

    /* If even at 1 GHz we don't reach required attenuation, return INFINITY */
    if (il_high < required_attn_db) return INFINITY;

    /* If at 1 kHz we already exceed required attenuation, return f_low */
    if (il_low >= required_attn_db) return f_low;

    /* Binary search */
    for (int iter = 0; iter < 60; iter++) {
        double log_low = log10(f_low);
        double log_high = log10(f_high);
        double log_mid = (log_low + log_high) / 2.0;
        double f_mid = pow(10.0, log_mid);

        double il_mid = emc_filter_insertion_loss(values, topology, f_mid,
                                                   z_source, z_load);

        if (il_mid < required_attn_db) {
            f_low = f_mid;
        } else {
            f_high = f_mid;
        }

        if (f_high - f_low < 1.0) break;  /* Converged within 1 Hz */
    }

    return f_high;
}

/* ============================================================================
 * L5: CM Choke Design Algorithm
 * ============================================================================
 *
 * A common-mode choke consists of two windings on a single magnetic
 * core. The CM current produces flux that adds (both windings in phase),
 * while the DM current produces flux that cancels (windings opposite).
 *
 * CM inductance: L_cm = N^2 * A_L
 *   where A_L = core inductance factor [nH/turn^2]
 *
 * DM leakage inductance: L_leak = L_cm * (1 - k)
 *   where k = coupling coefficient (0.98 - 0.995 for toroidal cores)
 *
 * Saturation constraint:
 *   B_max = (L_cm * I_cm_max) / (N * A_e)  must be < B_sat
 *   I_sat = (B_sat * N * A_e) / L_cm
 *
 * Where:
 *   A_e = core effective cross-sectional area [m^2]
 *   B_sat = saturation flux density [T]
 *
 * Design procedure:
 *   1. Calculate N = sqrt(L_cm_required / A_L)
 *   2. Check saturation: I_sat > I_cm_max ?
 *   3. If saturates, increase N or choose larger core
 */

void emc_cm_choke_design(const emc_cm_choke_params_t *params,
                          emc_cm_choke_result_t *result_out)
{
    if (!params || !result_out) return;
    memset(result_out, 0, sizeof(*result_out));

    double A_L_H_per_turn2 = params->al_nh_per_turn2 * 1e-9;
    if (A_L_H_per_turn2 <= 0.0 || params->required_cm_inductance_h <= 0.0) {
        return;
    }

    /* Step 1: Required number of turns */
    double N_exact = sqrt(params->required_cm_inductance_h / A_L_H_per_turn2);
    int N = (int)(ceil(N_exact));
    if (N < 1) N = 1;

    result_out->turns = N;
    result_out->achieved_cm_h = N * N * A_L_H_per_turn2;

    /* Step 2: Leakage inductance */
    double k = params->coupling_coefficient;
    if (k < 0.0) k = 0.0;
    if (k > 1.0) k = 1.0;
    result_out->leakage_inductance_h = result_out->achieved_cm_h * (1.0 - k);

    /* Step 3: Saturation current
     * B = (L * I) / (N * A_e)
     * I_sat = B_sat * N * A_e / L
     */
    double A_e_m2 = params->core_ae_mm2 * 1e-6;
    double B_sat = params->core_bsat_t;

    if (A_e_m2 > 0.0 && result_out->achieved_cm_h > 0.0) {
        result_out->saturation_current_a =
            (B_sat * N * A_e_m2) / result_out->achieved_cm_h;
    } else {
        result_out->saturation_current_a = INFINITY;
    }

    result_out->is_safe =
        (params->max_cm_current_a <= result_out->saturation_current_a) ? 1 : 0;
}

double emc_cm_choke_impedance(const emc_cm_choke_result_t *choke,
                               double freq_hz, double core_loss_factor)
{
    if (!choke || freq_hz <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * freq_hz;
    double X_L = omega * choke->achieved_cm_h;

    /* Core loss resistance increases with frequency (eddy current, hysteresis)
     * R_core ~ core_loss_factor * X_L */
    double R_core = core_loss_factor * X_L;

    return sqrt(X_L * X_L + R_core * R_core);
}

/* ============================================================================
 * L6: Canonical Problem -- Mains EMI Filter for SMPS
 * ============================================================================
 *
 * Design a complete mains-input EMI filter for a switch-mode power supply.
 *
 * The filter typically uses:
 *   - CM choke (toroidal core, high permeability) for common-mode attenuation
 *   - X-capacitors (across L-N) for differential-mode attenuation
 *   - Y-capacitors (L-G, N-G) for common-mode attenuation
 *   - Optional DM choke (or rely on CM choke leakage inductance)
 *
 * Safety constraints:
 *   - Y-capacitor leakage current: I_leak = 2*pi*f_line * 2*C_y * V_line
 *     Must be < 0.5 mA (medical), < 3.5 mA (IT equipment), < 5 mA (industrial)
 *   - X-capacitors must withstand AC line voltage + transients
 *   - Discharge resistor for X-capacitors (safety requirement)
 *
 * Design procedure:
 *   1. Determine required attenuation at switching frequency
 *   2. Size CM choke for low-frequency CM attenuation
 *   3. Size X-capacitors for DM attenuation
 *   4. Size Y-capacitors subject to leakage current constraint
 *   5. Verify 2-stage attenuation is adequate
 */

void emc_mains_filter_design(const emc_mains_filter_params_t *params,
                              emc_mains_filter_values_t *values_out)
{
    if (!params || !values_out) return;
    memset(values_out, 0, sizeof(*values_out));

    double f_sw  = params->switching_freq_hz;
    double V_line = params->line_voltage_vrms;
    double f_line = params->line_freq_hz;

    /* Step 1: Estimate required DM attenuation
     * For a typical SMPS, the DM noise at the switching frequency
     * fundamental is approximately 100-120 dBuV (before filtering).
     * CISPR 22 Class B QP limit at 150 kHz is 66 dBuV.
     * So we need roughly 120 - 66 = 54 dB, plus margin = ~60 dB.
     *
     * We''ll use a target of 60 dB at the switching frequency.
     */

    /* Step 2: Choose X-capacitor value
     * Size based on switching frequency: lower f_sw needs larger C_x
     * Practical values: 0.1 uF (high f_sw) to 1.0 uF (low f_sw)
     */
    double C_x = (f_sw > 500e3) ? 0.1e-6 :
                 (f_sw > 100e3) ? 0.47e-6 : 1.0e-6;
    values_out->cx1_f = C_x;
    values_out->cx2_f = C_x;  /* Second X-cap for Pi configuration */

    /* Step 3: Choose DM choke (or rely on CM choke leakage)
     * The DM corner frequency: f_c_dm = 1/(2*pi*sqrt(L_dm * C_x))
     * Target f_c = f_sw / 10 for effective attenuation
     * Typical CM choke leakage gives L_dm = 0.5%-2% of L_cm.
     */
    /* Step 4: Design CM choke
     * Target L_cm = 10-30 mH (typical for offline SMPS)
     */
    double L_cm_target = 27e-3;  /* 27 mH */
    values_out->cm_choke_h = L_cm_target;
    values_out->dm_choke_h = L_cm_target * 0.01;  /* 1% leakage = effective DM choke */

    /* Step 5: Y-capacitors
     * Maximum leakage current constraint:
     *   I_leak = 2*pi*f_line * 2*C_y * V_line  (two Y-caps)
     *   C_y_max = I_leak_max / (4*pi*f_line*V_line)
     *
     * For I_leak_max = 3.5 mA, V_line = 230 V, f_line = 50 Hz:
     *   C_y_max = 3.5e-3 / (4*pi*50*230) ~ 24 nF
     *
     * For medical (I_leak_max = 0.5 mA):
     *   C_y_max ~ 3.4 nF
     *
     * Choose Y2 capacitor: 2.2 nF (safe for most applications)
     */
    double C_y_max = params->max_leakage_current_ma * 1e-3 /
                     (4.0 * M_PI * f_line * V_line);

    /* Use the lesser of 2.2 nF and C_y_max */
    double C_y_chosen = 2.2e-9;
    if (C_y_chosen > C_y_max) C_y_chosen = C_y_max;
    if (C_y_chosen < 1e-12) C_y_chosen = 1e-12;

    values_out->cy1_f = C_y_chosen;
    values_out->cy2_f = C_y_chosen;

    /* Step 6: Compute actual leakage current */
    values_out->leakage_current_ma =
        4.0 * M_PI * f_line * C_y_chosen * V_line * 1e3;

    values_out->leakage_ok =
        (values_out->leakage_current_ma <= params->max_leakage_current_ma) ? 1 : 0;
}

double emc_mains_filter_loss(const emc_mains_filter_values_t *values,
                              double freq_hz, double source_z, double load_z)
{
    if (!values || freq_hz <= 0.0) return 0.0;

    /* DM path: X-capacitors + DM choke (or CM choke leakage)
     * Simplified: combine as single LC filter */
    double L_dm_total = values->cm_choke_h * 0.01;  /* Leakage */
    if (values->dm_choke_h > 0.0) L_dm_total += values->dm_choke_h;

    double C_x_total = values->cx1_f;
    if (values->cx2_f > 0.0) {
        /* Pi configuration: two X-caps */
        C_x_total = values->cx1_f + values->cx2_f;
    }

    double dm_loss = emc_filter_insertion_loss(
        &(emc_filter_values_t){
            .l1_h = L_dm_total,
            .c1_f = C_x_total
        },
        EMC_FILTER_L_SERIES, freq_hz, source_z, load_z);

    /* CM path: CM choke + Y-capacitors
     * Y-caps appear in series for CM (L-G and N-G paths are parallel
     * for CM signal, giving effective 2*C_y) */
    double C_y_eff = 2.0 * values->cy1_f;
    double cm_loss = emc_filter_insertion_loss(
        &(emc_filter_values_t){
            .l1_h = values->cm_choke_h,
            .c1_f = C_y_eff
        },
        EMC_FILTER_L_SERIES, freq_hz, 50.0, 50.0);

    /* Total loss is the minimum of DM and CM (worst case dominates) */
    return (dm_loss < cm_loss) ? dm_loss : cm_loss;
}

double emc_filter_required_attenuation(double worst_emission_dbuv,
                                        double limit_dbuv,
                                        double target_margin_db)
{
    return worst_emission_dbuv - limit_dbuv + target_margin_db;
}

/* ============================================================================
 * L5: Parasitic-Aware Component Impedance
 * ============================================================================
 *
 * Real capacitors and inductors deviate from ideal behavior at high
 * frequency due to parasitics:
 *
 * Capacitor impedance (series RLC model):
 *   Z_cap(jw) = ESR + j*(w*ESL - 1/(w*C))
 *
 *   At low frequency: Z ~ -j/(w*C) (capacitive)
 *   At resonance (w = w0): Z = ESR (purely resistive, minimum)
 *   Above resonance: Z ~ j*w*ESL (inductive!)
 *
 *   f_srf = 1 / (2*pi*sqrt(ESL*C))
 *
 * Inductor impedance (parallel RLC model for IWC):
 *   Z_ind(jw) = DCR + j*w*L / (1 - w^2*L*IWC)
 *
 *   At low frequency: Z ~ DCR + j*w*L (inductive)
 *   At resonance (w = w0): Z peaks (parallel resonance)
 *   Above resonance: Z becomes capacitive!
 *
 *   f_srf = 1 / (2*pi*sqrt(IWC*L))
 */

void emc_capacitor_impedance_parasitic(double capacitance_f,
                                        double esl_h, double esr_ohm,
                                        double freq_hz,
                                        double *z_real, double *z_imag)
{
    double omega = 2.0 * M_PI * freq_hz;

    /* Z = ESR + j*(w*ESL - 1/(w*C)) */
    double X_esl = omega * esl_h;
    double X_cap = -1.0 / (omega * capacitance_f);
    double X_total = X_esl + X_cap;

    if (z_real) *z_real = esr_ohm;
    if (z_imag) *z_imag = X_total;
}

void emc_inductor_impedance_parasitic(double inductance_h,
                                       double iwc_f, double dcr_ohm,
                                       double freq_hz,
                                       double *z_real, double *z_imag)
{
    double omega = 2.0 * M_PI * freq_hz;

    /* Simplified: treat IWC as parallel resonance
     *
     * The admittance of L in parallel with IWC:
     * Y_parallel = 1/(j*w*L) + j*w*IWC
     *            = j*(w*IWC - 1/(w*L))
     *
     * Impedance: Z = DCR + 1/Y_parallel
     *              = DCR + 1/(j*(w*IWC - 1/(w*L)))
     *
     * At resonance: w*IWC = 1/(w*L) -> w^2 = 1/(L*IWC)
     * At resonance, Z -> infinity (ideal, lossless)
     */

    double X_L  = omega * inductance_h;
    double X_C  = 1.0 / (omega * iwc_f);

    if (iwc_f <= 0.0) {
        /* No IWC -- pure inductor + DCR */
        if (z_real) *z_real = dcr_ohm;
        if (z_imag) *z_imag = X_L;
        return;
    }

    /* Parallel combination of L and C */
    double Y_imag = (1.0 / X_L) - (1.0 / X_C);  /* 1/X_L - 1/X_C */

    /* Z_parallel = 1 / (j*Y_imag) = -j/Y_imag */
    double Z_parallel_real = 0.0;
    double Z_parallel_imag;

    if (fabs(Y_imag) < 1e-15) {
        Z_parallel_imag = 1e15;  /* At parallel resonance -> high Z */
    } else {
        Z_parallel_imag = -1.0 / Y_imag;
    }

    /* Total: Z = DCR + Z_parallel */
    if (z_real) *z_real = dcr_ohm + Z_parallel_real;
    if (z_imag) *z_imag = Z_parallel_imag;
}

double emc_cap_self_resonant_freq(double c_f, double esl_h)
{
    if (c_f <= 0.0 || esl_h <= 0.0) return INFINITY;
    return 1.0 / (2.0 * M_PI * sqrt(esl_h * c_f));
}

double emc_ind_self_resonant_freq(double l_h, double iwc_f)
{
    if (l_h <= 0.0 || iwc_f <= 0.0) return INFINITY;
    return 1.0 / (2.0 * M_PI * sqrt(iwc_f * l_h));
}
