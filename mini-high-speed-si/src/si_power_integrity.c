/**
 * @file si_power_integrity.c
 * @brief Power Distribution Network (PDN) Analysis and Decoupling Design
 *
 * Implements: target impedance, capacitor modeling, PDN impedance profile,
 *   multi-capacitor analysis, decoupling selection algorithm, SSN analysis.
 */

#include "si_power_integrity.h"
#include "si_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * L1: PDN Target Impedance Computation
 * ============================================================================ */

void si_pdn_target_impedance(si_pdn_spec_t *spec) {
    if (!spec) return;

    /* Z_target = Vdd * ripple% / (I_transient * 0.5) */
    double ripple_ratio = spec->ripple_tolerance_percent / 100.0;
    spec->target_impedance_ohm = spec->nominal_voltage_v * ripple_ratio /
                                  (spec->max_transient_current_a * 0.5);
    if (spec->target_impedance_ohm <= 0.0) spec->target_impedance_ohm = 0.001;

    /* f_max = 0.35 / tr */
    if (spec->transient_rise_time_ns > 0.0) {
        spec->f_max_mhz = 0.35 / spec->transient_rise_time_ns * 1000.0;
    } else {
        spec->f_max_mhz = 100.0;  /* Default 100 MHz */
    }
}

/* ============================================================================
 * L1: Capacitor Impedance Modeling
 *
 * Real capacitor model: series R-L-C.
 * Z(f) = ESR + j*w*ESL + 1/(j*w*C)
 * |Z(f)| = sqrt(ESR^2 + (w*ESL - 1/(w*C))^2)
 *
 * At SRF: w*ESL = 1/(w*C) => f_srf = 1/(2*pi*sqrt(ESL*C))
 * At SRF: |Z| = ESR (minimum impedance)
 * Below SRF: capacitive behaviour dominates
 * Above SRF: inductive behaviour dominates (ESL * 2*pi*f)
 * ============================================================================ */

double complex si_cap_impedance(const si_capacitor_model_t *cap, double freq_hz) {
    if (!cap || cap->capacitance_f <= 0.0) return 1e6 + 0.0*I;

    double w = 2.0 * M_PI * freq_hz;
    double esl_h = (cap->mounted_inductance_h > 0.0) ? cap->mounted_inductance_h : cap->esl_h;
    double x = w * esl_h - 1.0 / (w * cap->capacitance_f);
    return cap->esr_ohm + I * x;
}

double si_cap_srf(const si_capacitor_model_t *cap) {
    if (!cap || cap->capacitance_f <= 0.0) return 0.0;
    if (cap->srf_hz > 0.0) return cap->srf_hz;

    double esl_h = (cap->mounted_inductance_h > 0.0) ? cap->mounted_inductance_h : cap->esl_h;
    if (esl_h <= 0.0) return 1e12;  /* ideal capacitor */

    return 1.0 / (2.0 * M_PI * sqrt(esl_h * cap->capacitance_f));
}

double si_mounted_inductance_estimate(const char *package_type,
                                       double via_length_mm, int num_vias) {
    if (num_vias < 1) num_vias = 1;

    /* Base ESL for surface-mount capacitors */
    double base_esl_nh = 0.5;  /* Default 0402 */

    if (strstr(package_type, "0201")) base_esl_nh = 0.3;
    else if (strstr(package_type, "0402")) base_esl_nh = 0.5;
    else if (strstr(package_type, "0603")) base_esl_nh = 0.7;
    else if (strstr(package_type, "0805")) base_esl_nh = 1.0;
    else if (strstr(package_type, "1206")) base_esl_nh = 1.5;
    else if (strstr(package_type, "1210")) base_esl_nh = 1.8;

    /* Via inductance approximation: L_via ~ 5.08 * h * (ln(2h/r) + 1) nH/mm */
    double via_radius_mm = 0.15;  /* ~12 mil via */
    double via_l_nh = 0.508 * via_length_mm *
                       (log(2.0 * via_length_mm / via_radius_mm + 1e-9) + 1.0);

    /* Total ESL = base ESL + via ESL / num_vias */
    double total_esl_nh = base_esl_nh + via_l_nh / num_vias;

    return total_esl_nh * 1e-9;  /* Convert nH to H */
}

/* ============================================================================
 * L3: PDN Impedance Profile Computation
 * ============================================================================ */

si_pdn_profile_t *si_pdn_profile_allocate(int num_points) {
    si_pdn_profile_t *pdn = (si_pdn_profile_t *)malloc(sizeof(si_pdn_profile_t));
    if (!pdn) return NULL;

    pdn->num_points = num_points;
    pdn->freq_hz = (double *)malloc(num_points * sizeof(double));
    pdn->impedance_ohm = (double *)malloc(num_points * sizeof(double));
    pdn->target_impedance_ohm = 0.0;
    pdn->vrm_impedance_ohm = 0.001;
    pdn->num_capacitors = 0;

    if (!pdn->freq_hz || !pdn->impedance_ohm) {
        free(pdn->freq_hz);
        free(pdn->impedance_ohm);
        free(pdn);
        return NULL;
    }

    return pdn;
}

void si_pdn_profile_free(si_pdn_profile_t *pdn) {
    if (!pdn) return;
    free(pdn->freq_hz);
    free(pdn->impedance_ohm);
    free(pdn);
}

/* ============================================================================
 * L5: VRM Impedance Model
 *
 * VRM can be modeled as ideal voltage source with series R + L.
 * Zrlm(f) = R_vrm + j*w*L_vrm
 * Above the VRM bandwidth, the output capacitor dominates.
 * ============================================================================ */

static double complex vrm_impedance(double r_vrm, double l_vrm, double freq_hz) {
    double w = 2.0 * M_PI * freq_hz;
    return r_vrm + I * w * l_vrm;
}

/* ============================================================================
 * L5: Plane Impedance Model
 *
 * Power-ground plane pair forms a parallel RLC:
 * Z_plane(f) = (R + j*w*L) || (1/(j*w*C))
 * ============================================================================ */

static double complex plane_impedance(double c_f, double esl_h, double esr_ohm,
                                       double freq_hz) {
    double w = 2.0 * M_PI * freq_hz;
    double complex z_rl = esr_ohm + I * w * esl_h;
    double complex z_c = 1.0 / (I * w * c_f + 1e-30);
    return (z_rl * z_c) / (z_rl + z_c);
}

/* ============================================================================
 * L5: Full PDN Impedance Analysis
 *
 * Z_pdn = Z_vrm || Z_plane || Z_cap1 || Z_cap2 || ...
 *
 * All components are in parallel (shunt to the power plane).
 * ============================================================================ */

void si_pdn_full_analysis(const si_capacitor_bank_t *bank,
                           double vrm_r_ohm, double vrm_l_h,
                           double plane_c_f, double plane_esl_h,
                           double plane_esr_ohm,
                           double f_min_hz, double f_max_hz,
                           int points_per_decade, si_pdn_profile_t *pdn) {
    (void)points_per_decade;  /* resolution handled via pdn->num_points */
    if (!bank || !pdn) return;

    /* Generate log-spaced frequency points */
    int num_points = pdn->num_points;
    double log_f_min = log10(f_min_hz);
    double log_f_max = log10(f_max_hz);

    for (int i = 0; i < num_points; i++) {
        double log_f = log_f_min + (log_f_max - log_f_min) * i / (num_points - 1);
        pdn->freq_hz[i] = pow(10.0, log_f);

        double freq = pdn->freq_hz[i];

        /* Compute admittance sum: Y_total = sum(Y_i) */
        double complex y_total = 0.0 + 0.0*I;

        /* VRM contribution */
        double complex z_vrm = vrm_impedance(vrm_r_ohm, vrm_l_h, freq);
        if (cabs(z_vrm) > 0.0) y_total += 1.0 / z_vrm;

        /* Plane contribution */
        double complex z_plane = plane_impedance(plane_c_f, plane_esl_h,
                                                  plane_esr_ohm, freq);
        if (cabs(z_plane) > 0.0) y_total += 1.0 / z_plane;

        /* Capacitor bank contribution */
        double complex y_bank = 0.0 + 0.0*I;
        for (int c = 0; c < bank->num_capacitors; c++) {
            if (bank->quantity[c] <= 0) continue;

            si_capacitor_model_t cap = bank->capacitors[c];
            /* Apply mounting inductance */
            if (bank->mounting_inductance_h) {
                cap.mounted_inductance_h = bank->mounting_inductance_h[c];
            }
            double complex z_cap = si_cap_impedance(&cap, freq);
            if (cabs(z_cap) > 0.0) {
                /* Parallel combination of N identical caps: Z_eq = Z_cap / N */
                y_bank += (double)(bank->quantity[c]) / z_cap;
            }
        }
        y_total += y_bank;

        /* Z_pdn = 1 / Y_total */
        pdn->impedance_ohm[i] = (cabs(y_total) > 0.0) ? 1.0 / cabs(y_total) : 1e6;
    }
}

/* ============================================================================
 * L5: Single-Capacitor PDN Analysis
 * ============================================================================ */

void si_pdn_single_cap_analysis(const si_pdn_spec_t *spec,
                                 const si_capacitor_model_t *cap,
                                 double plane_capacitance_f,
                                 double plane_esl_h, double plane_esr_ohm,
                                 double f_min_hz, double f_max_hz,
                                 int points_per_decade,
                                 si_pdn_profile_t *pdn) {
    si_capacitor_bank_t bank;
    bank.capacitors = (si_capacitor_model_t *)cap;
    bank.num_capacitors = 1;
    int qty = 1;
    bank.quantity = &qty;
    double mount_l = cap->mounted_inductance_h;
    bank.mounting_inductance_h = &mount_l;

    pdn->target_impedance_ohm = spec->target_impedance_ohm;
    pdn->num_capacitors = 1;

    si_pdn_full_analysis(&bank, 0.001, 1e-9, plane_capacitance_f,
                          plane_esl_h, plane_esr_ohm, f_min_hz, f_max_hz,
                          points_per_decade, pdn);
}

/* ============================================================================
 * L5: Capacitor Bank Impedance
 * ============================================================================ */

double complex si_capacitor_bank_impedance(const si_capacitor_bank_t *bank,
                                            double freq_hz) {
    if (!bank) return 1e6 + 0.0*I;

    double complex y_total = 0.0;
    for (int i = 0; i < bank->num_capacitors; i++) {
        if (bank->quantity[i] <= 0) continue;
        si_capacitor_model_t cap = bank->capacitors[i];
        if (bank->mounting_inductance_h) cap.mounted_inductance_h = bank->mounting_inductance_h[i];
        double complex z_cap = si_cap_impedance(&cap, freq_hz);
        if (cabs(z_cap) > 0.0) y_total += (double)(bank->quantity[i]) / z_cap;
    }

    return (cabs(y_total) > 0.0) ? 1.0 / y_total : 1e6 + 0.0*I;
}

/* ============================================================================
 * L5: Greedy Decoupling Capacitor Selection
 *
 * Algorithm:
 *   1. Compute initial PDN impedance (VRM + plane only)
 *   2. Find worst impedance peak exceeding Z_target
 *   3. Add a capacitor with SRF near the peak frequency
 *   4. Recompute, repeat until target met or max capacitors reached
 * ============================================================================ */

int si_decap_select(const si_pdn_spec_t *spec,
                     const si_capacitor_model_t *available,
                     int num_available, int max_capacitors,
                     double plane_c_f, si_decap_selection_t *result) {
    if (!spec || !available || !result || num_available < 1) return -1;

    memset(result, 0, sizeof(*result));
    result->available = (si_capacitor_model_t *)available;
    result->num_available = num_available;
    result->selected_quantity = (int *)calloc(num_available, sizeof(int));
    result->selected_index = (int *)malloc(num_available * sizeof(int));
    result->num_selected = 0;
    result->cost = 0.0;
    result->converged = 0;

    if (!result->selected_quantity || !result->selected_index) {
        free(result->selected_quantity);
        free(result->selected_index);
        return -1;
    }

    /* Simple PDN profile for checking */
    int n_pts = 200;
    si_pdn_profile_t *pdn = si_pdn_profile_allocate(n_pts);
    if (!pdn) return -1;

    pdn->target_impedance_ohm = spec->target_impedance_ohm;

    double z_target = spec->target_impedance_ohm;
    double f_min = 1000.0;   /* 1 kHz */
    double f_max = spec->f_max_mhz * 1e6;

    int total_caps = 0;

    for (int iter = 0; iter < max_capacitors && total_caps < max_capacitors; iter++) {
        /* Build current bank */
        si_capacitor_bank_t bank;
        bank.capacitors = (si_capacitor_model_t *)available;  /* read-only use */
        bank.num_capacitors = num_available;
        bank.quantity = result->selected_quantity;
        bank.mounting_inductance_h = NULL;

        /* Compute current PDN impedance */
        si_pdn_full_analysis(&bank, 0.001, 1e-9, plane_c_f, 5e-10, 0.001,
                              f_min, f_max, n_pts, pdn);

        /* Find peak exceeding target */
        double peak_z = 0.0;
        double peak_freq = 0.0;
        int peak_idx = -1;

        for (int i = 0; i < n_pts; i++) {
            if (pdn->impedance_ohm[i] > z_target && pdn->impedance_ohm[i] > peak_z) {
                peak_z = pdn->impedance_ohm[i];
                peak_freq = pdn->freq_hz[i];
                peak_idx = i;
            }
        }

        if (peak_idx < 0 || peak_z <= z_target) {
            result->converged = 1;
            break;
        }

        /* Select capacitor with SRF closest to peak frequency */
        int best_cap_idx = -1;
        double best_srf_dist = 1e20;

        for (int c = 0; c < num_available; c++) {
            if (available[c].capacitance_f <= 0.0) continue;
            double srf = si_cap_srf(&available[c]);
            double dist = fabs(srf - peak_freq);
            if (dist < best_srf_dist) {
                best_srf_dist = dist;
                best_cap_idx = c;
            }
        }

        if (best_cap_idx < 0) break;

        result->selected_quantity[best_cap_idx]++;
        total_caps++;
        result->peak_impedance_ohm = peak_z;
    }

    /* Build selected list */
    for (int c = 0; c < num_available; c++) {
        if (result->selected_quantity[c] > 0) {
            result->selected_index[result->num_selected++] = c;
            /* Simple cost model: capacitance value in uF as cost metric */
            result->cost += result->selected_quantity[c] * available[c].capacitance_f * 1e6;
        }
    }

    si_pdn_profile_free(pdn);

    return result->converged ? 0 : -1;
}

/* ============================================================================
 * L6: Plane Capacitance and Inductance
 * ============================================================================ */

double si_plane_capacitance(double er, double area_m2, double separation_m) {
    if (separation_m <= 0.0) return 0.0;
    return er * SI_VACUUM_PERMITTIVITY * area_m2 / separation_m;
}

double si_spreading_inductance(double separation_m, double via_radius_m,
                                double distance_to_edge_m) {
    if (via_radius_m <= 0.0 || separation_m <= 0.0) return 0.0;
    double r1 = via_radius_m;
    double r2 = distance_to_edge_m;
    if (r2 <= r1) r2 = r1 * 100.0;
    return SI_VACUUM_PERMEABILITY * separation_m * log(r2 / r1) / (2.0 * M_PI);
}

double si_plane_resonant_frequency(double c_plane, double l_spread) {
    if (c_plane <= 0.0 || l_spread <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * sqrt(l_spread * c_plane));
}

/* ============================================================================
 * L6: Simultaneous Switching Noise (SSN) Analysis
 *
 * V_noise = N * L_eff * dI/dt
 * Based on capacitor charge-sharing model when supply is interrupted.
 * ============================================================================ */

si_ssn_result_t si_ssn_analyze(const si_ssn_params_t *params,
                                double noise_limit_v) {
    si_ssn_result_t result;
    memset(&result, 0, sizeof(result));

    if (!params) return result;

    double i_per_driver = params->voltage_swing_v / params->output_impedance_ohm;
    double di_dt = i_per_driver / (params->rise_time_ps * 1e-12);

    /* Ground bounce / voltage droop */
    double v_noise = params->num_switching_outputs * params->effective_inductance_h * di_dt;

    /* Account for on-die capacitance */
    double q_switching = params->num_switching_outputs * i_per_driver *
                         params->rise_time_ps * 1e-12 * 0.5;
    double v_droop_from_cap = q_switching / (params->on_die_capacitance_f + 1e-12);

    result.peak_noise_v = v_noise;
    if (v_droop_from_cap < v_noise) result.peak_noise_v = v_droop_from_cap;
    result.ground_bounce_v = v_noise;
    result.voltage_droop_v = v_noise;
    result.is_within_spec = (result.peak_noise_v <= noise_limit_v) ? 1 : 0;

    /* PDN resonance frequency */
    double total_c = params->on_die_capacitance_f + 1e-9;  /* assume 1nF package cap */
    double total_l = params->effective_inductance_h + params->package_inductance_h;
    if (total_c > 0.0 && total_l > 0.0) {
        result.resonance_freq_hz = 1.0 / (2.0 * M_PI * sqrt(total_l * total_c));
    }

    /* Damping factor = R/(2) * sqrt(C/L) */
    double r_eff = 0.05;  /* typical 50 mOhm ESR */
    result.damping_factor = r_eff / 2.0 * sqrt(total_c / (total_l + 1e-12));

    return result;
}

int si_ssn_max_outputs(const si_ssn_params_t *params, double noise_limit_v) {
    if (!params) return 0;

    double i_per_driver = params->voltage_swing_v / params->output_impedance_ohm;
    double di_dt = i_per_driver / (params->rise_time_ps * 1e-12);
    double l_eff = params->effective_inductance_h;

    if (l_eff * di_dt <= 0.0) return params->num_switching_outputs;

    int n_max = (int)(noise_limit_v / (l_eff * di_dt));
    return (n_max > 0) ? n_max : 1;
}

double si_estimate_pdn_inductance(int num_power_vias, int num_ground_vias,
                                   double via_length_mm, double via_radius_mm,
                                   double board_thickness_mm,
                                   double package_inductance_nh) {
    /* Via inductance: L_via ~ 5.08 * h * (ln(2h/r) + 1) nH for h, r in mm */
    /* Actually formula: L = 2h * (ln(4h/d) + 1) nH/cm (Hall p.258) */
    double h = via_length_mm;  /* mm */
    double r = via_radius_mm;  /* mm */

    double via_inductance_nh = 5.08 * h * (log(2.0 * h / (r + 1e-9)) + 1.0);
    if (via_inductance_nh < 0.0) via_inductance_nh = 0.1;

    /* Effective inductance: vias in parallel reduce inductance */
    int total_vias = num_power_vias + num_ground_vias;
    if (total_vias < 2) total_vias = 2;

    double l_eff_nh = via_inductance_nh / (total_vias * 0.5) + package_inductance_nh;

    /* Plane spreading inductance contribution */
    double l_plane_nh = 0.1 * board_thickness_mm;  /* rough estimate */

    return (l_eff_nh + l_plane_nh) * 1e-9;  /* nH -> H */
}
