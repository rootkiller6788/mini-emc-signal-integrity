/* =========================================================================
 * esd_models_impl.c — ESD Physical Model Implementations
 *
 * HBM, CDM, MM, IEC 61000-4-2, TLP waveform parameters,
 * peak current scaling, energy storage, and field coupling models.
 * ========================================================================= */

#include "esd_models.h"

/* =========================================================================
 * L2: HBM Model
 * ========================================================================= */

double esd_hbm_peak_current(double v_precharge) {
    /* HBM peak: I = V / R_body
     * R_body = 1500 Ω per JS-001-2017
     */
    return v_precharge / ESD_HBM_R_BODY;
}

double esd_hbm_stored_energy(double v_precharge) {
    /* E = ½ C V² */
    return 0.5 * ESD_HBM_C_BODY * v_precharge * v_precharge;
}

double esd_hbm_time_constant(void) {
    /* τ = R * C = 1500 * 100e-12 = 150 ns */
    return ESD_HBM_R_BODY * ESD_HBM_C_BODY;
}

/* =========================================================================
 * L2: CDM Model
 * ========================================================================= */

double esd_cdm_peak_current(double v_precharge, double c_device) {
    /* CDM peak current depends on device capacitance.
     *
     * I_peak ≈ V / R_discharge for C_device → ∞
     * But C_device limits charge: Q = C * V
     * I_peak ≈ C_device * V / t_rise (charge redistribution)
     *
     * More accurate: I_peak = V * √(C_device / L_parasitic)
     * for critically damped case.
     */
    if (c_device <= 0) c_device = ESD_CDM_C_DEVICE_MIN;

    double l_par = 7.5e-9; /* ~7.5 nH for CDM tester */
    double r_dis = ESD_CDM_R_DISCHARGE;
    double omega0 = 1.0 / sqrt(l_par * c_device);
    double alpha = r_dis / (2.0 * l_par);

    if (alpha < omega0) {
        /* Underdamped: I_peak = V * √(C/L) at ω_d * t ≈ π/2 */
        return v_precharge * sqrt(c_device / l_par);
    } else {
        /* Overdamped: I_peak ≈ V / R */
        return v_precharge / r_dis;
    }
}

double esd_cdm_stored_energy(double v_precharge, double c_device) {
    return 0.5 * c_device * v_precharge * v_precharge;
}

/* =========================================================================
 * L2: MM Model
 * ========================================================================= */

double esd_mm_peak_current(double v_precharge) {
    /* MM: oscillatory discharge from 200 pF through ~0 Ω + parasitic L
     *
     * The waveform is underdamped LC:
     * ω0 = 1/√(L_loop * C_storage)
     * I_peak = V / Z0 where Z0 = √(L/C)
     *
     * For 200 pF, 0.5 μH: Z0 ≈ 50 Ω
     * At 400 V MM: I_peak ≈ 8 A (oscillatory, several rings)
     */
    double z0 = sqrt(ESD_MM_L_LOOP / ESD_MM_C_STORAGE);
    if (z0 <= 0) return v_precharge / 0.5; /* Fallback */
    return v_precharge / z0;
}

double esd_mm_oscillation_frequency(void) {
    /* f = 1 / (2π * √(L * C)) */
    return 1.0 / (2.0 * M_PI * sqrt(ESD_MM_L_LOOP * ESD_MM_C_STORAGE));
}

/* =========================================================================
 * L2: IEC 61000-4-2 Model
 * ========================================================================= */

double esd_iec_peak_current(double v_test) {
    /* Per IEC 61000-4-2 Ed. 2.0 Table 1:
     * I_peak (A) = 3.75 * V_test (kV) for contact discharge
     *
     * Level 1 (2 kV): 7.5 A
     * Level 2 (4 kV): 15 A
     * Level 3 (6 kV): 22.5 A
     * Level 4 (8 kV): 30 A
     */
    double v_kv = v_test / 1000.0;
    return 3.75 * v_kv;
}

double esd_iec_rise_time(void) {
    /* IEC 61000-4-2 contact discharge: tr = 0.7-1.0 ns (typ. 0.8 ns) */
    return 0.8e-9;
}

double esd_iec_current_at_30ns(double v_test) {
    /* I(30 ns) ≈ 8 A for 4 kV → = 0.533 * I_peak
     * Linear interpolation: I_30ns ≈ 2.0 * V_test(kV)
     */
    double v_kv = v_test / 1000.0;
    return 2.0 * v_kv;
}

double esd_iec_current_at_60ns(double v_test) {
    /* I(60 ns) ≈ 4 A for 4 kV → = 0.267 * I_peak */
    double v_kv = v_test / 1000.0;
    return 1.0 * v_kv;
}

double esd_iec_stored_energy(double v_test) {
    /* E = ½ * C_storage * V²
     * C_storage = 150 pF for IEC gun
     */
    return 0.5 * ESD_IEC_C_STORAGE * v_test * v_test;
}

/* =========================================================================
 * L2: TLP Model
 * ========================================================================= */

double esd_tlp_pulse_current(double v_charge, double z0_tlp, double r_dut) {
    /* TLP injects rectangular pulse:
     * I = V_charge / (Z0_TLP + R_DUT)
     * Z0_TLP typically 50 Ω
     */
    double denom = z0_tlp + r_dut;
    if (denom <= 0) return 0.0;
    return v_charge / denom;
}

double esd_tlp_pulse_energy(double i_pulse, double v_dut, double t_pulse) {
    /* E = V_DUT * I_pulse * t_pulse (rectangular pulse) */
    return v_dut * i_pulse * t_pulse;
}

/* =========================================================================
 * L3: Field Coupling Models
 * ========================================================================= */

double esd_e_field_point_charge(double charge, double distance) {
    /* E = (1 / 4πε₀) * Q / r²
     *
     * ε₀ = 8.8541878128 × 10⁻¹² F/m
     * 1/(4πε₀) ≈ 8.987551787 × 10⁹ N·m²/C²
     *
     * For HBM at 2 kV: Q = C * V = 100e-12 * 2000 = 0.2 μC
     * At r = 0.1 m: E ≈ 180 kV/m
     */
    if (distance <= 0.0) return 0.0;
    const double k_e = 8.987551787e9;
    return k_e * charge / (distance * distance);
}

double esd_b_field_current(double current, double distance) {
    /* B = μ₀ * I / (2π * r)  (Ampere's Law, long straight wire)
     *
     * μ₀ = 4π × 10⁻⁷ T·m/A
     *
     * At I = 30 A (IEC 8 kV), r = 0.01 m:
     * B = (4π×10⁻⁷ * 30) / (2π * 0.01) = 6 × 10⁻⁴ T = 0.6 mT
     */
    if (distance <= 0.0) return 0.0;
    const double mu0 = 4.0 * M_PI * 1e-7;
    return mu0 * current / (2.0 * M_PI * distance);
}

double esd_mutual_inductance_parallel(double length, double separation) {
    /* M ≈ (μ₀ * l / 2π) * [ln(2l / s) - 1 + s/l]
     *
     * For l >> s (length >> separation)
     * Reference: Rosa (1908), Grover (1946)
     */
    if (length <= 0.0 || separation <= 0.0) return 0.0;

    const double mu0 = 4.0 * M_PI * 1e-7;
    double ratio = 2.0 * length / separation;

    if (ratio <= 1.0) return 0.0;
    double term = log(ratio) - 1.0 + separation / length;

    return mu0 * length * term / (2.0 * M_PI);
}

double esd_wire_impedance_above_plane(double height, double diameter,
                                       double epsilon_r) {
    /* Z₀ ≈ (60/√ε_r) * ln(4h/d)  for h >> d
     *
     * This is the characteristic impedance of a thin wire
     * above a conducting ground plane — useful for estimating
     * ESD arc impedance.
     */
    if (height <= 0.0 || diameter <= 0.0) return 0.0;
    if (epsilon_r < 1.0) epsilon_r = 1.0;

    double ratio = 4.0 * height / diameter;
    if (ratio <= 1.0) ratio = 1.01;

    return (60.0 / sqrt(epsilon_r)) * log(ratio);
}
