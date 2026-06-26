/*
 * emc_layout_shielding.h - PCB-Level Shielding and Containment
 *
 * Part of mini-electronic-info / mini-emc-signal-integrity / mini-pcb-layout
 *
 * Core Definitions (L1):
 *   - Shielding effectiveness (SE) in dB
 *   - Via fence / via stitch parameters (pitch, diameter, aspect ratio)
 *   - Guard ring types (driven guard, passive shield, AC-coupled)
 *   - Cavity resonance mode indices (m,n)
 *   - Edge plating / castellated holes
 *
 * Core Concepts (L2):
 *   - Cavity resonance suppression via via fences
 *   - Board-edge shielding: edge plating, via stitching
 *   - Guard rings around sensitive analog nodes
 *   - Shield can / RF shield design
 *   - Slot antenna mitigation in ground pours
 *
 * Mathematical Structures (L3):
 *   - Cavity perturbation theory
 *   - Periodic structure (via fence) bandgap analysis
 *   - Slot antenna radiation model
 *   - Bethe's small aperture coupling theory
 *
 * Fundamental Laws (L4):
 *   - Shielding effectiveness: SE_dB = R_dB + A_dB + B_dB
 *     (Reflection + Absorption + Multiple-reflection losses)
 *   - Bethe's aperture theory: SE_aperture = 20*log10(lambda/(2*L_max))
 *   - Via fence bandgap condition: pitch < lambda/2 at f_max
 *   - Cavity resonance: f_mn = c0/(2*sqrt(er))*sqrt((m/a)^2+(n/b)^2)
 *   - Skin depth: delta = sqrt(rho/(pi*f*mu0))
 *
 * References:
 *   - Paul, "Introduction to EMC", Ch.8 "Shielding"
 *   - Ott, "Electromagnetic Compatibility Engineering", Ch.6
 *   - Kimmel & Gerke, "EMC Design Guidelines", IEEE 1995
 *   - Armstrong, "PCB Design for RF Immunity", EDN 2010
 *   - Bethe, "Theory of Diffraction by Small Holes", Phys. Rev. 1944
 */

#ifndef EMC_LAYOUT_SHIELDING_H
#define EMC_LAYOUT_SHIELDING_H

#include <stddef.h>

/* ================================================================
 * L1: Core Definitions - Shielding Parameters
 * ================================================================ */

typedef enum {
    EMC_SHIELD_METAL_CAN   = 0,
    EMC_SHIELD_CONDUCTIVE_FOAM = 1,
    EMC_SHIELD_ABSORBER    = 2,
    EMC_SHIELD_VIA_FENCE   = 3,
    EMC_SHIELD_EDGE_PLATING = 4
} emc_shield_type_t;

typedef enum {
    EMC_GUARD_PASSIVE      = 0,
    EMC_GUARD_DRIVEN       = 1,
    EMC_GUARD_AC_COUPLED   = 2
} emc_guard_type_t;

typedef struct {
    emc_shield_type_t type;
    double width_mm;
    double height_mm;
    double thickness_mm;
    double conductivity_s_per_m;
    double permeability;
    double pos_x_mm;
    double pos_y_mm;
} emc_shield_can_t;

typedef struct {
    double via_diameter_mm;
    double via_pitch_mm;
    double fence_length_mm;
    int num_vias;
    double trace_width_m;
    double dielectric_height_m;
    double er_eff;
    double max_frequency_hz;
} emc_via_fence_t;

typedef struct {
    emc_guard_type_t type;
    double ring_width_mm;
    double ring_inner_radius_mm;
    double ring_outer_radius_mm;
    double ring_to_ground_impedance_ohm;
    int is_continuous;
} emc_guard_ring_t;

typedef struct {
    double board_width_mm;
    double board_height_mm;
    double board_thickness_mm;
    double er_substrate;
    double er_coating;
    double plane_separation_mm;
} emc_cavity_t;

typedef struct {
    double shielding_effectiveness_db;
    double reflection_loss_db;
    double absorption_loss_db;
    double aperture_loss_db;
    double total_se_db;
    int passes_class_a;
    int passes_class_b;
} emc_shielding_result_t;

/* ================================================================
 * L2-L4: Shielding Effectiveness Calculations
 * ================================================================ */

int emc_shield_can_init(emc_shield_can_t *can,
                         double width_mm, double height_mm,
                         double thickness_mm,
                         double conductivity_s_per_m);

double emc_shielding_reflection_loss(double conductivity_s_per_m,
                                       double permeability,
                                       double frequency_hz,
                                       double distance_m);

double emc_shielding_absorption_loss(double thickness_m,
                                       double conductivity_s_per_m,
                                       double permeability,
                                       double frequency_hz);

double emc_shielding_effectiveness(const emc_shield_can_t *can,
                                     double frequency_hz,
                                     double distance_m,
                                     emc_shielding_result_t *result);

/**
 * Compute shielding effectiveness of a via fence.
 *
 * A row of closely-spaced vias acts as an approximate conducting
 * wall. The shielding effectiveness depends on:
 *   - Via spacing (pitch): must be < lambda/4 at f_max
 *   - Via diameter: larger = better connectivity
 *   - Number of vias: more = lower effective impedance
 *
 * For pitch < lambda/10:
 *   SE_dB ~ 20*log10(pi * pitch / (2 * via_diameter))
 *         + 20*log10(lambda / (2 * pitch))
 *
 * This is an approximation based on periodic structure theory.
 *
 * Reference: Kimmel & Gerke, "Via Fence EMC Design", 1995;
 *   Wu et al., "Via Fence for EMI Suppression", IEEE EMC 2013
 * Complexity: O(1)
 *
 * @param fence: Via fence parameters
 * @param frequency_hz: Frequency of interest (Hz)
 * @return Shielding effectiveness in dB (positive = attenuation)
 */
double emc_via_fence_se(const emc_via_fence_t *fence,
                          double frequency_hz);

int emc_via_fence_design(emc_via_fence_t *fence,
                           double fence_length_mm,
                           double max_frequency_hz,
                           double er_eff);

double emc_via_fence_bandgap_start(const emc_via_fence_t *fence);

/* ================================================================
 * L3-L4: Cavity Resonance Analysis
 * ================================================================ */

int emc_cavity_resonance_frequencies(const emc_cavity_t *cavity,
                                       int max_mode,
                                       double *frequencies_hz,
                                       int max_freqs);

double emc_cavity_q_factor(const emc_cavity_t *cavity,
                             int mode_m, int mode_n,
                             double frequency_hz);

int emc_cavity_suppress_resonance(const emc_cavity_t *cavity,
                                    double target_freq_hz,
                                    double *absorber_positions_mm,
                                    int max_positions);

/* ================================================================
 * L4-L5: Aperture and Slot Analysis
 * ================================================================ */

double emc_aperture_se(double max_aperture_dimension_m,
                         double frequency_hz);

double emc_max_aperture_for_se(double target_se_db,
                                 double frequency_hz);

double emc_slot_antenna_resonance(double slot_length_m,
                                    double er_eff);

/* ================================================================
 * L5-L6: Guard Ring Design
 * ================================================================ */

int emc_guard_ring_init(emc_guard_ring_t *ring,
                         emc_guard_type_t type,
                         double inner_radius_mm,
                         double ring_width_mm);

double emc_guard_ring_effectiveness(const emc_guard_ring_t *ring,
                                      double frequency_hz,
                                      double aggressor_voltage_v);

double emc_driven_guard_bandwidth(double opamp_gbw_hz,
                                    double guard_capacitance_pf);

/**
 * Compute the required edge stitching via pitch for board-edge shielding.
 *
 * Board edges are a common source of radiated EMI because fringing
 * fields from plane edges act as slot antennas. Edge stitching vias
 * suppress this radiation by shorting the fringing fields.
 *
 * Via pitch requirement (to suppress f < f_max):
 *   pitch < c0 / (4 * f_max * sqrt(er))
 *
 * This is the lambda/4 criterion applied to board perimeter.
 *
 * Reference: Montrose, Ch.8 "Board-Level Shielding";
 *   ARM, "System Design for EMC", App Note AN0003
 *
 * @param max_frequency_hz: Maximum frequency to suppress (Hz)
 * @param er: Board dielectric constant
 * @return Maximum via pitch in mm
 */
double emc_edge_stitching_pitch(double max_frequency_hz, double er);

int emc_edge_stitching_via_count(double board_perimeter_mm,
                                   double max_frequency_hz,
                                   double er);

double emc_edge_plating_se(double board_thickness_mm,
                             double conductivity_s_per_m,
                             double frequency_hz);

double emc_shielding_quality_score(const emc_shielding_result_t *result);

#endif /* EMC_LAYOUT_SHIELDING_H */