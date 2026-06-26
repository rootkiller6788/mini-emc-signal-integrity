/**
 * @file shielding_methods.h
 * @brief Shielding design methods, material selection, and analysis algorithms
 */

#ifndef SHIELDING_METHODS_H
#define SHIELDING_METHODS_H

#include "shielding_core.h"
#include <stddef.h>

typedef struct {
    double frequency_min_hz;
    double frequency_max_hz;
    int num_frequencies;
    double *frequencies_hz;
    double *se_db;
    shield_material_props_t material;
    double thickness_m;
    double distance_m;
} se_frequency_sweep_t;

typedef struct {
    shield_material_props_t material;
    double required_se_db;
    double frequency_hz;
    double field_type;
    double source_distance_m;
    double computed_thickness_mm;
    double computed_skin_depth_mm;
    double absorption_contribution_db;
    double reflection_contribution_db;
    int thickness_feasible;
    double cost_per_sq_m;
} material_optimization_t;

typedef struct {
    double gasket_resistivity_ohm_cm;
    double gasket_width_mm;
    double gasket_thickness_mm;
    double compression_pct;
    double contact_resistance_mohm;
    double transfer_impedance_ohm_per_m;
    double shielding_effectiveness_db;
    int gasket_material_code;
    int is_conductive_elastomer;
    int is_spring_finger;
    int is_conductive_fabric;
} gasket_config_t;

typedef struct {
    double seam_length_m;
    double seam_gap_mm;
    double screw_spacing_mm;
    int num_screws;
    double contact_resistance_per_point_mohm;
    double seam_impedance_ohm;
    double leakage_attenuation_db;
    double slot_antenna_gain_dbi;
} seam_config_t;

typedef struct {
    double waveguide_radius_m;
    double waveguide_length_m;
    double cutoff_frequency_hz;
    double operating_frequency_hz;
    double attenuation_db;
    int is_circular;
    int is_rectangular;
    double rectangular_width_m;
    double rectangular_height_m;
} waveguide_below_cutoff_t;

typedef enum {
    VENT_TYPE_HONEYCOMB     = 0,
    VENT_TYPE_PERFORATED    = 1,
    VENT_TYPE_WAVEGUIDE     = 2,
    VENT_TYPE_MESH          = 3,
    VENT_TYPE_LOUVERED      = 4
} vent_type_t;

typedef struct {
    vent_type_t type;
    double open_area_pct;
    double hole_diameter_m;
    double panel_thickness_m;
    double material_conductivity;
    double frequency_hz;
    double shield_effectiveness_db;
    double airflow_pct;
    double cutoff_frequency_hz;
} ventilation_shield_t;

typedef struct {
    double frequency_hz;
    double mesh_wire_diameter_m;
    double mesh_opening_size_m;
    int mesh_count_per_cm;
    double open_area_pct;
    double optical_coverage_pct;
    double shielding_effectiveness_db;
} mesh_shield_t;

typedef struct {
    double substrate_thickness_m;
    double substrate_epsilon_r;
    double coating_conductivity_s_per_m;
    double coating_thickness_m;
    double frequency_hz;
    double shielding_effectiveness_db;
    double transparency_pct;
} transparent_shield_t;

typedef struct {
    int num_joints;
    double joint_lengths_m[32];
    double joint_gaps_mm[32];
    double joint_material_codes[32];
    double frequency_hz;
    double total_se_db;
    double worst_joint_leakage_db;
    int critical_joint_index;
    double recommended_screw_spacing_mm;
} joint_leakage_analysis_t;

typedef struct {
    double panel_width_m;
    double panel_height_m;
    double frame_material_code;
    double panel_material_code;
    double gasket_material_code;
    double frequency_hz;
    double required_se_db;
    double actual_se_db;
    double worst_case_se_db;
    double manufacturing_tolerance_db;
    int passes_requirement;
    double margin_db;
} door_panel_se_t;

typedef struct {
    double cable_diameter_m;
    double connector_360_contact;
    double backshell_material_code;
    double frequency_hz;
    double connector_transfer_impedance_ohm;
    double connector_se_db;
    int has_emc_backshell;
    int has_ferrite_bead;
    int is_360_degree_terminated;
    double pigtail_equivalent_inductance_nh;
} connector_shield_t;

typedef struct {
    double *frequencies_hz;
    double *se_db;
    int num_points;
    double max_se_db;
    double min_se_db;
    double average_se_db;
    double bandwidth_3dB_hz;
    double compliance_margin_db;
} se_statistics_t;

void se_frequency_sweep_init(se_frequency_sweep_t *swp, double fmin, double fmax, int n);
void se_frequency_sweep_compute(se_frequency_sweep_t *swp, const shield_material_props_t *mat, double t, double d);
void se_frequency_sweep_free(se_frequency_sweep_t *swp);
void material_optimization_calculate(material_optimization_t *opt);
void gasket_config_init(gasket_config_t *g, int mat_code, double w_mm, double t_mm, double comp_pct);
void gasket_se_calculate(gasket_config_t *g, double freq_hz);
void seam_leakage_calculate(seam_config_t *seam, double freq_hz);
void waveguide_below_cutoff_design(waveguide_below_cutoff_t *wg, double freq_hz, double target_db);
void ventilation_shield_design(ventilation_shield_t *vent, double freq_hz, double airflow_pct, vent_type_t type);
void mesh_shield_calculate(mesh_shield_t *mesh, double freq_hz);
void transparent_shield_evaluate(transparent_shield_t *ts, double freq_hz);
void joint_leakage_analyze(joint_leakage_analysis_t *jla, double freq_hz);
void door_panel_se_calculate(door_panel_se_t *dp, double freq_hz);
void connector_shield_analyze(connector_shield_t *cs, double freq_hz);
void se_statistics_analyze(se_statistics_t *stats);

#endif /* SHIELDING_METHODS_H */
