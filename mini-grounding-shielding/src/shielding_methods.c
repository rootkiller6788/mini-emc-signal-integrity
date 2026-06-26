/**
 * @file shielding_methods.c
 * @brief Shielding design methods — SE sweep, material optimization, gaskets,
 *        seams, waveguide-below-cutoff, ventilation shields, mesh, transparent,
 *        joints, door panels, connector shields, SE statistics.
 *
 * References: Paul (2006), Ott (2009), MIL-STD-285, IEC 62153-4-3.
 *
 * L5 Algorithms: SE frequency sweep, material selection optimization,
 *                 gasket design, seam leakage, waveguide-below-cutoff,
 *                 ventilation honeycomb, mesh shielding, joint analysis.
 * L6 Canonical Problems: enclosure door design, connector shield, SE stats.
 */

#include "shielding_methods.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define C0  2.99792458e8
#define Z0  376.730313668
#define MU0 1.25663706212e-6

/* ──────────────────────────────────────────────────────────────
 * se_frequency_sweep_init/compute/free — SE vs. Frequency sweep
 *
 * Computes SE at logarithmically-spaced frequencies using Schelkunoff.
 * Each point is independent (embarrassingly parallel, but single-threaded).
 *
 * Complexity: O(N) where N = num_frequencies
 * ────────────────────────────────────────────────────────────── */
void se_frequency_sweep_init(se_frequency_sweep_t *swp, double fmin, double fmax,
                              int n) {
    if (!swp || n <= 0 || fmin <= 0.0 || fmax <= fmin) return;
    memset(swp, 0, sizeof(*swp));
    swp->frequency_min_hz = fmin;
    swp->frequency_max_hz = fmax;
    swp->num_frequencies = n;
    swp->frequencies_hz = malloc(n * sizeof(double));
    swp->se_db = malloc(n * sizeof(double));
    if (!swp->frequencies_hz || !swp->se_db) {
        se_frequency_sweep_free(swp);
        return;
    }
    double log_fmin = log10(fmin);
    double log_fmax = log10(fmax);
    for (int i = 0; i < n; i++) {
        swp->frequencies_hz[i] = pow(10.0, log_fmin
            + (double)i / (n - 1) * (log_fmax - log_fmin));
    }
}

void se_frequency_sweep_compute(se_frequency_sweep_t *swp,
                                 const shield_material_props_t *mat,
                                 double t, double d) {
    if (!swp || !mat) return;
    swp->material = *mat;
    swp->thickness_m = t;
    swp->distance_m = d;

    for (int i = 0; i < swp->num_frequencies; i++) {
        shielding_effectiveness_t cfg, res;
        memset(&cfg, 0, sizeof(cfg));
        cfg.thickness_m = t;
        cfg.frequency_hz = swp->frequencies_hz[i];
        cfg.source_distance_m = d;
        cfg.field_type = FIELD_TYPE_PLANE_WAVE;
        cfg.material = *mat;
        shielding_effectiveness_calculate(&cfg, &res);
        swp->se_db[i] = res.total_se_db;
    }
}

void se_frequency_sweep_free(se_frequency_sweep_t *swp) {
    if (!swp) return;
    free(swp->frequencies_hz);
    free(swp->se_db);
    swp->frequencies_hz = NULL;
    swp->se_db = NULL;
    swp->num_frequencies = 0;
}

/* ──────────────────────────────────────────────────────────────
 * material_optimization_calculate — Select optimal shield material
 *
 * Trade-off: Cost vs. SE vs. Weight vs. Corrosion resistance.
 *
 * For magnetic shielding (< 100 kHz): high mu_r materials (steel, mu-metal)
 * For electric shielding (> 1 MHz): high sigma materials (copper, aluminum)
 * For broadband: copper or aluminum with sufficient thickness
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void material_optimization_calculate(material_optimization_t *opt) {
    if (!opt) return;

    double sigma = opt->material.conductivity_s_per_m;
    double mur   = opt->material.relative_permeability;
    double f = opt->frequency_hz;
    double required = opt->required_se_db;

    if (sigma <= 0.0 || f <= 0.0) return;

    /* Skin depth */
    double delta = sqrt(1.0 / (M_PI * f * MU0 * mur * sigma));
    opt->computed_skin_depth_mm = delta * 1e3;

    /* Required thickness: SE ≈ A (absorption) + R (reflection)
     * A = 8.686 * t / delta → t = (SE - R) * delta / 8.686 */
    double R_est = 168.0 - 10.0 * log10(mur * f / sigma);
    double A_needed = required - R_est;
    if (A_needed < 0.0) A_needed = 0.0;
    opt->computed_thickness_mm = A_needed * delta * 1e3 / 8.686;

    opt->absorption_contribution_db = (opt->computed_thickness_mm > 0.0)
        ? 8.686 * opt->computed_thickness_mm * 1e-3 / delta : 0.0;
    opt->reflection_contribution_db = R_est;
    opt->thickness_feasible = (opt->computed_thickness_mm < 10.0) ? 1 : 0;

    /* Cost: proportional to thickness * material cost * density */
    opt->cost_per_sq_m = opt->computed_thickness_mm * 1e-3
        * opt->material.density_kg_per_m3 * opt->material.cost_per_kg;
}

/* ──────────────────────────────────────────────────────────────
 * gasket_config_init / gasket_se_calculate — EMI gasket design
 *
 * Gasket types:
 *   - Conductive elastomer (silicone + Ag/Cu/Ni particles)
 *   - Spring finger (beryllium copper)
 *   - Conductive fabric over foam
 *   - Wire mesh (Monel, SnCuFe)
 *
 * Transfer impedance: Z_T = R_contact + j*omega*L_gasket [ohm/m]
 * SE_gasket = -20*log10(Z_T * L / Z0)
 *
 * Reference: Ott (2009), Chapter 10; SAE ARP-1481.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void gasket_config_init(gasket_config_t *g, int mat_code, double w_mm,
                         double t_mm, double comp_pct) {
    if (!g) return;
    memset(g, 0, sizeof(*g));
    g->gasket_material_code = mat_code;
    g->gasket_width_mm = w_mm;
    g->gasket_thickness_mm = t_mm;
    g->compression_pct = (comp_pct > 100.0) ? 100.0 :
                          ((comp_pct < 0.0) ? 0.0 : comp_pct);

    /* Contact resistance depends on compression */
    g->contact_resistance_mohm = 10.0 * (1.0 - g->compression_pct / 100.0) + 1.0;
    g->gasket_resistivity_ohm_cm = 0.005;  /* typical Ag-filled elastomer */
}

void gasket_se_calculate(gasket_config_t *g, double freq_hz) {
    if (!g) return;

    /* Transfer impedance */
    double omega = 2.0 * M_PI * freq_hz;
    double R = g->contact_resistance_mohm * 1e-3;
    double L = 1e-9;  /* ~1 nH for compressed gasket */
    g->transfer_impedance_ohm_per_m = sqrt(R * R + omega * omega * L * L);

    /* SE referenced to free-space */
    g->shielding_effectiveness_db = -20.0
        * log10(g->transfer_impedance_ohm_per_m / Z0) + 20.0;
}

/* ──────────────────────────────────────────────────────────────
 * seam_leakage_calculate — Seam gap leakage analysis
 *
 * Seam acts as slot antenna: SE_gap = 20*log10(lambda/(2*gap))
 * Screw spacing: keep < lambda/20 for effective seam closure.
 *
 * For typical 0.1 mm gap at 1 GHz: SE ≈ 20*log10(300/0.2) = 64 dB
 * But with 10 cm screw spacing → additional degradation.
 *
 * Reference: Ott (2009), Section 10.3.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void seam_leakage_calculate(seam_config_t *seam, double freq_hz) {
    if (!seam) return;

    double lambda = (freq_hz > 0.0) ? C0 / freq_hz : 1.0;
    double gap = seam->seam_gap_mm * 1e-3;

    /* Basic gap leakage */
    if (gap > 0.0 && lambda > 2.0 * gap) {
        seam->leakage_attenuation_db = 20.0 * log10(lambda / (2.0 * gap));
    } else {
        seam->leakage_attenuation_db = 0.0;
    }

    /* Screw spacing effect */
    if (seam->screw_spacing_mm > 0.0 && seam->num_screws > 0) {
        double spacing_fraction = seam->screw_spacing_mm * 1e-3 / lambda;
        seam->leakage_attenuation_db += 20.0 * log10(1.0 + spacing_fraction);
    }

    /* Seam impedance */
    seam->seam_impedance_ohm = (seam->num_screws > 0)
        ? seam->contact_resistance_per_point_mohm * 1e-3 / seam->num_screws
        : seam->contact_resistance_per_point_mohm * 1e-3;

    /* Slot antenna gain */
    seam->slot_antenna_gain_dbi = (gap > 0.0)
        ? 10.0 * log10(seam->seam_length_m / gap) : 0.0;
}

/* ──────────────────────────────────────────────────────────────
 * waveguide_below_cutoff_design — Attenuation below cutoff
 *
 * Circular waveguide TE11 cutoff: f_c = 1.841 * c0 / (2*pi*a)
 * Rectangular waveguide TE10 cutoff: f_c = c0 / (2*a)
 *
 * Attenuation below cutoff:
 *   alpha_circular = 32 / a * sqrt(1 - (f/f_c)^2) [dB/m]
 *   alpha_rect = 27.3 / a * sqrt(1 - (f/f_c)^2) [dB/m]
 *
 * Used for ventilation panels that provide both airflow and shielding.
 *
 * Reference: Marcuvitz, "Waveguide Handbook", 1951.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void waveguide_below_cutoff_design(waveguide_below_cutoff_t *wg, double freq_hz,
                                    double target_db) {
    if (!wg) return;
    wg->operating_frequency_hz = freq_hz;

    if (wg->is_circular) {
        /* TE11 mode cutoff for circular waveguide */
        wg->cutoff_frequency_hz = 1.841 * C0 / (2.0 * M_PI * wg->waveguide_radius_m);

        if (freq_hz < wg->cutoff_frequency_hz) {
            double ratio = freq_hz / wg->cutoff_frequency_hz;
            double alpha_per_m = 32.0 / wg->waveguide_radius_m * sqrt(1.0 - ratio * ratio);
            wg->attenuation_db = alpha_per_m * wg->waveguide_length_m;
        } else {
            wg->attenuation_db = 0.0;  /* Above cutoff — no attenuation */
        }
    } else if (wg->is_rectangular) {
        /* TE10 mode cutoff: fc = c0/(2*a) */
        wg->cutoff_frequency_hz = C0 / (2.0 * wg->rectangular_width_m);

        if (freq_hz < wg->cutoff_frequency_hz) {
            double ratio = freq_hz / wg->cutoff_frequency_hz;
            double alpha_per_m = 27.3 / wg->rectangular_width_m * sqrt(1.0 - ratio * ratio);
            wg->attenuation_db = alpha_per_m * wg->waveguide_length_m;
        } else {
            wg->attenuation_db = 0.0;
        }
    }
    (void)target_db;  /* Reserved for length optimization */
}

/* ──────────────────────────────────────────────────────────────
 * ventilation_shield_design — Honeycomb/perforated vent shielding
 *
 * Honeycomb waveguide: each cell acts as waveguide-below-cutoff.
 * SE_honeycomb ≈ 27.3 * t / d * sqrt(1 - (f/f_c)^2) [dB]
 *   where t = panel thickness, d = cell diameter
 *
 * Perforated panel: SE ≈ 20*log10(lambda/(2*d)) - 10*log10(N)
 *
 * Trade-off: smaller holes → better SE but less airflow.
 *
 * Reference: Ott (2009), Chapter 10; MIL-STD-285.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ventilation_shield_design(ventilation_shield_t *vent, double freq_hz,
                                double airflow_pct, vent_type_t type) {
    if (!vent) return;
    vent->frequency_hz = freq_hz;
    vent->type = type;
    vent->airflow_pct = airflow_pct;

    double lambda = (freq_hz > 0.0) ? C0 / freq_hz : 1.0;
    double d = vent->hole_diameter_m;

    if (d <= 0.0) d = 0.003;  /* Default 3 mm holes */

    vent->cutoff_frequency_hz = C0 / (1.7 * d);

    if (freq_hz < vent->cutoff_frequency_hz) {
        double ratio = freq_hz / vent->cutoff_frequency_hz;
        if (type == VENT_TYPE_HONEYCOMB) {
            /* Honeycomb: waveguide-below-cutoff per cell */
            vent->shield_effectiveness_db = 27.3 * vent->panel_thickness_m
                / d * sqrt(1.0 - ratio * ratio);
        } else if (type == VENT_TYPE_PERFORATED) {
            /* Single perforated sheet */
            vent->shield_effectiveness_db = 20.0 * log10(lambda / (2.0 * d));
        } else if (type == VENT_TYPE_MESH) {
            /* Wire mesh */
            vent->shield_effectiveness_db = 40.0
                - 20.0 * log10(freq_hz / 1e6);
        } else {
            /* Louvered — limited SE */
            vent->shield_effectiveness_db = 20.0;
        }
    } else {
        vent->shield_effectiveness_db = 0.0;
    }
}

/* ──────────────────────────────────────────────────────────────
 * mesh_shield_calculate — Wire mesh shielding effectiveness
 *
 * SE_mesh ≈ 20*log10(lambda/(2*a)) + 20*log10(a/d_wire) [dB]
 * where a = opening size, d_wire = wire diameter
 *
 * Typical 100-mesh copper screen: ~50 dB at 100 MHz
 * Degrades at high frequency as openings approach wavelength.
 *
 * Reference: IEEE Std 299, "Shielding Effectiveness Measurement".
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void mesh_shield_calculate(mesh_shield_t *mesh, double freq_hz) {
    if (!mesh) return;
    mesh->frequency_hz = freq_hz;

    if (mesh->mesh_opening_size_m <= 0.0 || mesh->mesh_wire_diameter_m <= 0.0) return;

    double a = mesh->mesh_opening_size_m;
    double d_wire = mesh->mesh_wire_diameter_m;
    double lambda = (freq_hz > 0.0) ? C0 / freq_hz : 1.0;

    /* Opening contribution */
    double SE_opening = (lambda > 2.0 * a) ? 20.0 * log10(lambda / (2.0 * a)) : 0.0;

    /* Wire size contribution */
    double SE_wire = 20.0 * log10(a / d_wire);

    mesh->shielding_effectiveness_db = SE_opening + SE_wire;

    /* Optical coverage */
    mesh->open_area_pct = (1.0 - mesh->mesh_count_per_cm * d_wire * 100.0) * 100.0;
    if (mesh->open_area_pct < 0.0) mesh->open_area_pct = 0.0;
    mesh->optical_coverage_pct = 100.0 - mesh->open_area_pct;
}

/* ──────────────────────────────────────────────────────────────
 * transparent_shield_evaluate — Transparent conductive coating SE
 *
 * ITO (Indium Tin Oxide) on glass for display windows:
 *   SE ≈ 20*log10(1 + Z0/(2*R_sq)) [dB]  for thin film
 *   R_sq = 1/(sigma * t) [ohm/sq]
 *
 * Typical ITO: R_sq = 10-100 ohm/sq, transparency 85-95%
 * SE at 1 GHz: 20*log10(1+377/20) ≈ 26 dB for 10 ohm/sq
 *
 * Trade-off: conductivity vs. transparency.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void transparent_shield_evaluate(transparent_shield_t *ts, double freq_hz) {
    if (!ts) return;
    ts->frequency_hz = freq_hz;

    double sigma = ts->coating_conductivity_s_per_m;
    double t = ts->coating_thickness_m;

    if (sigma <= 0.0 || t <= 0.0) return;

    double R_sq = 1.0 / (sigma * t);
    ts->shielding_effectiveness_db = 20.0 * log10(1.0 + Z0 / (2.0 * R_sq));

    /* Transparency degrades with thicker coating */
    ts->transparency_pct = 100.0 * exp(-t / 1e-6);
}

/* ──────────────────────────────────────────────────────────────
 * joint_leakage_analyze — Multi-joint leakage analysis
 *
 * Finds worst-case joint leakage, recommends screw spacing.
 * Joints are the weak link in enclosure shielding.
 * Good design: conductive gasket + < lambda/20 fastener spacing.
 *
 * Complexity: O(num_joints)
 * ────────────────────────────────────────────────────────────── */
void joint_leakage_analyze(joint_leakage_analysis_t *jla, double freq_hz) {
    if (!jla) return;
    jla->frequency_hz = freq_hz;

    double lambda = (freq_hz > 0.0) ? C0 / freq_hz : 1.0;
    double total_leak = 0.0;
    jla->worst_joint_leakage_db = -200.0;
    jla->critical_joint_index = -1;

    for (int i = 0; i < jla->num_joints && i < 32; i++) {
        double gap = jla->joint_gaps_mm[i] * 1e-3;
        double leak_db = 0.0;
        if (gap > 0.0 && lambda > 2.0 * gap) {
            leak_db = 20.0 * log10(lambda / (2.0 * gap));
        }
        total_leak += pow(10.0, -leak_db / 20.0);

        if (leak_db > jla->worst_joint_leakage_db) {
            jla->worst_joint_leakage_db = leak_db;
            jla->critical_joint_index = i;
        }
    }

    if (total_leak > 0.0) {
        jla->total_se_db = -20.0 * log10(total_leak);
    }

    /* Recommended screw spacing: lambda/20 */
    jla->recommended_screw_spacing_mm = lambda / 20.0 * 1e3;
}

/* ──────────────────────────────────────────────────────────────
 * door_panel_se_calculate — Access panel / door SE
 *
 * Door is often the weakest point in shielded enclosure.
 * SE_door = SE_panel + SE_gasket + SE_contact
 *
 * Manufacturing tolerance: gap variation from warping/alignment.
 * Margin = actual_SE - required_SE
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void door_panel_se_calculate(door_panel_se_t *dp, double freq_hz) {
    if (!dp) return;
    dp->frequency_hz = freq_hz;

    /* Panel SE: use Schelkunoff */
    shield_material_props_t mat;
    shield_material_init(&mat, (int)dp->panel_material_code);
    shielding_effectiveness_t cfg, res;
    memset(&cfg, 0, sizeof(cfg));
    cfg.thickness_m = 0.001;  /* 1 mm panel */
    cfg.frequency_hz = freq_hz;
    cfg.source_distance_m = 1.0;
    cfg.field_type = FIELD_TYPE_PLANE_WAVE;
    cfg.material = mat;
    shielding_effectiveness_calculate(&cfg, &res);
    dp->actual_se_db = res.total_se_db;

    /* Gasket contribution */
    gasket_config_t gasket;
    gasket_config_init(&gasket, (int)dp->gasket_material_code, 10.0, 3.0, 30.0);
    gasket_se_calculate(&gasket, freq_hz);
    dp->actual_se_db = -20.0 * log10(pow(10.0, -dp->actual_se_db / 20.0)
        + pow(10.0, -gasket.shielding_effectiveness_db / 20.0));

    /* Manufacturing tolerance: 3 dB typical */
    dp->manufacturing_tolerance_db = 3.0;
    dp->worst_case_se_db = dp->actual_se_db - dp->manufacturing_tolerance_db;
    dp->passes_requirement = (dp->worst_case_se_db >= dp->required_se_db) ? 1 : 0;
    dp->margin_db = dp->worst_case_se_db - dp->required_se_db;
}

/* ──────────────────────────────────────────────────────────────
 * connector_shield_analyze — Connector / backshell shielding
 *
 * 360-degree termination: ideal, Z_T minimized.
 * Pigtail: severe degradation at RF — NEVER use for > 10 MHz.
 *
 * Connector Z_T: 0.1-10 mohm for good connectors at 1 GHz.
 * Ferrite bead on cable: adds common-mode impedance.
 *
 * Reference: IEC 62153-4-3; MIL-DTL-38999.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void connector_shield_analyze(connector_shield_t *cs, double freq_hz) {
    if (!cs) return;
    cs->frequency_hz = freq_hz;

    /* 360-degree termination: low Z_T */
    if (cs->is_360_degree_terminated) {
        cs->connector_transfer_impedance_ohm = 0.005;  /* 5 mohm typical */
    } else {
        /* Pigtail: L_pig dominates */
        cs->pigtail_equivalent_inductance_nh = 20.0;
        double omega = 2.0 * M_PI * freq_hz;
        cs->connector_transfer_impedance_ohm = omega
            * cs->pigtail_equivalent_inductance_nh * 1e-9;
    }

    cs->connector_se_db = (cs->connector_transfer_impedance_ohm > 0.0)
        ? -20.0 * log10(cs->connector_transfer_impedance_ohm / Z0) : 120.0;

    /* EMC backshell enhances SE by ~20 dB */
    if (cs->has_emc_backshell) cs->connector_se_db += 20.0;
}

/* ──────────────────────────────────────────────────────────────
 * se_statistics_analyze — Statistical analysis of SE data
 *
 * Computes max/min/mean SE, 3-dB bandwidth, compliance margin.
 *
 * Complexity: O(N)
 * ────────────────────────────────────────────────────────────── */
void se_statistics_analyze(se_statistics_t *stats) {
    if (!stats || stats->num_points <= 0) return;

    stats->max_se_db = stats->se_db[0];
    stats->min_se_db = stats->se_db[0];
    double sum = 0.0;

    for (int i = 0; i < stats->num_points; i++) {
        if (stats->se_db[i] > stats->max_se_db) stats->max_se_db = stats->se_db[i];
        if (stats->se_db[i] < stats->min_se_db) stats->min_se_db = stats->se_db[i];
        sum += stats->se_db[i];
    }

    stats->average_se_db = sum / stats->num_points;

    /* 3-dB bandwidth */
    double threshold = stats->max_se_db - 3.0;
    double f_low = 0.0, f_high = 0.0;
    for (int i = 0; i < stats->num_points; i++) {
        if (stats->se_db[i] >= threshold) {
            if (f_low <= 0.0) f_low = stats->frequencies_hz[i];
            f_high = stats->frequencies_hz[i];
        }
    }
    stats->bandwidth_3dB_hz = (f_high > f_low) ? f_high - f_low : 0.0;

    stats->compliance_margin_db = stats->min_se_db - 20.0;
}
