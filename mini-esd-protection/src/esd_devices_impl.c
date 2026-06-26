/* =========================================================================
 * esd_devices_impl.c — Protection Device Physics Models
 *
 * TVS diode semiconductor physics, Varistor nonlinear I-V,
 * GDT spark-over and arc characteristics, Polymer suppressor model,
 * device comparison and Figure of Merit computation.
 *
 * Reference:
 *   Duvvury & Amerasekera, "ESD in Silicon Integrated Circuits" (2002)
 *   Voldman, "ESD: Physics and Devices" (2004)
 *   ST/Semtech/Nexperia TVS, MOV, GDT datasheets
 *   IEC 61643-321 (Components for low-voltage surge protection)
 * ========================================================================= */

#include "esd_devices.h"
#include <string.h>

/* =========================================================================
 * L2: TVS Diode Model
 * ========================================================================= */

double esd_tvs_leakage_current(double v_applied, double i_saturation,
                                double n_ideality, double temperature) {
    /* I = I_s * [exp(V / (n * V_T)) - 1]
     * V_T = k * T / q
     *
     * k = 1.380649e-23 J/K (Boltzmann constant)
     * q = 1.602176634e-19 C (elementary charge)
     */
    if (temperature <= 0.0) return 0.0;

    double k_b = 1.380649e-23;
    double q   = 1.602176634e-19;
    double v_thermal = k_b * temperature / q;

    if (n_ideality <= 0.0) n_ideality = 1.0;
    if (v_applied < 0.0) v_applied = 0.0; /* Reverse bias: positive voltage */

    double exponent = v_applied / (n_ideality * v_thermal);
    if (exponent > 100.0) {
        /* Prevent overflow for large V */
        return i_saturation * exp(100.0);
    }
    return i_saturation * (exp(exponent) - 1.0);
}

double esd_tvs_breakdown_current(double v_applied, double v_breakdown,
                                  double miller_exp, double r_dynamic,
                                  double i_saturation) {
    /* Avalanche multiplication:
     * I = I_s * M(V) where M = 1 / (1 - (V/V_BR)^m)
     *
     * Miller's empirical formula for multiplication factor.
     *
     * For voltages well above V_BR, the junction enters
     * space-charge-limited conduction and the I-V follows
     * V = V_BR + I * R_dyn
     */
    if (v_breakdown <= 0.0) return 0.0;

    if (v_applied < v_breakdown * 0.8) {
        /* Below breakdown: normal reverse leakage */
        return i_saturation;
    }

    if (v_applied >= v_breakdown) {
        /* Above breakdown — use dynamic resistance model */
        if (r_dynamic <= 0.0) return 0.0;
        return (v_applied - v_breakdown) / r_dynamic;
    }

    /* Transition region: Miller multiplication */
    double v_ratio = v_applied / v_breakdown;
    if (v_ratio >= 1.0) v_ratio = 0.9999;

    double m_factor = 1.0 / (1.0 - pow(v_ratio, miller_exp));
    /* Clamp multiplication for numerical stability */
    if (m_factor < 1.0) m_factor = 1.0;
    if (m_factor > 10000.0) m_factor = 10000.0;

    return i_saturation * m_factor;
}

double esd_tvs_clamping_voltage(double current, double v_breakdown,
                                 double r_dynamic) {
    /* V_clamp = V_BR + I * R_dyn
     *
     * This is the linearized model valid for I >> I_leakage.
     * Real TVS devices may have snap-back (holding voltage < V_BR)
     * for thyristor-type structures.
     */
    if (current < 0.0) current = 0.0;
    return v_breakdown + current * r_dynamic;
}

double esd_tvs_power_derating(double p_max_25c, double temperature,
                               double derating_pct) {
    /* P_max(T) = P_max(25°C) * (1 - derating * (T - 25))
     *
     * derating_pct is fraction per °C (e.g., 0.008 for 0.8%/°C)
     *
     * Reference: JEDEC JESD51-1 thermal measurement standards
     */
    double delta_t = temperature - 25.0;
    double derated = p_max_25c * (1.0 - derating_pct * delta_t);
    if (derated < 0.0) derated = 0.0;
    return derated;
}

double esd_tvs_junction_temp_rise(double power, double t_pulse,
                                   double junction_area, double junction_depth) {
    /* Adiabatic heating of silicon junction during ESD pulse:
     *
     * ΔT = (P * t_pulse) / (ρ * c_p * A * d)
     *
     * ρ_Si = 2330 kg/m³
     * c_p_Si = 712 J/(kg·K)
     * Melting point Si: 1687 K
     *
     * If ΔT > T_melt - T_ambient ≈ 1412 K → failure
     */
    double rho_si = 2330.0;       /* kg/m³ */
    double cp_si  = 712.0;        /* J/(kg·K) */

    if (junction_area <= 0.0 || junction_depth <= 0.0) return 0.0;

    double volume = junction_area * junction_depth;
    double mass = rho_si * volume;
    double heat_capacity = mass * cp_si;

    if (heat_capacity <= 0.0) return 0.0;
    return power * t_pulse / heat_capacity;
}

/* =========================================================================
 * L2: Varistor (MOV/MLV) Model
 * ========================================================================= */

double esd_varistor_current(double voltage, double coefficient_k, double alpha) {
    /* Varistor I-V: I = k * V^α
     *
     * Typical ZnO: α = 20-50, k ≈ 10⁻³⁰ to 10⁻⁵⁰ (A/V^α)
     *
     * The extreme nonlinearity (α >> 1) gives excellent clamping.
     * Below V_rated, leakage is pA-nA. Above V_rated, current increases
     * by factor 10^6 for only 2x V increase.
     */
    if (voltage <= 0.0) return 0.0;
    if (alpha <= 0.0) return coefficient_k * voltage;

    return coefficient_k * pow(voltage, alpha);
}

double esd_varistor_clamping_ratio(double v_clamp, double v_rated) {
    /* Clamping ratio = V_clamp / V_rated
     *
     * Ideal: ratio → 1.0
     * Good ZnO: 1.5-1.8
     * Standard MOV: 1.8-2.5
     */
    if (v_rated <= 0.0) return 0.0;
    return v_clamp / v_rated;
}

double esd_varistor_energy_capability(double volume, double energy_density) {
    /* E_max = volume * energy_density
     *
     * Typical ZnO energy density: 200-500 J/cm³ for 8/20 μs pulse
     * (standard lightning surge waveform)
     *
     * Energy capability decreases for faster pulses (less time for heat
     * to distribute through the granular structure).
     */
    return volume * energy_density;
}

double esd_varistor_aging(double v_initial, int num_pulses, double aging_rate) {
    /* Varistor aging model:
     *
     * V_1mA(N) = V_1mA(0) * (1 - k * log₁₀(N + 1))
     *
     * where k ≈ 0.02-0.05 for ZnO.
     * N is the number of surge pulses experienced.
     *
     * When V_1mA drops below the operating voltage, the varistor
     * conducts during normal operation → thermal runaway → failure.
     */
    if (num_pulses < 0) num_pulses = 0;
    if (num_pulses > 100000) num_pulses = 100000;

    double log_term = log10((double)(num_pulses + 1));
    double degraded = v_initial * (1.0 - aging_rate * log_term);
    if (degraded < 0.0) degraded = 0.0;
    return degraded;
}

/* =========================================================================
 * L2: Gas Discharge Tube (GDT) Model
 * ========================================================================= */

double esd_gdt_sparkover_voltage(double gap_length, double pressure_pa,
                                  int gas_type) {
    /* GDT DC spark-over voltage determined by Paschen's Law.
     *
     * Gas types:
     *   0 = Argon (lower breakdown)
     *   1 = Neon (higher breakdown)
     *   2 = Ar/Ne mix
     *
     * For GDT: gap ~0.5-2 mm, pressure ~10-100 kPa
     *
     * Using simplified Paschen with gas-dependent A, B coefficients.
     */
    if (gap_length <= 0.0 || pressure_pa <= 0.0) return 0.0;

    double A, B, gamma_se;
    switch (gas_type) {
        case 0: /* Argon */
            A = 12.0; B = 180.0; gamma_se = 0.02;
            break;
        case 1: /* Neon */
            A = 4.0;  B = 100.0; gamma_se = 0.02;
            break;
        case 2: /* Ar/Ne mix (Penning mixture) */
            A = 10.0; B = 160.0; gamma_se = 0.03;
            break;
        default:
            A = 10.0; B = 273.78; gamma_se = 0.01;
            break;
    }

    double pd = pressure_pa * gap_length;
    double ln_term = log(A * pd) - log(log(1.0 + 1.0 / gamma_se));
    if (ln_term <= 0.0) return 0.0;

    return B * pd / ln_term;
}

double esd_gdt_arc_voltage(double current, int gas_type) {
    /* GDT arc voltage: typically 10-30 V once plasma is established.
     *
     * Arc voltage is nearly constant for wide current range (1-1000 A),
     * making GDT excellent for high-energy surge protection.
     *
     * The low arc voltage minimizes power dissipation in the device.
     * P_arc = V_arc * I_surge.
     */
    (void)current; /* Arc voltage is nearly independent of current */

    switch (gas_type) {
        case 0: return 15.0;  /* Argon */
        case 1: return 20.0;  /* Neon */
        case 2: return 12.0;  /* Ar/Ne mix — lowest arc voltage */
        default: return 15.0;
    }
}

double esd_gdt_response_time(double v_applied, double v_dc_sparkover,
                              double gap_length) {
    /* GDT response time:
     *
     * τ ≈ τ0 / (V_applied / V_DC_sparkover - 1)
     *
     * where τ0 depends on gap geometry and gas type.
     *
     * Higher overvoltage → faster response.
     * For ESD (dV/dt > 1 kV/ns), τ can be 50-500 ns.
     *
     * This is the main weakness of GDT: slow turn-on compared to
     * semiconductor devices (< 1 ns for TVS).
     */
    if (v_dc_sparkover <= 0.0) return 1e-3; /* Very slow */

    double overvoltage_ratio = v_applied / v_dc_sparkover;
    if (overvoltage_ratio <= 1.0) return 1e-3; /* No trigger */

    double tau0 = 50e-9 + gap_length * 25e-9; /* Base: ~50 ns + 25 ns/mm */
    return tau0 / (overvoltage_ratio - 1.0);
}

int esd_gdt_extinction_possible(double supply_voltage, double arc_voltage,
                                 double series_r) {
    /* GDT follow-on current problem:
     *
     * If DC supply voltage > GDT arc voltage, the GDT remains conducting
     * after the surge passes. This causes a short circuit.
     *
     * Extinction requires: V_supply < V_arc + I_hold_off * R_series
     * Or equivalently: I_loop = (V_supply - V_arc) / R_series < I_hold_off
     *
     * For AC: natural zero-crossing extinguishes the arc.
     * For DC: must use series impedance to reduce below hold-off current.
     *
     * Typical hold-off current: 100-500 mA for small GDT.
     */
    double i_hold_off_min = 0.05; /* 50 mA — conservative minimum */

    if (series_r <= 0.0) {
        /* No series impedance → extinction only if V_supply < V_arc */
        return (supply_voltage < arc_voltage) ? 1 : 0;
    }

    double i_loop = (supply_voltage - arc_voltage) / series_r;
    return (i_loop < i_hold_off_min) ? 1 : 0;
}

/* =========================================================================
 * L2: Polymer ESD Suppressor Model
 * ========================================================================= */

double esd_polymer_current(double v_applied, double v_trigger,
                            double r_off, double r_on) {
    /* Polymer ESD suppressor:
     *
     * Below V_trigger: behaves as high-impedance insulator (R_off > 10 MΩ)
     * Above V_trigger: conductive polymer chains form → R_on < 1 Ω
     *
     * Transition time: < 1 ns (faster than TVS, comparable to GDT arc)
     *
     * The trigger mechanism is voltage-dependent quantum tunneling
     * through conductive particles in the polymer matrix.
     */
    if (v_applied < v_trigger) {
        if (r_off <= 0.0) return 0.0;
        return v_applied / r_off;
    } else {
        if (r_on <= 0.0) return v_applied / 0.1; /* ~0.1 Ω minimum */
        /* Smooth transition at trigger */
        return v_applied / r_on;
    }
}

/* =========================================================================
 * L3: Device Comparison and Selection
 * ========================================================================= */

double esd_device_figure_of_merit(double capacitance, double v_clamp,
                                   double r_dynamic) {
    /* FOM = C_j * V_clamp * R_dyn  (lower is better)
     *
     * Units: F · V · Ω = (C/V)·(V)·(V/A) = C·V/A = s·V = J/A
     *
     * This is proportional to the RC time constant of the protection,
     * which determines how much ESD charge passes before clamping.
     *
     * Good TVS: FOM ≈ 1e-12 * 5 * 0.3 = 1.5e-12
     * Standard MOV: FOM ≈ 500e-12 * 40 * 2 = 4e-8
     * PESD: FOM ≈ 0.05e-12 * 10 * 0.5 = 2.5e-13 (excellent!)
     */
    if (v_clamp <= 0.0 || r_dynamic <= 0.0) return 0.0;
    return capacitance * v_clamp * r_dynamic;
}

int esd_compare_devices(const esd_device_params_t *dev_a,
                        const esd_device_params_t *dev_b) {
    /* Weighted scoring for device comparison.
     *
     * Weights:
     *   V_clamp: 35% — lower is better (protects sensitive ICs)
     *   C_j:     25% — lower is better (signal integrity)
     *   τ_resp:  20% — lower is better (faster protection)
     *   P_peak:  20% — higher is better (more rugged)
     *
     * Scores normalized: 1.0 = best in category
     */
    if (!dev_a || !dev_b) return 0;

    /* V_clamp score (inverse — lower is better) */
    double vcl_a = (dev_a->v_clamp > 0) ? 1.0 / dev_a->v_clamp : 1e9;
    double vcl_b = (dev_b->v_clamp > 0) ? 1.0 / dev_b->v_clamp : 1e9;
    double vcl_max = (vcl_a > vcl_b) ? vcl_a : vcl_b;
    double s_a_vcl = (vcl_max > 0) ? vcl_a / vcl_max : 0.5;
    double s_b_vcl = (vcl_max > 0) ? vcl_b / vcl_max : 0.5;

    /* Capacitance score (inverse) */
    double cj_a = (dev_a->c_junction > 0) ? 1.0 / dev_a->c_junction : 1e15;
    double cj_b = (dev_b->c_junction > 0) ? 1.0 / dev_b->c_junction : 1e15;
    double cj_max = (cj_a > cj_b) ? cj_a : cj_b;
    double s_a_cj = (cj_max > 0) ? cj_a / cj_max : 0.5;
    double s_b_cj = (cj_max > 0) ? cj_b / cj_max : 0.5;

    /* Response time score (inverse) */
    double tr_a = (dev_a->tau_response > 0) ? 1.0 / dev_a->tau_response : 1e15;
    double tr_b = (dev_b->tau_response > 0) ? 1.0 / dev_b->tau_response : 1e15;
    double tr_max = (tr_a > tr_b) ? tr_a : tr_b;
    double s_a_tr = (tr_max > 0) ? tr_a / tr_max : 0.5;
    double s_b_tr = (tr_max > 0) ? tr_b / tr_max : 0.5;

    /* Power rating score (direct) */
    double pp_max = (dev_a->p_peak > dev_b->p_peak) ? dev_a->p_peak : dev_b->p_peak;
    double s_a_pp = (pp_max > 0) ? dev_a->p_peak / pp_max : 0.5;
    double s_b_pp = (pp_max > 0) ? dev_b->p_peak / pp_max : 0.5;

    /* Weighted total */
    double score_a = 0.35 * s_a_vcl + 0.25 * s_a_cj + 0.20 * s_a_tr + 0.20 * s_a_pp;
    double score_b = 0.35 * s_b_vcl + 0.25 * s_b_cj + 0.20 * s_b_tr + 0.20 * s_b_pp;

    if (score_a > score_b + 0.01) return 1;
    if (score_b > score_a + 0.01) return 2;
    return 0; /* Tie */
}
