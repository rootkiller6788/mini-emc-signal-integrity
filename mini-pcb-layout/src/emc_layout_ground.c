/*
 * emc_layout_ground.c - Ground Plane Design Implementation
 *
 * Implements ground plane analysis, return path computation,
 * ground bounce estimation, and grounding strategy optimization.
 *
 * Knowledge coverage:
 *   L1: Ground plane parameters, impedance, bounce definitions
 *   L2: Topology types, return current distribution
 *   L3: PEEC concepts, cavity resonance model
 *   L4: Image theory, Faraday/Ampere/Lenz laws
 *   L5: Stitching via optimization, hatched plane analysis
 *   L6: Grounding strategy selection for mixed-signal boards
 */

#include "emc_layout_ground.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#define C0          299792458.0
#define MU0         1.25663706212e-6
#define EPS0        8.8541878128e-12
#define ETA0        376.730313668
#define CU_RHO      1.72e-8

/* ================================================================
 * L2: Ground Plane Initialization
 * ================================================================ */

int emc_ground_plane_init(emc_ground_plane_t *plane,
                           emc_ground_topology_t topology,
                           double width_m, double height_m,
                           double er)
{
    if (!plane || width_m <= 0.0 || height_m <= 0.0 || er < 1.0)
        return -1;

    memset(plane, 0, sizeof(emc_ground_plane_t));
    plane->topology = topology;
    plane->area_width_m = width_m;
    plane->area_height_m = height_m;
    plane->dielectric_er = er;
    plane->copper_thickness_m = 35e-6;   /* 1 oz copper */
    plane->copper_resistivity_ohm_m = CU_RHO;
    plane->dielectric_thickness_m = 0.2e-3;  /* 0.2mm dielectric */
    plane->dielectric_tan_d = 0.02;      /* FR-4 typical */
    plane->hatch_line_width_m = 0.2e-3;
    plane->hatch_opening_m = 0.5e-3;

    return 0;
}

/* ================================================================
 * L2-L3: DC and Sheet Properties
 * ================================================================ */

double emc_ground_dc_resistance(const emc_ground_plane_t *plane)
{
    if (!plane || plane->area_width_m <= 0.0 ||
        plane->copper_thickness_m <= 0.0) return -1.0;

    double sheet_r = plane->copper_resistivity_ohm_m /
                     plane->copper_thickness_m;
    double aspect = plane->area_height_m / plane->area_width_m;

    return sheet_r * aspect;  /* R = R_sheet * (L/W) */
}

double emc_ground_sheet_inductance(double dielectric_thickness_m)
{
    if (dielectric_thickness_m <= 0.0) return -1.0;
    return MU0 * dielectric_thickness_m;
}

double emc_ground_plane_capacitance(const emc_ground_plane_t *plane)
{
    if (!plane || plane->dielectric_thickness_m <= 0.0) return -1.0;

    double area = plane->area_width_m * plane->area_height_m;
    return EPS0 * plane->dielectric_er * area /
           plane->dielectric_thickness_m;
}

/* ================================================================
 * L3-L4: Plane Resonance Analysis (Cavity Modes)
 *
 * A rectangular power-ground plane pair forms a 2D cavity resonator.
 * TM_mn modes satisfy the 2D Helmholtz equation with magnetic wall
 * boundary conditions at the open edges.
 *
 * f_mn = c0/(2*sqrt(er)) * sqrt((m/a)^2 + (n/b)^2)
 *
 * Reference: Pozar, "Microwave Engineering", Ch.3.4
 * Complexity: O(max_mode^2)
 * ================================================================ */

int emc_plane_resonant_frequencies(const emc_ground_plane_t *plane,
                                     int max_mode,
                                     double *frequencies_hz,
                                     int max_freqs)
{
    if (!plane || !frequencies_hz || max_mode < 0 || max_freqs < 1)
        return -1;

    double a = plane->area_width_m;
    double b = plane->area_height_m;
    double er = plane->dielectric_er;
    double v = C0 / sqrt(er);  /* phase velocity in dielectric */

    int count = 0;
    for (int m = 0; m <= max_mode && count < max_freqs; m++) {
        for (int n = 0; n <= max_mode && count < max_freqs; n++) {
            if (m == 0 && n == 0) continue;

            double f_mn = (v / 2.0) *
                sqrt((m * m) / (a * a) + (n * n) / (b * b));
            frequencies_hz[count++] = f_mn;
        }
    }

    return count;
}

/* ================================================================
 * L3-L4: Ground Plane Impedance vs Frequency
 *
 * The ground plane impedance is a complex function of frequency,
 * combining DC resistance, skin effect, inductance, and
 * inter-plane capacitance.
 *
 * At DC: Z = R_dc (resistive)
 * At mid-freq: Z ~ j*omega*L (inductive, L = L_sheet * aspect)
 * At high-freq near resonance: Z = ESR (limited by dielectric loss)
 *
 * Reference: Smith, "PDN Design Methodology", IEEE EMC 1999
 * Complexity: O(1)
 * ================================================================ */

int emc_ground_plane_impedance(const emc_ground_plane_t *plane,
                                 double frequency_hz,
                                 emc_ground_impedance_t *impedance)
{
    if (!plane || !impedance || frequency_hz < 0.0) return -1;

    memset(impedance, 0, sizeof(emc_ground_impedance_t));
    double omega = 2.0 * M_PI * frequency_hz;

    if (frequency_hz == 0.0) {
        /* DC case */
        impedance->resistance_ohm = emc_ground_dc_resistance(plane);
        impedance->impedance_magnitude_ohm = impedance->resistance_ohm;
        impedance->impedance_phase_deg = 0.0;
        return 0;
    }

    /* DC resistance */
    double r_dc = emc_ground_dc_resistance(plane);

    /* Skin depth correction for AC resistance */
    double skin_depth = sqrt(plane->copper_resistivity_ohm_m /
        (M_PI * frequency_hz * MU0));
    double effective_thickness =
        fmin(plane->copper_thickness_m, skin_depth);
    double r_ac = (effective_thickness > 0.0)
        ? r_dc * plane->copper_thickness_m / effective_thickness
        : r_dc;

    /* Inductive reactance */
    double l_sheet = emc_ground_sheet_inductance(
        plane->dielectric_thickness_m);
    double aspect = plane->area_height_m / plane->area_width_m;
    double l_eff = l_sheet * aspect;
    double x_l = omega * l_eff;

    /* Capacitive reactance */
    double c_plane = emc_ground_plane_capacitance(plane);
    double x_c = (omega * c_plane > 0.0)
        ? 1.0 / (omega * c_plane) : 1e99;

    /* Total impedance */
    double x_total = x_l - x_c;
    double z_mag = sqrt(r_ac * r_ac + x_total * x_total);
    double z_phase = atan2(x_total, r_ac) * 180.0 / M_PI;

    impedance->resistance_ohm = r_ac;
    impedance->inductance_ph = l_eff * 1e12;
    impedance->capacitance_pf = c_plane * 1e12;
    impedance->impedance_magnitude_ohm = z_mag;
    impedance->impedance_phase_deg = z_phase;

    return 0;
}

/* ================================================================
 * L4: Transfer Impedance (Holloway & Kuester Model)
 *
 * Transfer impedance quantifies how much voltage appears at one
 * point on a ground plane when current is injected at another.
 *
 * At low frequencies (resistive spreading):
 *   Z21 ~ rho/(2*pi*t) * ln(r)  [Ohm]
 *
 * At high frequencies (inductive coupling, skin effect):
 *   Z21 ~ (j*omega*mu0*h)/(2*pi) * ln(r)
 *
 * The transition frequency depends on plane thickness vs skin depth.
 *
 * Reference: Holloway & Kuester, IEEE Trans. EMC, vol.40, 1998
 * Complexity: O(1)
 * ================================================================ */

double emc_ground_transfer_impedance(const emc_ground_plane_t *plane,
                                       double distance_m,
                                       double frequency_hz)
{
    if (!plane || distance_m <= 0.0 || frequency_hz < 0.0) return -1.0;

    if (frequency_hz == 0.0) {
        /* DC transfer resistance (simple 2D spreading) */
        double r_sheet = plane->copper_resistivity_ohm_m /
                         plane->copper_thickness_m;
        if (distance_m < 1e-6) distance_m = 1e-6;
        return (r_sheet / (2.0 * M_PI)) *
               log(1.0 + distance_m / plane->copper_thickness_m);
    }

    /* AC transfer impedance */
    double omega = 2.0 * M_PI * frequency_hz;

    /* Resistive component (skin effect corrected) */
    double skin_depth = sqrt(plane->copper_resistivity_ohm_m /
        (M_PI * frequency_hz * MU0));
    double t_eff = fmin(plane->copper_thickness_m, skin_depth);
    double r_ac_2d = (t_eff > 0.0)
        ? (plane->copper_resistivity_ohm_m / t_eff) *
          log(1.0 + distance_m / t_eff) / (2.0 * M_PI)
        : 0.0;

    /* Inductive component */
    double x_l = omega * MU0 * plane->dielectric_thickness_m *
                 log(1.0 + distance_m / plane->dielectric_thickness_m)
                 / (2.0 * M_PI);

    return sqrt(r_ac_2d * r_ac_2d + x_l * x_l);
}

/* ================================================================
 * L3-L4: Return Current Distribution
 *
 * At high frequencies, return current crowds under the signal trace
 * to minimize loop inductance. The distribution follows:
 *
 *   J(y) = (I0/(pi*h)) * 1/(1 + (y/h)^2)
 *
 * This is a consequence of the method of images applied to
 * the microstrip geometry. The ground plane can be replaced
 * by an image current at distance 2h below the trace.
 *
 * Reference: Johnson & Graham, Ch.5; Holloway & Kuester 1998
 * Complexity: O(1)
 * ================================================================ */

double emc_return_current_spread(double dielectric_height_m,
                                   double percentage)
{
    if (dielectric_height_m <= 0.0) return -1.0;
    if (percentage <= 0.0 || percentage > 100.0) return -1.0;

    /* Solve for y such that integral_{-y}^{y} J(x) dx = pct * I0 */
    double pct = percentage / 100.0;
    double h = dielectric_height_m;

    /* The integral of J(y) from -Y to Y / I0 = (2/pi)*atan(Y/h) */
    double spread = h * tan(M_PI * pct / 2.0);

    return spread;
}

/* ================================================================
 * L3-L4: Loop Inductance
 *
 * Total loop inductance for microstrip over solid plane:
 *
 *   L_loop = mu0 * h / w_eff
 *
 * where w_eff accounts for fringing field effects.
 * At DC w_eff ~ w, at HF w_eff ~ w + 2*t (fringing).
 *
 * This formula comes from the transmission-line relation:
 *   L_loop = Z0 / v_p
 *
 * Reference: Paul, Ch.8; Johnson & Graham, Ch.5
 * Complexity: O(1)
 * ================================================================ */

double emc_loop_inductance(double trace_width_m,
                             double dielectric_height_m,
                             double er,
                             double frequency_hz)
{
    if (trace_width_m <= 0.0 || dielectric_height_m <= 0.0 ||
        er < 1.0 || frequency_hz < 0.0) return -1.0;

    /* Effective width with fringing correction */
    double w_eff = trace_width_m;
    if (frequency_hz > 0.0) {
        /* High-frequency fringing field extends beyond physical width */
        w_eff = trace_width_m + 1.25 * dielectric_height_m / M_PI *
                log(2.0 * M_PI * dielectric_height_m / trace_width_m + 1.0);
    }

    /* L_loop = mu0 * h / w_eff */
    double l_loop = MU0 * dielectric_height_m / w_eff;

    /* Don't return negative or zero */
    if (l_loop <= 0.0) return MU0 * dielectric_height_m / trace_width_m;

    return l_loop;
}

int emc_return_path_analyze(double trace_width_m,
                              double dielectric_height_m,
                              double er,
                              double signal_frequency_hz,
                              emc_return_path_t *result)
{
    if (!result || trace_width_m <= 0.0 ||
        dielectric_height_m <= 0.0 || er < 1.0) return -1;

    memset(result, 0, sizeof(emc_return_path_t));

    double l_loop = emc_loop_inductance(trace_width_m,
        dielectric_height_m, er, signal_frequency_hz);
    double spread_80 = emc_return_current_spread(
        dielectric_height_m, 80.0);
    double l_sheet = emc_ground_sheet_inductance(dielectric_height_m);

    result->total_loop_inductance_nh_per_m = l_loop * 1e9;
    result->return_current_spread_mm = spread_80 * 1000.0;
    result->ground_plane_inductance_ph = l_sheet * 1e12;
    result->return_path_inductance_ph_per_mm =
        l_loop * 0.5 * 1e12;  /* ~50% of loop is return path */
    result->signal_trace_inductance_nh_per_m =
        l_loop * 0.5 * 1e9;

    return 0;
}

/* ================================================================
 * L4-L5: Ground Bounce Estimation
 *
 * Ground bounce = N_switching * L_gnd * di/dt
 *
 * This is the voltage developed across the package/board ground
 * inductance when multiple outputs switch simultaneously.
 * Mitigation: parallel ground vias, plane pairs, slew rate control.
 *
 * Reference: Ott, Ch.11 "Digital Circuit Grounding"
 * Complexity: O(1)
 * ================================================================ */

int emc_ground_bounce_calc(int num_switching,
                            double ground_inductance_nh,
                            double di_dt_ma_per_ns,
                            emc_ground_bounce_t *bounce)
{
    if (!bounce || num_switching < 0 || ground_inductance_nh < 0.0 ||
        di_dt_ma_per_ns < 0.0) return -1;

    memset(bounce, 0, sizeof(emc_ground_bounce_t));

    /* di/dt in A/s: 1 mA/ns = 1e6 A/s */
    double didt = di_dt_ma_per_ns * 1e6;
    double l_gnd = ground_inductance_nh * 1e-9;

    /* V_gb = N * L * di/dt */
    bounce->ground_bounce_v = num_switching * l_gnd * didt;
    bounce->effective_inductance_nh = ground_inductance_nh;

    /* SSN: simultaneous switching noise includes parasitic effects */
    bounce->ssn_v = bounce->ground_bounce_v * 1.2;  /* 20% margin */

    /* Bounce duration: ~2 * L/R time constant (R ~ 0.5 ohm for trace) */
    bounce->bounce_duration_ps = 2.0 * ground_inductance_nh / 0.5 * 1000.0;

    /* Quiet output noise: ~10% of ground bounce couples to quiet pins */
    bounce->quiet_output_noise_v = bounce->ground_bounce_v * 0.1;

    return 0;
}

int emc_min_ground_vias(int num_switching,
                         double per_via_inductance_nh,
                         double di_dt_ma_per_ns,
                         double max_bounce_v)
{
    if (num_switching <= 0 || per_via_inductance_nh <= 0.0 ||
        di_dt_ma_per_ns <= 0.0 || max_bounce_v <= 0.0) return -1;

    double didt = di_dt_ma_per_ns * 1e6;
    double l_via = per_via_inductance_nh * 1e-9;

    /* Required total inductance */
    double l_max = max_bounce_v / (num_switching * didt);

    /* Number of parallel vias */
    int n_vias = (int)ceil(l_via / l_max);
    if (n_vias < 1) n_vias = 1;

    return n_vias;
}

double emc_partial_inductance_voltage(double partial_inductance_nh,
                                        double current_a,
                                        double frequency_hz)
{
    if (partial_inductance_nh < 0.0 || current_a < 0.0 ||
        frequency_hz < 0.0) return -1.0;

    double omega = 2.0 * M_PI * frequency_hz;
    double l = partial_inductance_nh * 1e-9;

    /* V = omega * L * I */
    return omega * l * current_a;
}

/* ================================================================
 * L5-L6: Grounding Strategy Recommendations
 *
 * Different frequency regimes require different grounding strategies.
 * This implements Ott's frequency-based grounding decision tree.
 *
 * Reference: Ott, Ch.3 "Grounding"; Paul, Ch.11
 * Complexity: O(1)
 * ================================================================ */

emc_ground_topology_t emc_recommend_grounding(double max_frequency_hz)
{
    if (max_frequency_hz <= 0.0) return EMC_GND_SOLID;

    if (max_frequency_hz < 100e3) {
        /* Audio and low-frequency: single-point star ground OK */
        return EMC_GND_SPLIT;
    } else if (max_frequency_hz < 10e6) {
        /* Mid-frequency: hybrid approach (split with bridges) */
        return EMC_GND_MOATED;
    } else {
        /* High-frequency (>10 MHz): only solid plane works.
         * Inductance of any wire/trace dominates at these frequencies. */
        return EMC_GND_SOLID;
    }
}

double emc_max_ground_gap(double max_frequency_hz, double er)
{
    if (max_frequency_hz <= 0.0 || er < 1.0) return -1.0;

    /* lambda/10 rule */
    double lambda = C0 / (max_frequency_hz * sqrt(er));
    return lambda / 10.0;
}

int emc_stitching_via_count(double gap_length_m,
                              double max_frequency_hz,
                              double er)
{
    if (gap_length_m <= 0.0 || max_frequency_hz <= 0.0 || er < 1.0)
        return -1;

    /* lambda/20 spacing criterion for stitching vias */
    double lambda = C0 / (max_frequency_hz * sqrt(er));
    double max_spacing = lambda / 20.0;

    /* At least 2 vias per gap */
    int n = (int)(gap_length_m / max_spacing) + 1;
    if (n < 2) n = 2;

    return n;
}

/* ================================================================
 * L4-L5: Hatched Ground Plane Analysis
 *
 * Hatched (cross-hatch) ground planes are used in flex circuits
 * and low-cost boards, but have significantly higher inductance
 * than solid planes. The inductance penalty depends on the
 * ratio of opening to line width.
 *
 * Reference: IPC-2141A, Appendix D; Montrose, Ch.4
 * Complexity: O(1)
 * ================================================================ */

double emc_hatched_plane_impedance(const emc_ground_plane_t *plane,
                                     double solid_impedance_ohm)
{
    if (!plane || plane->topology != EMC_GND_HATCHED ||
        solid_impedance_ohm <= 0.0) return -1.0;

    double w_open = plane->hatch_opening_m;
    double w_line = plane->hatch_line_width_m;

    if (w_line <= 0.0) return solid_impedance_ohm * 10.0;  /* very bad */

    /* Fill factor: ratio of copper area to total area */
    double fill_factor = (2.0 * w_line * (w_open + w_line)) /
                         ((w_open + w_line) * (w_open + w_line));
    if (fill_factor >= 1.0) return solid_impedance_ohm;
    if (fill_factor <= 0.0) return solid_impedance_ohm * 100.0;

    /* Inductance increases as fill decreases */
    double inductance_penalty = 1.0 / sqrt(fill_factor);

    /* Resistance increases as effective conductor width decreases */
    double resistance_penalty = 1.0 / fill_factor;

    /* Combined impedance penalty (resistive dominates at low freq) */
    double z_penalty = sqrt(inductance_penalty * inductance_penalty * 0.7
                            + resistance_penalty * resistance_penalty * 0.3);

    return solid_impedance_ohm * z_penalty;
}
