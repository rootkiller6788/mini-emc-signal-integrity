/*
 * emc_layout_routing.h - EMC Trace Routing Rules and Topology
 *
 * Part of mini-electronic-info / mini-emc-signal-integrity / mini-pcb-layout
 *
 * Core Definitions (L1):
 *   - 3W rule spacing, 20H rule, edge-to-edge clearance
 *   - Propagation delay, skew, length matching tolerance
 *   - Bend geometry (miter ratio, chamfer)
 *   - Serpentine/accordion parameters (amplitude, pitch)
 *
 * Core Concepts (L2):
 *   - Differential pair routing (tight vs loose coupling)
 *   - Right-angle bend reflection vs mitered corners
 *   - Length matching for parallel buses
 *   - Layer transition and reference plane switching
 *   - Via stub effect on high-speed signals
 *
 * Mathematical Structures (L3):
 *   - Coupled transmission line theory (odd/even mode)
 *   - Telegrapher's equations applied to differential pairs
 *   - Bending loss calculation (mode conversion)
 *
 * Fundamental Laws (L4):
 *   - 3W rule: crosstalk < 10% for s >= 3w (microstrip)
 *   - 20H rule: board edge radiation reduced by ~70% with 20H pullback
 *   - Differential impedance: Z_diff = 2*Z_odd
 *   - Bend reflection: Gamma ~ C_miter * (w/lambda)
 *   - Delay matching: t_delay = length / v_p = length * sqrt(er_eff) / c0
 *
 * References:
 *   - Bogatin, "Signal and Power Integrity - Simplified", Prentice Hall 2018
 *   - Montrose, "PCB Design Techniques for EMC Compliance", IEEE 2000
 *   - IPC-2221A, "Generic Standard on Printed Board Design"
 *   - Johnson & Graham, "High-Speed Digital Design", Ch.7, Ch.9
 *   - Hall, Hall & McCall, "High-Speed Digital System Design", Wiley 2000
 */

#ifndef EMC_LAYOUT_ROUTING_H
#define EMC_LAYOUT_ROUTING_H

#include <stddef.h>

/* ================================================================
 * L1: Core Definitions - Routing Parameters
 * ================================================================ */

typedef enum {
    EMC_BEND_90_SHARP     = 0,
    EMC_BEND_90_MITERED   = 1,
    EMC_BEND_45_MITERED   = 2,
    EMC_BEND_CURVED       = 3,
    EMC_BEND_SERPENTINE   = 4
} emc_bend_type_t;

typedef enum {
    EMC_ROUTE_SINGLE_ENDED = 0,
    EMC_ROUTE_DIFFERENTIAL = 1,
    EMC_ROUTE_COPLANAR     = 2
} emc_route_mode_t;

typedef enum {
    EMC_LEN_MATCH_NONE     = 0,
    EMC_LEN_MATCH_SERPENTINE = 1,
    EMC_LEN_MATCH_TROMBONE = 2,
    EMC_LEN_MATCH_SAWTOOTH = 3
} emc_len_match_style_t;

typedef struct {
    double trace_width_m;
    double trace_thickness_m;
    double dielectric_height_m;
    double dielectric_er;
    double spacing_m;
    emc_route_mode_t mode;
} emc_routing_geometry_t;

typedef struct {
    double single_ended_z0_ohm;
    double differential_z0_ohm;
    double odd_mode_z0_ohm;
    double even_mode_z0_ohm;
    double coupling_coefficient;
    double propagation_delay_ps_per_mm;
    double effective_er;
    double attenuation_db_per_mm;
} emc_routing_result_t;

typedef struct {
    double bend_angle_deg;
    emc_bend_type_t style;
    double miter_fraction;
    double trace_width_m;
    double radius_m;
    double excess_capacitance_ff;
    double excess_inductance_ph;
    double reflection_coefficient;
    double impedance_decrease_ohm;
} emc_bend_t;

typedef struct {
    double total_route_length_mm;
    double target_length_mm;
    double length_mismatch_mm;
    double propagation_delay_ps_per_mm;
    double delay_mismatch_ps;
    double serpentine_amplitude_mm;
    double serpentine_pitch_mm;
    int num_serpentine_segments;
    emc_len_match_style_t style;
} emc_length_match_t;

typedef struct {
    double bandwidth_ghz;
    double eye_height_v;
    double eye_width_ps;
    double jitter_rms_ps;
    double crosstalk_mv;
    int is_open;
} emc_signal_quality_t;

/* ================================================================
 * L2-L4: Routing Rule Functions
 * ================================================================ */

int emc_routing_geometry_init(emc_routing_geometry_t *geo,
                               double trace_width_m,
                               double dielectric_height_m,
                               double er,
                               emc_route_mode_t mode);

int emc_routing_analyze(const emc_routing_geometry_t *geo,
                         emc_routing_result_t *result);

double emc_three_w_spacing(double trace_width_m);

double emc_crosstalk_spacing(double trace_width_m,
                               double height_to_plane_m,
                               double target_xtalk_db,
                               double coupling_length_m,
                               double rise_time_s,
                               int is_stripline);

double emc_20h_pullback(double dielectric_thickness_m, double h_multiplier);

double emc_20h_radiation_reduction_db(double h_multiplier);

double emc_max_via_stub(double bandwidth_3db_hz, double er_eff);

/* ================================================================
 * L3-L4: Bend and Discontinuity Analysis
 * ================================================================ */

int emc_bend_init(emc_bend_t *bend, double angle_deg,
                   emc_bend_type_t style, double trace_width_m);

double emc_bend_reflection_coefficient(const emc_bend_t *bend,
                                         double frequency_hz,
                                         double er_eff);

double emc_bend_excess_capacitance(const emc_bend_t *bend,
                                     double er_eff);

double emc_optimal_miter_fraction(double bend_angle_deg);

/* ================================================================
 * L4-L5: Length Matching
 * ================================================================ */

int emc_length_match_init(emc_length_match_t *lm,
                           double target_length_mm,
                           double delay_ps_per_mm,
                           double mismatch_tolerance_ps);

int emc_serpentine_design(emc_length_match_t *lm,
                           double available_space_mm,
                           double trace_width_m,
                           double min_spacing_m);

double emc_length_to_delay(double length_mm, double er_eff);

double emc_delay_to_length(double delay_ps, double er_eff);

double emc_max_length_mismatch(double bit_period_ps,
                                double timing_budget_fraction);

/* ================================================================
 * L5-L6: Layer Transition Management
 * ================================================================ */

double emc_layer_transition_inductance(const emc_routing_geometry_t *geo,
                                         int layer1_ref_plane_type,
                                         int layer2_ref_plane_type,
                                         double board_thickness_m);

int emc_return_path_vias(double barrel_length_m,
                          double signal_via_radius_m,
                          double return_via_distance_m,
                          double max_frequency_hz);

/* ================================================================
 * L6: Signal Quality Assessment
 * ================================================================ */

int emc_signal_quality_assess(double bit_rate_gbps,
                               double insertion_loss_db,
                               double return_loss_db,
                               double crosstalk_db,
                               double jitter_rms_ps,
                               emc_signal_quality_t *quality);

double emc_routing_quality_score(const emc_routing_geometry_t *geo,
                                  const emc_routing_result_t *result);

#endif /* EMC_LAYOUT_ROUTING_H */
