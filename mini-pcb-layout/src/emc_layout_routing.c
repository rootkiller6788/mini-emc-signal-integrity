/*
 * emc_layout_routing.c - EMC Trace Routing Implementation
 *
 * Implements EMC routing rules, bend analysis, length matching,
 * layer transition management, and signal quality assessment.
 *
 * Knowledge coverage:
 *   L1: 3W rule, 20H rule, routing geometry parameters
 *   L2: Bend types, differential routing, serpentine matching
 *   L3: Coupled transmission line analysis, mode decomposition
 *   L4: Bend reflection, crosstalk equations, impedance matching
 *   L5: Length matching design, via optimization
 *   L6: Signal quality eye diagram estimation
 */

#include "emc_layout_routing.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#define C0          299792458.0
#define MU0         1.25663706212e-6
#define EPS0        8.8541878128e-12
#define ETA0        376.730313668

/* ================================================================
 * L2: Routing Geometry Initialization
 * ================================================================ */

int emc_routing_geometry_init(emc_routing_geometry_t *geo,
                               double trace_width_m,
                               double dielectric_height_m,
                               double er,
                               emc_route_mode_t mode)
{
    if (!geo || trace_width_m <= 0.0 || dielectric_height_m <= 0.0 ||
        er < 1.0) return -1;

    memset(geo, 0, sizeof(emc_routing_geometry_t));
    geo->trace_width_m = trace_width_m;
    geo->dielectric_height_m = dielectric_height_m;
    geo->dielectric_er = er;
    geo->mode = mode;
    geo->trace_thickness_m = 35e-6;  /* 1 oz copper */
    geo->spacing_m = trace_width_m;  /* default: 1w spacing */

    return 0;
}

/* ================================================================
 * L2-L3: Routing Analysis
 *
 * Computes impedance, delay, and coupling parameters for a given
 * routing geometry. Uses IPC-2141 and Hammerstad-Jensen models
 * for microstrip, and analytical formulas for differential pairs.
 * ================================================================ */

int emc_routing_analyze(const emc_routing_geometry_t *geo,
                         emc_routing_result_t *result)
{
    if (!geo || !result) return -1;

    memset(result, 0, sizeof(emc_routing_result_t));
    double w = geo->trace_width_m;
    double h = geo->dielectric_height_m;
    double er = geo->dielectric_er;
    double s = geo->spacing_m;

    /* Effective dielectric constant (Schneider/Microstrip) */
    double er_eff;
    if (w / h <= 1.0) {
        er_eff = (er + 1.0) / 2.0 +
                 (er - 1.0) / 2.0 *
                 (1.0 / sqrt(1.0 + 12.0 * h / w) +
                  0.04 * (1.0 - w / h) * (1.0 - w / h));
    } else {
        er_eff = (er + 1.0) / 2.0 +
                 (er - 1.0) / 2.0 /
                 sqrt(1.0 + 12.0 * h / w);
    }
    result->effective_er = er_eff;

    /* Characteristic impedance (IPC-2141 microstrip) */
    double z0;
    if (w / h <= 1.0) {
        z0 = (ETA0 / (2.0 * M_PI * sqrt(2.0 * (er + 1.0)))) *
             log(8.0 * h / w + w / (4.0 * h));
    } else {
        z0 = ETA0 / (sqrt(er_eff) *
             (w / h + 1.393 + 0.667 * log(w / h + 1.444)));
    }
    result->single_ended_z0_ohm = z0;

    /* Propagation delay */
    result->propagation_delay_ps_per_mm =
        sqrt(er_eff) / C0 * 1e12 * 1e-3;

    /* Differential impedance (simplified edge-coupled model) */
    if (geo->mode == EMC_ROUTE_DIFFERENTIAL && s > 0.0) {
        /* Coupling coefficient estimate */
        double k = exp(-1.2 * s / h);
        if (k > 0.95) k = 0.95;
        result->coupling_coefficient = k;

        result->odd_mode_z0_ohm = z0 * sqrt((1.0 - k) / (1.0 + k));
        result->even_mode_z0_ohm = z0 * sqrt((1.0 + k) / (1.0 - k));
        result->differential_z0_ohm = 2.0 * result->odd_mode_z0_ohm;
    }

    /* Attenuation (dielectric loss dominant at high freq) */
    result->attenuation_db_per_mm = 0.0;  /* negligible for short traces */

    return 0;
}

/* ================================================================
 * L2-L4: 3W Rule Spacing
 *
 * The 3W rule is the most widely-used EMC routing guideline.
 * It states that edge-to-edge spacing between parallel traces
 * should be at least 3x the trace width to limit crosstalk.
 *
 * This rule is empirical but validated by extensive measurement.
 * It applies to microstrip configurations. Stripline (symmetric)
 * has inherently lower crosstalk due to TEM propagation.
 *
 * Reference: Montrose, Ch.4; Bogatin, Ch.10
 * Complexity: O(1)
 * ================================================================ */

double emc_three_w_spacing(double trace_width_m)
{
    if (trace_width_m <= 0.0) return -1.0;
    return 3.0 * trace_width_m;
}

double emc_crosstalk_spacing(double trace_width_m,
                               double height_to_plane_m,
                               double target_xtalk_db,
                               double coupling_length_m,
                               double rise_time_s,
                               int is_stripline)
{
    if (trace_width_m <= 0.0 || height_to_plane_m <= 0.0 ||
        target_xtalk_db >= 0.0 || coupling_length_m <= 0.0 ||
        rise_time_s <= 0.0) return -1.0;

    double er = 4.2;  /* Typical FR-4 */
    double vp = C0 / sqrt(er);

    /* Critical length for transmission line effects */
    double t_rise_equiv = rise_time_s / 3.0;  /* Rule of thumb */
    double crit_len = vp * t_rise_equiv / 2.0;

    /* Coupling factor K for microstrip vs stripline */
    double k_base = is_stripline ? 0.15 : 0.35;

    /* Length factor: longer coupling -> more crosstalk */
    double len_factor = fmin(coupling_length_m / crit_len, 1.0);

    /* Solve for spacing:
     * NEXT_dB = 20*log10(k_base / (1 + (s/h)^2) * len_factor)
     * s = h * sqrt(k_base * len_factor * 10^(-NEXT_dB/20) - 1)
     */
    double xtalk_linear = pow(10.0, target_xtalk_db / 20.0);
    double inner = k_base * len_factor / xtalk_linear - 1.0;

    if (inner <= 0.0) {
        /* Target crosstalk level is unachievable with this geometry */
        return 5.0 * trace_width_m;  /* return conservative spacing */
    }

    double spacing = height_to_plane_m * sqrt(inner);

    /* Enforce minimum = trace width */
    if (spacing < trace_width_m) spacing = trace_width_m;

    return spacing;
}

/* ================================================================
 * L2-L4: 20H Rule for Board Edge Radiation Control
 *
 * The 20H rule states that the power plane edge should be pulled
 * back from the ground plane edge by a distance of 20 times the
 * dielectric thickness between them.
 *
 * Physics: The fringing electric field at the board edge couples
 * to free space. Pulling back the power plane moves the fringe
 * field away from the board edge, reducing radiation.
 *
 * Reference: Montrose, Ch.3 "Bypassing and Decoupling"
 * Complexity: O(1)
 * ================================================================ */

double emc_20h_pullback(double dielectric_thickness_m, double h_multiplier)
{
    if (dielectric_thickness_m <= 0.0 || h_multiplier < 0.0) return -1.0;
    return h_multiplier * dielectric_thickness_m;
}

double emc_20h_radiation_reduction_db(double h_multiplier)
{
    if (h_multiplier < 0.0) return -1.0;

    /* Empirical model from Montrose (Fig.3-24):
     * Reduction ~ 70% at 20H, ~80% at 30H with diminishing returns */
    double effectiveness = 1.0 - exp(-0.06 * h_multiplier);

    /* Convert to dB of reduction */
    if (effectiveness >= 1.0) return 40.0;  /* Cap at 40 dB */
    if (effectiveness <= 0.0) return 0.0;

    double reduction_db = -20.0 * log10(1.0 - effectiveness);
    return fmin(reduction_db, 40.0);
}

/* ================================================================
 * L3-L4: Via Stub Resonance
 *
 * A via stub is the portion of the via barrel that extends beyond
 * the signal layer to an unused layer. It behaves as a quarter-wave
 * open stub, creating a notch at:
 *
 *   f_notch = c0 / (4 * L_stub * sqrt(er_eff))
 *
 * Reference: Johnson & Graham, "High-Speed Signal Propagation", Ch.7
 * Complexity: O(1)
 * ================================================================ */

double emc_max_via_stub(double bandwidth_3db_hz, double er_eff)
{
    if (bandwidth_3db_hz <= 0.0 || er_eff < 1.0) return -1.0;

    /* Ensure notch is > 1.5x the bandwidth for margin */
    double f_notch_min = 1.5 * bandwidth_3db_hz;
    double vp = C0 / sqrt(er_eff);

    /* f_notch = vp / (4 * L_stub) => L_stub = vp / (4 * f_notch) */
    return vp / (4.0 * f_notch_min);
}

/* ================================================================
 * L3-L4: Bend Analysis
 *
 * Right-angle bends create impedance discontinuities because
 * the trace width is effectively wider at the corner.
 * Excess capacitance at the bend reduces Z0 locally.
 *
 * A 45-degree miter reduces excess capacitance by ~50%.
 * A curved bend (r > 3w) virtually eliminates the discontinuity.
 *
 * Reference: Johnson & Graham, Ch.9; Bogatin, Ch.7
 * Complexity: O(1)
 * ================================================================ */

int emc_bend_init(emc_bend_t *bend, double angle_deg,
                   emc_bend_type_t style, double trace_width_m)
{
    if (!bend || angle_deg <= 0.0 || angle_deg > 180.0 ||
        trace_width_m <= 0.0) return -1;

    memset(bend, 0, sizeof(emc_bend_t));
    bend->bend_angle_deg = angle_deg;
    bend->style = style;
    bend->trace_width_m = trace_width_m;

    switch (style) {
    case EMC_BEND_90_SHARP:
        bend->miter_fraction = 0.0;
        break;
    case EMC_BEND_90_MITERED:
        bend->miter_fraction = 0.5;  /* 45-degree miter */
        break;
    case EMC_BEND_45_MITERED:
        bend->miter_fraction = 0.7;
        break;
    case EMC_BEND_CURVED:
        bend->miter_fraction = 1.0;
        bend->radius_m = 3.0 * trace_width_m;
        break;
    case EMC_BEND_SERPENTINE:
        bend->miter_fraction = 0.5;
        break;
    }

    return 0;
}

double emc_bend_reflection_coefficient(const emc_bend_t *bend,
                                         double frequency_hz,
                                         double er_eff)
{
    if (!bend || frequency_hz < 0.0 || er_eff < 1.0) return -1.0;

    /* Excess capacitance at bend (empirical, per Johnson & Graham) */
    double c_excess = emc_bend_excess_capacitance(bend, er_eff);
    if (c_excess <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * frequency_hz;

    /* Reflection: Gamma ~ omega * C_excess * Z0 / 2 */
    double z0 = 50.0;  /* assumed characteristic impedance */
    double gamma = omega * c_excess * 1e-15 * z0 / 2.0;

    if (gamma > 1.0) gamma = 1.0;
    return gamma;
}

double emc_bend_excess_capacitance(const emc_bend_t *bend,
                                     double er_eff)
{
    if (!bend || er_eff < 1.0) return -1.0;

    double w = bend->trace_width_m;
    double angle = bend->bend_angle_deg * M_PI / 180.0;

    /* Base excess capacitance for sharp 90-degree bend (Johnson, Ch.9) */
    double c_base_ff = 4.0 * EPS0 * er_eff * w * 1e15;  /* fF */

    /* Miter correction factor */
    double miter_correction;
    switch (bend->style) {
    case EMC_BEND_90_SHARP:
        miter_correction = 1.0;
        break;
    case EMC_BEND_90_MITERED:
        miter_correction = 0.5;
        break;
    case EMC_BEND_45_MITERED:
        miter_correction = 0.3;
        break;
    case EMC_BEND_CURVED:
        miter_correction = 0.1;
        break;
    case EMC_BEND_SERPENTINE:
        miter_correction = 0.6;
        break;
    default:
        miter_correction = 1.0;
    }

    /* Angle scaling: C ~ sin(angle/2) */
    double angle_factor = sin(angle / 2.0);

    return c_base_ff * miter_correction * angle_factor;
}

double emc_optimal_miter_fraction(double bend_angle_deg)
{
    /* For a 90-degree bend, the optimal miter fraction is ~0.535
     * (the point where impedance compensation is best).
     * For other angles, scale proportionally. */
    if (bend_angle_deg <= 0.0 || bend_angle_deg > 180.0) return -1.0;

    if (bend_angle_deg <= 45.0) return 0.3;
    if (bend_angle_deg <= 90.0) return 0.535;
    return 0.6;
}

/* ================================================================
 * L4-L5: Length Matching
 *
 * For parallel buses (DDR, PCIe), all signals in a group must
 * arrive at the receiver within a tight timing window.
 * Length matching ensures this by equalizing trace lengths.
 *
 * Delay matching tolerance is a fraction of the bit period:
 *   t_mismatch_max < bit_period * timing_budget
 *
 * Reference: Bogatin, Ch.9; Hall, Hall & McCall, Ch.8
 * Complexity: O(1)
 * ================================================================ */

int emc_length_match_init(emc_length_match_t *lm,
                           double target_length_mm,
                           double delay_ps_per_mm,
                           double mismatch_tolerance_ps)
{
    if (!lm || target_length_mm <= 0.0 || delay_ps_per_mm <= 0.0 ||
        mismatch_tolerance_ps < 0.0) return -1;

    memset(lm, 0, sizeof(emc_length_match_t));
    lm->target_length_mm = target_length_mm;
    lm->propagation_delay_ps_per_mm = delay_ps_per_mm;
    lm->delay_mismatch_ps = mismatch_tolerance_ps;
    lm->style = EMC_LEN_MATCH_SERPENTINE;

    return 0;
}

int emc_serpentine_design(emc_length_match_t *lm,
                           double available_space_mm,
                           double trace_width_m,
                           double min_spacing_m)
{
    if (!lm || available_space_mm <= 0.0 || trace_width_m <= 0.0 ||
        min_spacing_m <= 0.0) return -1;

    /* Serpentine geometry:
     * Each "accordion" segment adds 2*A of length (up and back)
     * where A = amplitude. The segment pitch = 2*A / tan(angle).
     *
     * Min pitch constrained by trace width + spacing.
     */

    double needed_extra = lm->length_mismatch_mm;
    if (needed_extra <= 0.0) {
        lm->num_serpentine_segments = 0;
        return 0;
    }

    /* Choose amplitude: use ~3x trace width for good signal quality */
    double amplitude = 3.0 * trace_width_m;
    double min_pitch = 2.0 * (trace_width_m + min_spacing_m);

    /* Each segment provides 2*amplitude of extra length */
    double extra_per_segment = 2.0 * amplitude;
    int n_segments = (int)ceil(needed_extra / extra_per_segment);

    /* Check if it fits in available space */
    double total_pitch_needed = n_segments * min_pitch;
    if (total_pitch_needed > available_space_mm) {
        /* Reduce amplitude to fit */
        amplitude = needed_extra / (2.0 * n_segments);
        if (amplitude < trace_width_m * 2.0) {
            /* Increase number of segments */
            n_segments = (int)ceil(needed_extra / (2.0 * trace_width_m * 2.0));
            amplitude = needed_extra / (2.0 * n_segments);
        }
    }

    lm->serpentine_amplitude_mm = amplitude;
    lm->serpentine_pitch_mm = min_pitch;
    lm->num_serpentine_segments = n_segments;

    return 0;
}

double emc_length_to_delay(double length_mm, double er_eff)
{
    if (length_mm < 0.0 || er_eff < 1.0) return -1.0;
    return length_mm * sqrt(er_eff) * 1e9 / C0;
}

double emc_delay_to_length(double delay_ps, double er_eff)
{
    if (delay_ps < 0.0 || er_eff < 1.0) return -1.0;
    return delay_ps * 1e-12 * C0 / sqrt(er_eff) * 1e3;
}

double emc_max_length_mismatch(double bit_period_ps,
                                double timing_budget_fraction)
{
    if (bit_period_ps <= 0.0 || timing_budget_fraction <= 0.0 ||
        timing_budget_fraction > 1.0) return -1.0;

    /* Mismatch in ps = bit_period * fraction */
    double max_mismatch_ps = bit_period_ps * timing_budget_fraction;

    /* Convert to length using FR-4 propagation delay (~6.67 ps/mm) */
    double delay_ps_per_mm = 6.67;  /* FR-4 microstrip */
    return max_mismatch_ps / delay_ps_per_mm;
}

/* ================================================================
 * L5-L6: Layer Transition Management
 *
 * When a signal changes layers, the return current must also
 * find a path between the reference planes. Without nearby
 * ground vias, the return current takes a long detour,
 * creating a large loop that radiates EMI.
 *
 * Reference: Hall, Hall & McCall, Ch.6; Bogatin, Ch.8
 * Complexity: O(1)
 * ================================================================ */

double emc_layer_transition_inductance(const emc_routing_geometry_t *geo,
                                         int layer1_ref_plane_type,
                                         int layer2_ref_plane_type,
                                         double board_thickness_m)
{
    if (!geo || board_thickness_m <= 0.0) return -1.0;

    /* Same reference plane -> minimal penalty */
    if (layer1_ref_plane_type == layer2_ref_plane_type)
        return geo->dielectric_height_m * MU0 / geo->trace_width_m * 0.1;

    /* Different reference planes -> large penalty */
    double l_per_mm = MU0 * board_thickness_m /
                      (2.0 * M_PI * geo->trace_width_m);

    return l_per_mm * board_thickness_m * 1e3;
}

int emc_return_path_vias(double barrel_length_m,
                          double signal_via_radius_m,
                          double return_via_distance_m,
                          double max_frequency_hz)
{
    if (barrel_length_m <= 0.0 || signal_via_radius_m <= 0.0 ||
        return_via_distance_m <= 0.0 || max_frequency_hz <= 0.0) return -1;

    /* Inductance of a single return via */
    double l_single = (MU0 * barrel_length_m / (2.0 * M_PI)) *
                      log(return_via_distance_m / signal_via_radius_m);

    /* Target inductance for lambda/20 at max_freq */
    double lambda = C0 / (max_frequency_hz * sqrt(4.2));
    double z_target = 50.0;  /* characteristic impedance */
    double l_target = z_target * lambda / (C0 * 20.0);

    int n_vias = (int)ceil(l_single / l_target);
    if (n_vias < 1) n_vias = 1;
    if (n_vias > 8) n_vias = 8;  /* Practical limit */

    return n_vias;
}

/* ================================================================
 * L6: Signal Quality Assessment
 *
 * Estimates signal quality metrics based on key parameters.
 * Uses simplified models based on insertion loss, return loss,
 * and crosstalk contributions.
 *
 * Reference: Bogatin, Ch.12 "Channel Analysis";
 *   PCI Express Base Specification, Rev 4.0
 * Complexity: O(1)
 * ================================================================ */

int emc_signal_quality_assess(double bit_rate_gbps,
                               double insertion_loss_db,
                               double return_loss_db,
                               double crosstalk_db,
                               double jitter_rms_ps,
                               emc_signal_quality_t *quality)
{
    if (!quality || bit_rate_gbps <= 0.0) return -1;

    memset(quality, 0, sizeof(emc_signal_quality_t));

    double bit_period_ps = 1000.0 / bit_rate_gbps;
    quality->bandwidth_ghz = bit_rate_gbps * 0.5;  /* NRZ bandwidth */

    /* Eye height: reduced by attenuation and reflections */
    double il_linear = pow(10.0, insertion_loss_db / 20.0);
    double rl_linear = pow(10.0, -fabs(return_loss_db) / 20.0);
    quality->eye_height_v = 1.0 * il_linear * (1.0 - rl_linear);

    /* Eye width: reduced by jitter and crosstalk */
    double xtalk_linear = pow(10.0, crosstalk_db / 20.0);
    double total_jitter_ps = jitter_rms_ps * 14.0 +  /* 14*sigma ~ BER 1e-12 */
                             bit_period_ps * xtalk_linear * 0.1;
    quality->eye_width_ps = bit_period_ps - total_jitter_ps;
    if (quality->eye_width_ps < 0.0) quality->eye_width_ps = 0.0;

    quality->jitter_rms_ps = jitter_rms_ps;
    quality->crosstalk_mv = xtalk_linear * 1000.0;

    /* Eye is "open" if height > 30% and width > 50% of ideal */
    quality->is_open = (quality->eye_height_v > 0.3 &&
                        quality->eye_width_ps > 0.5 * bit_period_ps);

    return 0;
}

double emc_routing_quality_score(const emc_routing_geometry_t *geo,
                                  const emc_routing_result_t *result)
{
    if (!geo || !result) return 0.0;

    double score = 0.0;

    /* Impedance control (35 pts): target 50 ohm +/- 10% */
    double z0 = result->single_ended_z0_ohm;
    if (z0 >= 45.0 && z0 <= 55.0) score += 35.0;
    else if (z0 >= 40.0 && z0 <= 60.0) score += 25.0;
    else if (z0 > 0.0) score += 10.0;

    /* Coupling control (25 pts): low coupling = better */
    double k = result->coupling_coefficient;
    if (k <= 0.05) score += 25.0;
    else if (k <= 0.10) score += 18.0;
    else if (k <= 0.20) score += 10.0;

    /* Propagation delay (20 pts): low delay = better */
    double delay = result->propagation_delay_ps_per_mm;
    if (delay <= 6.0) score += 20.0;
    else if (delay <= 8.0) score += 15.0;
    else score += 5.0;

    /* Attenuation (20 pts) */
    double atten = result->attenuation_db_per_mm;
    if (atten <= 0.001) score += 20.0;
    else if (atten <= 0.01) score += 10.0;

    return fmin(score, 100.0);
}
