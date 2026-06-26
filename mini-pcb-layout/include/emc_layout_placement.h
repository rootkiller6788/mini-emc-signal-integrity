/*
 * emc_layout_placement.h - Component Placement for EMC Optimization
 *
 * Part of mini-electronic-info / mini-emc-signal-integrity / mini-pcb-layout
 *
 * Core Definitions (L1):
 *   - Component EMC categories (noisy, sensitive, passive, power)
 *   - Decoupling radius of effectiveness
 *   - Placement adjacency score, thermal-EMC score
 *   - Keep-out zones for critical components
 *
 * Core Concepts (L2):
 *   - Decap placement proximity rule (within radius from IC pin)
 *   - Crystal/oscillator placement (keep away from I/O, edge)
 *   - Analog/digital component segregation
 *   - Power stage (DC-DC) layout: minimize hot loop area
 *   - Connector placement strategy (group by function, isolate noisy)
 *
 * Mathematical Structures (L3):
 *   - 2D placement optimization (simulated annealing basis)
 *   - Thermal-meets-EMC joint optimization cost function
 *   - Component adjacency graph with EMC edge weights
 *   - Pareto frontier of placement alternatives
 *
 * Fundamental Laws (L4):
 *   - Loop area minimization: L_loop proportional to A_loop
 *     -> Minimize current loop area to reduce magnetic field radiation
 *   - Faraday shielding: conductive enclosure reduces E-field
 *   - Decap effectiveness radius: r_eff < lambda/10 at max frequency
 *   - Antenna efficiency proportional to (l/lambda)^2 -> keep traces short
 *
 * References:
 *   - Ott, "Electromagnetic Compatibility Engineering", Ch.16
 *   - Montrose, "EMC and the Printed Circuit Board", IEEE 1999
 *   - Hubing, "PCB Design for Real-World EMI Control", Springer 2002
 *   - IPC-7351, "Generic Requirements for Surface Mount Design"
 *   - ARM, "PCB Design Guidelines for EMC", Application Note AN0001
 */

#ifndef EMC_LAYOUT_PLACEMENT_H
#define EMC_LAYOUT_PLACEMENT_H

#include <stddef.h>

/* ================================================================
 * L1: Core Definitions - Component Placement Types
 * ================================================================ */

typedef enum {
    EMC_COMP_NOISY_DIGITAL   = 0,
    EMC_COMP_NOISY_POWER     = 1,
    EMC_COMP_SENSITIVE_ANALOG = 2,
    EMC_COMP_SENSITIVE_RF    = 3,
    EMC_COMP_PASSIVE_RC      = 4,
    EMC_COMP_CONNECTOR_IO    = 5,
    EMC_COMP_MECHANICAL      = 6
} emc_component_emc_class_t;

typedef enum {
    EMC_DECAP_CERAMIC_MLCC   = 0,
    EMC_DECAP_TANTALUM       = 1,
    EMC_DECAP_ALUM_ELEC      = 2,
    EMC_DECAP_FILM           = 3,
    EMC_DECAP_SUPER_CAP      = 4
} emc_decap_type_t;

typedef struct {
    int component_id;
    emc_component_emc_class_t emc_class;
    char designator[16];
    double width_mm;
    double height_mm;
    double pos_x_mm;
    double pos_y_mm;
    double power_dissipation_w;
    double max_frequency_hz;
    double noise_emission_dbuv;
    double noise_susceptibility_dbuv;
} emc_component_t;

typedef struct {
    int decap_id;
    emc_decap_type_t type;
    double capacitance_f;
    double esr_ohm;
    double esl_nh;
    double voltage_rating_v;
    double self_resonant_freq_hz;
    double pos_x_mm;
    double pos_y_mm;
    int target_component_id;
    char package_code[8];
} emc_decap_t;

typedef struct {
    emc_component_t *components;
    int num_components;
    emc_decap_t *decaps;
    int num_decaps;
    double board_width_mm;
    double board_height_mm;
} emc_placement_layout_t;

typedef struct {
    double loop_area_mm2;
    double loop_inductance_nh;
    double magnetic_radiation_dbuv_per_m;
    double electric_radiation_dbuv_per_m;
    double decap_effectiveness_pct;
    int decap_count_adequate;
    double placement_quality_score;
} emc_placement_result_t;

/* ================================================================
 * L2: Component Classification and Rules
 * ================================================================ */

int emc_component_init(emc_component_t *comp,
                        emc_component_emc_class_t emc_class,
                        const char *designator,
                        double width_mm, double height_mm);

int emc_decap_init(emc_decap_t *decap,
                    emc_decap_type_t type,
                    double capacitance_f,
                    const char *package_code);

double emc_decap_self_resonant_freq(const emc_decap_t *decap);

/**
 * Compute the maximum effective distance for a decoupling capacitor.
 *
 * A decoupling capacitor can only effectively supply charge if it
 * is within a certain radius of the IC power pin. Beyond this
 * distance, the inductance of the connection (trace + via + plane
 * spreading) limits the capacitor's ability to respond to
 * transient current demands.
 *
 * r_eff = c0 / (pi * f_max * sqrt(er_eff))
 *
 * For f_max = 100 MHz (decoupling target):
 *   r_eff ~ 300e6 / (pi * 1e8 * 2) ~ 0.48 m (theoretical maximum)
 *
 * In practice, the trace/via inductance limits effectiveness to:
 *   r_eff_practical ~ L_target / L_per_mm
 *
 * where L_target is the maximum allowable inductance.
 *
 * Reference: Smith, "Power Distribution System Design Methodology", 1999
 * Complexity: O(1)
 *
 * @param max_freq_hz: Maximum frequency for effective decoupling (Hz)
 * @param er_eff: Effective dielectric constant
 * @param target_impedance_ohm: Target PDN impedance (ohm)
 * @param plane_inductance_ph_per_sq: Plane spreading inductance (pH/sq)
 * @return Effective radius in mm
 */
double emc_decap_effective_radius(double max_freq_hz, double er_eff,
                                    double target_impedance_ohm,
                                    double plane_inductance_ph_per_sq);

/* ================================================================
 * L3-L4: Placement Optimization Metrics
 * ================================================================ */

double emc_loop_area_mm2(double trace_length_mm,
                           double height_above_plane_mm);

double emc_radiation_from_loop(double loop_area_m2,
                                 double current_a,
                                 double frequency_hz,
                                 double distance_m);

double emc_min_sensitive_spacing(emc_component_emc_class_t noisy_class,
                                   emc_component_emc_class_t sensitive_class,
                                   double noisy_freq_hz);

double emc_placement_score(const emc_placement_layout_t *layout,
                            emc_placement_result_t *result);

/* ================================================================
 * L5: Decoupling Optimization
 * ================================================================ */

int emc_decap_placement_check(const emc_placement_layout_t *layout,
                               int component_id,
                               char *warnings[], int max_warnings);

int emc_optimal_decap_count(double target_impedance_ohm,
                              double pdn_inductance_nh,
                              double max_freq_hz);

double emc_decap_distance_penalty_db(double distance_mm,
                                       double effective_radius_mm);

/* ================================================================
 * L6: Special Component Placement Rules
 * ================================================================ */

double emc_crystal_keepout_radius(double crystal_freq_hz,
                                    double board_edge_mm);

double emc_connector_isolation_zone(double connector_voltage_v,
                                      double max_current_a);

int emc_power_stage_loop_area(double switch_node_length_mm,
                                double gnd_return_length_mm,
                                double *estimated_emi_dbuv_per_m);

double emc_thermal_emc_tradeoff(double power_dissipation_w,
                                  double max_allowed_temp_c,
                                  double emc_sensitivity_penalty);

int emc_placement_validate(const emc_placement_layout_t *layout,
                            char *violations[], int max_violations);

void emc_placement_layout_free(emc_placement_layout_t *layout);

#endif /* EMC_LAYOUT_PLACEMENT_H */