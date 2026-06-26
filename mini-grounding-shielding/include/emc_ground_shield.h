/**
 * @file emc_ground_shield.h
 * @brief Combined grounding + shielding EMC system analysis
 *
 * L7 Applications header: audio, medical, automotive, aerospace
 * L8 Advanced topics: system-level EMC modeling
 */

#ifndef EMC_GROUND_SHIELD_H
#define EMC_GROUND_SHIELD_H

#include "grounding_core.h"
#include "grounding_methods.h"
#include "shielding_core.h"
#include "shielding_methods.h"
#include <stddef.h>

/* ──────── L7: Applications ──────── */

typedef struct {
    double signal_level_dbv;
    double noise_floor_dbv;
    double hum_frequency_hz;
    double ground_loop_area_cm2;
    double chassis_resistance_ohm;
    double cable_shield_resistance_ohm;
    int balanced_input;
    double cmrr_db;
    double snr_db;
    double hum_voltage_uv;
    double required_snr_db;
    int passes_threshold;
} audio_grounding_design_t;

typedef struct {
    double patient_leakage_current_ua;
    double enclosure_leakage_current_ua;
    double isolation_voltage_v;
    double isolation_resistance_mohm;
    double ground_resistance_ohm;
    int meets_iec60601;
    double margin_pct;
    int isolated_power_system;
    int equipotential_bonding;
    double cf_applied_part_leakage_ua;
} medical_isolation_design_t;

typedef struct {
    double battery_voltage_v;
    double chassis_ground_resistance_ohm;
    double harness_impedance_ohm;
    double conducted_emission_dbuv;
    double radiated_emission_dbuv_per_m;
    int meets_cispr25;
    double alternator_ripple_v;
    double ignition_noise_db;
    double ecu_ground_offset_v;
    double worst_case_ground_shift_v;
} automotive_grounding_t;

typedef struct {
    double altitude_km;
    double airframe_resistance_ohm;
    double bonding_resistance_mohm;
    double lightning_current_ka;
    double composite_resistance_ohm_per_sq;
    int has_metallic_mesh;
    double mesh_effectiveness_db;
    int meets_do160;
    double hesd_threshold_kv;
    double fuel_tank_bonding_ohm;
} aerospace_grounding_t;

typedef struct {
    double chassis_ground_impedance_ohm;
    double pcb_ground_bounce_v;
    double enclosure_se_db;
    double cable_shield_se_db;
    double total_emission_margin_db;
    double total_immunity_margin_db;
    int num_violations;
    int violation_frequencies[16];
    double violation_margins_db[16];
} system_emc_budget_t;

/* ──────── L7: Application Functions ──────── */

void audio_grounding_design(audio_grounding_design_t *audio, double sig_level, double hum_freq);
void medical_isolated_ground_design(medical_isolation_design_t *med);
void automotive_ground_system_analyze(automotive_grounding_t *auto_gnd);
void aerospace_grounding_design(aerospace_grounding_t *aero);
void system_emc_budget_compute(system_emc_budget_t *budget);

/* ──────── L8: Advanced Topics ──────── */

typedef struct {
    int monte_carlo_iterations;
    double tolerance_mean_ohm;
    double tolerance_stddev_ohm;
    double *impedance_samples;
    double mean_impedance_ohm;
    double stddev_impedance_ohm;
    double percentile_95_ohm;
    double percentile_99_ohm;
    int worst_case_index;
    double worst_case_impedance_ohm;
} stochastic_ground_model_t;

typedef struct {
    double mesh_size_m;
    int num_elements_x;
    int num_elements_y;
    double *potential_grid;
    double *current_density_grid;
    double frequency_hz;
    double total_inductance_nh;
    double total_resistance_ohm;
} mesh_ground_model_t;

typedef struct {
    double time_constant_s;
    double initial_temperature_c;
    double ambient_temperature_c;
    double thermal_resistance_c_per_w;
    double current_a;
    double final_temperature_c;
    double time_to_rated_temp_s;
    double degradation_factor;
    int is_safe;
} thermal_electrical_bonding_t;

typedef struct {
    double agnd_area_cm2;
    double dgnd_area_cm2;
    double slot_resonance_hz;
    double radiation_efficiency;
    double max_emi_dbuv_per_m;
    double slot_width_mm;
    double stitching_capacitor_value_nf;
    double stitching_via_spacing_mm;
    int num_stitching_caps;
} mixed_signal_partitioning_t;

void stochastic_ground_analysis(stochastic_ground_model_t *sgm, int iterations);
void mesh_ground_model_solve(mesh_ground_model_t *mgm, double freq_hz);
void thermal_electrical_bonding_analyze(thermal_electrical_bonding_t *teb);
void mixed_signal_partitioning_optimize(mixed_signal_partitioning_t *msp, double freq_hz);

/* ──────── Utility ──────── */

double system_impedance_budget(const double *z_segments, int n);
double ground_plane_inductance_rectangular(double width_m, double length_m, double thickness_m);
double parallel_rod_ground_resistance(double r_single, int n, double spacing_m, double rod_length_m);
double cable_transfer_impedance_coaxial(double radius_inner_m, double radius_outer_m, double sigma_s_per_m, double freq_hz);
double cable_shield_coverage_to_se(double coverage_pct, double freq_hz);

#endif /* EMC_GROUND_SHIELD_H */
