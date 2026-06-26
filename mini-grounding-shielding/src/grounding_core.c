/**
 * @file grounding_core.c
 * @brief Core grounding implementations — conductor impedance, ground planes,
 *        return current paths, ground loops, ground bounce, bonding, earth electrodes.
 *
 * References:
 *   [1] Paul, C.R., "Introduction to Electromagnetic Compatibility", 2nd ed., Wiley, 2006.
 *   [2] Ott, H.W., "Electromagnetic Compatibility Engineering", Wiley, 2009.
 *   [3] Johnson, H. & Graham, M., "High-Speed Digital Design", Prentice Hall, 1993.
 *   [4] Grover, F.W., "Inductance Calculations", Dover, 1946.
 *   [5] IEEE Std 80-2013, "Guide for Safety in AC Substation Grounding".
 *   [6] IEEE Std 1100-2005, "Powering and Grounding Electronic Equipment".
 *   [7] IEC 60364-5-54, "Earthing arrangements and protective conductors".
 *
 * Knowledge Coverage:
 *   L1: ground_conductor_t, ground_impedance_t, ground_plane_t, ground_loop_t,
 *       ground_bounce_t, bonding_config_t, earth_electrode_t
 *   L2: Skin effect, return current path, ground loop physics, SSN
 *   L3: Complex impedance, partial inductance, image theory
 *   L4: Faraday's law (V_ind = -dPhi/dt), Ampere's law, maximum power transfer
 *   L5: Z(f) computation, ground plane resonance, earth electrode design
 */

#include "grounding_core.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ──────── Physical Constants ──────── */
#define MU0 1.25663706212e-6   /* Vacuum permeability [H/m] */
#define EPS0 8.8541878128e-12  /* Vacuum permittivity [F/m] */

/* ──────── Material Properties Database ──────── */
/* Index: 0=Cu, 1=Al, 2=Au, 3=Ag, 4=Brass, 5=Steel, 6=Sn, 7=Ni, 8=Fe, 9=SS304 */
static const double g_rho[] = {
    1.68e-8,  /* 0: Copper */
    2.82e-8,  /* 1: Aluminum */
    2.44e-8,  /* 2: Gold */
    1.59e-8,  /* 3: Silver */
    7.00e-8,  /* 4: Brass (70Cu-30Zn) */
    1.00e-6,  /* 5: Carbon Steel */
    4.70e-8,  /* 6: Tin */
    6.90e-8,  /* 7: Nickel */
    9.70e-8,  /* 8: Iron */
    4.82e-7   /* 9: Stainless Steel 304 */
};

static const double g_mu[] = {
    0.999994,   /* 0: Copper (diamagnetic, mu_r ~ 1) */
    1.000022,   /* 1: Aluminum (paramagnetic) */
    0.99996,    /* 2: Gold */
    0.99998,    /* 3: Silver */
    1.0,        /* 4: Brass */
    2000.0,     /* 5: Carbon Steel (ferromagnetic!) */
    1.0,        /* 6: Tin */
    600.0,      /* 7: Nickel (ferromagnetic) */
    5000.0,     /* 8: Iron (ferromagnetic) */
    1.008,      /* 9: Stainless Steel 304 (slightly paramagnetic) */
    100000.0    /* 10: Mu-metal (80Ni-15Fe, very high permeability) */
};

/* ──────────────────────────────────────────────────────────────
 * material_resistivity — Lookup resistivity by material code
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double material_resistivity(int code) {
    if (code < 0 || code > 9) return -1.0;
    return g_rho[code];
}

/* ──────────────────────────────────────────────────────────────
 * material_permeability — Lookup relative permeability by code
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double material_permeability(int code) {
    if (code < 0 || code > 10) return -1.0;
    return g_mu[code];
}

/* ──────────────────────────────────────────────────────────────
 * ground_conductor_init — Initialize conductor geometry
 *
 * Defaults: copper (1.68e-8 ohm-m), mu_r = 1
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_conductor_init(ground_conductor_t *c, double l, double a, double p,
                            double rho, double mur) {
    if (!c) return;
    c->length_m = (l > 0.0) ? l : 0.0;
    c->cross_section_m2 = (a > 0.0) ? a : 0.0;
    c->perimeter_m = (p > 0.0) ? p : 0.0;
    c->resistivity_ohm_m = (rho > 0.0) ? rho : 1.68e-8;
    c->relative_permeability = (mur >= 1.0) ? mur : 1.0;
}
/* ──────────────────────────────────────────────────────────────
 * skin_depth — Computes skin depth delta for a material
 *
 * delta = sqrt(rho / (pi * f * mu0 * mur))
 *
 * At d = 5*delta, current density falls below 1% of surface value.
 * For 1 oz copper at 100 MHz, delta ≈ 6.6 um.
 *
 * Reference: Paul (2006), Eq.(4.105).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double skin_depth(double rho, double mur, double f) {
    if (rho <= 0.0 || mur <= 0.0 || f <= 0.0) return 0.0;
    return sqrt(rho / (M_PI * f * MU0 * mur));
}

/* ──────────────────────────────────────────────────────────────
 * ac_dc_resistance_ratio — R_ac / R_dc due to skin effect
 *
 * For cylindrical conductor radius r:
 *   r/delta < 1: R_ac/R_dc ≈ 1 + r^4/(48*delta^4)
 *   r/delta > 2: R_ac/R_dc ≈ r/(2*delta) + 1/4
 *
 * Reference: Ramo, Whinnery & Van Duzer, "Fields and Waves", 1994.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double ac_dc_resistance_ratio(double radius_m, double delta_m) {
    if (radius_m <= 0.0 || delta_m <= 0.0) return 1.0;
    double rd = radius_m / delta_m;
    if (rd < 1.0) {
        double rd4 = rd * rd * rd * rd;
        return 1.0 + rd4 / 48.0;
    }
    return 0.5 * rd + 0.25;
}

/* ──────────────────────────────────────────────────────────────
 * ground_impedance_calculate — Full frequency-dependent impedance
 *
 * Components:
 *   R_DC = rho * L / A
 *   R_AC(f) = R_DC * (AC/DC ratio via skin effect)
 *   L_self ≈ 2*L*[ln(2L/r) - 0.75] nH (L in cm, round wire)
 *   L_strap ≈ 2*L*[ln(2L/(w+t)) + 0.5 + 0.2235*(w+t)/L] nH (strap)
 *
 * |Z(f)| = sqrt(R^2 + (omega*L)^2)
 * phase = atan2(omega*L, R)
 * Q = omega*L / R
 *
 * Reference: Grover (1946), Chapters 2-5.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_impedance_calculate(const ground_conductor_t *c, double f,
                                 ground_impedance_t *imp) {
    if (!c || !imp) return;
    memset(imp, 0, sizeof(*imp));
    imp->frequency_hz = f;

    if (c->cross_section_m2 <= 0.0 || c->length_m <= 0.0) return;

    /* DC Resistance */
    imp->resistance_dc_ohm = c->resistivity_ohm_m * c->length_m
                             / c->cross_section_m2;

    if (f <= 0.0) {
        imp->resistance_ac_ohm = imp->resistance_dc_ohm;
        imp->impedance_magnitude_ohm = imp->resistance_dc_ohm;
        imp->impedance_phase_rad = 0.0;
        return;
    }

    /* Skin depth at this frequency */
    double delta = skin_depth(c->resistivity_ohm_m, c->relative_permeability, f);

    /* Equivalent radius for cylindrical approximation */
    double eq_r = sqrt(c->cross_section_m2 / M_PI);
    double ratio = ac_dc_resistance_ratio(eq_r, delta);

    /* AC Resistance */
    if (c->perimeter_m > 0.0 && delta < c->perimeter_m / M_PI) {
        /* Perimeter-limited (thin skin) */
        imp->resistance_ac_ohm = c->resistivity_ohm_m * c->length_m
                                 / (delta * c->perimeter_m);
    } else {
        imp->resistance_ac_ohm = imp->resistance_dc_ohm * ratio;
    }

    /* Self-Inductance (Grover's formulas) */
    double Lcm = c->length_m * 100.0;  /* Length in cm */
    double rcm = eq_r * 100.0;         /* Radius in cm */

    if (rcm > 0.0 && Lcm > 0.0) {
        /* Round wire: L ≈ 2L[ln(2L/r) - 0.75] nH */
        imp->inductance_self_nh = 2.0 * Lcm * (log(2.0 * Lcm / rcm) - 0.75);
    }

    /* For rectangular strap (perimeter available) */
    if (c->perimeter_m > 0.0 && imp->inductance_self_nh <= 0.0) {
        double wcm = (c->perimeter_m / 2.0) * 100.0;
        if (wcm > 0.0) {
            imp->inductance_self_nh = 2.0 * Lcm
                * (log(2.0 * Lcm / wcm) + 0.5 + 0.2235 * wcm / Lcm);
        }
    }

    /* Total impedance magnitude and phase */
    double omega = 2.0 * M_PI * f;
    double XL = omega * imp->inductance_self_nh * 1e-9;
    double R = (f > 1e5) ? imp->resistance_ac_ohm : imp->resistance_dc_ohm;

    imp->impedance_magnitude_ohm = sqrt(R * R + XL * XL);
    imp->impedance_phase_rad = atan2(XL, R);
    imp->quality_factor = (R > 0.0) ? XL / R : 0.0;
}
/* ──────────────────────────────────────────────────────────────
 * wire_inductance_above_plane — Partial inductance of wire over ground plane
 *
 * L ≈ (mu0 * l / (2*pi)) * ln(2h / r)  [H]
 *
 * Image theory: the ground plane creates an image current in the opposite
 * direction at distance 2h below the wire. This cancels much of the
 * magnetic field, reducing inductance compared to isolated wire.
 *
 * Reference: Johnson & Graham (1993), Eq.(5.30).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double wire_inductance_above_plane(double length_m, double height_m,
                                    double radius_m) {
    if (length_m <= 0.0 || height_m <= 0.0 || radius_m <= 0.0) return 0.0;
    if (radius_m >= height_m) return 0.0;  /* Invalid: radius exceeds height */
    return (MU0 * length_m / (2.0 * M_PI)) * log(2.0 * height_m / radius_m);
}

/* ──────────────────────────────────────────────────────────────
 * transition_frequency — f_t where inductive reactance equals resistance
 *
 * f_t = R_DC / (2 * pi * L)
 *
 * Below f_t: resistive behavior dominates (return current follows least R)
 * Above f_t: inductive behavior dominates (return current follows least L)
 *
 * This explains why >100 kHz return currents flow directly beneath traces.
 *
 * Reference: Paul (2006), Section 3.2.4.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double transition_frequency(double rdc, double Lnh) {
    if (Lnh <= 0.0) return INFINITY;
    if (rdc <= 0.0) return 0.0;
    return rdc / (2.0 * M_PI * Lnh * 1e-9);
}

/* ──────────────────────────────────────────────────────────────
 * mutual_inductance_parallel_conductors — M between two parallel wires
 *
 * M = (mu0 * L / (2*pi)) * [ln(2L/s) - 1 + s/L] for s << L
 *
 * where s = center-to-center spacing.
 * For distant conductors (s > L): M ≈ (mu0 * L / (2*pi)) * ln(L/s)
 *
 * Reference: Grover (1946), Eq.(7).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double mutual_inductance_parallel_conductors(double length_m, double spacing_m) {
    if (length_m <= 0.0 || spacing_m <= 0.0) return 0.0;
    if (spacing_m >= length_m) {
        /* Distant conductors */
        return (MU0 * length_m / (2.0 * M_PI)) * log(length_m / spacing_m);
    }
    double r = spacing_m / length_m;
    return (MU0 * length_m / (2.0 * M_PI)) * (log(2.0 / r) - 1.0 + r);
}

/* ──────────────────────────────────────────────────────────────
 * ground_plane_init — Initialize rectangular ground plane
 *
 * Typical 4-layer PCB: 35 um (1 oz) copper, FR-4 dielectric (er=4.5),
 * 0.2-1.6 mm dielectric thickness.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_plane_init(ground_plane_t *p, double w, double l, double t,
                        double dt, double er, double rho) {
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->width_m = w;
    p->length_m = l;
    p->thickness_m = t;
    p->dielectric_thickness_m = dt;
    p->epsilon_r = er;
    p->resistivity_ohm_m = rho;
}

/* ──────────────────────────────────────────────────────────────
 * ground_plane_dc_resistance — DC and sheet resistance
 *
 * R_DC = rho * L / (W * t)
 * R_sheet = rho / t [ohm/square]
 * Z0_plane ≈ 377/sqrt(er) * d / W  (for wide parallel-plate)
 *
 * Four-point (Kelvin) measurement recommended for accurate R < 10 mohm.
 *
 * Reference: IPC-2221, Johnson & Graham (1993).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_plane_dc_resistance(ground_plane_t *plane) {
    if (!plane || plane->width_m <= 0.0 || plane->thickness_m <= 0.0) return;

    plane->dc_resistance_ohm = plane->resistivity_ohm_m * plane->length_m
                               / (plane->width_m * plane->thickness_m);
    plane->ac_resistance_ohm_per_sq = plane->resistivity_ohm_m
                                      / plane->thickness_m;

    /* Characteristic impedance of plane pair (parallel-plate approximation) */
    if (plane->epsilon_r > 0.0 && plane->dielectric_thickness_m > 0.0) {
        plane->characteristic_impedance_ohm = 377.0 / sqrt(plane->epsilon_r)
            * plane->dielectric_thickness_m / plane->width_m;
    }
}

/* ──────────────────────────────────────────────────────────────
 * ground_plane_resonance — First cavity-mode resonance frequency
 *
 * f_res = c0 / (2 * L * sqrt(er))
 *
 * where L = largest dimension. At resonance, plane impedance spikes and
 * ground plane becomes ineffective. Mitigation: add decoupling capacitors
 * or reduce plane dimensions.
 *
 * Reference: Johnson & Graham (1993), Section 5.4.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_plane_resonance(ground_plane_t *plane) {
    if (!plane || plane->epsilon_r <= 0.0) return;
    double max_dim = (plane->width_m > plane->length_m)
                     ? plane->width_m : plane->length_m;
    plane->resonance_freq_hz = 2.99792458e8 / (2.0 * max_dim
                                               * sqrt(plane->epsilon_r));
}

/* ──────────────────────────────────────────────────────────────
 * return_current_path_calculate — Return current distribution
 *
 * Current density on ground plane beneath a trace:
 *   J(d) = (I0 / (pi * h)) * 1 / (1 + (d/h)^2)
 *
 * 95% of current within d = +/- 3h of trace center.
 * For h = 0.2 mm, 95% within 1.2 mm.
 *
 * Crosstalk: Nearby victim traces within current spread pick up noise
 * via mutual inductance.
 *
 * Reference: Johnson & Graham (1993), pp.189-201.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void return_current_path_calculate(double tl, double ha, double f,
                                    return_current_path_t *rcp) {
    if (!rcp) return;
    memset(rcp, 0, sizeof(*rcp));
    rcp->signal_trace_length_m = tl;
    rcp->height_above_plane_m = ha;
    rcp->return_path_length_m = tl;

    /* 95% current spread: +/- 3h */
    rcp->current_spread_95pct_m = 6.0 * ha;

    /* Loop inductance: microstrip approximation */
    if (ha > 0.0) {
        rcp->loop_inductance_nh = wire_inductance_above_plane(tl, ha, 0.1e-3)
                                  * 1e9;
    }

    /* Crosstalk coefficient estimate */
    rcp->crosstalk_coefficient = 0.2;
    (void)f;  /* Frequency reserved for future skin-effect in plane */
}

/* ──────────────────────────────────────────────────────────────
 * ground_loop_analyze — Induced EMI in a ground loop
 *
 * Faraday's Law: V_ind = -d(Phi)/dt = -A * dB/dt
 * For sinusoidal B-field: V_ind = omega * B * A
 *
 * Loop inductance (rectangular approx): L ≈ mu0 * L_avg/pi * ln(2A/(P*r))
 *   where A = loop area, P = perimeter, r = wire radius
 *
 * Loop current: I = V_ind / sqrt(R^2 + (omega*L)^2)
 *
 * Common mitigation:
 *   - Reduce loop area (twist wires, route closely)
 *   - Break loop (isolate one end of shield)
 *   - Use common-mode choke
 *   - Magnetic shielding (mu-metal)
 *
 * Reference: Ott (2009), Chapter 3; Paul (2006), Section 3.2.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_loop_analyze(double area, double perim, double r, double B,
                          double f, ground_loop_t *gl) {
    if (!gl) return;
    memset(gl, 0, sizeof(*gl));

    gl->loop_area_m2 = area;
    gl->loop_perimeter_m = perim;
    gl->magnetic_flux_density_t = B;
    gl->frequency_hz = f;

    if (area <= 0.0 || f <= 0.0) return;

    double omega = 2.0 * M_PI * f;

    /* Faraday's law: V_ind = omega * B * A */
    gl->induced_voltage_v = omega * B * area;

    /* Loop inductance */
    if (perim > 0.0 && r > 0.0) {
        double Lavg = perim / 4.0;
        gl->loop_inductance_nh = (MU0 * Lavg / M_PI)
            * log(2.0 * area / (perim * r)) * 1e9;

        /* Loop resistance (copper wire approximation) */
        gl->loop_resistance_ohm = 1.68e-8 * perim / (M_PI * r * r);
    }

    /* Loop current */
    double XL = omega * gl->loop_inductance_nh * 1e-9;
    double Zmag = sqrt(gl->loop_resistance_ohm * gl->loop_resistance_ohm
                       + XL * XL);
    gl->induced_current_a = (Zmag > 0.0) ? gl->induced_voltage_v / Zmag : 0.0;
}
/* ──────────────────────────────────────────────────────────────
 * ground_bounce_calculate — Simultaneous Switching Noise (SSN)
 *
 * V_bounce = N * L_eff * di/dt
 * di/dt ≈ 0.8 * Delta_I / t_r  (10%-90% linear approximation)
 *
 * Ringing frequency: f_r = 1 / (2*pi * sqrt(L_eff * C_load))
 * Damping factor: zeta = (R_eff/2) * sqrt(C_load / L_eff)
 *
 * For 32-bit bus switching simultaneously:
 *   N=32, L_eff=5nH, dI=50mA, tr=1ns
 *   → V_bounce = 32 * 5e-9 * 0.8*0.05/1e-9 = 6.4V (!)
 *
 * Mitigation:
 *   - Reduce L_eff (more ground vias, shorter traces)
 *   - Reduce di/dt (series resistors, slew-rate control)
 *   - Stagger switching (spread in time)
 *
 * Reference: Bogatin, "Signal and Power Integrity — Simplified", 2nd ed., 2010.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_bounce_calculate(int n, double Leff, double dI, double tr,
                              double Cl, ground_bounce_t *gb) {
    if (!gb) return;
    memset(gb, 0, sizeof(*gb));

    gb->num_switching_outputs = n;
    gb->effective_inductance_nh = Leff;
    gb->current_step_a = dI;
    gb->rise_time_ns = tr;

    if (tr <= 0.0) return;

    /* Slew rate approximation */
    gb->slew_rate_a_per_ns = 0.8 * dI / tr;

    /* Ground bounce peak voltage */
    gb->ground_bounce_v = n * Leff * 1e-9 * gb->slew_rate_a_per_ns * 1e9;

    /* Ringing frequency (LC tank) */
    if (Leff > 0.0 && Cl > 0.0) {
        gb->ringing_freq_hz = 1.0 / (2.0 * M_PI
            * sqrt(Leff * 1e-9 * Cl * 1e-12));
        /* Damping: assume 0.5 ohm effective series resistance */
        gb->damping_factor = 0.25 * sqrt(Cl * 1e-12 / (Leff * 1e-9));
    }
}

/* ──────────────────────────────────────────────────────────────
 * bonding_init — Initialize bonding strap configuration
 *
 * Bonding ensures all metallic parts are at the same potential.
 * Key parameters:
 *   - DC resistance < 2.5 mohm (MIL-STD-464)
 *   - Short, wide straps minimize inductance
 *   - Galvanic corrosion potential between dissimilar metals
 *
 * Flat strap inductance (Grover):
 *   L ≈ 2L[ln(2L/(w+t)) + 0.5 + 0.2235(w+t)/L] nH  (L, w, t in cm)
 *
 * Reference: MIL-STD-464C, Appendix A; MIL-STD-188-124.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void bonding_init(bonding_config_t *b, double l, double w, double t, int mc) {
    if (!b) return;
    memset(b, 0, sizeof(*b));

    b->bond_length_m = l;
    b->bond_width_m = w;
    b->bond_cross_section_mm2 = w * t * 1e6;
    b->material_code = mc;

    double rho = material_resistivity(mc);
    if (rho < 0.0) rho = 1.68e-8;  /* Default to copper */

    /* DC resistance in milliohms */
    b->bond_resistance_mohm = rho * l / (w * t) * 1000.0;

    /* Inductance using Grover's strap formula */
    double Lcm = l * 100.0;
    double Wcm = w * 100.0;
    double Tcm = t * 100.0;
    double sum = Wcm + Tcm;

    if (Lcm > 0.0 && sum > 0.0) {
        b->bond_inductance_nh = 2.0 * Lcm
            * (log(2.0 * Lcm / sum) + 0.5 + 0.2235 * sum / Lcm);
    }

    /* Galvanic corrosion potential (vs. Cu/CuSO4 reference) */
    switch (mc) {
        case 0:  b->corrosion_potential_v =  0.00; break;  /* Copper (ref) */
        case 1:  b->corrosion_potential_v = -0.85; break;  /* Aluminum */
        case 2:  b->corrosion_potential_v = -0.45; break;  /* Steel */
        case 3:  b->corrosion_potential_v = -0.35; break;  /* Brass */
        default: b->corrosion_potential_v = -0.20; break;
    }
}

/* ──────────────────────────────────────────────────────────────
 * bonding_impedance — |Z_bond| at frequency f
 *
 * |Z| = sqrt(R_DC^2 + (omega * L)^2)
 *
 * At 100 MHz, a 10 cm strap (L ≈ 100 nH) has |Z| ≈ 63 ohm —
 * far too high for effective grounding! Keep straps < 5 cm.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double bonding_impedance(const bonding_config_t *b, double f) {
    if (!b) return 0.0;
    double R = b->bond_resistance_mohm * 1e-3;
    double XL = 2.0 * M_PI * f * b->bond_inductance_nh * 1e-9;
    return sqrt(R * R + XL * XL);
}

/* ──────────────────────────────────────────────────────────────
 * earth_electrode_design — Design earth electrode system
 *
 * Single vertical rod (L >> d):
 *   R_earth = (rho / (2*pi*L)) * [ln(8L/d) - 1]
 *
 * where:
 *   rho = soil resistivity [ohm-m]
 *   L = rod length [m], d = rod diameter [m]
 *
 * Soil resistivity ranges:
 *   - Moist soil:      10-100 ohm-m
 *   - Dry soil:        100-1000 ohm-m
 *   - Rocky ground:    1000+ ohm-m
 *
 * Multiple rods with mutual coupling:
 *   R_n ≈ (R_1 / n) * (1 + coupling * (n-1)/n)
 *   coupling ≈ 1/(1 + s/L) where s = rod spacing
 *
 * Step voltage: V_step = rho * I_fault * K_s / (pi * L^2)
 * Touch voltage: V_touch = rho * I_fault * K_t / (pi * L^2)
 *
 * Reference: IEEE Std 80-2013; IEC 60364-5-54.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void earth_electrode_design(earth_electrode_t *e) {
    if (!e) return;

    if (e->rod_length_m <= 0.0 || e->rod_radius_m <= 0.0
        || e->soil_resistivity_ohm_m <= 0.0) {
        e->resistance_to_earth_ohm = 0.0;
        return;
    }

    double rho = e->soil_resistivity_ohm_m;
    double L = e->rod_length_m;
    double d = 2.0 * e->rod_radius_m;

    /* Single rod resistance (Dwight's formula) */
    double R1 = (rho / (2.0 * M_PI * L)) * (log(8.0 * L / d) - 1.0);

    /* Multiple rods with mutual coupling adjustment */
    if (e->num_rods > 1 && e->rod_spacing_m > 0.0) {
        double coupling = 1.0 / (1.0 + e->rod_spacing_m / L);
        double n = (double)e->num_rods;
        e->resistance_to_earth_ohm = R1 / n
            * (1.0 + coupling * (n - 1.0) / n);
    } else {
        e->resistance_to_earth_ohm = R1;
    }

    /* Step and touch voltages (assume I_fault = 1000 A for rating) */
    double I_fault = 1000.0;
    e->step_voltage_v = rho * I_fault * 0.3 / (M_PI * L * L);
    e->touch_voltage_v = rho * I_fault * 0.6 / (M_PI * L * L);

    /* Grid resistance (simplified uniform current model) */
    double area_eq = e->rod_spacing_m * e->rod_spacing_m * e->num_rods;
    if (area_eq > 0.0) {
        e->grid_resistance_ohm = rho / (4.0 * sqrt(area_eq / M_PI))
            + (rho / (2.0 * M_PI * L)) * log(8.0 * L / d);
    } else {
        e->grid_resistance_ohm = e->resistance_to_earth_ohm;
    }
}
