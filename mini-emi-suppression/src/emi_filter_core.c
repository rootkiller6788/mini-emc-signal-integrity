/*
 * emi_filter_core.c — EMI Filter Design and Analysis (L2-L5)
 *
 * Implementation of filter transfer functions, ABCD matrices,
 * insertion loss calculations, and component synthesis algorithms.
 *
 * Reference: Paul (2006) Ch.5, Appendix A
 *            Ott (2009) Ch.13
 *            Erickson & Maksimovic (2001) Ch.18
 */
#include "emi_filter_core.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ===================================================================
 * L2: Filter Transfer Functions
 *
 * Each computes |H(f)| = |Vout(f)/Vin(f)| for the given topology.
 * These are derived from voltage divider analysis.
 * Reference: Paul (2006) section 5.2
 * =================================================================== */

double emi_filter_L_transfer_mag(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_impedance_t R_load_ohm)
{
    if (f_hz <= 0.0 || R_load_ohm <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;
    double XL = w * L_H;
    /* |H| = R_load / sqrt(R_load^2 + (wL)^2) */
    return R_load_ohm / sqrt(R_load_ohm * R_load_ohm + XL * XL);
}

double emi_filter_C_transfer_mag(emi_freq_t f_hz, emi_capacitance_t C_F,
    emi_impedance_t R_source_ohm)
{
    if (f_hz <= 0.0 || C_F <= 0.0 || R_source_ohm <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;
    /* |H| = 1 / sqrt(1 + (w*R*C)^2) */
    double wRC = w * R_source_ohm * C_F;
    return 1.0 / sqrt(1.0 + wRC * wRC);
}

double emi_filter_LC_transfer_mag(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C_F, emi_impedance_t R_load_ohm)
{
    if (f_hz <= 0.0 || L_H <= 0.0 || C_F <= 0.0 || R_load_ohm <= 0.0)
        return 0.0;
    double w = 2.0 * M_PI * f_hz;
    double w_sq = w * w;
    double LC = L_H * C_F;
    double L_over_R = L_H / R_load_ohm;

    /*
     * Transfer function of LC low-pass filter with resistive load:
     * H(s) = 1 / (1 + s*L/R + s^2*L*C)
     * |H(jw)| = 1 / sqrt((1 - w^2*L*C)^2 + (w*L/R)^2)
     *
     * At w = w0 = 1/sqrt(LC):
     *   |H(w0)| = R * sqrt(C/L) = Q (the quality factor)
     *
     * At w >> w0:
     *   |H(w)| ≈ 1/(w^2*L*C) ≈ (w0/w)^2  => -40 dB/decade
     */
    double real_part = 1.0 - w_sq * LC;
    double imag_part = w * L_over_R;
    return 1.0 / sqrt(real_part * real_part + imag_part * imag_part);
}

double emi_filter_CL_transfer_mag(emi_freq_t f_hz, emi_capacitance_t C_F,
    emi_inductance_t L_H, emi_impedance_t R_load_ohm)
{
    /* CL topology is electrically identical to LC for the transfer function
     * (it is still a 2nd-order low-pass filter), but source and load
     * impedance effects differ. */
    return emi_filter_LC_transfer_mag(f_hz, L_H, C_F, R_load_ohm);
}

double emi_filter_PI_transfer_mag(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C1_F, emi_capacitance_t C2_F,
    emi_impedance_t R_load_ohm)
{
    if (f_hz <= 0.0 || L_H <= 0.0 || C1_F <= 0.0 || C2_F <= 0.0
        || R_load_ohm <= 0.0)
        return 0.0;
    double w = 2.0 * M_PI * f_hz;

    /*
     * PI filter transfer function (C1-L-C2 with resistive load):
     * Using ABCD cascade: [C1 shunt] * [L series] * [C2 shunt || R_load]
     *
     * For equal capacitors C1 = C2 = C:
     * |H(jw)| = 1 / |(1 - w^2*L*C) + j*(w*L/R - w^3*L*C^2*R/2 + 2*w*C*R)|
     *
     * At high frequency (w >> w0):
     * |H| ≈ 1 / [(w/w0)^3 * (C*R*w0/2)] ≈ (w0/w)^3 => -60 dB/decade
     */

    double wL  = w * L_H;

    /* Build ABCD cascade:
     * M1 = shunt C1: [1, 0; jwC1, 1]
     * M2 = series L: [1, jwL; 0, 1]
     * C2 shunt loaded by R: effective shunt = jwC2 + 1/R
     * But for transfer magnitude, we compute H directly from impedance dividers.
     */

    /* Equivalent approach: compute the voltage divider at each stage */
    /* Stage 1: C1 shunt across source => V1/Vin = 1/(1 + jw*C1*Z_eq1) */
    /* Build ABCD cascade for PI filter:
     * M1 = shunt C1 (Y = jwC1)
     * M2 = series L (Z = jwL)
     * M3 = shunt C2 + load (Y = jwC2 + 1/R_load)
     * M_total = M1 * M2 * M3
     * Then |H| = 1/|A| (open-circuit voltage ratio) */
    double Y_C1 = w * C1_F;
    emi_abcd_matrix_t M1 = {1.0, 0.0, Y_C1, 1.0}; /* shunt admittance */

    double Z_L_val = wL;
    emi_abcd_matrix_t M2 = {1.0, Z_L_val, 0.0, 1.0}; /* series impedance */

    /* C2 shunt loaded by R_load: admittance = 1/R + jwC2 */
    double Y_C2_plus_load = 1.0 / R_load_ohm + w * C2_F;
    emi_abcd_matrix_t M3 = {1.0, 0.0, Y_C2_plus_load, 1.0};

    /* Cascade: M_total = M1 * M2 * M3 */
    emi_abcd_matrix_t M12 = emi_abcd_multiply(&M1, &M2);
    emi_abcd_matrix_t M_total = emi_abcd_multiply(&M12, &M3);

    /* |H| = |V2/V1|, with I2=0 (no further load → open circuit):
     * V1 = A*V2, so |H| = 1/|A| */
    double mag = 1.0 / sqrt(M_total.A * M_total.A);
    return (mag < 1.0) ? mag : 1.0;
}

double emi_filter_T_transfer_mag(emi_freq_t f_hz, emi_inductance_t L1_H,
    emi_inductance_t L2_H, emi_capacitance_t C_F,
    emi_impedance_t R_load_ohm)
{
    if (f_hz <= 0.0 || L1_H <= 0.0 || L2_H <= 0.0 || C_F <= 0.0
        || R_load_ohm <= 0.0)
        return 0.0;
    double w = 2.0 * M_PI * f_hz;

    /* T filter: L1 series - C shunt - L2 series
     * ABCD cascade: [1, jwL1; 0, 1] * [1, 0; jwC, 1] * [1, jwL2; 0, 1]
     * Load: R_load
     */
    double Z_L1 = w * L1_H;
    double Z_L2 = w * L2_H;
    double Y_C  = w * C_F;

    emi_abcd_matrix_t M1 = {1.0, Z_L1, 0.0, 1.0};
    emi_abcd_matrix_t M2 = {1.0, 0.0, Y_C, 1.0};
    emi_abcd_matrix_t M3 = {1.0, Z_L2, 0.0, 1.0};

    emi_abcd_matrix_t M12 = emi_abcd_multiply(&M1, &M2);
    emi_abcd_matrix_t M_total = emi_abcd_multiply(&M12, &M3);

    /* For T filter with resistive load, |H| = R_load / |A*R_load + B| */
    double den_real = M_total.A * R_load_ohm + M_total.B;
    double gain = R_load_ohm / sqrt(den_real * den_real);
    return (gain < 1.0) ? gain : 1.0;
}

double emi_filter_transfer_mag(emi_freq_t f_hz, emi_filter_topology_t topology,
    const emi_filter_values_t *values, emi_impedance_t R_load_ohm)
{
    if (!values) return 0.0;
    switch (topology) {
    case EMI_TOPOLOGY_SINGLE_L:
        return emi_filter_L_transfer_mag(f_hz, values->L_series_1_H, R_load_ohm);
    case EMI_TOPOLOGY_SINGLE_C:
        return emi_filter_C_transfer_mag(f_hz, values->C_shunt_1_F, R_load_ohm);
    case EMI_TOPOLOGY_LC:
        return emi_filter_LC_transfer_mag(f_hz, values->L_series_1_H,
            values->C_shunt_1_F, R_load_ohm);
    case EMI_TOPOLOGY_CL:
        return emi_filter_CL_transfer_mag(f_hz, values->C_shunt_1_F,
            values->L_series_1_H, R_load_ohm);
    case EMI_TOPOLOGY_PI:
        return emi_filter_PI_transfer_mag(f_hz, values->L_series_1_H,
            values->C_shunt_1_F, values->C_shunt_2_F, R_load_ohm);
    case EMI_TOPOLOGY_T:
        return emi_filter_T_transfer_mag(f_hz, values->L_series_1_H,
            values->L_series_2_H, values->C_shunt_1_F, R_load_ohm);
    default:
        return 0.0;
    }
}

/* ===================================================================
 * L3: ABCD Matrix Operations (Paul Appendix A)
 * =================================================================== */

emi_abcd_matrix_t emi_abcd_series(emi_impedance_t Z_ohm)
{
    emi_abcd_matrix_t M = {1.0, Z_ohm, 0.0, 1.0};
    return M;
}

emi_abcd_matrix_t emi_abcd_shunt(emi_impedance_t Z_ohm)
{
    double Y;
    if (fabs(Z_ohm) < 1e-15) {
        Y = INFINITY;
    } else {
        Y = 1.0 / Z_ohm;
    }
    emi_abcd_matrix_t M = {1.0, 0.0, Y, 1.0};
    return M;
}

emi_abcd_matrix_t emi_abcd_multiply(const emi_abcd_matrix_t *M1,
    const emi_abcd_matrix_t *M2)
{
    emi_abcd_matrix_t result;
    if (!M1 || !M2) {
        result.A = 1.0; result.B = 0.0; result.C = 0.0; result.D = 1.0;
        return result;
    }
    result.A = M1->A * M2->A + M1->B * M2->C;
    result.B = M1->A * M2->B + M1->B * M2->D;
    result.C = M1->C * M2->A + M1->D * M2->C;
    result.D = M1->C * M2->B + M1->D * M2->D;
    return result;
}

double emi_abcd_to_S21_mag(const emi_abcd_matrix_t *M, emi_impedance_t Z0_ohm)
{
    if (!M || Z0_ohm <= 0.0) return 0.0;
    double denominator = M->A + M->B / Z0_ohm + M->C * Z0_ohm + M->D;
    if (fabs(denominator) < 1e-15) return 0.0;
    return 2.0 / fabs(denominator);
}

/* ===================================================================
 * L3-L4: Insertion Loss Calculations (Paul Ch.5.3)
 * =================================================================== */

double emi_insertion_loss_from_abcd(const emi_abcd_matrix_t *M,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm)
{
    if (!M || Z_source_ohm <= 0.0 || Z_load_ohm <= 0.0) return 0.0;
    /*
     * IL = 20 * log10(|V_without| / |V_with|)
     *
     * V_without = Vs * Z_load / (Z_source + Z_load)
     * V_with = Vs * Z_load / (A*Z_load + B + Z_source*(C*Z_load + D))
     *
     * IL = 20 * log10(|A*Z_load + B + Z_source*(C*Z_load + D)| / |Z_source + Z_load|)
     */
    double Z_sum = Z_source_ohm + Z_load_ohm;
    double numerator = M->A * Z_load_ohm + M->B +
        Z_source_ohm * (M->C * Z_load_ohm + M->D);
    if (fabs(Z_sum) < 1e-15) return 0.0;
    double ratio = fabs(numerator) / Z_sum;
    if (ratio < 1.0) ratio = 1.0;
    return 20.0 * log10(ratio);
}

double emi_insertion_loss_LC(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C_F, emi_impedance_t Z_source_ohm,
    emi_impedance_t Z_load_ohm)
{
    if (f_hz <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;
    double Z_L = w * L_H;
    double Y_C = w * C_F;

    /*
     * ABCD for LC filter (L series, C shunt):
     * M_LC = [1, jwL; 0, 1] * [1, 0; jwC, 1]
     *       = [1 + jwL*jwC, jwL; jwC, 1]
     * For real-valued computation:
     * A = 1 (real), B = jwL (imag)
     * C = jwC (imag), D = 1 (real)
     */
    /* For LC filter with source/load impedances:
     * ABCD: A=1, B=jwL, C=jwC, D=1
     * |V_without/V_with| = |(Z_load+Zs) + j*(wL+wC*Zs*Z_load)| / |Zs+Z_load|
     */
    double real_num = Z_load_ohm + Z_source_ohm;
    double imag_num = Z_L + Y_C * Z_source_ohm * Z_load_ohm;
    double mag_num = sqrt(real_num * real_num + imag_num * imag_num);
    double mag_den = Z_source_ohm + Z_load_ohm;

    if (mag_den < 1e-15) return 0.0;
    double ratio = mag_num / mag_den;
    if (ratio < 1.0) ratio = 1.0;
    return 20.0 * log10(ratio);
}

double emi_insertion_loss_PI(emi_freq_t f_hz, emi_inductance_t L_H,
    emi_capacitance_t C1_F, emi_capacitance_t C2_F,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm)
{
    if (f_hz <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;

    /* PI filter ABCD cascade:
     * M1 = shunt C1 (Y1 = jwC1)
     * M2 = series L  (Z = jwL)
     * M3 = shunt C2 (Y2 = jwC2)
     */
    emi_abcd_matrix_t M1 = {1.0, 0.0, w * C1_F, 1.0};
    emi_abcd_matrix_t M2 = {1.0, w * L_H, 0.0, 1.0};
    emi_abcd_matrix_t M3 = {1.0, 0.0, w * C2_F, 1.0};

    emi_abcd_matrix_t M12 = emi_abcd_multiply(&M1, &M2);
    emi_abcd_matrix_t M_total = emi_abcd_multiply(&M12, &M3);

    return emi_insertion_loss_from_abcd(&M_total, Z_source_ohm, Z_load_ohm);
}

double emi_insertion_loss_T(emi_freq_t f_hz, emi_inductance_t L1_H,
    emi_inductance_t L2_H, emi_capacitance_t C_F,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm)
{
    if (f_hz <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;

    emi_abcd_matrix_t M1 = {1.0, w * L1_H, 0.0, 1.0};
    emi_abcd_matrix_t M2 = {1.0, 0.0, w * C_F, 1.0};
    emi_abcd_matrix_t M3 = {1.0, w * L2_H, 0.0, 1.0};

    emi_abcd_matrix_t M12 = emi_abcd_multiply(&M1, &M2);
    emi_abcd_matrix_t M_total = emi_abcd_multiply(&M12, &M3);

    return emi_insertion_loss_from_abcd(&M_total, Z_source_ohm, Z_load_ohm);
}

double emi_insertion_loss(emi_freq_t f_hz, emi_filter_topology_t topology,
    const emi_filter_values_t *values,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm)
{
    if (!values) return 0.0;
    switch (topology) {
    case EMI_TOPOLOGY_LC:
        return emi_insertion_loss_LC(f_hz, values->L_series_1_H,
            values->C_shunt_1_F, Z_source_ohm, Z_load_ohm);
    case EMI_TOPOLOGY_PI:
        return emi_insertion_loss_PI(f_hz, values->L_series_1_H,
            values->C_shunt_1_F, values->C_shunt_2_F,
            Z_source_ohm, Z_load_ohm);
    case EMI_TOPOLOGY_T:
        return emi_insertion_loss_T(f_hz, values->L_series_1_H,
            values->L_series_2_H, values->C_shunt_1_F,
            Z_source_ohm, Z_load_ohm);
    default:
        return 0.0;
    }
}

/* ===================================================================
 * L5: Filter Component Synthesis (Ott Ch.13.5, Paul Ch.5.4)
 * =================================================================== */

int emi_synthesize_LC_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out)
{
    if (!params || !values_out) return -1;
    if (params->target_freq_hz <= 0.0 || params->insertion_loss_db <= 0.0)
        return -1;
    if (params->load_z_ohm <= 0.0) return -1;

    double atten_ratio = pow(10.0, params->insertion_loss_db / 20.0);
    if (atten_ratio < 1.0) return -1;

    /* For 2nd order LC: |H| ≈ (fc/f)^2 at f >> fc
     * atten_ratio = (f_target / fc)^2
     * fc = f_target / sqrt(atten_ratio) */
    double fc = params->target_freq_hz / sqrt(atten_ratio);

    values_out->L_series_1_H = params->load_z_ohm / (2.0 * M_PI * fc);
    values_out->C_shunt_1_F = 1.0 / (2.0 * M_PI * fc * params->load_z_ohm);
    values_out->L_series_2_H = 0.0;
    values_out->C_shunt_2_F = 0.0;
    values_out->R_damping_ohm = emi_optimal_damping_resistor(
        values_out->L_series_1_H, values_out->C_shunt_1_F, 0.7);

    return 0;
}

int emi_synthesize_PI_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out)
{
    if (!params || !values_out) return -1;
    if (params->target_freq_hz <= 0.0 || params->insertion_loss_db <= 0.0)
        return -1;
    if (params->load_z_ohm <= 0.0) return -1;

    double atten_ratio = pow(10.0, params->insertion_loss_db / 20.0);
    if (atten_ratio < 1.0) return -1;

    /* For 3rd order: |H| ≈ (fc/f)^3 at f >> fc
     * fc = f_target / atten_ratio^(1/3) */
    double fc = params->target_freq_hz / pow(atten_ratio, 1.0 / 3.0);
    double R = params->load_z_ohm;

    values_out->L_series_1_H = R / (2.0 * M_PI * fc);
    values_out->C_shunt_1_F = 1.0 / (4.0 * M_PI * fc * R);
    values_out->C_shunt_2_F = values_out->C_shunt_1_F;
    values_out->L_series_2_H = 0.0;
    values_out->R_damping_ohm = emi_optimal_damping_resistor(
        values_out->L_series_1_H, values_out->C_shunt_1_F, 0.5);

    return 0;
}

int emi_synthesize_T_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out)
{
    if (!params || !values_out) return -1;
    if (params->target_freq_hz <= 0.0 || params->insertion_loss_db <= 0.0)
        return -1;
    if (params->load_z_ohm <= 0.0) return -1;

    double atten_ratio = pow(10.0, params->insertion_loss_db / 20.0);
    if (atten_ratio < 1.0) return -1;

    double fc = params->target_freq_hz / pow(atten_ratio, 1.0 / 3.0);
    double R = params->load_z_ohm;

    values_out->L_series_1_H = R / (4.0 * M_PI * fc);
    values_out->L_series_2_H = values_out->L_series_1_H;
    values_out->C_shunt_1_F = 1.0 / (2.0 * M_PI * fc * R);
    values_out->C_shunt_2_F = 0.0;
    values_out->R_damping_ohm = 0.0;

    return 0;
}

int emi_synthesize_filter(const emi_filter_params_t *params,
    emi_filter_values_t *values_out)
{
    if (!params || !values_out) return -1;
    switch (params->topology) {
    case EMI_TOPOLOGY_LC:
        return emi_synthesize_LC_filter(params, values_out);
    case EMI_TOPOLOGY_PI:
        return emi_synthesize_PI_filter(params, values_out);
    case EMI_TOPOLOGY_T:
        return emi_synthesize_T_filter(params, values_out);
    default:
        return -1;
    }
}

/* ===================================================================
 * L2-L5: Filter Design Utilities
 * =================================================================== */

double emi_filter_damped_Q(emi_inductance_t L_H, emi_capacitance_t C_F,
    emi_resistance_t R_load_ohm, emi_resistance_t R_damping_ohm)
{
    if (L_H <= 0.0 || C_F <= 0.0 || R_load_ohm <= 0.0) return 0.0;
    double Q0 = R_load_ohm * sqrt(C_F / L_H);
    if (R_damping_ohm <= 0.0) return Q0;
    if (R_damping_ohm < 1e-15) return 0.0;
    return Q0 / (1.0 + R_load_ohm / R_damping_ohm);
}

double emi_optimal_damping_resistor(emi_inductance_t L_H,
    emi_capacitance_t C_F, double target_zeta)
{
    if (L_H <= 0.0 || C_F <= 0.0 || target_zeta <= 0.0) return 0.0;
    /*
     * For parallel R-L-C circuit:
     * zeta = (1/(2*R)) * sqrt(L/C)
     * R_opt = sqrt(L/C) / (2*zeta)
     */
    double Z_char = sqrt(L_H / C_F);
    return Z_char / (2.0 * target_zeta);
}

double emi_resonant_frequency(emi_inductance_t L_H, emi_capacitance_t C_F)
{
    return emi_self_resonant_freq(L_H, C_F);
}

double emi_filter_characteristic_impedance(emi_inductance_t L_H,
    emi_capacitance_t C_F)
{
    if (C_F <= 0.0) return INFINITY;
    return sqrt(L_H / C_F);
}

void emi_filter_il_sweep(emi_freq_t f_start_hz, emi_freq_t f_stop_hz,
    int n_points, const emi_filter_params_t *params,
    const emi_filter_values_t *values,
    emi_freq_t *freqs_out, emi_loss_db_t *il_out)
{
    if (!params || !values || !freqs_out || !il_out || n_points <= 0)
        return;
    if (f_stop_hz <= f_start_hz) return;

    double log_f_start = log10(f_start_hz);
    double log_f_stop  = log10(f_stop_hz);
    double step = (log_f_stop - log_f_start) / (double)(n_points - 1);

    for (int i = 0; i < n_points; i++) {
        double log_f = log_f_start + step * (double)i;
        freqs_out[i] = pow(10.0, log_f);
        il_out[i] = emi_insertion_loss(freqs_out[i], params->topology,
            values, params->source_z_ohm, params->load_z_ohm);
    }
}

double emi_worst_case_insertion_loss(const emi_filter_params_t *params,
    const emi_filter_values_t *values,
    emi_impedance_t Z_source_min, emi_impedance_t Z_source_max,
    emi_impedance_t Z_load_min, emi_impedance_t Z_load_max)
{
    /* Check the 4 corner cases of the impedance rectangle */
    double il1 = emi_insertion_loss(params->target_freq_hz,
        params->topology, values, Z_source_min, Z_load_min);
    double il2 = emi_insertion_loss(params->target_freq_hz,
        params->topology, values, Z_source_min, Z_load_max);
    double il3 = emi_insertion_loss(params->target_freq_hz,
        params->topology, values, Z_source_max, Z_load_min);
    double il4 = emi_insertion_loss(params->target_freq_hz,
        params->topology, values, Z_source_max, Z_load_max);

    double min_il = il1;
    if (il2 < min_il) min_il = il2;
    if (il3 < min_il) min_il = il3;
    if (il4 < min_il) min_il = il4;
    return min_il;
}

double emi_compliance_margin(emi_amplitude_dbuV_t noise_dBuV,
    emi_loss_db_t filter_IL_dB, emi_amplitude_dbuV_t limit_dBuV)
{
    return limit_dBuV - (noise_dBuV - filter_IL_dB);
}

int emi_filter_meets_limit(const emi_measurement_point_t *measurements,
    int num_measurements,
    const emi_filter_params_t *params,
    const emi_filter_values_t *values,
    emi_standard_family_t standard,
    emi_emission_class_t class)
{
    if (!measurements || !params || !values) return 0;

    for (int i = 0; i < num_measurements; i++) {
        double il = emi_insertion_loss(measurements[i].freq_hz,
            params->topology, values,
            params->source_z_ohm, params->load_z_ohm);
        double limit = emi_regulatory_limit(measurements[i].freq_hz,
            standard, class, EMI_EMISSION_CONDUCTED);
        double margin = emi_compliance_margin(measurements[i].amplitude,
            il, limit);
        if (margin < 0.0) return 0;  /* Violation */
    }
    return 1;  /* All points compliant */
}

/* End of emi_filter_core.c */
