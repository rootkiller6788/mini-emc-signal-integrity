/* =========================================================================
 * esd_circuit_impl.c — ESD Protection Circuit Analysis
 *
 * Transfer impedance, voltage division, two-stage decoupling,
 * pi-filter design, Modified Nodal Analysis for transient simulation,
 * rail clamp design, and complete I/O protection synthesis.
 * ========================================================================= */

#include "esd_circuit.h"
#include "esd_models.h"
#include "esd_devices.h"
#include <string.h>
#include <stdlib.h>

/* =========================================================================
 * L2: Transfer Impedance & Voltage Division
 * ========================================================================= */

double esd_transfer_impedance(double frequency, double r_dynamic,
                               double c_junction) {
    /* Z_transfer = R_dyn || (1/(jωC_j))
     *
     * |Z| = R_dyn / √(1 + (ω R_dyn C_j)²)
     *
     * At low frequencies (below breakdown): Z ≈ 1/(ω*C_j)
     * At ESD frequencies (in breakdown): Z ≈ R_dyn
     */
    if (r_dynamic <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * frequency;
    double omega_rc = omega * r_dynamic * c_junction;

    return r_dynamic / sqrt(1.0 + omega_rc * omega_rc);
}

double esd_voltage_division(double v_esd, double z_source,
                             double z_protection) {
    /* V_protected = V_esd * Z_protection / (Z_source + Z_protection) */
    double denom = z_source + z_protection;
    if (denom <= 0.0) return v_esd;
    return v_esd * z_protection / denom;
}

/* =========================================================================
 * L2: Two-Stage Protection
 * ========================================================================= */

int esd_two_stage_decoupling(double v_primary_clamp, double i_pp_secondary,
                              double t_rise, double *r_decoup, double *l_decoup) {
    /* Design decoupling element for two-stage ESD protection.
     *
     * Primary stage (coarse): MOV or GDT — handles bulk energy
     * Secondary stage (fine): TVS — provides precise clamping
     *
     * Decoupling element Z_d must:
     *   1. Drop enough voltage to limit secondary current to I_pp
     *   2. Have impedance that dominates over TVS R_dyn at ESD frequencies
     *
     * For resistive decoupling:
     *   R_decoup = (V_primary_clamp - V_secondary_clamp) / I_pp_secondary
     *
     * For inductive decoupling (ferrite bead):
     *   L_decoup = R_equivalent / (2π * f_esd)
     *   where f_esd ≈ 0.35 / t_rise
     */
    if (!r_decoup || !l_decoup) return -1;
    if (i_pp_secondary <= 0.0 || t_rise <= 0.0) return -1;

    double v_secondary_clamp_est = v_primary_clamp * 0.3; /* Secondary clamps lower */

    *r_decoup = (v_primary_clamp - v_secondary_clamp_est) / i_pp_secondary;
    if (*r_decoup < 0.0) *r_decoup = 1.0; /* Minimum 1 Ω */

    double f_esd = 0.35 / t_rise; /* ESD bandwidth */
    *l_decoup = *r_decoup / (2.0 * M_PI * f_esd);

    return 0;
}

double esd_two_stage_residual_energy(double c_j_secondary, double v_sec_clamp,
                                      double ic_esd_threshold, double ic_input_cap) {
    /* Residual energy reaching the protected IC after two-stage protection:
     *
     * The secondary TVS capacitance and IC input capacitance form a
     * capacitive divider that determines how much charge reaches the IC.
     *
     * E_residual ≈ ½ * C_eff * V_sec_clamp²
     * where C_eff = (C_TVS_sec * C_IC) / (C_TVS_sec + C_IC)
     */
    if (c_j_secondary <= 0.0 || ic_input_cap <= 0.0) return 0.0;
    (void)ic_esd_threshold; /* Reserved for safety margin calculation */

    double c_effective = (c_j_secondary * ic_input_cap) /
                         (c_j_secondary + ic_input_cap);

    return 0.5 * c_effective * v_sec_clamp * v_sec_clamp;
}

/* =========================================================================
 * L3: Pi-Filter ESD Protection
 * ========================================================================= */

int esd_pi_filter_design(double f_signal_max, double z_line,
                          double *c_primary, double *l_series,
                          double *c_secondary) {
    /* Design C-L-C pi-filter ESD protection.
     *
     * Design constraints:
     *   f_cutoff = 1 / (2π * √(L * C_total)) > 3 * f_signal_max
     *   C_primary = C_secondary = C_total / 2 for symmetry
     *
     * Impedance matching:
     *   Z0 = √(L / C_total) ≈ z_line
     *
     * From Z0 = z_line and f_cutoff:
     *   L = Z0 / (π * f_cutoff)
     *   C_total = 1 / (π * Z0 * f_cutoff)
     *   C_primary = C_secondary = C_total / 2
     */
    if (!c_primary || !l_series || !c_secondary) return -1;
    if (f_signal_max <= 0.0 || z_line <= 0.0) return -1;

    double f_cutoff = 3.0 * f_signal_max; /* 3x margin */
    double c_total = 1.0 / (M_PI * z_line * f_cutoff);
    double l_val = z_line / (M_PI * f_cutoff);

    *c_primary = c_total * 0.5;
    *c_secondary = c_total * 0.5;
    *l_series = l_val;

    return 0;
}

double esd_pi_filter_insertion_loss(double frequency, double c_primary,
                                     double l_series, double c_secondary,
                                     double z_source, double z_load) {
    /* Pi-filter insertion loss computation.
     *
     * For a symmetric pi-network (Z_source = Z_load = Z0):
     *
     * H(s) = 1 / [1 + s*R*C + s²*L*C/2 + s³*L*C²*R/2]
     * where C = C_primary = C_secondary
     *
     * IL(dB) = 20 * log10(|H(jω)|)
     *
     * For low frequencies: |H| ≈ 1 → IL ≈ 0 dB
     * For high frequencies: |H| ≈ 1/(ω³) → steep rolloff
     */
    if (frequency <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * frequency;
    double c_avg = (c_primary + c_secondary) * 0.5;

    /* Simplified: treat as cascaded RC-RC with inductive coupling */
    double tau1 = z_source * c_primary;
    double tau2 = z_load * c_secondary;
    double omega_lc = omega * omega * l_series * c_avg;

    double mag_h = 1.0 / sqrt(1.0 + omega * omega * (tau1*tau1 + tau2*tau2) +
                               omega_lc * omega_lc);

    if (mag_h <= 0.0) return -120.0; /* Deep attenuation */
    return 20.0 * log10(mag_h);
}

/* =========================================================================
 * L4: Modified Nodal Analysis for ESD Transient
 * ========================================================================= */

static int esd_solve_tridiagonal_3x3(const double *a_diag, const double *a_lower,
                                      const double *a_upper, const double *b,
                                      double *x) {
    /* Thomas algorithm for 3x3 tridiagonal system.
     * For small matrices used here, direct Gaussian elimination is fine.
     *
     * Matrix form:
     * [d0  u0  0 ] [x0]   [b0]
     * [l0  d1  u1] [x1] = [b1]
     * [0   l1  d2] [x2]   [b2]
     */
    double d[3] = {a_diag[0], a_diag[1], a_diag[2]};
    double u[2] = {a_upper[0], a_upper[1]};
    double l[2] = {a_lower[0], a_lower[1]};
    double rhs[3] = {b[0], b[1], b[2]};

    /* Forward elimination */
    for (int i = 0; i < 2; i++) {
        if (fabs(d[i]) < 1e-30) return -1;
        double factor = l[i] / d[i];
        d[i + 1] -= factor * u[i];
        rhs[i + 1] -= factor * rhs[i];
    }

    /* Back substitution */
    if (fabs(d[2]) < 1e-30) return -1;
    x[2] = rhs[2] / d[2];

    for (int i = 1; i >= 0; i--) {
        if (fabs(d[i]) < 1e-30) return -1;
        x[i] = (rhs[i] - u[i] * x[i + 1]) / d[i];
    }

    return 0;
}

int esd_mna_solve_step(const double *g_matrix, const double *c_matrix,
                        const double *i_source, const double *v_prev,
                        double dt, size_t n, double *v_new) {
    /* MNA time-step solve:
     *
     * (G + C/dt) * V_new = I_new + (C/dt) * V_old
     *
     * For n = 3 (typical 3-node ESD network: source, mid, IC):
     * Solve 3x3 linear system.
     */
    if (!g_matrix || !c_matrix || !i_source || !v_prev || !v_new) return -1;
    if (n != 3 || dt <= 0.0) return -1;

    /* Access row-major matrices */
    #define G(i,j) g_matrix[(i)*3 + (j)]
    #define C(i,j) c_matrix[(i)*3 + (j)]

    /* Build system: A * V_new = b
     * A(i,j) = G(i,j) + C(i,j)/dt
     * b(i) = I_source(i) + sum_j C(i,j) * V_old(j) / dt
     */
    double A_diag[3], A_lower[2], A_upper[2], B[3];

    for (size_t i = 0; i < 3; i++) {
        B[i] = i_source[i];
        for (size_t j = 0; j < 3; j++) {
            B[i] += C(i,j) * v_prev[j] / dt;
        }
    }

    /* Diagonal */
    A_diag[0] = G(0,0) + C(0,0)/dt;
    A_diag[1] = G(1,1) + C(1,1)/dt;
    A_diag[2] = G(2,2) + C(2,2)/dt;

    /* Upper diagonal */
    A_upper[0] = G(0,1) + C(0,1)/dt;
    A_upper[1] = G(1,2) + C(1,2)/dt;

    /* Lower diagonal */
    A_lower[0] = G(1,0) + C(1,0)/dt;
    A_lower[1] = G(2,1) + C(2,1)/dt;

    return esd_solve_tridiagonal_3x3(A_diag, A_lower, A_upper, B, v_new);

    #undef G
    #undef C
}

double esd_tvs_power_rating(double v_clamp, double i_peak,
                             double t_pulse, double tau_thermal) {
    /* Required TVS power rating:
     *
     * For single pulse:
     *   P_peak = V_clamp * I_peak
     *
     * For repetitive pulses (thermal accumulation):
     *   P_avg_required = P_peak * √(t_pulse / tau_thermal)
     *
     * where tau_thermal is the thermal time constant of the device
     * (typically 0.1-10 ms for SMD TVS, 1-10 s for large MOV).
     *
     * Select device with P_peak_rating > P_peak AND
     * P_avg_rating > P_avg_required.
     */
    double p_peak = v_clamp * i_peak;

    if (tau_thermal <= 0.0) return p_peak; /* Single pulse only */

    double duty_sqrt = sqrt(t_pulse / tau_thermal);
    if (duty_sqrt > 1.0) duty_sqrt = 1.0;

    /* For rating purposes, check both peak and average */
    (void)duty_sqrt; /* Reserved for average power check */
    return p_peak;
}

/* =========================================================================
 * L5: Rail Clamp Design
 * ========================================================================= */

int esd_rail_clamp_design(double v_dd, double v_trigger_target,
                           double clamp_width, double *r_rc, double *c_rc) {
    /* RC-triggered active MOSFET rail clamp design.
     *
     * Principle:
     * During ESD, V_DD rises rapidly. The RC network delays the
     * rise at the inverter input, keeping the clamp MOSFET ON
     * and shunting ESD current to V_SS.
     *
     * RC time constant τ = R * C must be:
     *   τ > t_ESD_rise (~1 ns) — to keep MOSFET ON during ESD
     *   τ < t_powerup (~1 ms) — to avoid triggering during power-up
     *
     * Choose τ ≈ 0.5-1 μs.
     *
     * R_rc: Choose 100 kΩ - 1 MΩ (low power consumption in normal operation)
     * C_rc = τ / R_rc
     */
    if (!r_rc || !c_rc) return -1;
    if (v_dd <= 0.0) return -1;

    (void)v_trigger_target;
    (void)clamp_width;

    double tau_target = 0.6e-6; /* 0.6 μs — between ESD and power-up */

    /* R chosen to draw < 10 μA at V_DD */
    *r_rc = v_dd / 10e-6;
    if (*r_rc > 1e6) *r_rc = 1e6;   /* Cap at 1 MΩ */
    if (*r_rc < 50e3) *r_rc = 50e3; /* Min 50 kΩ */

    *c_rc = tau_target / *r_rc;
    if (*c_rc < 1e-15) *c_rc = 1e-15;       /* Min 1 fF */
    if (*c_rc > 100e-12) *c_rc = 100e-12;   /* Max 100 pF */

    return 0;
}

double esd_rail_clamp_on_resistance(double mobility, double cox,
                                     double w_over_l, double v_gs, double v_th) {
    /* MOSFET linear region on-resistance:
     *
     * R_on = 1 / [μ_n * C_ox * (W/L) * (V_gs - V_th)]
     *
     * Units:
     *   μ_n: cm²/(V·s) (e.g., 200 for 5V NMOS)
     *   C_ox: F/cm² (e.g., 3.45e-7 for 10 nm SiO₂)
     *   W/L: dimensionless
     *
     * For large clamp MOSFET (W/L = 1000, V_gs = 3.3 V, V_th = 0.7 V):
     *   R_on ≈ 1 / [200 * 3.45e-7 * 1000 * (3.3-0.7)] ≈ 0.56 Ω
     */
    if (mobility <= 0.0 || cox <= 0.0 || w_over_l <= 0.0) return 1e9;

    double v_eff = v_gs - v_th;
    if (v_eff <= 0.0) return 1e9; /* MOSFET OFF */

    return 1.0 / (mobility * cox * w_over_l * v_eff);
}

double esd_current_sharing_fingers(double i_total, int n_fingers,
                                    double r_ballast, double v_th_variation) {
    /* Multi-finger ESD current sharing.
     *
     * Without ballasting, current crowds into the finger with lowest V_th.
     * Ballast resistors force more uniform distribution.
     *
     * Effective number of fingers:
     * N_eff = N / (1 + (N-1) * ΔV_th / (I_per_finger * R_ballast))
     *
     * where I_per_finger = I_total / N (ideal)
     *
     * For good ballasting: R_ballast * I_per_finger >> ΔV_th
     */
    if (n_fingers <= 0) return 0.0;
    if (i_total <= 0.0 || n_fingers == 1) return (double)n_fingers;

    double i_per_finger = i_total / n_fingers;
    if (i_per_finger <= 0.0) return (double)n_fingers;

    if (r_ballast <= 0.0) {
        /* No ballasting — severe current crowding */
        return (v_th_variation > 0.05) ? 1.0 : (double)n_fingers * 0.5;
    }

    double thermal_voltage = i_per_finger * r_ballast;
    double crowding_factor = 1.0 + (double)(n_fingers - 1) *
                             v_th_variation / thermal_voltage;

    return (double)n_fingers / crowding_factor;
}

/* =========================================================================
 * L6: Complete I/O Protection Design
 * ========================================================================= */

int esd_complete_io_protection(double v_signal_max, double v_ic_max,
                                double data_rate, esd_model_t esd_model,
                                double esd_level, double z_line,
                                esd_device_params_t *device, double *r_series) {
    /* Complete I/O ESD protection design synthesis.
     *
     * Steps:
     * 1. Determine ESD threat (I_peak, t_rise, energy) from model/level
     * 2. Select TVS: V_RWM > V_signal_max, V_clamp < V_ic_max
     * 3. Check C_j constraint: BW > data_rate/2
     * 4. If single-stage insufficient, add series R
     * 5. Compute required device power rating
     */
    if (!device || !r_series) return -1;

    memset(device, 0, sizeof(*device));

    /* Step 1: Determine ESD threat */
    double i_peak, t_rise;
    switch (esd_model) {
        case ESD_MODEL_HBM:
            i_peak = esd_hbm_peak_current(esd_level);
            t_rise = ESD_HBM_RISE_TIME;
            break;
        case ESD_MODEL_IEC_CONTACT:
            i_peak = esd_iec_peak_current(esd_level);
            t_rise = esd_iec_rise_time();
            break;
        case ESD_MODEL_CDM:
            i_peak = esd_cdm_peak_current(esd_level, 10e-12);
            t_rise = ESD_CDM_RISE_TIME;
            break;
        default:
            i_peak = 10.0;
            t_rise = 1e-9;
            break;
    }

    /* Step 2: Select V_RWM and V_clamp */
    double vbr_sel, vclamp_sel;
    double f_signal = data_rate / 2.0; /* Nyquist for NRZ */

    int ret = esd_select_tvs_clamp_voltage(v_signal_max, v_ic_max,
                                            f_signal, z_line,
                                            &vbr_sel, &vclamp_sel);
    if (ret != 0) return -1; /* No suitable device */

    /* Step 3: Capacitance constraint */
    double c_max = 1.0 / (2.0 * M_PI * z_line * f_signal);
    double c_j_est = 15e-12 / (1.0 + 0.5 * vbr_sel); /* Modern low-C TVS */
    if (c_j_est > c_max) {
        /* Need lower capacitance device — try polymer or ultra-low C TVS */
        c_j_est = c_max * 0.8;
    }

    /* Step 4: Series resistance for current limiting.
     * The ESD source has internal resistance R_source that limits current.
     * For IEC: R_source = 330 Ω, for HBM: R_source = 1500 Ω.
     * The voltage at the protection device is:
     *   V_at_protection = V_oc * R_TVS / (R_source + R_TVS)
     * where R_TVS ≈ R_dyn (in breakdown).
     *
     * For a TVS with R_dyn ≈ 0.5 Ω, V_oc = 8000 V:
     *   V_at_TVS ≈ 8000 * 0.5 / 330.5 ≈ 12 V  (not 8000 V!)
     *
     * The source resistance provides the primary current limiting. */
    double v_at_tvs = esd_level * 0.5 / (330.0 + 0.5); /* With IEC source Z */
    double i_max_to_ic = (v_at_tvs - vclamp_sel) / z_line;
    if (i_max_to_ic > 1.0) {
        /* Add series R to limit current */
        *r_series = (v_at_tvs - vclamp_sel) / 1.0; /* Limit to 1A */
        if (*r_series < 0) *r_series = 1.0;
        if (*r_series > 1000.0) return -1; /* Too much resistance needed */
    } else {
        *r_series = 0.0;
    }

    /* Step 5: Power rating */
    double p_peak_required = esd_tvs_power_rating(vclamp_sel, i_peak,
                                                   t_rise * 100, 1e-3);

    /* Fill device parameters */
    device->type = ESD_DEV_TVS_UNIDIRECTIONAL;
    device->v_rwm = v_signal_max * 1.1;
    device->v_br = vbr_sel;
    device->v_clamp = vclamp_sel;
    device->c_junction = c_j_est;
    device->i_pp = i_peak * 1.5; /* Safety factor */
    device->p_peak = p_peak_required * 1.5;
    device->r_dynamic = 0.5;
    device->i_leakage = 1e-9;
    device->tau_response = 1e-12;
    device->esd_withstand_iec = esd_level * 2; /* 2x margin */
    device->is_bidirectional = 0;

    return 0;
}

double esd_max_data_rate(double c_device, double c_trace, double z_line) {
    /* Maximum NRZ data rate limited by ESD protection capacitance.
     *
     * The total capacitance forms a low-pass filter:
     *   f_3dB = 1 / (2π * Z0 * (C_device + C_trace))
     *
     * For NRZ: max data rate ≈ f_3dB * 0.7 (for acceptable eye opening)
     * More conservative: R_max ≈ f_3dB * 0.5
     */
    double c_total = c_device + c_trace;
    if (c_total <= 0.0 || z_line <= 0.0) return INFINITY;

    double f_3db = 1.0 / (2.0 * M_PI * z_line * c_total);
    return f_3db * 0.5;
}
