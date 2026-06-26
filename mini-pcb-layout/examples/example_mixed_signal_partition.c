/* example_mixed_signal_partition.c
 * End-to-end example: Mixed-signal PCB partition for ADC application
 * Demonstrates zone definition, adjacency, bridge placement, and validation.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "emc_layout_partition.h"
#include "emc_layout_ground.h"

int main(void) {
    printf("=== Mixed-Signal PCB Partition for ADC System ===\n\n");

    /* Define zones: 3-zone mixed-signal board (Digital MCU, Analog ADC, I/O USB) */
    emc_zone_t zones[3];
    emc_zone_adjacency_t adjs[4];
    emc_partition_bridge_t bridges[8];
    emc_partition_layout_t layout = {zones, 3, adjs, 0, bridges, 0, 100, 80, 4, 8000};

    emc_zone_init(&zones[0], EMC_ZONE_DIGITAL, "MCU+FPGA", 4000);
    zones[0].center_x_mm = 30; zones[0].center_y_mm = 40;

    emc_zone_init(&zones[1], EMC_ZONE_SENSITIVE, "24-bit ADC", 1500);
    zones[1].center_x_mm = 70; zones[1].center_y_mm = 40;

    emc_zone_init(&zones[2], EMC_ZONE_IO, "USB+UART", 2500);
    zones[2].center_x_mm = 50; zones[2].center_y_mm = 10;

    printf("Zones defined:\n");
    for (int i = 0; i < 3; i++) {
        printf("  Zone %d: %s (type=%d, area=%.0f mm2, fmax=%.0f MHz)\n",
               i, zones[i].name, zones[i].type, zones[i].area_mm2,
               zones[i].max_signal_freq_hz / 1e6);
    }

    /* Add adjacencies */
    emc_adjacency_add(&layout, 0, 1, 60, 2.0);  /* Digital-Analog: 2mm moat */
    emc_adjacency_add(&layout, 0, 2, 50, 0.0);  /* Digital-IO: contiguous */
    emc_adjacency_add(&layout, 1, 2, 40, 1.0);  /* Analog-IO: 1mm gap */
    layout.num_adjacencies = 3;

    printf("\nAdjacencies:\n");
    for (int i = 0; i < layout.num_adjacencies; i++) {
        printf("  %s <-> %s: boundary=%.0f mm, gap=%.1f mm\n",
               zones[adjs[i].zone_a_id].name,
               zones[adjs[i].zone_b_id].name,
               adjs[i].shared_boundary_mm,
               adjs[i].separation_gap_mm);
    }

    /* Add bridges across critical boundaries */
    emc_partition_bridge_t b;
    memset(&b, 0, sizeof(b));
    b.type = EMC_BRIDGE_STITCH_CAP;
    b.component_value = 10e-9;  /* 10 nF stitching cap */
    b.width_mm = 0.5;
    b.position_x_mm = 30; b.position_y_mm = 40;
    emc_bridge_add(&layout, &b);

    b.position_x_mm = 70; b.position_y_mm = 40;
    emc_bridge_add(&layout, &b);

    b.type = EMC_BRIDGE_FERRITE_BEAD;
    b.component_value = 600;  /* 600 ohm @ 100 MHz */
    b.position_x_mm = 50; b.position_y_mm = 25;
    emc_bridge_add(&layout, &b);

    printf("\nBridges placed: %d\n", layout.num_bridges);

    /* Validate partition */
    printf("\n--- Partition Validation ---\n");
    char *violations[10];
    int nv = emc_partition_validate(&layout, violations, 10);
    printf("Violations found: %d\n", nv);
    for (int i = 0; i < nv && i < 10; i++) {
        if (violations[i]) {
            printf("  [%d] %s\n", i+1, violations[i]);
            free(violations[i]);
        }
    }

    /* Quality score */
    double quality = emc_partition_quality_score(&layout);
    printf("\nPartition Quality Score: %.1f / 100\n", quality);

    /* Gap analysis */
    emc_ground_plane_t plane;
    emc_ground_plane_init(&plane, EMC_GND_SOLID, 0.1, 0.08, 4.2);
    double max_gap = emc_max_ground_gap(1e9, 4.2);
    printf("Max allowable ground gap at 1 GHz: %.2f mm\n", max_gap * 1000);

    double slot = emc_max_slot_length(&layout);
    printf("Maximum slot length in layout: %.1f mm\n", slot);
    if (slot > max_gap * 1000) {
        printf("WARNING: Slot length exceeds lambda/10 limit!\n");
        printf("  Consider adding more bridges to break up the slot.\n");
    } else {
        printf("OK: Slot length within lambda/10 limit.\n");
    }

    /* Bridge suggestion */
    emc_bridge_type_t suggested = emc_suggest_bridge(0, 100e6, 50e6, 0);
    printf("\nRecommended bridge type for Digital-Analog: %d\n", suggested);

    /* Creepage/clearance */
    double clearance = emc_min_clearance(48, EMC_ISOLATION_BASIC, 2, 0);
    double creepage = emc_min_creepage(48, 300, 2);
    printf("\nSafety isolation (48V): clearance=%.2f mm, creepage=%.2f mm\n",
           clearance, creepage);

    printf("\n=== Example complete ===\n");
    return 0;
}
