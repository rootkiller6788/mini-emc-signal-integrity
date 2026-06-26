/*
 * emc_layout_ground.h — Ground Plane Design and Return Path Analysis
 *
 * Part of mini-electronic-info / mini-emc-signal-integrity / mini-pcb-layout
 *
 * Core Definitions (L1):
 *   - Ground plane impedance, transfer impedance (Z_transfer)
 *   - Ground bounce voltage, simultaneous switching noise (SSN)
 *   - Reference plane inductance (sheet inductance L_sq)
 *   - Plane pair capacitance and spreading inductance
 *
 * Core Concepts (L2):
 *   - Solid vs hatched vs split ground planes
 *   - Return current path and image current theory
 *   - Ground plane resonance (cavity modes)
 *   - Stitching via effect on ground impedance
 *   - Low-frequency vs high-frequency grounding strategies
 *
 * Mathematical Structures (L3):
 *   - Partial element equivalent circuit (PEEC) for ground planes
 *   - Cavity resonator model for plane pairs
 *   - Transmission line model for ground return paths
 *   - Eigenmode analysis of rectangular plane cavities
 *
 * Fundamental Laws (L4):
 *   - Image theory / method of images for return current distribution
 *   - Faraday's law: induced voltage in ground loops
 *   - Ampere's law: magnetic field around signal/return loop
 *   - Lenz's law: eddy current shielding in ground planes
 *   - Plane pair resonance: f_mn = c0/(2*sqrt(er)) * sqrt((m/a)^2+(n/b)^2)
 *
 * References:
 *   - Ott, "Electromagnetic Compatibility Engineering", Ch.3, Ch.16
 *   - Paul, "Introduction to EMC", Ch.10, Ch.11
 *   - Johnson & Graham, "High-Speed Digital Design", Ch.5, Ch.7
 *   - Holloway & Kuester, "Net and Partial Inductance of a Microstrip
 *     Ground Plane", IEEE Trans. EMC, 1998
 *   - Lei et al., "Power Distribution Network Design for VLSI", Wiley 2004
 */

#ifndef EMC_LAYOUT_GROUND_H
#define EMC_LAYOUT_GROUND_H

#include <stddef.h>

/* ================================================================
 * L1: Core Definitions — Ground Plane Parameters
 * ================================================================ */

typedef enum {
    EMC_GND_SOLID            = 0,
    EMC_GND_HATCHED          = 1,
    EMC_GND_SPLIT            = 2,
    EMC_GND_MOATED           = 3
} emc_ground_topology_t;

typedef struct {
    double copper_thickness_m;
    double copper_resistivity_ohm_m;
    double area_width_m;
    double area_height_m;
    double dielectric_thickness_m;
    double dielectric_er;
    double dielectric_tan_d;
    emc_ground_topology_t topology;
    double hatch_line_width_m;
    double hatch_opening_m;
} emc_ground_plane_t;

typedef struct {
    double resistance_ohm;
    double inductance_ph;
    double capacitance_pf;
    double impedance_magnitude_ohm;
    double impedance_phase_deg;
} emc_ground_impedance_t;

typedef struct {
    double ground_bounce_v;
    double ssn_v;
    double effective_inductance_nh;
    double bounce_duration_ps;
    double quiet_output_noise_v;
} emc_ground_bounce_t;

typedef struct {
    double return_path_inductance_ph_per_mm;
    double return_current_spread_mm;
    double ground_plane_inductance_ph;
    double signal_trace_inductance_nh_per_m;
    double total_loop_inductance_nh_per_m;
} emc_return_path_t;

/* ================================================================
 * L2-L4: Ground Plane Analysis Functions
 * ================================================================ */

int emc_ground_plane_init(emc_ground_plane_t *plane,
                           emc_ground_topology_t topology,
                           double width_m, double height_m,
                           double er);

double emc_ground_dc_resistance(const emc_ground_plane_t *plane);

double emc_ground_sheet_inductance(double dielectric_thickness_m);

double emc_ground_plane_capacitance(const emc_ground_plane_t *plane);

int emc_plane_resonant_frequencies(const emc_ground_plane_t *plane,
                                     int max_mode,
                                     double *frequencies_hz,
                                     int max_freqs);

int emc_ground_plane_impedance(const emc_ground_plane_t *plane,
                                 double frequency_hz,
                                 emc_ground_impedance_t *impedance);

double emc_ground_transfer_impedance(const emc_ground_plane_t *plane,
                                       double distance_m,
                                       double frequency_hz);

/* ================================================================
 * L2-L4: Return Path Analysis
 * ================================================================ */

double emc_return_current_spread(double dielectric_height_m,
                                   double percentage);

double emc_loop_inductance(double trace_width_m,
                             double dielectric_height_m,
                             double er,
                             double frequency_hz);

int emc_return_path_analyze(double trace_width_m,
                              double dielectric_height_m,
                              double er,
                              double signal_frequency_hz,
                              emc_return_path_t *result);

/* ================================================================
 * L4-L5: Ground Bounce and SSN Analysis
 * ================================================================ */

int emc_ground_bounce_calc(int num_switching,
                            double ground_inductance_nh,
                            double di_dt_ma_per_ns,
                            emc_ground_bounce_t *bounce);

int emc_min_ground_vias(int num_switching,
                         double per_via_inductance_nh,
                         double di_dt_ma_per_ns,
                         double max_bounce_v);

double emc_partial_inductance_voltage(double partial_inductance_nh,
                                        double current_a,
                                        double frequency_hz);

/* ================================================================
 * L5-L6: Grounding Strategy Optimization
 * ================================================================ */

emc_ground_topology_t emc_recommend_grounding(double max_frequency_hz);

double emc_max_ground_gap(double max_frequency_hz, double er);

int emc_stitching_via_count(double gap_length_m,
                              double max_frequency_hz,
                              double er);

double emc_hatched_plane_impedance(const emc_ground_plane_t *plane,
                                     double solid_impedance_ohm);

#endif /* EMC_LAYOUT_GROUND_H */
