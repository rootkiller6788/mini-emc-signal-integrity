/*
 * emc_layout_iofilter.h - I/O Connector EMC and Filter Layout
 *
 * Part of mini-electronic-info / mini-emc-signal-integrity / mini-pcb-layout
 *
 * Core Definitions (L1):
 *   - Common-mode (CM) vs differential-mode (DM) filtering
 *   - Connector pin assignment, pinout EMC metrics
 *   - Ferrite bead impedance curve, common-mode choke parameters
 *   - I/O filter insertion loss, filter order
 *   - Cable shield termination types
 *
 * Core Concepts (L2):
 *   - Filter placement: as close to connector as possible
 *   - "Dirty box" concept: connector zone isolation
 *   - Pin mapping for minimal crosstalk: power/ground between signals
 *   - Cable shield termination: 360-degree vs pigtail
 *   - CM choke saturation and frequency response
 *
 * Mathematical Structures (L3):
 *   - LC/CLC/Pi/T filter transfer functions with parasitic models
 *   - Common-mode to differential-mode conversion analysis
 *   - Connector pin coupling matrix (capacitive and inductive)
 *   - Two-port network analysis for filter + connector cascade
 *
 * Fundamental Laws (L4):
 *   - Filter insertion loss: IL_dB = 20*log10(|V_without/V_with|)
 *   - CM choke: Z_cm(omega) = j*omega*L_cm + R_core(omega)
 *   - Ferrite bead: Z(omega) = R(omega) + j*omega*L(omega)
 *   - Maximum power transfer theorem applied to CM noise
 *   - Transmission line termination at connector boundary
 *
 * Algorithms (L5):
 *   - Optimal pin assignment: minimize total coupling energy
 *   - Multi-stage filter synthesis for broadband suppression
 *   - Ferrite bead selection algorithm (freq vs Z vs DC bias)
 *
 * References:
 *   - Paul, "Introduction to EMC", Ch.6 "EMC Filters"
 *   - Ott, "Electromagnetic Compatibility Engineering", Ch.11, Ch.19
 *   - Williams, "EMC for Product Designers", 5th Ed., Newnes 2016
 *   - Murata, "Ferrite Bead Selection Guide", Application Manual
 *   - IEC 61000-4-6, "Conducted Disturbances Induced by RF Fields"
 */

#ifndef EMC_LAYOUT_IOFILTER_H
#define EMC_LAYOUT_IOFILTER_H

#include <stddef.h>

/* ================================================================
 * L1: Core Definitions - I/O Filter Types and Parameters
 * ================================================================ */

typedef enum {
    EMC_IO_USB        = 0,
    EMC_IO_ETHERNET   = 1,
    EMC_IO_HDMI       = 2,
    EMC_IO_GPIO       = 3,
    EMC_IO_ANALOG_IN  = 4,
    EMC_IO_ANALOG_OUT = 5,
    EMC_IO_POWER_IN   = 6,
    EMC_IO_CAN_RS485  = 7,
    EMC_IO_COUNT      = 8
} emc_io_type_t;

typedef enum {
    EMC_FILTER_NONE      = 0,
    EMC_FILTER_RC_LP     = 1,
    EMC_FILTER_LC_LP     = 2,
    EMC_FILTER_CLC_PI    = 3,
    EMC_FILTER_LCL_T     = 4,
    EMC_FILTER_CM_CHOKE  = 5,
    EMC_FILTER_FERRITE   = 6,
    EMC_FILTER_TVS_ESD   = 7
} emc_filter_topology_t;

typedef enum {
    EMC_SHIELD_TERM_360      = 0,
    EMC_SHIELD_TERM_PIGTAIL  = 1,
    EMC_SHIELD_TERM_CAPACITIVE = 2,
    EMC_SHIELD_TERM_FLOATING = 3
} emc_shield_termination_t;

typedef struct {
    int pin_number;
    char signal_name[32];
    double max_frequency_hz;
    double max_voltage_v;
    double max_current_a;
    double impedance_ohm;
    double noise_emission_dbuv;
    double noise_susceptibility_dbuv;
    int is_differential;
    int is_noisy;
    int is_sensitive;
    int requires_filter;
    int requires_shield;
} emc_connector_pin_t;

typedef struct {
    emc_io_type_t io_type;
    int num_pins;
    emc_connector_pin_t *pins;
    double connector_width_mm;
    double connector_height_mm;
    double pos_x_mm;
    double pos_y_mm;
    emc_shield_termination_t shield_termination;
} emc_connector_t;

typedef struct {
    emc_filter_topology_t topology;
    double r_series_ohm;
    double c_shunt_f;
    double l_series_h;
    double cutoff_freq_hz;
    double insertion_loss_at_100mhz_db;
    double component_pos_x_mm;
    double component_pos_y_mm;
    double distance_to_connector_mm;
} emc_io_filter_t;

typedef struct {
    double dc_resistance_ohm;
    double inductance_h;
    double saturation_current_a;
    double self_resonant_freq_hz;
    double cm_impedance_at_100mhz_ohm;
    double leakage_inductance_h;
} emc_cm_choke_t;

typedef struct {
    double impedance_at_100mhz_ohm;
    double dc_resistance_ohm;
    double rated_current_a;
    double rated_current_derated_a;
    double inductance_at_low_freq_h;
    double peak_z_frequency_hz;
    double package_size_mm[3];
} emc_ferrite_bead_t;

typedef struct {
    double insertion_loss_db;
    double cm_rejection_db;
    double crosstalk_between_pins_db;
    double filter_effectiveness_pct;
    int passes_iec_61000_4_6;
    double quality_score;
} emc_io_result_t;

/* ================================================================
 * L2-L3: Filter Design Functions
 * ================================================================ */

int emc_connector_pin_init(emc_connector_pin_t *pin,
                            int pin_number,
                            const char *signal_name,
                            emc_io_type_t io_type);

int emc_filter_init(emc_io_filter_t *filter,
                     emc_filter_topology_t topology);

double emc_filter_cutoff_freq(const emc_io_filter_t *filter);

double emc_filter_insertion_loss(const emc_io_filter_t *filter,
                                   double frequency_hz);

int emc_filter_design_rc(emc_io_filter_t *filter,
                           double cutoff_hz,
                           double source_impedance_ohm,
                           double load_impedance_ohm);

int emc_filter_design_lc(emc_io_filter_t *filter,
                           double cutoff_hz,
                           double characteristic_impedance_ohm);

int emc_filter_design_pi(emc_io_filter_t *filter,
                           double cutoff_hz,
                           double characteristic_impedance_ohm);

/* ================================================================
 * L2-L4: Connector EMC Functions
 * ================================================================ */

double emc_pin_crosstalk_estimate(const emc_connector_pin_t *pin_a,
                                    const emc_connector_pin_t *pin_b,
                                    double connector_pitch_mm,
                                    double frequency_hz);

double emc_connector_crosstalk_matrix(const emc_connector_t *conn,
                                        double frequency_hz,
                                        double *coupling_db_matrix,
                                        int matrix_size);

int emc_optimal_pin_assignment(emc_connector_t *conn);

double emc_shield_termination_se(emc_shield_termination_t termination,
                                   double frequency_hz,
                                   double pigtail_length_mm);

/* ================================================================
 * L4-L5: Ferrite and CM Choke Selection
 * ================================================================ */

int emc_ferrite_bead_init(emc_ferrite_bead_t *bead,
                            double z_at_100mhz,
                            double rated_current_a,
                            const char *package_mm);

int emc_cm_choke_init(emc_cm_choke_t *choke,
                        double inductance_h,
                        double rated_current_a);

double emc_ferrite_bead_z(const emc_ferrite_bead_t *bead,
                            double frequency_hz,
                            double dc_bias_current_a);

double emc_cm_choke_cm_z(const emc_cm_choke_t *choke,
                           double frequency_hz);

double emc_cm_choke_dm_z(const emc_cm_choke_t *choke,
                           double frequency_hz);

int emc_select_ferrite_bead(double target_z_at_freq_ohm,
                              double target_freq_hz,
                              double max_dc_current_a,
                              emc_ferrite_bead_t *result);

/* ================================================================
 * L5-L6: System-Level I/O EMC Assessment
 * ================================================================ */

int emc_io_emc_assess(const emc_connector_t *conn,
                       const emc_io_filter_t *filter,
                       double frequency_hz,
                       emc_io_result_t *result);

double emc_io_emc_quality_score(const emc_io_result_t *result);

int emc_io_filter_placement_validate(const emc_io_filter_t *filter,
                                       const emc_connector_t *conn,
                                       double max_distance_to_conn_mm);

double emc_cable_emission_estimate(double signal_voltage_v,
                                     double signal_frequency_hz,
                                     double cable_length_m,
                                     double cm_impedance_ohm);

void emc_connector_free(emc_connector_t *conn);

#endif /* EMC_LAYOUT_IOFILTER_H */