/**
 * @file si_differential.c
 * @brief Differential Signaling Analysis for High-Speed Links
 *
 * Implements: diff pair parameter computation, skew analysis, LVDS link budget,
 *   differential standards lookup, TDR for differential pairs, via optimization.
 */

#include "si_differential.h"
#include "si_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * L1: Differential Pair Parameter Computation
 * ============================================================================ */

int si_diff_pair_compute(double w, double s, double h, double t,
                          double er, si_tl_type_t tl_type,
                          si_diff_pair_params_t *params) {
    (void)t;  /* thickness correction reserved for future refinement */
    if (!params || h <= 0.0) return -1;

    memset(params, 0, sizeof(*params));

    /* Compute odd and even mode impedances */
    double z_odd, z_even;

    if (tl_type == SI_TL_EDGE_COUPLED_MICROSTRIP) {
        z_odd = si_odd_mode_z0(w, h, s, er);
        z_even = si_even_mode_z0(w, h, s, er);
    } else {
        /* Default: use edge-coupled microstrip formulas */
        z_odd = si_odd_mode_z0(w, h, s, er);
        z_even = si_even_mode_z0(w, h, s, er);
    }

    params->z_odd_ohm = z_odd;
    params->z_even_ohm = z_even;
    params->z_diff_ohm = 2.0 * z_odd;
    params->z_comm_ohm = z_even / 2.0;

    /* Coupling coefficient: k = (Z_even - Z_odd)/(Z_even + Z_odd) */
    if (z_even + z_odd > 0.0) {
        params->coupling_coefficient = (z_even - z_odd) / (z_even + z_odd);
    }

    /* Propagation delay from effective dielectric constant */
    double er_eff_odd = si_microstrip_er_eff(w, h, er);
    params->phase_velocity_odd_mps = SI_SPEED_OF_LIGHT_MPS / sqrt(er_eff_odd);
    params->differential_delay_ps = 1000.0 / params->phase_velocity_odd_mps * 1e12;

    /* Common-mode velocity slightly different due to different er_eff */
    params->phase_velocity_even_mps = params->phase_velocity_odd_mps * 0.98;
    params->common_mode_delay_ps = 1000.0 / params->phase_velocity_even_mps * 1e12;

    return 0;
}

/* ============================================================================
 * L2: Intra-Pair Skew Analysis
 *
 * Skew converts differential signal to common-mode:
 * V_CM_max = V_diff * skew / tr
 *
 * Signal loss due to skew:
 * The skewed signal is no longer perfectly complementary, so at the
 * receiver, the differential amplitude is reduced by:
 * A_diff(skew) / A_diff(0) = sin(pi/2 * (1 - skew/UI)) for skew < UI
 *                           ~ cos(pi * skew / (2 * UI)) simplified
 * ============================================================================ */

si_skew_analysis_t si_analyze_skew(double skew_ps, double rise_time_ps,
                                    double v_diff_swing, double ui_ps) {
    si_skew_analysis_t result;
    memset(&result, 0, sizeof(result));

    result.intra_pair_skew_ps = skew_ps;

    /* Common-mode voltage due to skew */
    if (rise_time_ps > 0.0) {
        result.differential_to_common_mv = v_diff_swing * skew_ps / rise_time_ps * 1000.0;
    }

    /* Signal loss: loss occurs because the transitions aren't simultaneous */
    if (ui_ps > 0.0 && skew_ps < ui_ps) {
        result.signal_loss_percent = (1.0 - cos(M_PI * skew_ps / ui_ps)) * 100.0;
        if (result.signal_loss_percent < 0.0) result.signal_loss_percent = 0.0;
        if (result.signal_loss_percent > 100.0) result.signal_loss_percent = 100.0;
    } else if (skew_ps >= ui_ps) {
        result.signal_loss_percent = 100.0;  /* complete loss */
    }

    /* Check compliance (typical standard: < 0.15 UI) */
    double max_skew_ui = 0.15;
    result.in_compliance = (skew_ps < max_skew_ui * ui_ps) ? 1 : 0;

    return result;
}

/* ============================================================================
 * L6: Differential Signaling Standards Database
 * ============================================================================ */

static const si_diff_standard_spec_t diff_standards[] = {
    { SI_DIFF_STD_LVDS,   350.0, 247.0, 454.0, 1.25, 100.0, 100.0, 3.125, 50.0,
      "TIA/EIA-644 LVDS" },
    { SI_DIFF_STD_CML,    800.0, 400.0, 1200.0, 1.0, 50.0, 50.0, 28.0, 20.0,
      "Current Mode Logic" },
    { SI_DIFF_STD_LVPECL, 800.0, 600.0, 1000.0, 2.0, 100.0, 50.0, 10.0, 30.0,
      "Low-Voltage PECL" },
    { SI_DIFF_STD_HCSL,   700.0, 500.0, 900.0, 0.75, 100.0, 50.0, 5.0, 25.0,
      "High-speed Current Steering Logic" },
    { SI_DIFF_STD_RSDS,   200.0, 100.0, 600.0, 1.2, 100.0, 100.0, 1.0, 100.0,
      "Reduced Swing Differential Signaling" },
    { SI_DIFF_STD_MLVDS,  480.0, 300.0, 650.0, 1.2, 100.0, 100.0, 0.5, 100.0,
      "Multipoint LVDS (TIA/EIA-899)" },
    { SI_DIFF_STD_SUBLVDS,150.0, 100.0, 200.0, 0.9, 100.0, 100.0, 0.2, 200.0,
      "Sub-LVDS" },
    { SI_DIFF_STD_PCIe,   800.0, 600.0, 1200.0, 0.0, 85.0, 85.0, 32.0, 8.0,
      "PCI Express Base Specification" },
    { SI_DIFF_STD_USB3,   900.0, 700.0, 1100.0, 0.0, 90.0, 90.0, 10.0, 15.0,
      "USB 3.x SuperSpeed" },
    { SI_DIFF_STD_XAUI,   800.0, 500.0, 1200.0, 0.0, 100.0, 100.0, 3.125, 20.0,
      "10 Gigabit Attachment Unit Interface" }
};

static const int diff_standards_count = sizeof(diff_standards) / sizeof(diff_standards[0]);

const si_diff_standard_spec_t *si_diff_standard_lookup(si_diff_standard_t std) {
    for (int i = 0; i < diff_standards_count; i++) {
        if (diff_standards[i].standard == std) return &diff_standards[i];
    }
    return &diff_standards[0];  /* default: LVDS */
}

/* ============================================================================
 * L6: LVDS Link Analysis
 *
 * LVDS uses a 3.5mA current source with 100 Ohm termination.
 * V_OD = 3.5 mA * 100 Ohm = 350 mV (differential)
 * Common mode: driver maintains ~1.2V common mode
 * Power: P = Vdd * I_source (for both differential paths)
 * ============================================================================ */

si_lvds_link_t si_lvds_analyze(double driver_current_ma, double r_term,
                                double vdd, double receiver_threshold_mv) {
    si_lvds_link_t link;
    memset(&link, 0, sizeof(link));

    link.driver_current_ma = driver_current_ma;
    link.termination_resistance_ohm = r_term;

    /* Differential voltage across termination */
    link.differential_voltage_mv = driver_current_ma * r_term;

    /* Common-mode: typically mid-supply = Vdd/2 */
    link.common_mode_voltage_v = vdd / 2.0;

    /* DC power: Vdd * I = Vdd * driver_current (for both polarities) */
    link.power_consumption_mw = vdd * driver_current_ma;

    /* Noise margin: difference between received signal and receiver threshold */
    /* Assuming unity gain, V_rx = V_OD */
    link.noise_margin_mv = link.differential_voltage_mv - receiver_threshold_mv;
    if (link.noise_margin_mv < 0.0) link.noise_margin_mv = 0.0;

    return link;
}

/* ============================================================================
 * L6: Differential Link Budget
 *
 * Budget = TX power - channel loss - RX sensitivity
 * ============================================================================ */

si_link_budget_t si_differential_link_budget(const si_tl_geometry_t *geom,
                                              double length_m, double freq_hz,
                                              double connector_loss_db,
                                              double tx_swing_dbm,
                                              double rx_sensitivity_dbm) {
    si_link_budget_t budget;
    memset(&budget, 0, sizeof(budget));

    budget.freq_hz = freq_hz;

    /* Dielectric loss */
    double er_eff = si_microstrip_er_eff(geom->trace_width_um, geom->dielectric_height_um,
                                          geom->dielectric_er);
    budget.dielectric_loss_db = si_dielectric_loss(geom->dielectric_er, er_eff,
                                                    geom->loss_tangent, freq_hz) * length_m;

    /* Conductor loss */
    double z0 = si_microstrip_z0(geom->trace_width_um, geom->dielectric_height_um,
                                   geom->trace_thickness_um, geom->dielectric_er);
    budget.conductor_loss_db = si_conductor_loss_microstrip(geom->trace_width_um,
                                geom->dielectric_height_um, geom->trace_thickness_um,
                                geom->dielectric_er, geom->copper_conductivity,
                                z0, freq_hz) * length_m;

    /* Connector loss */
    budget.connector_loss_db = connector_loss_db;

    /* Reflection loss (mismatch) */
    double gamma_mag = fabs((z0 - 100.0) / (z0 + 100.0));  /* assume 100 Ohm diff pair */
    budget.reflection_loss_db = -10.0 * log10(1.0 - gamma_mag * gamma_mag + 1e-9);

    /* Total insertion loss (positive value, as loss) */
    budget.total_loss_db = budget.dielectric_loss_db + budget.conductor_loss_db +
                           budget.connector_loss_db + budget.reflection_loss_db;

    /* Crosstalk noise as equivalent SNR degradation (simplified) */
    budget.crosstalk_noise_db = 30.0;  /* Assume -30 dB isolation */

    /* Link budget */
    budget.available_budget_db = tx_swing_dbm - budget.total_loss_db - rx_sensitivity_dbm;

    return budget;
}

/* ============================================================================
 * L3: Differential TDR
 *
 * Z_diff(t) = 2 * Z0 * (V_inc_diff + V_ref_diff(t)) / (V_inc_diff - V_ref_diff(t))
 *
 * For differential excitation: V_inc_p = +V_inc, V_inc_n = -V_inc
 * V_inc_diff = V_inc_p - V_inc_n = 2 * V_inc
 * V_ref_diff(t) = V_ref_p(t) - V_ref_n(t)
 * ============================================================================ */

void si_differential_tdr(const double *v_ref_p, const double *v_ref_n,
                          double v_inc_p, double v_inc_n,
                          double z0, int n, double *z_diff) {
    if (!v_ref_p || !v_ref_n || !z_diff || n <= 0) return;

    double v_inc_diff = v_inc_p - v_inc_n;
    if (fabs(v_inc_diff) < 1e-12) return;

    for (int i = 0; i < n; i++) {
        double v_ref_diff = v_ref_p[i] - v_ref_n[i];

        /* Clamp to avoid singularities */
        double ratio = v_ref_diff / v_inc_diff;
        if (ratio > 0.999) ratio = 0.999;
        if (ratio < -0.999) ratio = -0.999;

        z_diff[i] = 2.0 * z0 * (1.0 + ratio) / (1.0 - ratio);
    }
}

int si_differential_impedance_check(const double *z_diff,
                                     const double *time_ps, int n,
                                     double z_target, double tolerance_percent,
                                     double *violation_positions_ps,
                                     int max_violations) {
    if (!z_diff || !time_ps || !violation_positions_ps || n < 2) return 0;

    double tol_low = z_target * (1.0 - tolerance_percent / 100.0);
    double tol_high = z_target * (1.0 + tolerance_percent / 100.0);
    int found = 0;

    /* Skip first few samples (launch) and last (end reflection) */
    int skip = n / 20;
    for (int i = skip; i < n - skip && found < max_violations; i++) {
        if (z_diff[i] < tol_low || z_diff[i] > tol_high) {
            violation_positions_ps[found++] = time_ps[i];
        }
    }

    return found;
}

/* ============================================================================
 * L8: Differential Via Analysis
 *
 * Via stub creates a quarter-wave resonance:
 * f_stub = v_p / (4 * L_stub) where v_p is propagation velocity in the via.
 *
 * At the quarter-wave frequency, the stub acts as a short circuit,
 * causing a deep notch in the insertion loss.
 * ============================================================================ */

void si_diff_via_analyze(const si_diff_via_params_t *params, double er,
                          double *z_diff_out, double *stub_freq_ghz_out) {
    if (!params) return;

    /* Via impedance estimation */
    /* Z_via ~ (60/sqrt(er)) * ln(1.5 * d_antipad / d_via) */
    double z_via = 50.0;
    if (params->antipad_diameter_mm > 0.0 && params->via_diameter_mm > 0.0) {
        z_via = (60.0 / sqrt(er)) * log(1.5 * params->antipad_diameter_mm /
                                        params->via_diameter_mm);
    }

    /* Differential via impedance: 2 * Z_via is a rough estimate */
    *z_diff_out = 2.0 * z_via;

    /* Via stub resonance */
    if (params->stub_length_mm > 0.0) {
        double vp = SI_SPEED_OF_LIGHT_MPS / sqrt(er);
        double lambda_quarter = params->stub_length_mm * 1e-3;  /* stub = quarter-wave */
        double lambda = lambda_quarter * 4.0;
        double f_stub = vp / lambda;
        *stub_freq_ghz_out = f_stub / 1e9;
    } else {
        *stub_freq_ghz_out = 1e3;  /* No stub = effectively infinite resonance freq */
    }
}
