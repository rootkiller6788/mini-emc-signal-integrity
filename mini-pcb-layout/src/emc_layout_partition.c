/*
 * emc_layout_partition.c - PCB Zone Partitioning Implementation
 *
 * Implements zone partitioning strategies for EMC-compliant PCB layout.
 *
 * Knowledge coverage:
 *   L1: Zone type definitions, isolation parameters, bridge types
 *   L2: Zone initialization, adjacency management, signal-to-zone mapping
 *   L3: Adjacency graph construction, constraint satisfaction
 *   L4: Creepage/clearance per IEC 60664-1 & IPC-2221
 *   L5: Bridge position optimization, partition validation
 *   L6: Mixed-signal partition quality scoring
 */

#include "emc_layout_partition.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define C0            299792458.0
#define ETA0          376.730313668
#define MAX_ZONES     32
#define MAX_BRIDGES   128
#define MAX_ADJACENCIES 128

/* ================================================================
 * L2: Zone Initialization
 * ================================================================ */

int emc_zone_init(emc_zone_t *zone, emc_zone_type_t type,
                  const char *name, double area_mm2)
{
    if (!zone || !name || area_mm2 <= 0.0) return -1;

    memset(zone, 0, sizeof(emc_zone_t));
    zone->type = type;
    strncpy(zone->name, name, sizeof(zone->name) - 1);
    zone->name[sizeof(zone->name) - 1] = '\0';
    zone->area_mm2 = area_mm2;
    zone->separate_reference = 0;
    zone->isolated_power = 0;

    switch (type) {
    case EMC_ZONE_ANALOG:
        zone->max_signal_freq_hz = 100e3;
        zone->max_slew_rate_v_per_ns = 0.1;
        zone->noise_floor_uv = 10.0;
        zone->max_noise_tolerance_uv = 100.0;
        zone->reference_plane_z_ohm = 0.05;
        break;
    case EMC_ZONE_DIGITAL:
        zone->max_signal_freq_hz = 500e6;
        zone->max_slew_rate_v_per_ns = 5.0;
        zone->noise_floor_uv = 1000.0;
        zone->max_noise_tolerance_uv = 50000.0;
        zone->reference_plane_z_ohm = 0.1;
        break;
    case EMC_ZONE_POWER:
        zone->max_signal_freq_hz = 2e6;
        zone->max_slew_rate_v_per_ns = 10.0;
        zone->noise_floor_uv = 5000.0;
        zone->max_noise_tolerance_uv = 50000.0;
        zone->reference_plane_z_ohm = 0.01;
        zone->separate_reference = 1;
        break;
    case EMC_ZONE_IO:
        zone->max_signal_freq_hz = 100e6;
        zone->max_slew_rate_v_per_ns = 2.0;
        zone->noise_floor_uv = 500.0;
        zone->max_noise_tolerance_uv = 10000.0;
        zone->reference_plane_z_ohm = 0.2;
        break;
    case EMC_ZONE_SENSITIVE:
        zone->max_signal_freq_hz = 1e6;
        zone->max_slew_rate_v_per_ns = 0.01;
        zone->noise_floor_uv = 1.0;
        zone->max_noise_tolerance_uv = 10.0;
        zone->reference_plane_z_ohm = 0.01;
        zone->separate_reference = 1;
        break;
    case EMC_ZONE_QUIET_DIGITAL:
        zone->max_signal_freq_hz = 10e6;
        zone->max_slew_rate_v_per_ns = 0.5;
        zone->noise_floor_uv = 50.0;
        zone->max_noise_tolerance_uv = 200.0;
        zone->reference_plane_z_ohm = 0.1;
        break;
    case EMC_ZONE_MIXED:
        zone->max_signal_freq_hz = 100e6;
        zone->max_slew_rate_v_per_ns = 2.0;
        zone->noise_floor_uv = 100.0;
        zone->max_noise_tolerance_uv = 1000.0;
        zone->reference_plane_z_ohm = 0.05;
        zone->separate_reference = 1;
        break;
    default:
        return -1;
    }

    return 0;
}

/* ================================================================
 * L2: Adjacency and Bridge Management
 * ================================================================ */

int emc_adjacency_add(emc_partition_layout_t *layout,
                      int zone_a_id, int zone_b_id,
                      double boundary_mm, double gap_mm)
{
    if (!layout || !layout->adjacencies) return -1;
    if (zone_a_id < 0 || zone_b_id < 0) return -1;
    if (zone_a_id >= layout->num_zones || zone_b_id >= layout->num_zones)
        return -1;
    if (zone_a_id == zone_b_id) return -1;
    if (boundary_mm <= 0.0) return -1;
    if (layout->num_adjacencies >= MAX_ADJACENCIES) return -1;

    emc_zone_adjacency_t *adj =
        &layout->adjacencies[layout->num_adjacencies];
    memset(adj, 0, sizeof(emc_zone_adjacency_t));
    adj->zone_a_id = zone_a_id;
    adj->zone_b_id = zone_b_id;
    adj->shared_boundary_mm = boundary_mm;
    adj->separation_gap_mm = gap_mm;
    adj->isolation = (gap_mm > 0.0) ? EMC_ISOLATION_FUNCTIONAL
                                     : EMC_ISOLATION_NONE;
    adj->num_bridges = 0;
    adj->noise_coupling_db = 0.0;
    adj->is_low_speed_only = (gap_mm > 0.5);

    layout->num_adjacencies++;
    return 0;
}

int emc_bridge_add(emc_partition_layout_t *layout,
                   const emc_partition_bridge_t *bridge)
{
    if (!layout || !bridge || !layout->bridges) return -1;
    if (layout->num_bridges >= MAX_BRIDGES) return -1;

    layout->bridges[layout->num_bridges] = *bridge;
    layout->bridges[layout->num_bridges].bridge_id = layout->num_bridges;
    layout->num_bridges++;
    return 0;
}

void emc_partition_layout_free(emc_partition_layout_t *layout)
{
    if (!layout) return;
    free(layout->zones);
    free(layout->adjacencies);
    free(layout->bridges);
    memset(layout, 0, sizeof(emc_partition_layout_t));
}

/* ================================================================
 * L3: Signal-to-Zone Mapping and Crossing Rules
 * ================================================================ */

emc_zone_type_t emc_signal_to_zone(emc_signal_class_t signal_class)
{
    switch (signal_class) {
    case EMC_SIGNAL_NOISY_FAST:    return EMC_ZONE_DIGITAL;
    case EMC_SIGNAL_NOISY_POWER:   return EMC_ZONE_POWER;
    case EMC_SIGNAL_SENSITIVE:     return EMC_ZONE_SENSITIVE;
    case EMC_SIGNAL_QUIET_DIGITAL: return EMC_ZONE_QUIET_DIGITAL;
    case EMC_SIGNAL_EXTERNAL_IO:   return EMC_ZONE_IO;
    case EMC_SIGNAL_RF:            return EMC_ZONE_SENSITIVE;
    default:                       return EMC_ZONE_DIGITAL;
    }
}

int emc_signal_crossing_allowed(emc_signal_class_t signal_class,
                                 emc_zone_type_t from_zone,
                                 emc_zone_type_t to_zone,
                                 int has_bridge)
{
    /* Same zone: always allowed */
    if (from_zone == to_zone) return 1;

    /* Sensitive zone protection: noisy signals need bridge */
    if (to_zone == EMC_ZONE_SENSITIVE) {
        if (signal_class == EMC_SIGNAL_NOISY_FAST ||
            signal_class == EMC_SIGNAL_NOISY_POWER)
            return has_bridge ? 1 : 0;
        if (signal_class == EMC_SIGNAL_SENSITIVE ||
            signal_class == EMC_SIGNAL_RF)
            return 1;
    }

    /* Digital to analog: only with bridge and quiet signals */
    if ((from_zone == EMC_ZONE_DIGITAL && to_zone == EMC_ZONE_ANALOG) ||
        (from_zone == EMC_ZONE_ANALOG && to_zone == EMC_ZONE_DIGITAL)) {
        if (!has_bridge) return 0;
        if (signal_class == EMC_SIGNAL_QUIET_DIGITAL) return 1;
        if (signal_class == EMC_SIGNAL_SENSITIVE &&
            has_bridge) return 1;
        return 0;
    }

    /* I/O zone: any signal allowed with bridge */
    if (from_zone == EMC_ZONE_IO || to_zone == EMC_ZONE_IO) {
        return has_bridge ? 1 : 0;
    }

    /* Power zone crossing: only with specific isolation */
    if (from_zone == EMC_ZONE_POWER || to_zone == EMC_ZONE_POWER) {
        return has_bridge ? 1 : 0;
    }

    return 1;
}

/* ================================================================
 * L4: Creepage and Clearance (IEC 60664-1 & IPC-2221)
 *
 * These are fundamental safety isolation requirements that also
 * serve EMC purposes: sufficient spacing prevents arc-over that
 * would create broadband EMI.
 * ================================================================ */

double emc_min_clearance(double voltage_peak, emc_isolation_type_t isolation,
                          int pollution_degree, int coated)
{
    if (voltage_peak <= 0.0 || pollution_degree < 1 || pollution_degree > 4)
        return -1.0;

    double base;

    /* IPC-2221 functional isolation baseline */
    if (coated) {
        /* Conformal coating multiplies clearance by 0.5 */
        base = 0.003 * voltage_peak;  /* mm, for V < 500V */
    } else {
        base = 0.005 * voltage_peak;  /* mm, uncoated per IPC-2221 */
    }

    /* IEC 60664-1 pollution degree correction */
    double pd_factor[] = {1.0, 1.0, 1.4, 2.0};  /* PD 1-4 */
    base *= pd_factor[pollution_degree - 1];

    /* Isolation type multiplier */
    switch (isolation) {
    case EMC_ISOLATION_NONE:
        return base * 0.5;  /* No isolation requirement */
    case EMC_ISOLATION_FUNCTIONAL:
        return base;
    case EMC_ISOLATION_BASIC:
        return base * 1.5;
    case EMC_ISOLATION_REINFORCED:
        return base * 3.0;  /* Double basic */
    default:
        return base;
    }
}

double emc_min_creepage(double voltage_rms, double cti, int pollution_degree)
{
    if (voltage_rms <= 0.0 || cti <= 0.0 ||
        pollution_degree < 1 || pollution_degree > 4)
        return -1.0;

    /* CTI-based coefficient per IEC 60664-1 Table 4 */
    double creepage_coeff;
    if (cti >= 600.0)       creepage_coeff = 0.025;  /* Material Group I */
    else if (cti >= 400.0)  creepage_coeff = 0.04;   /* Material Group II */
    else if (cti >= 175.0)  creepage_coeff = 0.08;   /* Material Group IIIa */
    else                    creepage_coeff = 0.16;   /* Material Group IIIb */

    double base = creepage_coeff * voltage_rms + 0.5;  /* mm */

    /* Pollution degree multiplier */
    double pd_factor[] = {1.0, 1.0, 1.7, 2.5};
    base *= pd_factor[pollution_degree - 1];

    /* Minimum practical creepage */
    if (base < 0.5) base = 0.5;

    return base;
}

/* ================================================================
 * L3-L4: Coupling Estimation
 *
 * Noise coupling between adjacent zones is estimated using
 * a simplified parallel-plate capacitive coupling model
 * with frequency-dependent correction.
 * ================================================================ */

double emc_zone_coupling_estimate(const emc_partition_layout_t *layout,
                                    int zone_a_id, int zone_b_id,
                                    double freq_hz)
{
    if (!layout || freq_hz <= 0.0) return 0.0;

    /* Find the adjacency entry */
    emc_zone_adjacency_t *adj = NULL;
    for (int i = 0; i < layout->num_adjacencies; i++) {
        emc_zone_adjacency_t *a = &layout->adjacencies[i];
        if ((a->zone_a_id == zone_a_id && a->zone_b_id == zone_b_id) ||
            (a->zone_a_id == zone_b_id && a->zone_b_id == zone_a_id)) {
            adj = a;
            break;
        }
    }
    if (!adj) return 0.0;

    /* Coupling proportional to boundary length, inversely to gap */
    double boundary_m = adj->shared_boundary_mm * 1e-3;
    double gap_m = (adj->separation_gap_mm > 0.001)
                   ? adj->separation_gap_mm * 1e-3 : 0.1e-3;

    /* Capacitive coupling coefficient */
    double eps0 = 8.8541878128e-12;
    double er_avg = 4.2;  /* Typical FR-4 */
    double c_coupling = eps0 * er_avg * boundary_m / gap_m;

    /* Frequency-dependent coupling impedance */
    double z_coupling = 1.0 / (2.0 * M_PI * freq_hz * c_coupling + 1e-30);

    /* Normalize to a reference impedance (50 ohm) */
    double coupling_db = 20.0 * log10(z_coupling / 50.0);

    /* Clamp: coupling cannot be positive (passive system) */
    if (coupling_db > 0.0) coupling_db = 0.0;

    adj->noise_coupling_db = coupling_db;
    return coupling_db;
}

/* ================================================================
 * L5: Partition Validation
 *
 * Validates a partition layout against EMC design rules.
 * Each check addresses a specific EMC failure mechanism.
 * ================================================================ */

int emc_partition_validate(const emc_partition_layout_t *layout,
                            char *violations[], int max_violations)
{
    if (!layout) return -1;

    int vcount = 0;

    /* Check 1: All zones have non-zero area */
    for (int i = 0; i < layout->num_zones && vcount < max_violations; i++) {
        if (layout->zones[i].area_mm2 <= 0.0) {
            if (violations) {
                char buf[128];
                snprintf(buf, sizeof(buf),
                         "Zone %d (%s) has zero area", i,
                         layout->zones[i].name);
                violations[vcount] = strdup(buf);
            }
            vcount++;
        }
    }

    /* Check 2: Total area consistency */
    double zone_area_sum = 0.0;
    for (int i = 0; i < layout->num_zones; i++)
        zone_area_sum += layout->zones[i].area_mm2;
    if (layout->total_area_mm2 > 0.0 &&
        zone_area_sum > layout->total_area_mm2 * 1.5 &&
        vcount < max_violations) {
        if (violations) {
            char buf[128];
            snprintf(buf, sizeof(buf),
                     "Zone area sum (%.1f mm2) exceeds board area (%.1f mm2)",
                     zone_area_sum, layout->total_area_mm2);
            violations[vcount] = strdup(buf);
        }
        vcount++;
    }

    /* Check 3: Digital zones not directly adjacent to sensitive */
    for (int i = 0; i < layout->num_adjacencies && vcount < max_violations; i++) {
        emc_zone_adjacency_t *adj = &layout->adjacencies[i];
        emc_zone_type_t ta = layout->zones[adj->zone_a_id].type;
        emc_zone_type_t tb = layout->zones[adj->zone_b_id].type;

        if ((ta == EMC_ZONE_DIGITAL && tb == EMC_ZONE_SENSITIVE) ||
            (ta == EMC_ZONE_SENSITIVE && tb == EMC_ZONE_DIGITAL)) {
            if (adj->num_bridges < 1 || adj->separation_gap_mm < 0.5) {
                if (violations) {
                    char buf[128];
                    snprintf(buf, sizeof(buf),
                             "Digital-Sensitive adjacency zones %d-%d needs "
                             "at least 1 bridge and 0.5mm gap",
                             adj->zone_a_id, adj->zone_b_id);
                    violations[vcount] = strdup(buf);
                }
                vcount++;
            }
        }
    }

    /* Check 4: I/O zones have bridges */
    for (int i = 0; i < layout->num_adjacencies && vcount < max_violations; i++) {
        emc_zone_adjacency_t *adj = &layout->adjacencies[i];
        emc_zone_type_t ta = layout->zones[adj->zone_a_id].type;
        emc_zone_type_t tb = layout->zones[adj->zone_b_id].type;

        if ((ta == EMC_ZONE_IO || tb == EMC_ZONE_IO) &&
            adj->num_bridges < 1) {
            if (violations) {
                char buf[128];
                snprintf(buf, sizeof(buf),
                         "I/O zone adjacency %d-%d has no bridge",
                         adj->zone_a_id, adj->zone_b_id);
                violations[vcount] = strdup(buf);
            }
            vcount++;
        }
    }

    return vcount;
}

/* ================================================================
 * L5: Partition Quality Scoring
 *
 * Quality score is a weighted composite metric that evaluates
 * the overall EMC robustness of the PCB partition layout.
 * ================================================================ */

double emc_partition_quality_score(const emc_partition_layout_t *layout)
{
    if (!layout || layout->num_zones < 1) return 0.0;

    double score = 0.0;

    /* 1. Zone type distribution balance (25 pts) */
    int type_counts[EMC_ZONE_COUNT];
    memset(type_counts, 0, sizeof(type_counts));
    for (int i = 0; i < layout->num_zones; i++)
        type_counts[layout->zones[i].type]++;

    double balance = 0.0;
    for (int t = 0; t < EMC_ZONE_COUNT; t++) {
        if (type_counts[t] > 0) balance += 1.0;
    }
    score += (balance / fmax(1.0, (double)layout->num_zones)) * 25.0;

    /* 2. Boundary interface quality (20 pts) */
    if (layout->num_adjacencies > 0) {
        double good_boundaries = 0.0;
        for (int i = 0; i < layout->num_adjacencies; i++) {
            emc_zone_adjacency_t *adj = &layout->adjacencies[i];
            if (adj->num_bridges > 0 ||
                adj->separation_gap_mm >= 0.5) good_boundaries += 1.0;
        }
        score += (good_boundaries / layout->num_adjacencies) * 20.0;
    } else {
        score += 20.0;  /* No adjacencies = no conflicts */
    }

    /* 3. Bridge adequacy (20 pts) */
    if (layout->num_bridges > 0) {
        int bridges_per_boundary =
            layout->num_bridges / fmax(1, layout->num_adjacencies);
        double bridge_score = fmin(bridges_per_boundary / 3.0, 1.0);
        score += bridge_score * 20.0;
    } else if (layout->num_adjacencies == 0) {
        score += 20.0;
    }

    /* 4. Isolation compliance (20 pts) */
    int violations = emc_partition_validate(layout, NULL, 0);
    if (violations >= 0) {
        double isolation_factor = 1.0 / (1.0 + violations * 0.2);
        score += isolation_factor * 20.0;
    }

    /* 5. Return path continuity (15 pts) */
    if (emc_reference_continuity_check(layout))
        score += 15.0;

    return fmin(score, 100.0);
}

/* ================================================================
 * L5: Bridge Position Optimization
 *
 * Distributes bridges along a zone boundary to minimize
 * the maximum slot segment length, suppressing slot antenna
 * radiation below the target frequency.
 * ================================================================ */

int emc_optimal_bridge_positions(const emc_partition_layout_t *layout,
                                  int zone_a_id, int zone_b_id,
                                  double max_freq_hz, double er_eff,
                                  double *positions, int max_positions)
{
    if (!layout || !positions || max_positions < 2) return -1;
    if (max_freq_hz <= 0.0 || er_eff <= 1.0) return -1;

    /* Find the adjacency */
    emc_zone_adjacency_t *adj = NULL;
    for (int i = 0; i < layout->num_adjacencies; i++) {
        emc_zone_adjacency_t *a = &layout->adjacencies[i];
        if ((a->zone_a_id == zone_a_id && a->zone_b_id == zone_b_id) ||
            (a->zone_a_id == zone_b_id && a->zone_b_id == zone_a_id)) {
            adj = a;
            break;
        }
    }
    if (!adj) return -1;

    /* Maximum slot length for lambda/10 suppression at f_max */
    double lambda_max = C0 / (max_freq_hz * sqrt(er_eff));
    double max_slot_m = lambda_max / 10.0;

    double boundary_m = adj->shared_boundary_mm * 1e-3;

    /* Number of bridges needed */
    int n_bridges = (int)ceil(boundary_m / max_slot_m);
    if (n_bridges > max_positions / 2) n_bridges = max_positions / 2;
    if (n_bridges < 1) n_bridges = 1;

    /* Distribute evenly along the boundary */
    double spacing = boundary_m / (n_bridges + 1);
    for (int i = 0; i < n_bridges && i * 2 + 1 < max_positions; i++) {
        positions[i * 2]     = (i + 1) * spacing * 1000.0;  /* x in mm */
        positions[i * 2 + 1] = 0.0;  /* y in mm (on boundary) */
    }

    return n_bridges;
}

emc_bridge_type_t emc_suggest_bridge(int needs_dc_isolation,
                                       double max_signal_freq_hz,
                                       double max_noise_freq_hz,
                                       double isolation_voltage)
{
    if (isolation_voltage > 50.0) {
        return EMC_BRIDGE_ISOLATOR;  /* Galvanic isolation required */
    }

    if (needs_dc_isolation && max_signal_freq_hz < 1e6) {
        return EMC_BRIDGE_STITCH_CAP;  /* AC coupling for low-freq signals */
    }

    if (max_noise_freq_hz > 50e6) {
        return EMC_BRIDGE_FERRITE_BEAD;  /* HF noise suppression */
    }

    if (!needs_dc_isolation && max_noise_freq_hz > 10e6) {
        return EMC_BRIDGE_COMMON_MODE;  /* CM noise rejection */
    }

    return EMC_BRIDGE_NARROW_TRACE;  /* Default: simple DC connection */
}

int emc_build_adjacency_matrix(const emc_partition_layout_t *layout,
                                uint8_t *adj_matrix, size_t matrix_bytes)
{
    if (!layout || !adj_matrix) return -1;

    int n = layout->num_zones;
    size_t needed = ((size_t)n * (n - 1)) / 8 + 1;
    if (matrix_bytes < needed) return -1;

    memset(adj_matrix, 0, needed);

    for (int i = 0; i < layout->num_adjacencies; i++) {
        int a = layout->adjacencies[i].zone_a_id;
        int b = layout->adjacencies[i].zone_b_id;
        if (a >= n || b >= n) continue;

        /* Store in upper triangular bit matrix */
        if (a > b) { int t = a; a = b; b = t; }
        size_t bit_idx = (size_t)a * n - ((size_t)a * (a + 1)) / 2 + (b - a - 1);
        size_t byte_idx = bit_idx / 8;
        int bit_offset = (int)(bit_idx % 8);

        if (byte_idx < needed)
            adj_matrix[byte_idx] |= (1u << bit_offset);
    }

    return 0;
}

int emc_reference_continuity_check(const emc_partition_layout_t *layout)
{
    if (!layout || layout->num_zones < 1) return 0;

    /* A simple check: for each zone, verify at least one adjacent
     * zone shares a reference (no moat without bridge). Zones
     * with separate_reference=1 are intentionally isolated. */
    for (int i = 0; i < layout->num_zones; i++) {
        if (layout->zones[i].separate_reference) continue;

        int has_connection = 0;
        for (int j = 0; j < layout->num_adjacencies; j++) {
            emc_zone_adjacency_t *adj = &layout->adjacencies[j];
            if (adj->zone_a_id == i || adj->zone_b_id == i) {
                if (adj->separation_gap_mm == 0.0 || adj->num_bridges > 0) {
                    has_connection = 1;
                    break;
                }
            }
        }
        if (!has_connection && layout->num_adjacencies > 0)
            return 0;
    }

    return 1;
}

double emc_max_slot_length(const emc_partition_layout_t *layout)
{
    if (!layout || layout->num_adjacencies < 1) return 0.0;

    double max_length = 0.0;
    for (int i = 0; i < layout->num_adjacencies; i++) {
        emc_zone_adjacency_t *adj = &layout->adjacencies[i];
        if (adj->separation_gap_mm > 0.0 && adj->num_bridges == 0) {
            /* Unbridged gap -> entire boundary is a slot */
            if (adj->shared_boundary_mm > max_length)
                max_length = adj->shared_boundary_mm;
        } else if (adj->num_bridges > 0) {
            /* With bridges, max slot = boundary / (bridges + 1) */
            double slot_segment =
                adj->shared_boundary_mm / (adj->num_bridges + 1);
            if (slot_segment > max_length)
                max_length = slot_segment;
        }
    }

    return max_length;
}
