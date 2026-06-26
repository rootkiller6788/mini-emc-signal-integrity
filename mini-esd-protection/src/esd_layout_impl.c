/* =========================================================================
 * esd_layout_impl.c — PCB Layout Implementation for ESD Immunity
 *
 * Trace impedance, capacitance, inductance calculations,
 * via design, spark gap breakdown, ground plane impedance,
 * connector grounding, and complete stackup evaluation.
 * ========================================================================= */

#include "esd_layout.h"

/* =========================================================================
 * L2: Trace Parameters
 * ========================================================================= */

double esd_trace_capacitance_per_meter(double w, double h, double epsilon_r) {
    /* C' ≈ (ε₀ * ε_eff * w) / h  for w/h > 0.5 (microstrip)
     *
     * More accurate wide-microstrip formula:
     * C' ≈ ε₀ * ε_r * [w/h + 1.393 + 0.667 * ln(w/h + 1.444)]
     * for w/h ≥ 1
     *
     * Reference: Bahl & Trivedi (1977), Hammerstad (1975)
     */
    if (w <= 0.0 || h <= 0.0) return 0.0;

    const double eps0 = 8.8541878128e-12;
    double wh = w / h;

    if (wh < 1.0) {
        /* Narrow microstrip */
        double eps_eff = esd_effective_epsilon(epsilon_r, w, h);
        return eps0 * eps_eff * wh;
    } else {
        /* Wide microstrip */
        double term = wh + 1.393 + 0.667 * log(wh + 1.444);
        return eps0 * epsilon_r * term;
    }
}

double esd_trace_inductance_per_meter(double z0, double epsilon_eff) {
    /* L' = Z₀ * √ε_eff / c₀
     *
     * where c₀ = 2.99792458 × 10⁸ m/s (speed of light in vacuum)
     *
     * For Z₀ = 50 Ω, ε_eff = 3.5:
     *   L' = 50 * √3.5 / 3e8 ≈ 312 nH/m
     */
    if (epsilon_eff < 1.0) epsilon_eff = 1.0;

    const double c0 = 2.99792458e8;
    return z0 * sqrt(epsilon_eff) / c0;
}

double esd_effective_epsilon(double epsilon_r, double w, double h) {
    /* Microstrip effective dielectric constant:
     *
     * ε_eff = (ε_r + 1)/2 + (ε_r - 1)/2 * 1/√(1 + 12·h/w)
     *
     * This accounts for the fact that some field lines are in
     * the substrate and some in air above the trace.
     */
    if (w <= 0.0 || h <= 0.0) return epsilon_r;
    if (epsilon_r < 1.0) epsilon_r = 1.0;

    double term = 1.0 / sqrt(1.0 + 12.0 * h / w);
    return (epsilon_r + 1.0) / 2.0 + (epsilon_r - 1.0) / 2.0 * term;
}

/* =========================================================================
 * L3: Spark Gap Design
 * ========================================================================= */

double esd_spark_gap_breakdown(double gap_distance, double pressure_pa) {
    /* PCB spark gap breakdown voltage.
     *
     * For air at STP, d > 10 μm:
     *   V_bd ≈ 3.0 × 10⁶ * d  (d in meters)
     *
     * More accurate: Paschen's curve, but linear approximation
     * holds well for PCB-typical gaps (0.1-1.0 mm).
     *
     * Practical spark gaps:
     *   0.1 mm → ~300 V (useful for low-level protection)
     *   0.25 mm → ~750 V
     *   0.5 mm → ~1500 V
     *   1.0 mm → ~3000 V
     *
     * Note: Breakdown voltage decreases with humidity, contamination,
     * and altitude (pressure). Degrades with repeated discharges due
     * to electrode erosion.
     */
    if (gap_distance <= 0.0) return 0.0;
    if (pressure_pa <= 0.0) pressure_pa = 101325.0; /* STP */

    /* Calculate using Paschen's Law for accuracy */
    double A = 10.95;
    double B = 273.78;
    double gamma_se = 0.01;

    double pd = pressure_pa * gap_distance;
    double ln_term = log(A * pd) - log(log(1.0 + 1.0 / gamma_se));

    if (ln_term <= 0.0) {
        /* For very small gaps, use linear approximation */
        return 3.0e6 * gap_distance;
    }

    return B * pd / ln_term;
}

double esd_spark_gap_energy(double v_arc, double i_peak, double t_duration) {
    /* E = V_arc * I_peak * t_duration
     *
     * Arc voltage in air: ~20-50 V depending on electrode material
     * and gap distance. Copper electrodes: ~30 V.
     *
     * Energy is low because arc voltage is low, but gap provides
     * a first line of defense that can trigger a GDT or MOV.
     */
    return v_arc * i_peak * t_duration;
}

/* =========================================================================
 * L3: Via Design
 * ========================================================================= */

double esd_via_inductance(double height, double diameter) {
    /* Via inductance:
     *
     * L_via ≈ (h / 5) * [1 + ln(4h / d)]  nH, with h, d in mm
     *
     * Converted to SI:
     * L_via(H) ≈ 2e-10 * h_mm * [1 + ln(4 * h_mm / d_mm)]
     *
     * For a 1.6 mm board with 0.3 mm via:
     *   L_via ≈ (1.6/5) * [1 + ln(4*1.6/0.3)] ≈ 0.32 * [1 + ln(21.3)]
     *   ≈ 0.32 * [1 + 3.06] ≈ 1.30 nH
     *
     * Reference: Goldfarb & Pucel, IEEE MTT, 1989.
     */
    if (height <= 0.0 || diameter <= 0.0) return 0.0;

    double h_mm = height * 1000.0;
    double d_mm = diameter * 1000.0;

    double ratio = 4.0 * h_mm / d_mm;
    if (ratio < 1.0) ratio = 1.0;

    double l_nH = (h_mm / 5.0) * (1.0 + log(ratio));
    return l_nH * 1e-9; /* Convert nH to H */
}

double esd_via_coupling_capacitance(double spacing, double diameter,
                                     double height, double epsilon_r) {
    /* Via-via coupling capacitance:
     *
     * C ≈ (π * ε₀ * ε_r * h) / cosh⁻¹(s / d)
     *
     * where cosh⁻¹(x) = ln(x + √(x² - 1)) for x ≥ 1
     *
     * This is the capacitance between two parallel cylinders
     * representing two vias in the PCB.
     */
    if (spacing <= diameter || height <= 0.0 || diameter <= 0.0) return 0.0;

    const double eps0 = 8.8541878128e-12;
    double x = spacing / diameter;
    if (x < 1.0) x = 1.0;

    double acosh_x = log(x + sqrt(x * x - 1.0));
    if (acosh_x <= 0.0) return 0.0;

    return M_PI * eps0 * epsilon_r * height / acosh_x;
}

int esd_stitching_via_count(double l_per_via, double l_target) {
    /* N = ceil(L_via / L_target)
     *
     * Vias in parallel reduce total inductance.
     * L_total = L_via / N (for identical, uncoupled vias).
     *
     * Realistically, coupling between nearby vias reduces the
     * effectiveness. Rule of thumb: space vias > 2× diameter apart.
     */
    if (l_per_via <= 0.0 || l_target <= 0.0) return 1;

    double n = l_per_via / l_target;
    return (int)ceil(n);
}

/* =========================================================================
 * L4: Ground Plane Design
 * ========================================================================= */

double esd_ground_plane_impedance(double frequency, double width,
                                   double thickness, double length,
                                   double resistivity) {
    /* Ground plane impedance at frequency f:
     *
     * DC resistance: R_dc = ρ * l / (w * t)
     * AC resistance (skin effect): R_ac = ρ * l / (w * δ)
     *   where δ = √(ρ / (π * f * μ₀)) is skin depth
     *
     * Inductive reactance: X_L = 2π * f * L_plane
     *   L_plane ≈ μ₀ * l / (2π) * ln(2l/w) for l >> w
     *
     * Total: |Z| = √(R² + X_L²)
     */
    if (width <= 0.0 || thickness <= 0.0 || length <= 0.0) return 0.0;

    /* DC resistance */
    double r_dc = resistivity * length / (width * thickness);

    /* Skin depth at frequency */
    const double mu0 = 4.0 * M_PI * 1e-7;
    double skin_depth;
    if (frequency > 0.0) {
        skin_depth = sqrt(resistivity / (M_PI * frequency * mu0));
        if (skin_depth > thickness) skin_depth = thickness;
    } else {
        skin_depth = thickness;
    }

    double r_ac = resistivity * length / (width * skin_depth);

    /* Inductance (approximate for plane) */
    double l_plane = mu0 * length / (2.0 * M_PI) * log(2.0 * length / width);
    if (l_plane < 0.0) l_plane = 0.0;

    double x_l = 2.0 * M_PI * frequency * l_plane;

    /* Use AC resistance for high frequencies */
    double r_eff = (frequency > 1e6) ? r_ac : r_dc;

    return sqrt(r_eff * r_eff + x_l * x_l);
}

double esd_ground_bounce(double l_ground, double r_ground,
                          double i_peak, double t_rise) {
    /* Ground bounce during ESD:
     *
     * V_bounce = L_gnd * dI/dt + R_gnd * I
     *
     * The inductive term dominates for fast ESD:
     *   V_bounce_L = L_gnd * I_peak / t_rise
     *
     * For I_peak = 30 A, t_rise = 1 ns, L_gnd = 2 nH:
     *   V_bounce ≈ 2e-9 * 30 / 1e-9 = 60 V !!!
     *
     * This is why ESD current must have a dedicated low-inductance
     * path to chassis ground — not through the signal ground.
     */
    if (t_rise <= 0.0) return 0.0;

    double v_inductive = l_ground * i_peak / t_rise;
    double v_resistive = r_ground * i_peak;

    return v_inductive + v_resistive;
}

double esd_ground_ring_width(esd_sensitivity_class_t esd_class) {
    /* Ground ring width recommendation:
     *
     * Class 0-1: 1.5 mm
     * Class 2:   2.5 mm
     * Class 3A:  4.0 mm
     * Class 3B:  5.0 mm
     *
     * Wider ring → lower inductance → better ESD current handling.
     */
    switch (esd_class) {
        case ESD_CLASS_0:  return 1.5e-3;
        case ESD_CLASS_1A: return 1.5e-3;
        case ESD_CLASS_1B: return 2.0e-3;
        case ESD_CLASS_1C: return 2.0e-3;
        case ESD_CLASS_2:  return 2.5e-3;
        case ESD_CLASS_3A: return 4.0e-3;
        case ESD_CLASS_3B: return 5.0e-3;
        default:           return 2.5e-3;
    }
}

/* =========================================================================
 * L5: Guard Trace & Isolation
 * ========================================================================= */

double esd_flashover_distance(double v_esd, int contamination,
                               double humidity_pct) {
    /* PCB surface flashover prevention distance.
     *
     * Clean, dry FR4: E_breakdown ≈ 15-25 kV/cm
     * Contaminated, humid: E_breakdown ≈ 3-8 kV/cm
     *
     * d_min = V_esd / E_breakdown
     *
     * Reference: IEC 60664-1 insulation coordination
     */
    double e_breakdown; /* V/m */

    if (contamination) {
        /* Contaminated surface */
        if (humidity_pct > 80.0) {
            e_breakdown = 300e3; /* 3 kV/cm — worst case */
        } else if (humidity_pct > 60.0) {
            e_breakdown = 500e3; /* 5 kV/cm */
        } else {
            e_breakdown = 800e3; /* 8 kV/cm */
        }
    } else {
        /* Clean surface */
        if (humidity_pct > 80.0) {
            e_breakdown = 1.5e6; /* 15 kV/cm */
        } else {
            e_breakdown = 2.5e6; /* 25 kV/cm */
        }
    }

    if (e_breakdown <= 0.0) return 1e-3; /* 1 mm minimum */

    double d = v_esd / e_breakdown;
    if (d < 0.2e-3) d = 0.2e-3; /* 0.2 mm minimum for any PCB */

    return d;
}

double esd_guard_ring_impedance(double width, double thickness,
                                 double length, double frequency) {
    /* Guard ring impedance:
     *
     * |Z| = √(R_dc² + (ωL)²)
     *
     * R_dc = ρ_Cu * l / (w * t)
     * L ≈ 2e-7 * l * [ln(2l/(w+t)) + 0.5]
     *
     * At ESD frequencies (100 MHz-1 GHz), inductive reactance dominates.
     */
    if (width <= 0.0 || thickness <= 0.0 || length <= 0.0) return 0.0;

    const double rho_cu = 1.68e-8; /* Ohm·m */

    double r_dc = rho_cu * length / (width * thickness);

    /* Inductance: Grover formula */
    double effective_w = width + thickness;
    double ratio = 2.0 * length / effective_w;
    double l_trace;
    if (ratio > 1.0) {
        l_trace = 2.0e-7 * length * (log(ratio) + 0.5);
    } else {
        l_trace = 2.0e-7 * length * 0.5;
    }

    double omega = 2.0 * M_PI * frequency;
    double x_l = omega * l_trace;

    return sqrt(r_dc * r_dc + x_l * x_l);
}

/* =========================================================================
 * L5: Connector ESD Layout
 * ========================================================================= */

double esd_placement_overshoot(double distance, double trace_width,
                                double i_peak, double t_rise) {
    /* Additional voltage overshoot from ESD device placement distance.
     *
     * The trace between connector (ESD entry point) and protection device
     * adds inductance L_trace. This inductance develops voltage:
     *   V_over = L_trace * dI/dt
     *
     * For 10 mm of 0.5 mm trace: L ≈ 8 nH
     * With IEC 4 kV: dI/dt ≈ 15 A/ns → V_over ≈ 120 V
     *
     * This additional overshoot appears at the IC pin BEFORE the TVS
     * can respond, potentially causing damage.
     *
     * Rule: Place TVS < 2 mm from connector for best protection.
     */
    if (t_rise <= 0.0) return 0.0;

    /* Estimate trace inductance */
    double l_trace = esd_trace_inductance(distance, trace_width,
                                           35e-6, 0.2e-3);
    return l_trace * i_peak / t_rise;
}

double esd_connector_ground_inductance(double l_single, int n_contacts) {
    /* Multiple ground contacts reduce total inductance.
     *
     * L_effective = L_single / √N  (with mutual coupling)
     * L_effective = L_single / N    (ideal, no coupling)
     *
     * Realistically, use √N relationship to account for partial coupling
     * between adjacent contacts.
     *
     * Reference: Holloway & Kuester, IEEE TEMC, 1995.
     */
    if (n_contacts <= 0) return l_single;
    if (n_contacts == 1) return l_single;

    /* Geometric mean between parallel and coupled cases */
    double l_parallel = l_single / (double)n_contacts;
    double l_coupled = l_single / sqrt((double)n_contacts);

    return (l_parallel + l_coupled) * 0.5;
}

void esd_connector_current_split(double i_total,
                                  const double *pin_impedance, int n_pins,
                                  double *pin_currents) {
    /* Current division: I_k = I_total * (Y_k / Σ Y_i)
     * where Y_k = 1 / Z_k (admittance)
     *
     * Current splits among parallel paths in proportion to admittance.
     */
    if (!pin_impedance || !pin_currents || n_pins <= 0) return;

    double total_admittance = 0.0;
    for (int i = 0; i < n_pins; i++) {
        if (pin_impedance[i] > 0.0) {
            total_admittance += 1.0 / pin_impedance[i];
        }
    }

    if (total_admittance <= 0.0) {
        /* Equal split as fallback */
        for (int i = 0; i < n_pins; i++) {
            pin_currents[i] = i_total / n_pins;
        }
        return;
    }

    for (int i = 0; i < n_pins; i++) {
        if (pin_impedance[i] > 0.0) {
            double y_i = 1.0 / pin_impedance[i];
            pin_currents[i] = i_total * y_i / total_admittance;
        } else {
            pin_currents[i] = 0.0;
        }
    }
}

/* =========================================================================
 * L6: Complete Stackup Evaluation
 * ========================================================================= */

double esd_stackup_evaluate(const esd_layout_params_t *layout) {
    /* ESD immunity Figure of Merit for PCB stackup.
     *
     * FOM = Σ(w_i * metric_i)
     *
     * Weighted combination of:
     *   1. Ground plane quality (width, thickness → low Z)
     *   2. Via quality (count, diameter → low L)
     *   3. Isolation distance (creepage → high V withstand)
     *   4. Dielectric quality (higher ε_r → slower edge, less radiation)
     *
     * Higher FOM = better ESD immunity.
     */
    if (!layout) return 0.0;

    double score = 0.0;

    /* 1. Ground plane: wider copper → lower impedance (30%) */
    double gnd_score = layout->trace_width / 1e-3; /* Normalize to 1 mm */
    if (gnd_score > 1.0) gnd_score = 1.0;
    score += 0.30 * gnd_score;

    /* 2. Via count: more vias → lower inductance (25%) */
    double via_score = (double)layout->num_ground_vias / 10.0;
    if (via_score > 1.0) via_score = 1.0;
    score += 0.25 * via_score;

    /* 3. Guard ring width: wider is better (15%) */
    double guard_score = layout->guard_ring_width / 5e-3;
    if (guard_score > 1.0) guard_score = 1.0;
    score += 0.15 * guard_score;

    /* 4. Creepage distance: larger is better (15%) */
    double creepage_score = layout->creepage_distance / 8e-3;
    if (creepage_score > 1.0) creepage_score = 1.0;
    score += 0.15 * creepage_score;

    /* 5. Dielectric thickness: thicker → lower capacitance (10%) */
    double diel_score = layout->dielectric_thickness / 1.6e-3;
    if (diel_score > 1.0) diel_score = 1.0;
    score += 0.10 * diel_score;

    /* 6. Poly pour: reduces impedance (5%) */
    score += 0.05 * (double)layout->polygon_pour;

    return score;
}

double esd_current_path_inductance(const esd_layout_params_t *layout,
                                    double trace_length) {
    /* Total ESD current path inductance:
     * L_total = L_connector + L_trace + L_via + L_plane
     *
     * Each element adds inductance that degrades ESD performance.
     */
    if (!layout) return 0.0;

    double l_total = 0.0;

    /* 1. Trace inductance */
    l_total += esd_trace_inductance(trace_length, layout->trace_width,
                                     35e-6 * layout->copper_weight,
                                     layout->plane_spacing);

    /* 2. Via inductance */
    double l_via = esd_via_inductance(layout->dielectric_thickness,
                                       layout->via_diameter);
    l_total += l_via * layout->num_ground_vias; /* Series vias don't help...
                                                    but if parallel: */
    if (layout->num_ground_vias > 0) {
        l_total += l_via / layout->num_ground_vias;
    }

    /* 3. Plane inductance (approximate) */
    double l_plane = esd_trace_inductance(0.1, 0.1, 35e-6, 0.2e-3);
    l_total += l_plane;

    return l_total;
}

double esd_path_resonant_frequency(double l_path, double c_protection) {
    /* f_res = 1 / (2π * √(L_path * C_protection))
     *
     * If ESD energy contains frequency components near f_res,
     * the protection network can ring, causing voltage overshoot
     * above the clamp voltage.
     *
     * Mitigation: add series resistance to damp the resonance.
     * R_damping > 2 * √(L_path / C_protection) for critical damping.
     */
    if (l_path <= 0.0 || c_protection <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * sqrt(l_path * c_protection));
}
