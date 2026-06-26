/**
 * @file shielding_core.c
 * @brief Shielding effectiveness, wave impedance, aperture/enclosure/cable shielding.
 *
 * References:
 *   [1] Paul, C.R., "Introduction to Electromagnetic Compatibility", 2nd ed., Wiley, 2006.
 *   [2] Ott, H.W., "Electromagnetic Compatibility Engineering", Wiley, 2009.
 *   [3] Schelkunoff, S.A., "Electromagnetic Waves", Van Nostrand, 1943.
 *
 * Schelkunoff's Shielding Theory: SE_total = R + A + B [dB]
 *   R = reflection loss (impedance mismatch at interfaces)
 *   A = absorption loss (exponential decay within material)
 *   B = multiple-reflection correction (thin shields)
 *
 * Knowledge Coverage:
 *   L1: shield_material_props_t, shielding_effectiveness_t, aperture_params_t
 *   L2: Electric/magnetic/plane wave shielding, Schelkunoff decomposition
 *   L3: Wave impedance, intrinsic impedance, skin depth formula
 *   L4: Schelkunoff theory verification (C implementation)
 *   L5: SE computation, aperture analysis, enclosure SE, cable Z_T
 */

#include "shielding_core.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ──────── Physical Constants ──────── */
#define MU0 1.25663706212e-6   /* Vacuum permeability [H/m] */
#define EPS0 8.8541878128e-12  /* Vacuum permittivity [F/m] */
#define C0  2.99792458e8       /* Speed of light [m/s] */
#define Z0  376.730313668      /* Free space impedance [ohm] */

/* ──────── Material Database ──────── */
/* Index: 0=Cu, 1=Al, 2=Steel, 3=MuMetal, 4=TinPlated, 5=Ni,
 *        6=AgEpoxy, 7=CondFabric, 8=Stainless, 9=Ag, 10=Brass, 11=Au */
static const double g_sigma[] = {
    5.80e7,  /* 0: Copper */
    3.50e7,  /* 1: Aluminum */
    1.00e7,  /* 2: Steel (carbon) */
    0.10e7,  /* 3: Mu-Metal (80Ni-15Fe) */
    0.02e7,  /* 4: Tin-Plated steel */
    8.50e6,  /* 5: Nickel */
    2.50e7,  /* 6: Silver-Epoxy */
    1.00e5,  /* 7: Conductive Fabric */
    1.40e6,  /* 8: Stainless Steel 304 */
    6.20e7,  /* 9: Silver */
    9.30e6,  /* 10: Brass */
    0.61e7   /* 11: Gold */
};

static const double g_mur[] = {
    1.0, 1.0, 2000.0, 100000.0, 1.0, 600.0,
    1.0, 1.0, 1.008, 1.0, 1.0, 1.0
};

static const char *g_names[] = {
    "Copper", "Aluminum", "Steel", "Mu-Metal",
    "Tin-Plated", "Nickel", "Silver-Epoxy", "Cond-Fabric",
    "Stainless", "Silver", "Brass", "Gold"
};

/* ──────────────────────────────────────────────────────────────
 * shield_material_init — Initialize material properties
 *
 * sigma_Cu = 5.8e7 S/m, mu_r_Cu = 1 (non-magnetic)
 * sigma_Steel = 1.0e7, mu_r_Steel = 2000 (ferromagnetic)
 * mu_r_MuMetal = 100000 (high-permeability alloy)
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void shield_material_init(shield_material_props_t *m, int mc) {
    if (!m) return;
    memset(m, 0, sizeof(*m));
    if (mc < 0 || mc > 11) mc = 0;
    m->material_code = mc;
    m->conductivity_s_per_m = g_sigma[mc];
    m->relative_permeability = g_mur[mc];
    m->relative_permittivity = 1.0;
    m->density_kg_per_m3 = 8900.0;
    m->cost_per_kg = (g_sigma[mc] > 1e7) ? 5.0 : 15.0;
    strncpy(m->name, g_names[mc], 31);
    m->name[31] = '\0';
}

/* ──────────────────────────────────────────────────────────────
 * intrinsic_impedance_free_space — Z0 = sqrt(mu0/eps0) ≈ 377 ohm
 *
 * Reference: Balanis, "Advanced Engineering EM", Eq.(2-22).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double intrinsic_impedance_free_space(void) {
    return Z0;
}

/* ──────────────────────────────────────────────────────────────
 * intrinsic_impedance_medium — Z_medium for lossy dielectric
 *
 * General: eta = sqrt(j*omega*mu / (sigma + j*omega*eps))
 * Good conductor (sigma >> omega*eps): eta = sqrt(omega*mu/(2*sigma)) * (1 + j)
 *
 * Reference: Paul (2006), Eq.(2.40)-(2.42).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double intrinsic_impedance_medium(double sigma, double er, double mr, double f) {
    if (f <= 0.0 || sigma < 0.0) return Z0;
    double omega = 2.0 * M_PI * f;
    double eps = EPS0 * er;
    double mu = MU0 * mr;

    /* Loss tangent: tan_delta = sigma / (omega * eps) */
    double tan_delta = (omega * eps > 0.0) ? sigma / (omega * eps) : INFINITY;

    /* Good conductor approximation */
    if (tan_delta > 100.0) {
        return sqrt(omega * mu / (2.0 * sigma));
    }

    /* General lossy medium */
    double den = sqrt(sigma * sigma + omega * omega * eps * eps);
    return (den > 0.0) ? sqrt(omega * mu / den) : Z0;
}

/* ──────────────────────────────────────────────────────────────
 * skin_depth_calc — delta = 1/sqrt(pi*f*mu0*mur*sigma)
 *
 * Skin effect: current density J(d) = J0 * exp(-d/delta)
 * At d = delta, current density drops to 1/e ≈ 37% of surface value.
 * At d = 5*delta, < 1% remains.
 *
 * Reference: Paul (2006), Eq.(4.105).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double skin_depth_calc(double sigma, double mr, double f) {
    if (sigma <= 0.0 || f <= 0.0) return INFINITY;
    return sqrt(1.0 / (M_PI * f * MU0 * mr * sigma));
}

/* ──────────────────────────────────────────────────────────────
 * dB <-> linear conversion
 * ────────────────────────────────────────────────────────────── */
double convert_db_to_linear(double db) {
    return pow(10.0, db / 20.0);
}

double convert_linear_to_db(double linear) {
    if (linear <= 0.0) return -200.0;
    return 20.0 * log10(linear);
}

/* ──────────────────────────────────────────────────────────────
 * wave_impedance_estimate — Zw at distance r from source
 *
 * Near-field impedance depends on source type:
 *   Electric dipole: Zw ≈ Z0 * lambda/(2*pi*r)  (> Z0, high-Z)
 *   Magnetic dipole: Zw ≈ Z0 * 2*pi*r/lambda    (< Z0, low-Z)
 *   Far-field (r > lambda/2pi): Zw → Z0
 *
 * Near/far boundary: r_nf = lambda/(2*pi) ≈ lambda/6
 *
 * Reference: Ott (2009), Section 6.2.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void wave_impedance_estimate(double f, double dist, field_type_t dom,
                              wave_impedance_params_t *wp) {
    if (!wp) return;
    memset(wp, 0, sizeof(*wp));
    wp->frequency_hz = f;
    wp->source_distance_m = dist;
    wp->dominant_field_type = dom;

    double lambda = (f > 0.0) ? C0 / f : 1.0;
    wp->near_far_boundary_m = lambda / (2.0 * M_PI);

    if (dom == FIELD_TYPE_ELECTRIC_NEAR && dist > 0.0) {
        /* Electric field source: high impedance near-field */
        wp->wave_impedance_ohm = Z0 * lambda / (2.0 * M_PI * dist);
    } else if (dom == FIELD_TYPE_MAGNETIC_NEAR && dist > 0.0) {
        /* Magnetic field source: low impedance near-field */
        wp->wave_impedance_ohm = Z0 * (2.0 * M_PI * dist) / lambda;
    } else {
        /* Plane wave (far-field) */
        wp->wave_impedance_ohm = Z0;
    }
}

/* ──────────────────────────────────────────────────────────────
 * shielding_effectiveness_calculate — Full Schelkunoff SE model
 *
 * SE [dB] = A + R + B
 *
 * Absorption loss: A = 20*log10(e^(t/delta)) = 8.686 * t/delta [dB]
 *   — Independent of wave impedance
 *   — Increases linearly with thickness
 *   — Decreases with frequency (skin depth shrinks)
 *
 * Reflection loss for plane wave: R_pw = 168 - 10*log10(mu_r * f_MHz / sigma_r)
 *   where sigma_r = sigma / sigma_Cu (relative to copper)
 *
 * For E-field (high-Z): R_e = 322 - 10*log10(sigma / (mu_r * f^3 * r^2 * Zw^2))
 * For H-field (low-Z): R_h = 14.6 - 10*log10(mu_r * f / (sigma * Zw^2))
 *
 * Multiple-reflection correction B:
 *   B = 20*log10(|1 - Gamma^2 * exp(-2*t/delta)|)
 *   where Gamma = (Zw - Z0)/(Zw + Z0)
 *   B ≈ 0 when A > 15 dB (sufficient absorption)
 *
 * Reference: Paul (2006), Eq.(9.14)-(9.25).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void shielding_effectiveness_calculate(const shielding_effectiveness_t *cfg,
                                        shielding_effectiveness_t *res) {
    if (!cfg || !res) return;
    memcpy(res, cfg, sizeof(*res));

    if (cfg->thickness_m <= 0.0 || cfg->frequency_hz <= 0.0) {
        res->total_se_db = 0.0;
        return;
    }

    double sigma = cfg->material.conductivity_s_per_m;
    double mur   = cfg->material.relative_permeability;
    double f = cfg->frequency_hz;
    double t = cfg->thickness_m;

    /* Skin depth */
    double delta = skin_depth_calc(sigma, mur, f);
    res->skin_depth_m = delta;

    if (delta <= 0.0 || sigma <= 0.0) {
        res->total_se_db = 0.0;
        return;
    }

    /* Wave impedance at observation distance */
    wave_impedance_params_t wp;
    wave_impedance_estimate(f, cfg->source_distance_m, cfg->field_type, &wp);
    res->wave_impedance_ohm = wp.wave_impedance_ohm;

    /* ── A: Absorption Loss ── */
    double A = 8.686 * t / delta;
    res->absorption_loss_db = A;

    /* ── R: Reflection Loss ── */
    double Zw = wp.wave_impedance_ohm;
    double K;

    if (Zw > Z0 * 0.9 && Zw < Z0 * 1.1) {
        /* Plane wave */
        K = 168.0 - 10.0 * log10(mur * f / sigma);
    } else if (Zw > Z0) {
        /* E-field (high impedance) */
        K = 322.0 - 10.0 * log10(mur * f * f * f / (sigma * Zw * Zw));
    } else {
        /* H-field (low impedance) */
        K = 14.6 - 10.0 * log10(sigma / (mur * f * Zw * Zw));
    }
    res->reflection_loss_db = K;

    /* ── B: Multiple-Reflection Correction ── */
    double B = 0.0;
    if (A < 15.0) {
        double refl_coeff = (Zw - Z0) / (Zw + Z0);
        double term = 1.0 - refl_coeff * refl_coeff * exp(-2.0 * t / delta);
        B = 20.0 * log10(fabs(term));
    }
    res->multiple_reflection_correction_db = B;

    /* Total: SE = A + R + B */
    res->total_se_db = A + K + B;
    res->transmitted_field_ratio = pow(10.0, -res->total_se_db / 20.0);
}

/* ──────────────────────────────────────────────────────────────
 * aperture_parameters_init — Initialize aperture geometry
 *
 * Slot cutoff: f_c = c0/(2*L) for slot length L (acts as slot antenna)
 * Below cutoff: SE_aperture = 20*log10(lambda/(2*d)) for d = max dimension
 *
 * Reference: Ott (2009), Chapter 10.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void aperture_parameters_init(aperture_params_t *ap, double l, double w, int slot) {
    if (!ap) return;
    memset(ap, 0, sizeof(*ap));
    ap->aperture_length_m = l;
    ap->aperture_width_m  = w;
    ap->max_dimension_m = (l > w) ? l : w;
    ap->is_slot = slot;
    ap->is_circular = (fabs(l - w) < 1e-9) ? 1 : 0;

    if (ap->max_dimension_m > 0.0) {
        /* Slot antenna cutoff: half-wavelength resonance */
        ap->cutoff_frequency_hz = C0 / (2.0 * ap->max_dimension_m);
    }

    if (slot && w > 0.0) {
        /* SE degradation relative to solid panel */
        ap->se_degradation_db = 20.0 * log10(l / w);
    }
}

/* ──────────────────────────────────────────────────────────────
 * aperture_se_calculate — Aperture shielding effectiveness
 *
 * SE_aperture = 20*log10(lambda/(2*d)) for d < lambda/2
 * For N identical apertures: SE_total = SE_single - 10*log10(N)
 *
 * This assumes apertures are incoherent (worst-case).
 * For coherent arrays, degradation can be greater.
 *
 * Reference: Paul (2006), Section 9.6.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void aperture_se_calculate(const aperture_params_t *ap, aperture_se_t *res) {
    if (!ap || !res) return;
    memset(res, 0, sizeof(*res));

    res->frequency_hz = 1.0e9;  /* Default: 1 GHz analysis */
    res->skin_depth_m = 0.0;
    res->absorption_through_thickness_db = 0.0;

    if (ap->max_dimension_m <= 0.0) {
        res->aperture_se_db = 0.0;
        res->total_se_db = 0.0;
        return;
    }

    double lambda = C0 / res->frequency_hz;
    double d = ap->max_dimension_m;

    if (lambda > 2.0 * d) {
        res->aperture_se_db = 20.0 * log10(lambda / (2.0 * d));
    } else {
        /* Aperture is resonant — no shielding */
        res->aperture_se_db = 0.0;
    }

    /* Multiple aperture correction */
    if (ap->num_apertures > 1) {
        res->aperture_se_db -= 10.0 * log10((double)ap->num_apertures);
    }

    res->total_se_db = res->aperture_se_db;
}

/* ──────────────────────────────────────────────────────────────
 * enclosure_config_init — Initialize rectangular enclosure
 *
 * Typical enclosure materials:
 *   - Steel: low-cost, magnetic shielding at low freq
 *   - Aluminum: lightweight, good conductivity
 *   - Copper: best conductivity, expensive
 *   - Mu-metal: very high permeability, expensive, saturates
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void enclosure_config_init(enclosure_config_t *enc, double l, double w,
                            double h, double t, int mat) {
    if (!enc) return;
    memset(enc, 0, sizeof(*enc));
    enc->length_m = l;
    enc->width_m  = w;
    enc->height_m = h;
    enc->thickness_m = t;
    shield_material_init(&enc->material, mat);
}

/* ──────────────────────────────────────────────────────────────
 * enclosure_se_compute — Composite enclosure shielding
 *
 * Total SE combines:
 *   1. Material SE (Schelkunoff)
 *   2. Aperture leakage (slot antenna model)
 *   3. Seam leakage (gap model)
 *
 * Power-sum combination: SE_total = -20*log10(SUM 10^(-SE_i/20))
 *
 * Cavity resonance warning when f ≈ c0/(2*Lmax)
 * (first TE/TM mode of rectangular cavity)
 *
 * Reference: Ott (2009), Chapter 6; MIL-STD-285.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void enclosure_se_compute(const enclosure_config_t *enc, double f,
                           enclosure_se_result_t *res) {
    if (!enc || !res) return;
    memset(res, 0, sizeof(*res));
    res->frequency_hz = f;

    /* ── Material SE ── */
    shielding_effectiveness_t cfg, se_res;
    memset(&cfg, 0, sizeof(cfg));
    cfg.thickness_m = enc->thickness_m;
    cfg.frequency_hz = f;
    cfg.source_distance_m = 1.0;         /* Assume 1m for plane wave */
    cfg.field_type = FIELD_TYPE_PLANE_WAVE;
    cfg.material = enc->material;
    shielding_effectiveness_calculate(&cfg, &se_res);
    res->enclosure_se_db = se_res.total_se_db;

    /* ── Aperture Contribution ── */
    res->aperture_se_db = 200.0;  /* Essentially no leakage */
    if (enc->num_apertures > 0 && enc->total_aperture_area_m2 > 0.0) {
        double lambda = (f > 0.0) ? C0 / f : 1.0;
        double d_max = sqrt(4.0 * enc->total_aperture_area_m2
                            / (M_PI * enc->num_apertures));
        if (lambda > 2.0 * d_max) {
            res->aperture_se_db = 20.0 * log10(lambda / (2.0 * d_max));
            if (enc->num_apertures > 1) {
                res->aperture_se_db -= 10.0 * log10((double)enc->num_apertures);
            }
        }
    }

    /* ── Seam Leakage ── */
    res->seam_leakage_db = 200.0;
    if (enc->num_seams > 0 && enc->seam_gap_m > 0.0) {
        double lambda = (f > 0.0) ? C0 / f : 1.0;
        res->seam_leakage_db = 20.0 * log10(lambda / (2.0 * enc->seam_gap_m));
    }

    /* ── Power-Sum Combination ── */
    double s1 = pow(10.0, -res->enclosure_se_db / 20.0);
    double s2 = pow(10.0, -res->aperture_se_db / 20.0);
    double s3 = pow(10.0, -res->seam_leakage_db / 20.0);
    res->total_se_db = -20.0 * log10(s1 + s2 + s3);

    /* ── Cavity Resonance Warning ── */
    double Lmax = enc->length_m;
    if (enc->width_m  > Lmax) Lmax = enc->width_m;
    if (enc->height_m > Lmax) Lmax = enc->height_m;
    double f_res = C0 / (2.0 * Lmax);
    res->resonance_warning = (f > 0.7 * f_res && f < 1.3 * f_res) ? 1 : 0;

    res->waveguide_attenuation_db = 0.0;
    res->gasket_se_db = 0.0;
}

/* ──────────────────────────────────────────────────────────────
 * cable_shield_init — Initialize braided cable shield config
 *
 * Optical coverage: fraction of surface covered by braid wires.
 * Higher coverage → lower transfer impedance → better shielding.
 * Typical: 85-95% for good braids.
 *
 * Transfer impedance Z_T = V_out / (I_in * L) [ohm/m]
 *   measures coupling through shield.
 *
 * Reference: IEC 62153-4-3, "Transfer impedance measurements".
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void cable_shield_init(cable_shield_config_t *cs, double l, double cov,
                        int nc, double wd) {
    if (!cs) return;
    memset(cs, 0, sizeof(*cs));
    cs->cable_length_m = l;
    cs->shield_coverage_pct = (cov > 100.0) ? 100.0 :
                               ((cov < 0.0) ? 0.0 : cov);
    cs->num_carriers = nc;
    cs->wire_diameter_m = wd;
    cs->optical_coverage_pct = cs->shield_coverage_pct / 100.0;
    cs->braid_angle_deg = 35.0;
    cs->shield_diameter_m = wd;
}

/* ──────────────────────────────────────────────────────────────
 * cable_shield_performance_calc — Compute Z_T and SE
 *
 * Transfer impedance components:
 *   Z_T = R_DC + j*omega*M_braid
 *
 * At low frequencies: Z_T ≈ R_DC (resistive coupling through braid)
 * At high frequencies: Z_T ≈ j*omega*M (inductive coupling through holes)
 *
 * Pigtail effect (non-360-degree termination):
 *   Creates series inductance that severely degrades high-freq SE.
 *   L_pigtail ≈ 10-20 nH for typical 5-10 cm pigtail.
 *   SE degradation = 20*log10(omega*L_pig/Z0) + const
 *
 * Reference: Paul (2006), Sections 9.2-9.3; IEC 62153-4-3.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void cable_shield_performance_calc(const cable_shield_config_t *cs,
                                    double f, cable_shield_performance_t *perf) {
    if (!cs || !perf) return;
    memset(perf, 0, sizeof(*perf));
    perf->frequency_hz = f;

    if (f <= 0.0) return;

    double cov = cs->shield_coverage_pct / 100.0;
    if (cov < 0.01) cov = 0.01;

    double D = cs->shield_diameter_m;
    double d = cs->wire_diameter_m;
    if (D <= 0.0 || d <= 0.0) return;

    double sigma_cu = 5.8e7;

    /* DC resistance per meter of braid */
    double R_dc = 1.0 / (sigma_cu * M_PI * D * d * cs->num_carriers * cov);

    /* AC resistance with skin effect */
    double delta_wire = skin_depth_calc(sigma_cu, 1.0, f);
    double R_ac;
    if (delta_wire < d / 2.0 && delta_wire > 0.0) {
        R_ac = R_dc * 0.5 * d / delta_wire;
    } else {
        R_ac = R_dc;
    }

    /* Mutual inductance due to braid leakage */
    double L_braid = MU0 / (4.0 * M_PI * M_PI)
                     * (1.0 - cov) * cs->cable_length_m;

    double omega = 2.0 * M_PI * f;
    perf->transfer_impedance_mag = sqrt(R_ac * R_ac
                                         + omega * omega * L_braid * L_braid);
    perf->transfer_impedance_phase_rad = atan2(omega * L_braid, R_ac);

    /* Screening attenuation: referenced to transfer impedance */
    perf->screening_attenuation_db = -20.0 * log10(perf->transfer_impedance_mag);

    /* Pigtail effect */
    perf->pigtail_inductance_nh = 15.0;  /* Typical: 10-20 nH */
    double Z_pigtail = omega * perf->pigtail_inductance_nh * 1e-9;
    perf->pigtail_degradation_db = 20.0 * log10(Z_pigtail / Z0) + 30.0;

    /* Total cable shielding */
    perf->total_shielding_db = perf->screening_attenuation_db
                               + perf->pigtail_degradation_db;
    perf->connector_leakage_db = 0.0;
}

/* ──────────────────────────────────────────────────────────────
 * field_specific_se_compute — SE for each field type
 *
 * Computes SE independently for:
 *   - Electric field (near-field, high-Z source)
 *   - Magnetic field (near-field, low-Z source)
 *   - Plane wave (far-field)
 *
 * This enables worst-case design: SE_min = min(SE_E, SE_H, SE_PW)
 *
 * Key insight: Magnetic field shielding is HARDEST
 *   - Low wave impedance → poor reflection
 *   - Must rely on absorption (thick shield or high-permeability material)
 *
 * Reference: Paul (2006), Section 9.4; Ott (2009), Section 6.4.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void field_specific_se_compute(field_specific_se_t *fs) {
    if (!fs) return;

    double sigma = fs->material.conductivity_s_per_m;
    double mur   = fs->material.relative_permeability;
    double f = fs->frequency_hz;
    double t = fs->shield_thickness_m;
    double dist = fs->near_field_source_distance_m;

    if (sigma <= 0.0 || f <= 0.0 || t <= 0.0) return;

    double delta = skin_depth_calc(sigma, mur, f);
    if (delta <= 0.0) return;

    /* Absorption is common to all field types */
    fs->absorption_loss_db = 8.686 * t / delta;
    double lambda = C0 / f;

    /* ── Electric Field (High-Z) Reflection ── */
    /* Zw_e >> Z0 → high reflection (good for E-field) */
    double Zw_e = (dist > 0.0) ? Z0 * lambda / (2.0 * M_PI * dist) : Z0;
    fs->reflection_loss_e_db = 322.0
        - 10.0 * log10(sigma / (mur * f * f * f * Zw_e * Zw_e));

    /* ── Magnetic Field (Low-Z) Reflection ── */
    /* Zw_h << Z0 → low reflection (poor for H-field) */
    double Zw_h = (dist > 0.0) ? Z0 * (2.0 * M_PI * dist) / lambda : Z0;
    fs->reflection_loss_h_db = 14.6
        - 10.0 * log10(mur * f / (sigma * Zw_h * Zw_h));

    /* ── Plane Wave Reflection ── */
    fs->reflection_loss_pw_db = 168.0 - 10.0 * log10(mur * f / sigma);

    fs->multiple_correction_db = 0.0;

    /* Total SE per field type */
    fs->electric_field_se_db = fs->absorption_loss_db
                                + fs->reflection_loss_e_db;
    fs->magnetic_field_se_db = fs->absorption_loss_db
                                + fs->reflection_loss_h_db;
    fs->plane_wave_se_db = fs->absorption_loss_db
                           + fs->reflection_loss_pw_db;
}
