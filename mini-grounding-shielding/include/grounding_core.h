/**
 * @file grounding_core.h
 * @brief Core definitions and types for electrical grounding systems
 *
 * Reference: Paul, C.R., "Introduction to Electromagnetic Compatibility",
 *            2nd ed., Wiley, 2006. Chapters 3, 8.
 *
 * L1 Definitions: ground types, ground impedance, ground plane parameters
 * L2 Concepts: single/multi-point, return current, ground bounce
 */

#ifndef GROUNDING_CORE_H
#define GROUNDING_CORE_H

#include <stddef.h>
#include <stdint.h>
#include <math.h>

/* ──────────────────────────────────────────────────────────────
 * L1: Core Definitions — Ground System Types
 * ────────────────────────────────────────────────────────────── */

typedef enum {
    GROUND_TYPE_SAFETY      = 0,
    GROUND_TYPE_SIGNAL      = 1,
    GROUND_TYPE_CHASSIS     = 2,
    GROUND_TYPE_EARTH       = 3,
    GROUND_TYPE_LIGHTNING   = 4,
    GROUND_TYPE_ANALOG      = 5,
    GROUND_TYPE_DIGITAL     = 6,
    GROUND_TYPE_POWER       = 7,
    GROUND_TYPE_ISOLATED    = 8,
    GROUND_TYPE_HYBRID      = 9
} ground_type_t;

typedef enum {
    GROUND_TOPOLOGY_SINGLE_POINT_SERIES    = 0,
    GROUND_TOPOLOGY_SINGLE_POINT_PARALLEL  = 1,
    GROUND_TOPOLOGY_MULTI_POINT            = 2,
    GROUND_TOPOLOGY_HYBRID                 = 3,
    GROUND_TOPOLOGY_FLOATING               = 4
} ground_topology_t;

typedef struct {
    double length_m;
    double cross_section_m2;
    double perimeter_m;
    double resistivity_ohm_m;
    double relative_permeability;
} ground_conductor_t;

typedef struct {
    double frequency_hz;
    double resistance_dc_ohm;
    double resistance_ac_ohm;
    double inductance_self_nh;
    double inductance_mutual_nh;
    double impedance_magnitude_ohm;
    double impedance_phase_rad;
    double quality_factor;
} ground_impedance_t;

typedef struct {
    double width_m;
    double length_m;
    double thickness_m;
    double dielectric_thickness_m;
    double epsilon_r;
    double resistivity_ohm_m;
    double dc_resistance_ohm;
    double ac_resistance_ohm_per_sq;
    double resonance_freq_hz;
    double characteristic_impedance_ohm;
} ground_plane_t;

typedef struct {
    double loop_area_m2;
    double loop_perimeter_m;
    double loop_inductance_nh;
    double loop_resistance_ohm;
    double magnetic_flux_density_t;
    double frequency_hz;
    double induced_voltage_v;
    double induced_current_a;
} ground_loop_t;

typedef struct {
    double signal_trace_length_m;
    double signal_trace_width_m;
    double height_above_plane_m;
    double return_path_length_m;
    double loop_inductance_nh;
    double transition_freq_hz;
    double current_spread_95pct_m;
    double mutual_inductance_nh;
    double crosstalk_coefficient;
} return_current_path_t;

typedef struct {
    int num_switching_outputs;
    double effective_inductance_nh;
    double current_step_a;
    double rise_time_ns;
    double slew_rate_a_per_ns;
    double ground_bounce_v;
    double ringing_freq_hz;
    double damping_factor;
} ground_bounce_t;

typedef struct {
    double bond_resistance_mohm;
    double bond_inductance_nh;
    double bond_cross_section_mm2;
    double bond_length_m;
    double bond_width_m;
    double tightening_torque_nm;
    int material_code;
    double corrosion_potential_v;
} bonding_config_t;

typedef struct {
    double rod_length_m;
    double rod_radius_m;
    double soil_resistivity_ohm_m;
    double burial_depth_m;
    int num_rods;
    double rod_spacing_m;
    double resistance_to_earth_ohm;
    double step_voltage_v;
    double touch_voltage_v;
    double grid_resistance_ohm;
} earth_electrode_t;

void ground_conductor_init(ground_conductor_t *c, double l, double a, double p, double rho, double mur);
void ground_impedance_calculate(const ground_conductor_t *c, double f, ground_impedance_t *imp);
void ground_plane_init(ground_plane_t *p, double w, double l, double t, double dt, double er, double rho);
void ground_plane_dc_resistance(ground_plane_t *plane);
void ground_plane_resonance(ground_plane_t *plane);
void return_current_path_calculate(double tl, double ha, double f, return_current_path_t *rcp);
void ground_loop_analyze(double area, double perim, double r, double B, double f, ground_loop_t *gl);
void ground_bounce_calculate(int n, double Leff, double dI, double tr, double Cl, ground_bounce_t *gb);
void bonding_init(bonding_config_t *b, double l, double w, double t, int mc);
double bonding_impedance(const bonding_config_t *bond, double freq_hz);
void earth_electrode_design(earth_electrode_t *e);
double mutual_inductance_parallel_conductors(double length_m, double spacing_m);
double skin_depth(double rho, double mur, double freq_hz);
double ac_dc_resistance_ratio(double radius_m, double delta_m);
double wire_inductance_above_plane(double length_m, double height_m, double radius_m);
double transition_frequency(double rdc, double Lnh);
double material_resistivity(int code);
double material_permeability(int code);

#endif /* GROUNDING_CORE_H */
