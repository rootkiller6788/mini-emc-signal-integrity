/**
 * @file shielding_core.h
 * @brief Core definitions for electromagnetic shielding
 *
 * Reference: Paul, C.R., "Introduction to Electromagnetic Compatibility",
 *            2nd ed., Wiley, 2006. Chapters 2, 9.
 *            Ott, H.W., "Electromagnetic Compatibility Engineering", Wiley, 2009.
 *
 * Shielding effectiveness (SE) = R + A + B (Schelkunoff's theory)
 *   R = reflection loss [dB]
 *   A = absorption loss [dB]
 *   B = multiple-reflection correction [dB]
 */

#ifndef SHIELDING_CORE_H
#define SHIELDING_CORE_H

#include <stddef.h>
#include <math.h>

typedef enum {
    SHIELD_MATERIAL_COPPER      = 0,
    SHIELD_MATERIAL_ALUMINUM    = 1,
    SHIELD_MATERIAL_STEEL       = 2,
    SHIELD_MATERIAL_MU_METAL    = 3,
    SHIELD_MATERIAL_TIN_PLATED  = 4,
    SHIELD_MATERIAL_NICKEL      = 5,
    SHIELD_MATERIAL_SILVER_EPOXY= 6,
    SHIELD_MATERIAL_CONDUCTIVE_FABRIC = 7,
    SHIELD_MATERIAL_STAINLESS_STEEL   = 8
} shield_material_t;

typedef enum {
    FIELD_TYPE_ELECTRIC_NEAR    = 0,
    FIELD_TYPE_MAGNETIC_NEAR    = 1,
    FIELD_TYPE_PLANE_WAVE       = 2,
    FIELD_TYPE_MIXED            = 3
} field_type_t;

typedef struct {
    int material_code;
    double conductivity_s_per_m;
    double relative_permeability;
    double relative_permittivity;
    double density_kg_per_m3;
    double cost_per_kg;
    char name[32];
} shield_material_props_t;

typedef struct {
    double thickness_m;
    double frequency_hz;
    double source_distance_m;
    field_type_t field_type;
    shield_material_props_t material;
    double skin_depth_m;
    double absorption_loss_db;
    double reflection_loss_db;
    double multiple_reflection_correction_db;
    double total_se_db;
    double transmitted_field_ratio;
    double wave_impedance_ohm;
} shielding_effectiveness_t;

typedef struct {
    double frequency_hz;
    double source_distance_m;
    double wave_impedance_ohm;
    field_type_t dominant_field_type;
    double near_far_boundary_m;
} wave_impedance_params_t;

typedef struct {
    double aperture_length_m;
    double aperture_width_m;
    double aperture_diameter_m;
    int num_apertures;
    double max_dimension_m;
    double cutoff_frequency_hz;
    double se_degradation_db;
    int is_slot;
    int is_circular;
} aperture_params_t;

typedef struct {
    double frequency_hz;
    double thickness_m;
    double max_aperture_dimension_m;
    int num_apertures;
    double skin_depth_m;
    double aperture_se_db;
    double absorption_through_thickness_db;
    double total_se_db;
} aperture_se_t;

typedef struct {
    double length_m;
    double width_m;
    double height_m;
    double thickness_m;
    shield_material_props_t material;
    int num_apertures;
    double total_aperture_area_m2;
    int num_seams;
    double seam_length_m;
    double seam_gap_m;
    int has_gasket;
    int has_waveguide_below_cutoff;
    double waveguide_diameter_m;
    double waveguide_length_m;
} enclosure_config_t;

typedef struct {
    double frequency_hz;
    double field_type;
    double enclosure_se_db;
    double aperture_se_db;
    double seam_leakage_db;
    double total_se_db;
    double waveguide_attenuation_db;
    double gasket_se_db;
    int resonance_warning;
} enclosure_se_result_t;

typedef struct {
    double cable_length_m;
    double shield_coverage_pct;
    double transfer_impedance_ohm_per_m;
    double transfer_admittance_s_per_m;
    double optical_coverage_pct;
    double braid_angle_deg;
    int num_carriers;
    double wire_diameter_m;
    double shield_diameter_m;
} cable_shield_config_t;

typedef struct {
    double frequency_hz;
    double transfer_impedance_mag;
    double transfer_impedance_phase_rad;
    double screening_attenuation_db;
    double pigtail_degradation_db;
    double connector_leakage_db;
    double total_shielding_db;
    double pigtail_inductance_nh;
} cable_shield_performance_t;

typedef struct {
    double frequency_hz;
    double near_field_source_distance_m;
    double shield_thickness_m;
    shield_material_props_t material;
    double electric_field_se_db;
    double magnetic_field_se_db;
    double plane_wave_se_db;
    double reflection_loss_e_db;
    double reflection_loss_h_db;
    double reflection_loss_pw_db;
    double absorption_loss_db;
    double multiple_correction_db;
} field_specific_se_t;

void shield_material_init(shield_material_props_t *m, int material_code);
void shielding_effectiveness_calculate(const shielding_effectiveness_t *config, shielding_effectiveness_t *result);
void wave_impedance_estimate(double freq_hz, double distance_m, field_type_t dominant, wave_impedance_params_t *wp);
void aperture_parameters_init(aperture_params_t *ap, double length_m, double width_m, int is_slot);
void aperture_se_calculate(const aperture_params_t *ap, aperture_se_t *result);
void enclosure_config_init(enclosure_config_t *enc, double l, double w, double h, double t, int mat);
void enclosure_se_compute(const enclosure_config_t *enc, double freq_hz, enclosure_se_result_t *result);
void cable_shield_init(cable_shield_config_t *cs, double length_m, double coverage_pct, int carriers, double wd_m);
void cable_shield_performance_calc(const cable_shield_config_t *cs, double freq_hz, cable_shield_performance_t *perf);
void field_specific_se_compute(field_specific_se_t *fs);
double intrinsic_impedance_free_space(void);
double intrinsic_impedance_medium(double sigma, double epsilon_r, double mu_r, double freq_hz);
double skin_depth_calc(double sigma, double mu_r, double freq_hz);
double convert_db_to_linear(double db);
double convert_linear_to_db(double linear);

#endif /* SHIELDING_CORE_H */
