/*
 * emc_layout_shielding.c - PCB Shielding and Containment Implementation
 *
 * Implements shielding effectiveness calculations, via fence design,
 * cavity resonance analysis, aperture theory, and guard ring design.
 *
 * Knowledge coverage:
 *   L1: Shielding types, SE, guard ring parameters
 *   L2: Via fence, board-edge shielding, shield can design
 *   L3: Cavity resonance modes, periodic structure bandgap
 *   L4: Bethe aperture theory, skin depth, shielding theory
 *   L5: Via fence optimization, cavity resonance suppression
 *   L6: Multi-region shielding strategies
 */

#include "emc_layout_shielding.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#define C0          299792458.0
#define MU0         1.25663706212e-6
#define EPS0        8.8541878128e-12
#define ETA0        376.730313668
#define CU_SIGMA    5.8e7

/* ================================================================
 * L2: Shield Can Initialization
 * ================================================================ */

int emc_shield_can_init(emc_shield_can_t *can,
                         double width_mm, double height_mm,
                         double thickness_mm,
                         double conductivity_s_per_m)
{
    if (!can || width_mm <= 0.0 || height_mm <= 0.0 ||
        thickness_mm <= 0.0 || conductivity_s_per_m <= 0.0) return -1;

    memset(can, 0, sizeof(emc_shield_can_t));
    can->type = EMC_SHIELD_METAL_CAN;
    can->width_mm = width_mm;
    can->height_mm = height_mm;
    can->thickness_mm = thickness_mm;
    can->conductivity_s_per_m = conductivity_s_per_m;
    can->permeability = 1.0;  /* Non-magnetic (copper, aluminum) */

    return 0;
}

/* ================================================================
 * L2-L4: Shielding Effectiveness
 *
 * Shielding Effectiveness (SE) = R_dB + A_dB + B_dB
 * where:
 *   R = Reflection loss (Z_wave mismatch at air-shield interface)
 *   A = Absorption loss (exponential decay inside shield)
 *   B = Multiple-reflection correction (important for thin shields)
 *
 * For metal shields at high frequencies, R dominates.
 * For thick shields at low frequencies, A dominates.
 * B is negligible when A > 10 dB.
 *
 * Reference: Paul, Ch.8 "Shielding"; Ott, Ch.6
 * Complexity: O(1)
 * ================================================================ */

double emc_shielding_reflection_loss(double conductivity_s_per_m,
                                       double permeability,
                                       double frequency_hz,
                                       double distance_m)
{
    if (conductivity_s_per_m <= 0.0 || permeability <= 0.0 ||
        frequency_hz <= 0.0 || distance_m <= 0.0) return -1.0;

    /* Wave impedance of the shield material */
    double omega = 2.0 * M_PI * frequency_hz;

    /* Shield impedance (same as intrinsic impedance of conductor) */
    double z_shield = sqrt(omega * MU0 * permeability /
                            conductivity_s_per_m);

    /* For near-field (distance < lambda/2pi): wave impedance depends
     * on source type. For far-field: Z_wave = ETA0 = 377 Ohm.
     * Using far-field approximation for simplicity. */
    double z_wave = ETA0;

    /* Reflection loss: R = 20*log10(|Z_wave + Z_shield|^2/(4*Z_wave*Z_shield)) */
    double r_num = (z_wave + z_shield) * (z_wave + z_shield);
    double r_den = 4.0 * z_wave * z_shield;
    double r_db = 20.0 * log10(r_num / r_den);

    return r_db;
}

double emc_shielding_absorption_loss(double thickness_m,
                                       double conductivity_s_per_m,
                                       double permeability,
                                       double frequency_hz)
{
    if (thickness_m <= 0.0 || conductivity_s_per_m <= 0.0 ||
        permeability <= 0.0 || frequency_hz <= 0.0) return -1.0;

    double omega = 2.0 * M_PI * frequency_hz;
    double skin_depth = sqrt(2.0 / (omega * MU0 * permeability *
                                     conductivity_s_per_m));

    /* A_dB = 8.686 * t / delta */
    double a_db = 8.686 * thickness_m / skin_depth;

    return a_db;
}

double emc_shielding_effectiveness(const emc_shield_can_t *can,
                                     double frequency_hz,
                                     double distance_m,
                                     emc_shielding_result_t *result)
{
    if (!can || frequency_hz <= 0.0 || distance_m <= 0.0) return -1.0;

    memset(result, 0, sizeof(emc_shielding_result_t));

    double t = can->thickness_mm * 1e-3;
    double sigma = can->conductivity_s_per_m;
    double mu = can->permeability;

    result->reflection_loss_db = emc_shielding_reflection_loss(
        sigma, mu, frequency_hz, distance_m);
    result->absorption_loss_db = emc_shielding_absorption_loss(
        t, sigma, mu, frequency_hz);
    result->aperture_loss_db = 0.0;  /* No apertures in solid can */

    /* Total SE */
    double se_db = result->reflection_loss_db +
                   result->absorption_loss_db;
    if (result->absorption_loss_db > 10.0) {
        /* Multiple reflection correction negligible */
    } else {
        /* B_dB correction for thin shields */
        double b_db = 20.0 * log10(fabs(1.0 -
            exp(-2.0 * result->absorption_loss_db / 8.686)));
        se_db += b_db;
    }

    result->total_se_db = se_db;
    result->shielding_effectiveness_db = se_db;

    /* Pass/fail against typical EMC limits */
    result->passes_class_a = (se_db >= 30.0);  /* Industrial */
    result->passes_class_b = (se_db >= 40.0);  /* Residential */

    return se_db;
}

/* ================================================================
 * L3-L4: Via Fence Design
 *
 * A row of closely-spaced vias creates an approximate conducting wall.
 * This is used to suppress cavity resonances and isolate noisy
 * regions on a PCB. The via fence acts as a periodic structure
 * with a bandgap that suppresses propagation below the cutoff.
 *
 * Bandgap start frequency:
 *   f_bg ~ c0 / (4 * pitch * sqrt(er_eff))
 *
 * For effective suppression at frequency f, pitch < c0/(4*f*sqrt(er))
 *
 * Reference: Wu et al., "Via Fence for EMI Suppression", IEEE EMC 2013
 *   Kimmel & Gerke, "Via Fence EMC Design Guidelines", 1995
 * Complexity: O(1)
 * ================================================================ */

double emc_via_fence_se(const emc_via_fence_t *fence,
                          double frequency_hz)
{
    if (!fence || frequency_hz <= 0.0) return -1.0;

    double lambda = C0 / (frequency_hz * sqrt(fence->er_eff));
    double pitch_m = fence->via_pitch_mm * 1e-3;
    double via_d_m = fence->via_diameter_mm * 1e-3;

    /* First term: aperture effect (Bethe theory) */
    double se_aperture = 20.0 * log10(lambda / (2.0 * pitch_m));

    /* Second term: effective wall per via */
    double fill_ratio = via_d_m / pitch_m;
    if (fill_ratio > 1.0) fill_ratio = 1.0;
    double se_fill = 20.0 * log10(1.0 / (1.0 - fill_ratio + 0.01));

    /* Number of vias enhancement: each additional via in the
     * direction of propagation adds ~3 dB */
    double n_factor = sqrt((double)fence->num_vias);
    double se_multi = 20.0 * log10(n_factor);

    double se_total = se_aperture + se_fill * 0.5 + se_multi;
    if (se_total < 0.0) se_total = 0.0;

    return se_total;
}

int emc_via_fence_design(emc_via_fence_t *fence,
                           double fence_length_mm,
                           double max_frequency_hz,
                           double er_eff)
{
    if (!fence || fence_length_mm <= 0.0 ||
        max_frequency_hz <= 0.0 || er_eff < 1.0) return -1;

    memset(fence, 0, sizeof(emc_via_fence_t));
    fence->fence_length_mm = fence_length_mm;
    fence->max_frequency_hz = max_frequency_hz;
    fence->er_eff = er_eff;

    /* Via pitch = lambda/8 at max frequency for good suppression */
    double lambda = C0 / (max_frequency_hz * sqrt(er_eff));
    double max_pitch_m = lambda / 8.0;
    fence->via_pitch_mm = max_pitch_m * 1000.0;

    /* Typical via diameter = 0.3 mm */
    fence->via_diameter_mm = 0.3;

    /* Number of vias */
    fence->num_vias = (int)(fence_length_mm / fence->via_pitch_mm) + 1;
    if (fence->num_vias < 2) fence->num_vias = 2;

    return 0;
}

double emc_via_fence_bandgap_start(const emc_via_fence_t *fence)
{
    if (!fence || fence->via_pitch_mm <= 0.0 ||
        fence->er_eff < 1.0) return -1.0;

    double pitch_m = fence->via_pitch_mm * 1e-3;
    return C0 / (4.0 * pitch_m * sqrt(fence->er_eff));
}

/* ================================================================
 * L3-L4: Cavity Resonance Analysis
 *
 * A rectangular PCB cavity (power-ground plane pair) supports
 * TM_mn resonant modes. At resonance, the impedance between
 * planes becomes very high, causing:
 *   1. Power integrity problems (high Z at IC)
 *   2. EMI radiation from board edges (slot antenna effect)
 *
 * Mitigation: decoupling capacitors placed at field antinodes,
 * resistive terminations at board edges, via fences.
 *
 * Reference: Lei et al., "Power Distribution Network Design", Ch.3
 * Complexity: O(max_mode^2)
 * ================================================================ */

int emc_cavity_resonance_frequencies(const emc_cavity_t *cavity,
                                       int max_mode,
                                       double *frequencies_hz,
                                       int max_freqs)
{
    if (!cavity || !frequencies_hz || max_mode < 0 || max_freqs < 1)
        return -1;

    double a = cavity->board_width_mm * 1e-3;
    double b = cavity->board_height_mm * 1e-3;
    double er = cavity->er_substrate;
    double v = C0 / sqrt(er);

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

double emc_cavity_q_factor(const emc_cavity_t *cavity,
                             int mode_m, int mode_n,
                             double frequency_hz)
{
    if (!cavity || mode_m < 0 || mode_n < 0 || frequency_hz <= 0.0)
        return -1.0;

    /* Q factor = 1 / tan_delta for low-loss dielectric */
    double tan_d = 0.02;  /* FR-4 typical */
    double q_dielectric = 1.0 / tan_d;

    /* Conductor loss contribution */
    double skin_depth = sqrt(2.0 / (2.0 * M_PI * frequency_hz *
                                     MU0 * CU_SIGMA));
    double q_conductor = cavity->plane_separation_mm * 1e-3 / skin_depth;

    /* Total Q: parallel combination */
    double q_total = 1.0 / (1.0 / q_dielectric + 1.0 / q_conductor);

    return q_total;
}

int emc_cavity_suppress_resonance(const emc_cavity_t *cavity,
                                    double target_freq_hz,
                                    double *absorber_positions_mm,
                                    int max_positions)
{
    if (!cavity || target_freq_hz <= 0.0 || !absorber_positions_mm ||
        max_positions < 2) return -1;

    /* Find the dominant mode at target frequency */
    double a = cavity->board_width_mm;
    double b = cavity->board_height_mm;
    double er = cavity->er_substrate;
    double v_mm_per_s = C0 / sqrt(er) * 1000.0;

    int best_m = 0, best_n = 0;
    double best_diff = 1e99;

    for (int m = 0; m <= 5; m++) {
        for (int n = 0; n <= 5; n++) {
            if (m == 0 && n == 0) continue;
            double f_mn = (v_mm_per_s / 2.0) *
                sqrt((m * m) / (a * a) + (n * n) / (b * b));
            double diff = fabs(f_mn - target_freq_hz);
            if (diff < best_diff) {
                best_diff = diff;
                best_m = m;
                best_n = n;
            }
        }
    }

    /* Place absorbers at E-field antinodes for this mode:
     * E-field peaks at positions (a*(2i+1)/(2m), b*(2j+1)/(2n))
     * For fundamental mode (1,0): peak at center (a/2)
     * For mode (0,1): peak at center (b/2) */

    int count = 0;
    if (best_m > 0 && count < max_positions) {
        for (int i = 0; i < best_m && count + 1 < max_positions; i++) {
            absorber_positions_mm[count++] = a * (2 * i + 1) / (2 * best_m);
        }
    }
    if (best_n > 0 && count < max_positions) {
        for (int j = 0; j < best_n && count + 1 < max_positions; j++) {
            absorber_positions_mm[count++] = b * (2 * j + 1) / (2 * best_n);
        }
    }
    if (count == 0 && max_positions >= 2) {
        absorber_positions_mm[0] = a / 2.0;
        absorber_positions_mm[1] = b / 2.0;
        count = 2;
    }

    return count;
}

/* ================================================================
 * L4: Bethe Aperture Theory
 *
 * A small aperture (hole) in a conducting shield allows
 * electromagnetic energy to pass through. The shielding
 * effectiveness of an aperture is:
 *
 *   SE_aperture = 20*log10(lambda / (2 * L_max))
 *
 * where L_max is the maximum linear dimension of the aperture.
 *
 * For multiple apertures: SE decreases by 10*log10(N).
 *
 * Reference: Bethe, "Theory of Diffraction by Small Holes",
 *   Physical Review, vol.66, 1944
 * Complexity: O(1)
 * ================================================================ */

double emc_aperture_se(double max_aperture_dimension_m,
                         double frequency_hz)
{
    if (max_aperture_dimension_m <= 0.0 || frequency_hz <= 0.0)
        return -1.0;

    double lambda = C0 / frequency_hz;

    /* Bethe's formula: SE = 20*log10(lambda/(2*L_max)) */
    double se_db = 20.0 * log10(lambda / (2.0 * max_aperture_dimension_m));

    return se_db;
}

double emc_max_aperture_for_se(double target_se_db,
                                 double frequency_hz)
{
    if (target_se_db <= 0.0 || frequency_hz <= 0.0) return -1.0;

    double lambda = C0 / frequency_hz;

    /* L_max = lambda / (2 * 10^(SE/20)) */
    double l_max = lambda / (2.0 * pow(10.0, target_se_db / 20.0));

    return l_max;
}

double emc_slot_antenna_resonance(double slot_length_m,
                                    double er_eff)
{
    if (slot_length_m <= 0.0 || er_eff < 1.0) return -1.0;

    /* Half-wave slot resonance:
     * f_res = c0 / (2 * L_slot * sqrt(er_eff)) */
    return C0 / (2.0 * slot_length_m * sqrt(er_eff));
}

/* ================================================================
 * L4-L5: Guard Ring Design
 *
 * Guard rings provide localized shielding for sensitive nodes
 * (e.g., op-amp summing junctions, ADC inputs). Three types:
 *   - Passive: grounded copper ring (E-field shield)
 *   - Driven: ring driven by buffer at same potential (bootstrapped)
 *   - AC-coupled: ring connected to ground via capacitor
 *
 * Effectiveness depends on ring width, continuity, and impedance
 * to ground. Driven guard is most effective (no leakage current).
 *
 * Reference: Ott, Ch.15 "PCB Layout for EMC";
 *   Kester, "Guard Rings for Op Amps", Analog Devices MT-069
 * Complexity: O(1)
 * ================================================================ */

int emc_guard_ring_init(emc_guard_ring_t *ring,
                         emc_guard_type_t type,
                         double inner_radius_mm,
                         double ring_width_mm)
{
    if (!ring || inner_radius_mm <= 0.0 || ring_width_mm <= 0.0)
        return -1;

    memset(ring, 0, sizeof(emc_guard_ring_t));
    ring->type = type;
    ring->ring_inner_radius_mm = inner_radius_mm;
    ring->ring_width_mm = ring_width_mm;
    ring->ring_outer_radius_mm = inner_radius_mm + ring_width_mm;
    ring->is_continuous = 1;
    ring->ring_to_ground_impedance_ohm = 0.01;  /* Solid ground plane */

    return 0;
}

double emc_guard_ring_effectiveness(const emc_guard_ring_t *ring,
                                      double frequency_hz,
                                      double aggressor_voltage_v)
{
    if (!ring || frequency_hz <= 0.0 || aggressor_voltage_v < 0.0)
        return -1.0;

    /* Capacitive coupling from aggressor to sensitive node
     * through a guard ring is attenuated by the ring's
     * impedance to ground. */

    /* Coupling capacitance estimate (parallel plate between
     * ring inner edge and sensitive node) */
    double h = 0.2e-3;  /* Typical dielectric height */
    double perimeter = 2.0 * M_PI * ring->ring_inner_radius_mm * 1e-3;
    double c_couple = EPS0 * 4.2 * perimeter * 35e-6 / h;

    double omega = 2.0 * M_PI * frequency_hz;
    double z_couple = 1.0 / (omega * c_couple + 1e-30);
    double z_ring = ring->ring_to_ground_impedance_ohm;

    /* Attenuation: the guard shunts coupled current to ground */
    double attenuation;
    if (ring->type == EMC_GUARD_DRIVEN) {
        /* Driven guard: near-perfect cancellation */
        attenuation = 60.0;  /* dB typical */
    } else if (ring->type == EMC_GUARD_AC_COUPLED) {
        /* AC-coupled: good at high frequency */
        attenuation = 20.0 * log10(1.0 + z_couple / z_ring);
    } else {
        /* Passive: depends on ground impedance */
        attenuation = 20.0 * log10(1.0 + z_couple / z_ring);
    }

    if (attenuation < 0.0) attenuation = 0.0;
    return attenuation;
}

double emc_driven_guard_bandwidth(double opamp_gbw_hz,
                                    double guard_capacitance_pf)
{
    if (opamp_gbw_hz <= 0.0 || guard_capacitance_pf < 0.0) return -1.0;

    /* The op-amp driving the guard must have sufficient bandwidth
     * to track the signal. The bandwidth is limited by the
     * capacitive load of the guard ring. */

    double c_load = guard_capacitance_pf * 1e-12;
    double r_out = 50.0;  /* Typical op-amp output impedance */

    /* Pole from output R and guard C */
    double f_pole = 1.0 / (2.0 * M_PI * r_out * c_load);

    /* Effective bandwidth: min of op-amp GBW and load pole */
    return fmin(opamp_gbw_hz, f_pole);
}

/* ================================================================
 * L5-L6: Edge Stitching
 *
 * Board-edge stitching vias suppress radiation from the board
 * perimeter by shorting fringing fields between planes.
 * The via pitch must be less than lambda/4 at the maximum
 * frequency of interest.
 *
 * Reference: Montrose, Ch.8; ARM App Note AN0003
 * Complexity: O(1)
 * ================================================================ */

double emc_edge_stitching_pitch(double max_frequency_hz, double er)
{
    if (max_frequency_hz <= 0.0 || er < 1.0) return -1.0;

    double lambda = C0 / (max_frequency_hz * sqrt(er));

    /* lambda/8 pitch for robust suppression */
    return (lambda / 8.0) * 1000.0;  /* mm */
}

int emc_edge_stitching_via_count(double board_perimeter_mm,
                                   double max_frequency_hz,
                                   double er)
{
    if (board_perimeter_mm <= 0.0 || max_frequency_hz <= 0.0 || er < 1.0)
        return -1;

    double pitch_mm = emc_edge_stitching_pitch(max_frequency_hz, er);
    if (pitch_mm <= 0.0) return -1;

    int count = (int)(board_perimeter_mm / pitch_mm) + 1;
    if (count < 4) count = 4;  /* At least one per corner */

    return count;
}

double emc_edge_plating_se(double board_thickness_mm,
                             double conductivity_s_per_m,
                             double frequency_hz)
{
    if (board_thickness_mm <= 0.0 || conductivity_s_per_m <= 0.0 ||
        frequency_hz <= 0.0) return -1.0;

    double t = board_thickness_mm * 1e-3;

    /* Edge plating is a narrow conductor on the board edge.
     * It acts as a loop antenna terminator. SE is limited
     * by the conductivity of the plated layer. */

    double skin_depth = sqrt(2.0 / (2.0 * M_PI * frequency_hz *
                                     MU0 * conductivity_s_per_m));
    double effective_t = fmin(t, skin_depth);

    /* Surface resistivity */
    double r_surface = 1.0 / (conductivity_s_per_m * effective_t);

    /* SE ~ 20*log10(ETA0 / (2 * R_surface)) */
    double se_db = 20.0 * log10(ETA0 / (2.0 * r_surface + 1e-9));

    if (se_db < 0.0) se_db = 0.0;
    return se_db;
}

double emc_shielding_quality_score(const emc_shielding_result_t *result)
{
    if (!result) return 0.0;

    double score = 0.0;

    /* Passes both Class A and B (40 pts) */
    if (result->passes_class_a && result->passes_class_b)
        score += 40.0;
    else if (result->passes_class_a)
        score += 20.0;

    /* Total SE magnitude (30 pts) */
    if (result->total_se_db >= 60.0) score += 30.0;
    else if (result->total_se_db >= 40.0) score += 20.0;
    else if (result->total_se_db >= 20.0) score += 10.0;

    /* Absorption dominance (20 pts): absorption > reflection = good */
    if (result->absorption_loss_db > result->reflection_loss_db)
        score += 20.0;
    else if (result->absorption_loss_db > 10.0)
        score += 10.0;

    /* Low aperture loss (10 pts) */
    if (result->aperture_loss_db < 3.0) score += 10.0;
    else if (result->aperture_loss_db < 10.0) score += 5.0;

    return fmin(score, 100.0);
}
