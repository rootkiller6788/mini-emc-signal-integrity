/**
 * @file grounding_methods.h
 * @brief Grounding design methods and analysis techniques
 */

#ifndef GROUNDING_METHODS_H
#define GROUNDING_METHODS_H

#include "grounding_core.h"
#include <stddef.h>

typedef struct {
    ground_topology_t topology;
    int num_nodes;
    double reference_impedance_ohm;
    int frequency_points;
    double frequencies_hz[64];
    double node_voltages[64];
    double branch_currents[128];
    double max_ground_potential_diff_v;
    double noise_coupling_db;
} grounding_network_t;

typedef struct {
    double analog_ground_impedance_ohm;
    double digital_ground_impedance_ohm;
    double isolation_impedance_ohm;
    double frequency_hz;
    double noise_coupling_v;
    double isolation_db;
    int split_plane;
    double bridge_width_m;
    double bridge_location_m;
    double slot_antenna_freq_hz;
} mixed_signal_ground_t;

typedef struct {
    double pcb_thickness_m;
    double copper_weight_oz;
    int num_layers;
    int has_ground_plane;
    int has_power_plane;
    double epsilon_r;
    double trace_width_m;
    double trace_thickness_m;
    double dielectric_thickness_m;
    double via_inductance_nh;
    double via_resistance_mohm;
    int num_ground_vias;
} pcb_stackup_t;

typedef struct {
    double frequency_hz;
    double trace_impedance_ohm;
    double ground_plane_impedance_per_sq_ohm;
    double return_loss_db;
    double voltage_standing_wave_ratio;
    double propagation_delay_ps;
    double attenuation_db_per_m;
    double crosstalk_near_end_db;
    double crosstalk_far_end_db;
    double power_plane_impedance_ohm;
} pcb_ground_performance_t;

typedef struct {
    double chassis_size_m;
    int num_ground_points;
    double bonding_strap_impedance_ohm[16];
    double bonding_locations_m[16][3];
    double emi_frequency_hz;
    double chassis_resonance_hz;
    double grounding_effectiveness_db;
    double surface_current_density_a_per_m;
    int recommended_topology;
} chassis_ground_design_t;

typedef struct {
    int topology;
    double rail_impedance_ohm;
    double device_impedance_ohm[16];
    int num_devices;
    double device_current_a[16];
    double device_frequency_hz[16];
    double ground_potential_rise_v[16];
    double max_noise_v;
    double crosstalk_between_devices_db[16][16];
} equipment_ground_system_t;

typedef struct {
    double frequency_hz;
    double ground_impedance_target_ohm;
    double conductor_length_m;
    double conductor_width_m;
    double conductor_thickness_m;
    double conductor_material_code;
    double required_cross_section_mm2;
    double actual_dc_resistance_ohm;
    double actual_ac_resistance_ohm;
    double actual_inductance_nh;
    int meets_requirement;
    double margin_pct;
} ground_conductor_sizing_t;

typedef struct {
    double wire_separation_m;
    double wire_radius_m;
    double wire_length_m;
    double twitch_per_meter;
    double capacitance_per_meter_f;
    double inductance_per_meter_h;
    double characteristic_impedance_ohm;
    double common_mode_rejection_ratio_db;
    double differential_mode_impedance_ohm;
    double common_mode_impedance_ohm;
    int is_shielded;
} twisted_pair_grounding_t;

typedef struct {
    double f_min_hz;
    double f_max_hz;
    int points_per_decade;
    int num_points;
    double *frequencies_hz;
    double *impedance_ohm;
    double *phase_deg;
    double max_impedance_ohm;
    double min_impedance_ohm;
    double resonance_frequencies_hz[5];
    int num_resonances;
} impedance_profile_t;

typedef struct {
    double agnd_width_m;
    double dgnd_width_m;
    double agnd_length_m;
    double dgnd_length_m;
    double gap_width_m;
    double bridge_width_m;
    double plane_thickness_m;
    double epsilon_r;
    double dielectric_thickness_m;
    double isolation_at_100MHz_db;
    double bridge_inductance_nh;
    double slot_antenna_freq_hz;
    int passes_emc;
} split_plane_design_t;

void grounding_network_init(grounding_network_t *net, ground_topology_t topo, int nodes);
void grounding_network_analyze(grounding_network_t *net);
void mixed_signal_ground_init(mixed_signal_ground_t *msg, double Za, double Zd, double Zi);
void mixed_signal_ground_analyze(mixed_signal_ground_t *msg, double freq_hz);
void pcb_stackup_init(pcb_stackup_t *pcb, int layers, int has_gnd, int has_pwr, double er);
void pcb_ground_analyze(const pcb_stackup_t *pcb, double freq_hz, pcb_ground_performance_t *perf);
void chassis_ground_design(chassis_ground_design_t *design);
void equipment_ground_system_analyze(equipment_ground_system_t *egs);
void ground_conductor_size(ground_conductor_sizing_t *size, double freq_hz, double target_z_ohm);
void twisted_pair_grounding_init(twisted_pair_grounding_t *tp, double sep, double r, double l);
void twisted_pair_grounding_analyze(twisted_pair_grounding_t *tp, double freq_hz);
void impedance_profile_compute(impedance_profile_t *prof, const ground_conductor_t *gc, double fmin, double fmax, int ppd);
void impedance_profile_free(impedance_profile_t *prof);
void split_plane_design_init(split_plane_design_t *sp, double aw, double dw, double al, double dl, double gw);
void split_plane_analyze(split_plane_design_t *sp, double freq_hz);
double common_mode_choke_impedance(double L_common_nh, double freq_hz);
double differential_mode_filter_impedance(double L_diff_nh, double C_shunt_pf, double freq_hz);
double ground_loop_break_frequency(double C_isolation_pf, double R_loop_ohm);
int grounding_effectiveness_rating(double impedance_ohm, double frequency_hz, double target_ohm);

#endif /* GROUNDING_METHODS_H */
