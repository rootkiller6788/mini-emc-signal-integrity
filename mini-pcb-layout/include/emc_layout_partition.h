/*
 * emc_layout_partition.h — PCB Zone Partitioning for EMC
 *
 * Part of mini-electronic-info / mini-emc-signal-integrity / mini-pcb-layout
 *
 * Core Definitions (L1):
 *   - PCB zone types (analog, digital, power, I/O, sensitive, quiet)
 *   - Isolation voltage, creepage distance, clearance distance
 *   - Partition boundary, bridge/stitching capacitor
 *   - Zone adjacency, zone budget (area ratio)
 *
 * Core Concepts (L2):
 *   - Mixed-signal partition strategy (keep analog separate from digital)
 *   - Star-ground topology vs bus-ground topology
 *   - Single-point grounding vs multi-point grounding
 *   - Partition bridge placement for controlled return current
 *   - "Moating" — intentional gaps in ground planes
 *
 * Mathematical Structures (L3):
 *   - Partition adjacency graph (undirected weighted)
 *   - Zone constraint satisfaction problem (CSP)
 *
 * Fundamental Laws (L4):
 *   - Maxwell boundary conditions at dielectric/conductor discontinuities
 *   - Faraday's law applied to slot antennas in split planes
 *   - Image current theory for return path at partition gaps
 *   - Creepage/clearance standards: IEC 60664-1, IPC-2221
 *
 * References:
 *   - Paul, "Introduction to Electromagnetic Compatibility", 2nd Ed., Wiley 2006
 *   - Ott, "Electromagnetic Compatibility Engineering", Wiley 2009
 *   - Montrose, "PCB Design Techniques for EMC Compliance", IEEE 2000
 *   - IPC-2221, "Generic Standard on Printed Board Design"
 *   - IEC 60664-1, "Insulation coordination for equipment"
 */

#ifndef EMC_LAYOUT_PARTITION_H
#define EMC_LAYOUT_PARTITION_H

#include <stddef.h>
#include <stdint.h>

/* ================================================================
 * L1: Core Definitions — PCB Zone Types and Parameters
 * ================================================================ */

/**
 * Zone type classification for EMC partitioning.
 *
 * Each zone has a different electromagnetic personality:
 * - Analog zones: low-level signals, high impedance, susceptible to noise
 * - Digital zones: fast edges, generate broadband EMI
 * - Power zones: high di/dt, dv/dt switching transients
 * - I/O zones: interface between internal circuits and external cables
 * - Sensitive zones: extremely low-noise requirements (RF front-end)
 */
typedef enum {
    EMC_ZONE_ANALOG         = 0,
    EMC_ZONE_DIGITAL        = 1,
    EMC_ZONE_POWER          = 2,
    EMC_ZONE_IO             = 3,
    EMC_ZONE_SENSITIVE      = 4,
    EMC_ZONE_QUIET_DIGITAL  = 5,
    EMC_ZONE_MIXED          = 6,
    EMC_ZONE_COUNT          = 7
} emc_zone_type_t;

typedef enum {
    EMC_ISOLATION_NONE      = 0,
    EMC_ISOLATION_FUNCTIONAL = 1,
    EMC_ISOLATION_BASIC     = 2,
    EMC_ISOLATION_REINFORCED = 3
} emc_isolation_type_t;

typedef enum {
    EMC_BRIDGE_NONE         = 0,
    EMC_BRIDGE_STITCH_CAP   = 1,
    EMC_BRIDGE_FERRITE_BEAD = 2,
    EMC_BRIDGE_COMMON_MODE  = 3,
    EMC_BRIDGE_NARROW_TRACE = 4,
    EMC_BRIDGE_ISOLATOR     = 5
} emc_bridge_type_t;

typedef struct {
    int bridge_id;
    double position_x_mm;
    double position_y_mm;
    double width_mm;
    emc_bridge_type_t type;
    double component_value;
} emc_partition_bridge_t;

typedef struct {
    int zone_id;
    emc_zone_type_t type;
    char name[32];
    double area_mm2;
    double center_x_mm;
    double center_y_mm;
    double max_signal_freq_hz;
    double max_slew_rate_v_per_ns;
    double reference_plane_z_ohm;
    int separate_reference;
    int isolated_power;
    double noise_floor_uv;
    double max_noise_tolerance_uv;
} emc_zone_t;

typedef struct {
    int zone_a_id;
    int zone_b_id;
    double shared_boundary_mm;
    double separation_gap_mm;
    emc_isolation_type_t isolation;
    int num_bridges;
    double noise_coupling_db;
    int is_low_speed_only;
} emc_zone_adjacency_t;

typedef struct {
    emc_zone_t *zones;
    int num_zones;
    emc_zone_adjacency_t *adjacencies;
    int num_adjacencies;
    emc_partition_bridge_t *bridges;
    int num_bridges;
    double board_width_mm;
    double board_height_mm;
    int num_layers;
    double total_area_mm2;
} emc_partition_layout_t;

typedef enum {
    EMC_SIGNAL_NOISY_FAST    = 0,
    EMC_SIGNAL_NOISY_POWER   = 1,
    EMC_SIGNAL_SENSITIVE     = 2,
    EMC_SIGNAL_QUIET_DIGITAL = 3,
    EMC_SIGNAL_EXTERNAL_IO   = 4,
    EMC_SIGNAL_RF            = 5
} emc_signal_class_t;

/* ================================================================
 * L2: Zone Partition Strategy
 * ================================================================ */

int emc_zone_init(emc_zone_t *zone, emc_zone_type_t type,
                  const char *name, double area_mm2);

int emc_adjacency_add(emc_partition_layout_t *layout,
                      int zone_a_id, int zone_b_id,
                      double boundary_mm, double gap_mm);

int emc_bridge_add(emc_partition_layout_t *layout,
                   const emc_partition_bridge_t *bridge);

double emc_min_clearance(double voltage_peak, emc_isolation_type_t isolation,
                          int pollution_degree, int coated);

double emc_min_creepage(double voltage_rms, double cti, int pollution_degree);

/* ================================================================
 * L3: Zone Assignment and Optimization
 * ================================================================ */

emc_zone_type_t emc_signal_to_zone(emc_signal_class_t signal_class);

int emc_signal_crossing_allowed(emc_signal_class_t signal_class,
                                 emc_zone_type_t from_zone,
                                 emc_zone_type_t to_zone,
                                 int has_bridge);

double emc_zone_coupling_estimate(const emc_partition_layout_t *layout,
                                    int zone_a_id, int zone_b_id,
                                    double freq_hz);

int emc_partition_validate(const emc_partition_layout_t *layout,
                            char *violations[], int max_violations);

double emc_partition_quality_score(const emc_partition_layout_t *layout);

int emc_optimal_bridge_positions(const emc_partition_layout_t *layout,
                                  int zone_a_id, int zone_b_id,
                                  double max_freq_hz, double er_eff,
                                  double *positions, int max_positions);

emc_bridge_type_t emc_suggest_bridge(int needs_dc_isolation,
                                       double max_signal_freq_hz,
                                       double max_noise_freq_hz,
                                       double isolation_voltage);

/* ================================================================
 * L5: Graph-Based Zone Optimization
 * ================================================================ */

int emc_build_adjacency_matrix(const emc_partition_layout_t *layout,
                                uint8_t *adj_matrix, size_t matrix_bytes);

int emc_reference_continuity_check(const emc_partition_layout_t *layout);

double emc_max_slot_length(const emc_partition_layout_t *layout);

/**
 * Free all dynamically allocated memory in a partition layout.
 * Must be called to avoid leaks when done with the layout.
 *
 * @param layout: Layout to free (pointers set to NULL after free)
 */
void emc_partition_layout_free(emc_partition_layout_t *layout);

#endif /* EMC_LAYOUT_PARTITION_H */
