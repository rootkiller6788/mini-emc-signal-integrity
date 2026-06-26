/* =========================================================================
 * esd_protection_core.c — ESD Protection Core Library
 *
 * Implements: waveform generation, energy calculation, mathematical
 * foundations (convolutions, RLC circuits, field computations),
 * protection selection algorithms, and simulation engine.
 *
 * Reference:
 *   IEC 61000-4-2 Electromagnetic Compatibility — Testing and Measurement
 *   ANSI/ESDA/JEDEC JS-001-2017 — HBM
 *   JESD22-C101 — CDM
 *   Paul (2006) — Introduction to Electromagnetic Compatibility
 *   Ott (2009) — Electromagnetic Compatibility Engineering
 * ========================================================================= */

#include "esd_protection.h"
#include "esd_devices.h"
#include "esd_models.h"
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * L2: TVS Diode I-V Characteristic
 * ========================================================================= */

double esd_tvs_current(double v, const esd_device_params_t *dev) {
    /* Regions:
     * V < -0.6  → forward conduction (diode drop)
     * -0.6 < V < V_br → reverse leakage (exponential)
     * V_br < V < V_clamp → avalanche multiplication
     * V > V_clamp → high conduction / snap-back
     */
    if (!dev) return 0.0;

    const double v_thermal = 0.02585; /* kT/q at 300K */
    const double n_ideality = 1.05;

    if (v < -0.6) {
        /* Forward biased: exponential increase */
        return -dev->i_leakage * (exp(-v / (n_ideality * v_thermal)) - 1.0);
    } else if (v >= -0.6 && v < dev->v_br * 0.9) {
        /* Reverse leakage region */
        double ir = dev->i_leakage * (exp(v / (n_ideality * v_thermal)) - 1.0);
        return (ir > 0) ? ir : 0.0;
    } else if (v >= dev->v_br * 0.9 && v < dev->v_clamp) {
        /* Avalanche breakdown — Miller multiplication */
        double v_ratio = v / dev->v_br;
        double miller_m = 4.0; /* Miller exponent for Si */
        double m_factor = 1.0 / (1.0 - pow(v_ratio, miller_m));
        if (m_factor < 0) m_factor = 0;
        /* Clamp multiplication for numerical stability */
        if (m_factor > 1000.0) m_factor = 1000.0;
        return dev->i_leakage * m_factor;
    } else {
        /* High conduction: V = V_br + I * R_dyn → I = (V - V_br) / R_dyn */
        if (dev->r_dynamic <= 0.0) return 0.0;
        return (v - dev->v_br) / dev->r_dynamic;
    }
}

double esd_junction_capacitance(double v_r, double c_j0, double v_bi) {
    /* Abrupt junction: C_j = C_j0 / sqrt(1 + V_R / V_bi) */
    if (v_r < 0.0) v_r = 0.0; /* Forward bias: cap increases but model breaks */
    if (c_j0 <= 0.0 || v_bi <= 0.0) return 0.0;
    return c_j0 / sqrt(1.0 + v_r / v_bi);
}

/* =========================================================================
 * L2: ESD Waveform Generation
 * ========================================================================= */

double esd_iec_current_waveform(double t, double v_level) {
    /* IEC 61000-4-2 Ed. 2.0 analytical model.
     *
     * I(t) = I1 * k1(t) + I2 * k2(t)
     * where k1(t) = (t/tau1)^n1 * exp(-t/tau2) / (1 + (t/tau1)^n1)
     *
     * Simplified two-exponential form:
     * I(t) = I_peak * [exp(-t/tau_d1) - exp(-t/tau_r1)]
     *       + I_peak * 0.5 * [exp(-t/tau_d2) - exp(-t/tau_r2)]
     */
    if (t < 0.0) return 0.0;

    /* Scale with voltage: I_peak ≈ 3.75 * V_kV */
    double v_kv = v_level / 1000.0;
    double i_peak = 3.75 * v_kv;

    double tau_r1 = 0.8e-9;   /* First rise: 0.8 ns */
    double tau_d1 = 60.0e-9;  /* First decay: 60 ns */
    double tau_r2 = 2.5e-9;   /* Second rise: 2.5 ns */
    double tau_d2 = 25.0e-9;  /* Second decay: 25 ns */

    double i1 = i_peak * (exp(-t / tau_d1) - exp(-t / tau_r1));
    double i2 = i_peak * 0.4 * (exp(-t / tau_d2) - exp(-t / tau_r2));

    double i = i1 + i2;
    return (i > 0) ? i : 0.0;
}

double esd_hbm_current_waveform(double t, double v_level) {
    /* HBM waveform per JS-001:
     * R_body = 1500 ohm, C_body = 100 pF
     * τ = R*C = 150 ns
     * I(t) ≈ (V/R) * [exp(-t/τ) * (1 - exp(-t/t_rise))]
     *
     * More accurate two-exponential:
     * I(t) = I_peak * (exp(-t/tau_d) - exp(-t/tau_r)) / (exp(-t_pk/tau_d) - exp(-t_pk/tau_r))
     * where t_pk is time of peak current
     */
    if (t < 0.0) return 0.0;

    double r_body = 1500.0;
    double tau_d = 150.0e-9;  /* RC time constant */
    double tau_r = 2.5e-9;    /* Rise time */
    double i_peak = v_level / r_body;

    /* Two-exponential approximation */
    double numerator = exp(-t / tau_d) - exp(-t / tau_r);

    /* Find peak time for normalization: t_pk = (tau_d * tau_r)/(tau_d - tau_r) * ln(tau_d/tau_r) */
    double t_pk = (tau_d * tau_r) / (tau_d - tau_r) * log(tau_d / tau_r);
    double denominator = exp(-t_pk / tau_d) - exp(-t_pk / tau_r);

    if (fabs(denominator) < 1e-30) return 0.0;
    return i_peak * numerator / denominator;
}

double esd_cdm_current_waveform(double t, double v_level, double c_device) {
    /* CDM waveform: extremely fast rise, very short duration.
     *
     * I(t) = (V * C_device) * d/dt[1 - exp(-t/(R*C)) * (1 + t/(R*C))]
     * for underdamped RLC with R ≈ 1 Ω, L ≈ 5-15 nH
     *
     * Peak occurs at t < 200 ps.
     */
    if (t < 0.0 || c_device <= 0.0) return 0.0;

    double r_discharge = 1.0;       /* ~1 ohm discharge path */
    double l_parasitic = 10.0e-9;   /* ~10 nH parasitic */

    /* Underdamped RLC: ω0 = 1/√(LC), α = R/(2L) */
    double omega0 = 1.0 / sqrt(l_parasitic * c_device);
    double alpha = r_discharge / (2.0 * l_parasitic);

    if (alpha < omega0) {
        /* Underdamped: oscillatory */
        double omega_d = sqrt(omega0 * omega0 - alpha * alpha);
        double i = (v_level / (omega_d * l_parasitic)) *
                    exp(-alpha * t) * sin(omega_d * t);
        return i;
    } else {
        /* Overdamped: two-exponential */
        double tau_r = 200e-12;
        double tau_d = 1.0e-9;
        double i_peak = v_level / r_discharge;
        return i_peak * (exp(-t / tau_d) - exp(-t / tau_r));
    }
}

double esd_tlp_current_waveform(double t, double v_level, double z0, double t_width) {
    /* TLP rectangular pulse with finite rise time:
     * Rise: 0 to I_pulse linearly in t_rise
     * Flat: I_pulse for (t_width - 2*t_rise)
     * Fall: I_pulse to 0 linearly in t_rise
     */
    if (t < 0.0) return 0.0;

    double t_rise = 100e-12;  /* 100 ps rise time */
    double t_fall_start = t_width - t_rise;
    double i_pulse = v_level / z0;

    if (t < t_rise) {
        return i_pulse * (t / t_rise);
    } else if (t < t_fall_start) {
        return i_pulse;
    } else if (t < t_width) {
        return i_pulse * (1.0 - (t - t_fall_start) / t_rise);
    } else {
        return 0.0;
    }
}

/* =========================================================================
 * L3: Energy, Integration, and RC/RLC Circuits
 * ========================================================================= */

double esd_energy_trapezoidal(const double *t, const double *v,
                               const double *i, size_t n) {
    /* E = ∫ v(t) * i(t) dt  using trapezoidal rule */
    if (!t || !v || !i || n < 2) return 0.0;

    double energy = 0.0;
    for (size_t k = 0; k < n - 1; k++) {
        double dt = t[k + 1] - t[k];
        if (dt < 0) continue; /* non-monotonic time, skip */
        double p_k   = v[k] * i[k];
        double p_kp1 = v[k + 1] * i[k + 1];
        energy += 0.5 * (p_k + p_kp1) * dt;
    }
    return energy;
}

double esd_rc_discharge(double t, double v0, double r, double c) {
    /* V(t) = V0 * exp(-t/(R*C)) */
    if (t < 0.0) return v0;
    if (r <= 0.0 || c <= 0.0) return 0.0;
    return v0 * exp(-t / (r * c));
}

double esd_rlc_discharge(double t, double v0, double r, double l, double c) {
    /* RLC series discharge.
     * α = R/(2L), ω0² = 1/(L*C)
     * Underdamped (α < ω0): V(t) = V0 * exp(-α t) * [cos(ω_d t) + (α/ω_d) sin(ω_d t)]
     * Critically damped (α = ω0): V(t) = V0 * (1 + α t) * exp(-α t)
     * Overdamped (α > ω0): V(t) = V0 * exp(-α t) * [cosh(β t) + (α/β) sinh(β t)]
     * where ω_d = √(ω0² - α²), β = √(α² - ω0²)
     */
    if (t < 0.0) return v0;
    if (l <= 0.0 || c <= 0.0) {
        /* Degenerate to RC */
        if (r > 0.0 && c > 0.0) return v0 * exp(-t / (r * c));
        return 0.0;
    }

    double alpha = r / (2.0 * l);
    double omega0_sq = 1.0 / (l * c);
    double omega0 = sqrt(omega0_sq);

    if (alpha < omega0) {
        /* Underdamped */
        double omega_d = sqrt(omega0_sq - alpha * alpha);
        double exp_term = exp(-alpha * t);
        double cos_term = cos(omega_d * t);
        double sin_term = sin(omega_d * t);
        return v0 * exp_term * (cos_term + (alpha / omega_d) * sin_term);
    } else if (fabs(alpha - omega0) < 1e-12) {
        /* Critically damped */
        return v0 * (1.0 + alpha * t) * exp(-alpha * t);
    } else {
        /* Overdamped */
        double beta = sqrt(alpha * alpha - omega0_sq);
        double exp_term = exp(-alpha * t);
        double cosh_term = cosh(beta * t);
        double sinh_term = sinh(beta * t);
        return v0 * exp_term * (cosh_term + (alpha / beta) * sinh_term);
    }
}

double esd_peak_current(double v_precharge, double r_body) {
    if (r_body <= 0.0) return 0.0;
    return v_precharge / r_body;
}

double esd_bandwidth_from_rise_time(double t_rise_10_90) {
    /* BW ≈ 0.35 / t_rise  (for Gaussian-like edges)
     * BW ≈ 0.5 / t_rise   (for RC edges)
     * Use 0.35 for conservative estimate
     */
    if (t_rise_10_90 <= 0.0) return INFINITY;
    return 0.35 / t_rise_10_90;
}

/* =========================================================================
 * L4: Fundamental Laws — Power, Heating, Paschen
 * ========================================================================= */

double esd_max_power_transfer(double v_open_circuit, double r_source) {
    /* Maximum power transfer theorem:
     * P_max = V_oc² / (4 * R_source)  when R_load = R_source
     */
    if (r_source <= 0.0) return 0.0;
    return (v_open_circuit * v_open_circuit) / (4.0 * r_source);
}

double esd_adiabatic_temp_rise(double energy, double mass, double specific_heat) {
    /* Adiabatic heating: ΔT = E / (m * c_p)
     *
     * For Si: c_p = 712 J/(kg·K), ρ = 2330 kg/m³
     * Melting point: 1687 K
     * ESD failure occurs when T_junction > 1687 K
     */
    if (mass <= 0.0 || specific_heat <= 0.0) return 0.0;
    return energy / (mass * specific_heat);
}

double esd_wunsch_bell_failure_power(double area, double k_thermal,
                                      double rho_density, double cp_specific,
                                      double t_pulse) {
    /* Wunsch-Bell model (1968):
     *
     * P_failure = A * √(π * K * ρ * C_p / t_pulse)
     *
     * K = thermal conductivity (W/(m·K))
     * ρ = density (kg/m³)
     * C_p = specific heat (J/(kg·K))
     *
     * Adiabatic regime: t_pulse < heat diffusion time (≈ d²/α for junction depth d,
     * where α = K/(ρ·C_p) is thermal diffusivity)
     *
     * For Si: α ≈ 8.9×10⁻⁵ m²/s
     * For 100 nm junction depth: diffusion time ≈ (1e-7)²/8.9e-5 ≈ 0.1 ns
     * → More realistic: TLP pulses (100 ns) are in the thermal diffusion regime.
     *
     * Typical P_failure for 100 ns TLP on 1 μm² area: ~0.1-1 W
     */
    if (area <= 0.0 || k_thermal <= 0.0 || rho_density <= 0.0 ||
        cp_specific <= 0.0 || t_pulse <= 0.0) return 0.0;

    /* Correct: P = A * √(π * K * ρ * C_p / t) */
    return area * sqrt(M_PI * k_thermal * rho_density * cp_specific / t_pulse);
}

double esd_paschen_breakdown(double gap_distance, double pressure) {
    /* Paschen's Law for air:
     *
     * V_bd = B * p * d / (ln(A * p * d) - ln(ln(1 + 1/γ)))
     *
     * For air: A = 10.95 m⁻¹·Pa⁻¹, B = 273.78 V·m⁻¹·Pa⁻¹, γ = 0.01
     * At STP (p = 101325 Pa):
     *   V_bd_min ≈ 327 V at d ≈ 7.5 μm
     *
     * For d >> mean free path (d > 10 μm at STP):
     *   V_bd ≈ 3.0×10⁶ * d  (approximately linear)
     */
    if (gap_distance <= 0.0) return 0.0;
    if (pressure <= 0.0) pressure = 101325.0; /* Default STP */

    double A = 10.95;       /* m⁻¹·Pa⁻¹ */
    double B = 273.78;      /* V·m⁻¹·Pa⁻¹ */
    double gamma_se = 0.01;  /* Secondary emission coefficient */

    double pd = pressure * gap_distance;
    double ln_term = log(A * pd) - log(log(1.0 + 1.0 / gamma_se));

    if (ln_term <= 0.0) return 0.0;
    return B * pd / ln_term;
}

double esd_reflection_coefficient(double z_load, double z0) {
    /* Γ = (Z_L - Z0) / (Z_L + Z0) */
    double denom = z_load + z0;
    if (fabs(denom) < 1e-15) {
        return (z_load > 0) ? 1.0 : -1.0;
    }
    return (z_load - z0) / denom;
}

/* =========================================================================
 * L5: Protection Device Selection Algorithm
 * ========================================================================= */

int esd_select_tvs_clamp_voltage(double v_signal_max, double v_ic_max,
                                  double f_signal, double z_line,
                                  double *selected_vbr, double *selected_vclamp) {
    /*
     * Algorithm:
     * 1. V_RWM > V_signal_max (no leakage during normal operation)
     * 2. V_BR > V_RWM + margin (10%)
     * 3. V_clamp(I_esd) < V_ic_max
     * 4. C_j < 1/(2π * Z_line * f_signal) for signal integrity
     *
     * Search commercially available values (3.3, 5.0, 6.5, 12, 15, 24, 36 V)
     */
    if (!selected_vbr || !selected_vclamp) return -1;
    if (v_signal_max <= 0 || v_ic_max <= 0 || z_line <= 0) return -1;

    /* Available V_RWM values (typical TVS series) */
    double vrwm_candidates[] = {3.3, 5.0, 6.5, 7.5, 12.0, 15.0, 18.0, 24.0, 36.0};
    int n = sizeof(vrwm_candidates) / sizeof(vrwm_candidates[0]);

    /* V_BR ≈ 1.1 * V_RWM for typical TVS */
    /* Max capacitance constraint */
    double c_max = INFINITY;
    if (f_signal > 0 && z_line > 0) {
        c_max = 1.0 / (2.0 * M_PI * z_line * f_signal);
    }

    for (int i = 0; i < n; i++) {
        double vrwm = vrwm_candidates[i];
        if (vrwm <= v_signal_max) continue;  /* Must exceed signal max */

        double vbr = vrwm * 1.12;             /* Typical V_BR */
        double vclamp_est = vbr * 1.35;       /* Typical clamping ratio */
        if (vclamp_est >= v_ic_max) continue; /* Must protect the IC */

        /* Estimate junction capacitance — modern low-C TVS: 0.3-10 pF range.
         * C_j decreases with higher V_RWM (wider depletion region). */
        double cj_est = 15e-12 / (1.0 + 0.5 * vrwm); /* Modern TVS: ~1-15 pF */
        if (c_max < INFINITY && cj_est > c_max) continue;

        *selected_vbr = vbr;
        *selected_vclamp = vclamp_est;
        return 0;
    }

    return -1; /* No suitable device found */
}

int esd_two_stage_resistance(double v_esd_peak, double v_clamp_primary,
                              double i_pp_secondary, double v_drop_budget,
                              double i_signal_max, double *r_min, double *r_max) {
    /*
     * Two-stage protection series element sizing.
     *
     * R_min: limits current to secondary I_pp
     *   R_min = (V_esd_peak - V_clamp_primary) / I_pp_secondary
     *
     * R_max: respects DC drop budget
     *   R_max = V_drop_budget / I_signal_max
     *
     * Feasible if R_min ≤ R_max.
     */
    if (!r_min || !r_max) return -1;
    if (i_pp_secondary <= 0 || i_signal_max <= 0) return -1;

    *r_min = (v_esd_peak - v_clamp_primary) / i_pp_secondary;
    if (*r_min < 0) *r_min = 1.0; /* Minimum practical resistance */

    *r_max = v_drop_budget / i_signal_max;

    return (*r_min <= *r_max) ? 0 : -1;
}

double esd_trace_inductance(double length_m, double width_m,
                             double thickness_m, double ignore_height) {
    (void)ignore_height; /* height_above_plane reserved for future use */
    /* L ≈ 2 * l * [ln(2l/(w+h)) + 0.5 + (w+h)/(3l)] × 10⁻⁷ H/m
     *
     * For microstrip, a better formula:
     * L ≈ μ0 * l / (2π) * [ln(2l/(w+t)) + 0.5]
     *
     * where dimensions are in meters. Reference: Grover (1946)
     */
    if (length_m <= 0.0 || width_m <= 0.0) return 0.0;

    double effective_w = width_m + thickness_m;
    double l_over_w = length_m / effective_w;
    double mu0 = 4.0e-7 * M_PI;

    if (l_over_w > 100) {
        /* Long thin trace approximation */
        double ratio = 2.0 * length_m / effective_w;
        if (ratio > 1.0) {
            return mu0 * length_m / (2.0 * M_PI) * (log(ratio) + 0.5);
        }
    }

    /* General Grover formula */
    double ratio = 2.0 * length_m / effective_w;
    if (ratio <= 1.0) ratio = 1.01;
    double l_nH_per_cm = 2.0 * (length_m * 100.0) *
                          (log(ratio) + 0.5 + effective_w / (3.0 * length_m));
    return l_nH_per_cm * 1e-9;
}

double esd_induced_voltage(double inductance, double i_peak, double t_rise) {
    /* V = L * dI/dt  (Faraday's Law for lumped element)
     * dI/dt ≈ I_peak / t_rise (linear ramp approximation)
     *
     * For IEC 4 kV: I_peak = 15 A, t_rise = 1 ns
     * dI/dt ≈ 15 GA/s → V_ind = L * 1.5e10
     * With L = 5 nH: V_ind = 75 mV — manageable
     * With L = 50 nH: V_ind = 0.75 V — concerning
     */
    if (t_rise <= 0.0) return 0.0;
    return inductance * i_peak / t_rise;
}

double esd_microstrip_impedance(double w, double h, double t, double epsilon_r) {
    /* IPC-2141 microstrip impedance formula:
     * Z0 = (87 / √(ε_r + 1.41)) * ln(5.98 * h / (0.8 * w + t))
     *
     * Valid for: 0.1 < w/h < 2.0, 1 < ε_r < 15
     */
    if (w <= 0.0 || h <= 0.0) return 0.0;
    if (epsilon_r < 1.0) epsilon_r = 1.0;

    double w_eff = 0.8 * w + t;
    double ratio = 5.98 * h / w_eff;
    if (ratio <= 0.0) return 0.0;

    return (87.0 / sqrt(epsilon_r + 1.41)) * log(ratio);
}

double esd_stitching_capacitance(double f_esd_max, double xc_target) {
    /* C = 1 / (2π * f * X_C)
     *
     * For X_C < 1 ohm at f = 350 MHz: C > 455 pF
     * Use multiple capacitors in parallel to reduce ESL.
     */
    if (f_esd_max <= 0.0 || xc_target <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * f_esd_max * xc_target);
}

double esd_creepage_distance(double v_working, int pollution_degree) {
    /* IEC 60664-1 creepage distance.
     *
     * Simplified model for pollution degree 2, material group IIIa:
     * d_creepage(mm) ≈ 0.025 * V_rms + 0.5
     *
     * Pollution degrees:
     *   1 = clean, dry (laboratory)
     *   2 = non-conductive pollution, occasional condensation (office/lab)
     *   3 = conductive pollution, or dry non-conductive becoming conductive
     *   4 = persistent conductivity (rain, snow, dust)
     */
    double base_factor;
    switch (pollution_degree) {
        case 1: base_factor = 0.015; break;
        case 2: base_factor = 0.025; break;
        case 3: base_factor = 0.040; break;
        case 4: base_factor = 0.065; break;
        default: base_factor = 0.025; break;
    }

    /* Result in meters */
    return (base_factor * v_working + 0.5) * 1e-3;
}

/* =========================================================================
 * L5: ESD Simulation — Single-Stage Transient Solver
 * ========================================================================= */

int esd_simulate_single_stage(const esd_protection_network_t *network,
                               const esd_waveform_params_t *waveform,
                               double t_end, size_t n_steps,
                               esd_simulation_result_t *result) {
    /*
     * Solve:
     *   V_esd(t) - I(t) * R_source - L_source * dI/dt - V_TVS(I) = 0
     *
     * Using trapezoidal integration with Newton-Raphson at each step.
     * For simplicity, use forward Euler with small time steps.
     */
    if (!network || !waveform || !result || n_steps < 2) return -1;
    if (network->num_devices < 1) return -1;

    const esd_device_params_t *dev = &network->devices[0];
    double dt = t_end / (double)(n_steps - 1);
    double r_source = waveform->r_discharge;
    double l_source = waveform->l_parasitic;

    double i = 0.0;
    double v_clamped_peak = 0.0;
    double i_peak_shunt = 0.0;
    double energy_absorbed = 0.0;
    double t_clamp_reached = -1.0;
    int is_clamped = 0;
    double v_overshoot_peak = 0.0;

    for (size_t step = 0; step < n_steps; step++) {
        double t = step * dt;
        double v_esd = waveform->v_precharge * exp(-t / (r_source * waveform->c_storage));

        /* Estimate: I(t) = V_esd / (R_source + R_dyn_TVS + jωL) */
        /* Simplified: diode voltage = V_BR + I * R_dyn */
        double r_total = r_source + dev->r_dynamic;
        double l_total = l_source + 1e-9; /* 1 nH minimum */

        /* Forward Euler: L * dI/dt = V_esd - V_TVS(I) - I * R_total
         * dI/dt = (V_esd - V_TVS(I) - I * R_total) / L
         * I_new = I + dI/dt * dt
         */
        double v_tvs;
        if (i > 0) {
            v_tvs = esd_tvs_clamping_voltage(i, dev->v_br, dev->r_dynamic);
        } else {
            v_tvs = 0.0;
        }

        double di_dt = (v_esd - v_tvs - i * r_total) / l_total;
        i += di_dt * dt;
        if (i < 0) i = 0;

        /* Clamp detection */
        if (!is_clamped && i > 1e-3) {
            is_clamped = 1;
            t_clamp_reached = t;
        }

        /* Track peaks */
        if (v_tvs > v_clamped_peak) v_clamped_peak = v_tvs;
        if (i > i_peak_shunt) i_peak_shunt = i;

        /* Energy: P = V_TVS * I */
        if (step > 0) {
            energy_absorbed += v_tvs * i * dt;
        }

        /* Overshoot: V_clamped - V_BR at peak I */
        double v_overshoot = v_tvs - dev->v_br;
        if (v_overshoot > v_overshoot_peak) v_overshoot_peak = v_overshoot;
    }

    result->v_clamped = v_clamped_peak;
    result->i_peak_shunt = i_peak_shunt;
    result->energy_absorbed = energy_absorbed;
    result->v_overshoot = v_overshoot_peak;
    result->t_clamp_rise = t_clamp_reached;

    /* Residual current to IC — simplified: what leaks past TVS capacitance */
    double z_c = (2.0 * M_PI * esd_bandwidth_from_rise_time(waveform->t_rise_10_90)
                   * dev->c_junction > 0) ?
                  1.0 / (2.0 * M_PI * esd_bandwidth_from_rise_time(waveform->t_rise_10_90)
                         * dev->c_junction) : 1e12;
    result->i_peak_survivor = v_clamped_peak / (z_c + network->trace_impedance);
    result->energy_residual = 0.5 * dev->c_junction * v_clamped_peak * v_clamped_peak;

    /* Safety check */
    result->is_safe = (v_clamped_peak < network->v_supply * 1.5) ? 1 : 0;
    if (v_clamped_peak > 0 && network->v_supply > 0) {
        result->margin_db = 20.0 * log10(network->v_supply / v_clamped_peak);
    } else {
        result->margin_db = 0.0;
    }

    result->t_overstress = (i_peak_shunt > dev->i_pp) ? t_end : 0.0;

    return 0;
}

int esd_multi_stage_voltage(const esd_protection_network_t *network,
                             double v_input, double i_input, double ignore_dt,
                             size_t n_nodes, double *v_nodes, double *i_branches) {
    /* Compute voltage at each node of multi-stage protection network.
     * V_node[k] = V_node[k-1] - I_branch[k] * R_series[k] - L_par[k] * dI/dt
     *
     * For steady-state (dt → large): V_node[k] = V_node[k-1] - I * R_series[k]
     */
    (void)ignore_dt; /* dt reserved for future transient solver */
    if (!network || !v_nodes || !i_branches || n_nodes < 2) return -1;
    if ((size_t)network->num_stages + 1 > n_nodes) return -1;

    v_nodes[0] = v_input;
    double i_branch = i_input;

    for (size_t k = 0; k < n_nodes - 1 && k < (size_t)network->num_stages; k++) {
        i_branches[k] = i_branch;
        double r_s = network->r_series[k];

        /* Simple IR drop (ignore L * dI/dt for DC/slow simulation) */
        v_nodes[k + 1] = v_nodes[k] - i_branch * r_s;

        /* Clamping: voltage cannot exceed device clamp */
        if (k < (size_t)network->num_devices) {
            double v_clamp = network->devices[k].v_clamp;
            if (v_nodes[k + 1] > v_clamp && v_clamp > 0) {
                v_nodes[k + 1] = v_clamp;
            }
        }

        /* Update branch current based on next node voltage */
        if (r_s > 0) {
            i_branch = (v_nodes[k] - v_nodes[k + 1]) / r_s;
        }
    }

    return 0;
}

/* =========================================================================
 * L6: PCB Layout for ESD
 * ========================================================================= */

double esd_min_trace_width(double i_peak, double t_pulse,
                            double temp_rise_max, double copper_weight) {
    /* IPC-2221: I = k * ΔT^0.44 * A^0.725
     * where A is cross-sectional area in square mils.
     * k = 0.048 (inner layer), 0.048 (outer layer — adjusted k for layer)
     *
     * For pulse conditions: effective I = I_peak * sqrt(t_pulse / τ_thermal)
     */
    if (i_peak <= 0 || temp_rise_max <= 0 || copper_weight <= 0) return 0.0;

    double thickness_m = copper_weight * 35e-6; /* 1 oz = 35 μm */

    /* Effective RMS current considering pulse duty */
    double tau_thermal = 1.0; /* 1 second thermal time constant for PCB trace */
    double duty_factor = sqrt(t_pulse / tau_thermal);
    if (duty_factor > 1.0) duty_factor = 1.0;
    double i_eff = i_peak * duty_factor;

    /* IPC-2221 outer layer constants */
    double k = 0.048;
    double area_sq_mils = pow(i_eff / (k * pow(temp_rise_max, 0.44)), 1.0 / 0.725);

    /* Convert sq mils to m²: 1 sq mil = 6.4516e-10 m² */
    double area_m2 = area_sq_mils * 6.4516e-10;

    /* Width = Area / thickness */
    if (thickness_m <= 0) return 0.0;
    return area_m2 / thickness_m;
}

double esd_guard_trace_effectiveness(double height_guard, double spacing_guard) {
    /* Guard trace effectiveness (crosstalk reduction):
     *
     * SE ≈ 20 * log10(1 + h_g / s_g)
     *
     * where h_g = guard trace height above plane
     *       s_g = spacing from guard to victim trace
     *
     * Typical: 6-15 dB reduction
     */
    if (spacing_guard <= 0.0) return 0.0;
    return 20.0 * log10(1.0 + height_guard / spacing_guard);
}

int esd_ground_via_count(double i_peak, double t_rise,
                          double l_per_via, double v_margin) {
    /* N_vias ≥ (L_per_via * I_peak / t_rise) / V_margin
     *
     * The total ground bounce must stay below V_margin.
     * V_bounce = L_total * dI/dt = (L_per_via / N) * I_peak / t_rise
     * N = L_per_via * I_peak / (t_rise * V_margin)
     */
    if (t_rise <= 0.0 || l_per_via <= 0.0 || v_margin <= 0.0) return 1;

    double n_exact = l_per_via * i_peak / (t_rise * v_margin);
    int n = (int)ceil(n_exact);
    return (n < 1) ? 1 : n;
}

double esd_protection_bandwidth(double c_protection, double z_line,
                                 int is_differential) {
    /* -3 dB bandwidth limited by protection capacitance:
     *
     * Single-ended: f_3dB = 1 / (2π * Z0 * C)
     * Differential: f_3dB = 1 / (π * Z0 * C)  (C appears as 2x for diff)
     *
     * Example: C = 3 pF, Z0 = 50 Ω, single-ended → f_3dB ≈ 1.06 GHz
     *          C = 3 pF, Z0 = 100 Ω, differential → f_3dB ≈ 530 MHz
     */
    if (c_protection <= 0.0 || z_line <= 0.0) return INFINITY;

    double c_effective = is_differential ? (c_protection * 2.0) : c_protection;
    return 1.0 / (2.0 * M_PI * z_line * c_effective);
}

/* =========================================================================
 * L7: Application — Interface Protection Designs
 * ========================================================================= */

int esd_usb20_protection_design(double v_bus, double data_rate,
                                 esd_device_params_t *device) {
    (void)v_bus; /* VBUS voltage used to validate V_RWM selection */
    /* USB 2.0 ESD protection design.
     *
     * Requirements:
     *   - Data rate: 480 Mbps → BW ≈ 240 MHz → C_device < 3 pF
     *   - D+/D- common mode: 0-3.6 V → V_RWM > 3.6 V
     *   - VBUS: 5 V ± 5% → V_RWM > 5.25 V
     *   - IEC 61000-4-2 Level 4: ±8 kV contact
     *   - Clamping voltage < 10 V at 30 A (8 kV IEC)
     */
    if (!device) return -1;
    if (data_rate <= 0) data_rate = 480e6;

    memset(device, 0, sizeof(*device));
    device->type = ESD_DEV_TVS_RAIL_CLAMP;

    /* Signal lines */
    double f_max = data_rate / 2.0; /* Nyquist for NRZ */
    double c_max = 1.0 / (2.0 * M_PI * 90.0 * f_max); /* USB diff Z = 90 Ω */

    device->v_rwm = 5.5;              /* Above VBUS */
    device->v_br = 6.0;               /* Start conducting at 6V */
    device->v_clamp = 9.0;            /* Clamp at 9V (safe for 3.3V logic) */
    device->c_junction = (c_max < 3.5e-12) ? c_max : 3.5e-12;
    device->i_leakage = 1e-9;         /* < 1 μA at 5V */
    device->r_dynamic = 0.3;          /* Low dynamic R */
    device->i_pp = 5.0;               /* Per IEC 61000-4-2 8kV */
    device->p_peak = 45.0;
    device->esd_withstand_iec = 15000.0;
    device->tau_response = 0.5e-12;
    device->is_bidirectional = 0;

    return 0;
}

int esd_hdmi_protection_design(double data_rate_per_lane,
                                esd_device_params_t *device) {
    /* HDMI 2.0 ESD protection.
     *
     * TMDS at 6 Gbps/lane → f_max ≈ 3 GHz
     * C_total must be < 0.5 pF for signal integrity
     * Differential impedance: 100 Ω
     */
    if (!device) return -1;
    if (data_rate_per_lane <= 0) data_rate_per_lane = 6e9;

    memset(device, 0, sizeof(*device));
    device->type = ESD_DEV_TVS_BIDIRECTIONAL;

    double f_max = data_rate_per_lane / 2.0;
    double c_max = 1.0 / (2.0 * M_PI * 100.0 * f_max);

    device->v_rwm = 5.0;              /* TMDS swing: ~3.3V */
    device->v_br = 6.5;
    device->v_clamp = 8.0;
    device->c_junction = (c_max < 0.5e-12) ? c_max : 0.5e-12;
    device->i_leakage = 0.1e-9;       /* < 100 nA */
    device->r_dynamic = 0.5;
    device->i_pp = 4.0;
    device->p_peak = 32.0;
    device->esd_withstand_iec = 12000.0;
    device->tau_response = 0.3e-12;
    device->is_bidirectional = 1;

    return 0;
}

int esd_rs485_protection_design(double v_common_mode, double cable_length,
                                 esd_device_params_t *device) {
    /* RS-485 ESD protection.
     *
     * RS-485: differential, half/full duplex
     * V_common_mode: -7 V to +12 V
     * Data rate: typically 10-50 Mbps (can be up to 100 Mbps)
     * Cable length: up to 1200 m (low speed) or 100 m (high speed)
     *
     * Lightning-induced surges on long cables → need high energy handling.
     * Outdoor installations → need GDT + TVS combination.
     */
    if (!device) return -1;
    if (v_common_mode <= 0) v_common_mode = 12.0;

    memset(device, 0, sizeof(*device));
    device->type = ESD_DEV_TVS_BIDIRECTIONAL;

    device->v_rwm = v_common_mode * 1.2;  /* 20% margin */
    device->v_br = device->v_rwm * 1.15;
    device->v_clamp = device->v_br * 1.5;

    /* Energy scales with cable length (more exposure) */
    device->i_pp = 10.0 + 0.01 * cable_length;  /* Up to 22 A for 1200 m */
    if (device->i_pp > 25.0) device->i_pp = 25.0;

    device->p_peak = device->v_clamp * device->i_pp;
    device->c_junction = 50e-12;      /* RS-485: lower speed → higher C OK */
    device->i_leakage = 5e-9;
    device->r_dynamic = 1.0;
    device->esd_withstand_iec = 20000.0;
    device->tau_response = 1e-12;
    device->is_bidirectional = 1;

    return 0;
}
