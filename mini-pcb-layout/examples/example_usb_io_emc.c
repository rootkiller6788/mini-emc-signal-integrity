/* example_usb_io_emc.c
 * End-to-end example: USB 2.0 I/O connector EMC design
 * Demonstrates filter design, pin assignment, shield termination,
 * ferrite bead selection, and compliance assessment.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "emc_layout_iofilter.h"
#include "emc_layout_shielding.h"

int main(void) {
    printf("=== USB 2.0 High-Speed I/O EMC Design ===\n\n");

    /* Define USB connector pins */
    emc_connector_t conn;
    memset(&conn, 0, sizeof(conn));
    emc_connector_pin_t pins[5];
    conn.pins = pins; conn.num_pins = 5;
    conn.io_type = EMC_IO_USB;
    conn.shield_termination = EMC_SHIELD_TERM_360;

    emc_connector_pin_init(&pins[0], 1, "VBUS", EMC_IO_POWER_IN);
    pins[0].max_current_a = 0.5;
    emc_connector_pin_init(&pins[1], 2, "D-", EMC_IO_USB);
    emc_connector_pin_init(&pins[2], 3, "D+", EMC_IO_USB);
    emc_connector_pin_init(&pins[3], 4, "ID", EMC_IO_GPIO);
    emc_connector_pin_init(&pins[4], 5, "GND", EMC_IO_GPIO);

    printf("USB Connector Pinout:\n");
    printf("  Pin %d: %-8s (diff=%d, filter=%d, shield=%d)\n",
           1, pins[0].signal_name, pins[0].is_differential,
           pins[0].requires_filter, pins[0].requires_shield);
    for (int i = 1; i < 5; i++) {
        printf("  Pin %d: %-8s (diff=%d, fmax=%.0f MHz, Z=%.0f ohm)\n",
               i+1, pins[i].signal_name, pins[i].is_differential,
               pins[i].max_frequency_hz/1e6, pins[i].impedance_ohm);
    }

    /* Pin crosstalk analysis */
    printf("\n--- Pin Crosstalk Matrix at 240 MHz ---\n");
    double coupling[25];  /* 5x5 matrix */
    double worst = emc_connector_crosstalk_matrix(&conn, 240e6, coupling, 25);
    printf("Worst-case crosstalk: %.1f dB\n", worst);
    printf("Crosstalk matrix (dB):\n");
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            printf("%6.1f ", coupling[i*5 + j]);
        }
        printf("\n");
    }

    /* Design LC filter for VBUS (power input filtering) */
    printf("\n--- VBUS Power Filter Design ---\n");
    emc_io_filter_t vbus_filter;
    emc_filter_design_lc(&vbus_filter, 100e3, 1.0);
    vbus_filter.distance_to_connector_mm = 5;
    double il_10mhz = emc_filter_insertion_loss(&vbus_filter, 10e6);
    double il_100mhz = emc_filter_insertion_loss(&vbus_filter, 100e6);
    printf("LC Filter: L=%.2f uH, C=%.0f nF\n",
           vbus_filter.l_series_h * 1e6,
           vbus_filter.c_shunt_f * 1e9);
    printf("  Insertion loss @ 10 MHz: %.1f dB\n", il_10mhz);
    printf("  Insertion loss @ 100 MHz: %.1f dB\n", il_100mhz);

    /* Design CM choke for D+/D- */
    printf("\n--- Common-Mode Choke for D+/D- ---\n");
    emc_cm_choke_t choke;
    emc_cm_choke_init(&choke, 90e-6, 0.5);
    double z_cm_100m = emc_cm_choke_cm_z(&choke, 100e6);
    double z_dm_100m = emc_cm_choke_dm_z(&choke, 100e6);
    printf("CM Choke: L_cm=%.0f uH, L_leak=%.3f uH\n",
           choke.inductance_h * 1e6,
           choke.leakage_inductance_h * 1e6);
    printf("  Z_cm @ 100 MHz: %.0f ohm\n", z_cm_100m);
    printf("  Z_dm @ 100 MHz: %.1f ohm (very low = no DM impact)\n", z_dm_100m);

    /* Ferrite bead for VBUS */
    printf("\n--- VBUS Ferrite Bead Selection ---\n");
    emc_ferrite_bead_t bead;
    emc_select_ferrite_bead(600, 100e6, 0.5, &bead);
    printf("Selected: %s package, Z@100MHz=%.0f ohm, Idc=%.1f A\n",
           bead.package_size_mm[0] >= 2.0 ? "0805" : "0603",
           bead.impedance_at_100mhz_ohm,
           bead.rated_current_a);
    printf("  Z @ 100 MHz (0 A bias): %.0f ohm\n",
           emc_ferrite_bead_z(&bead, 100e6, 0));
    printf("  Z @ 100 MHz (0.5 A bias): %.0f ohm (derated)\n",
           emc_ferrite_bead_z(&bead, 100e6, 0.5));

    /* Shield termination effectiveness */
    printf("\n--- Shield Termination Analysis ---\n");
    double se_360 = emc_shield_termination_se(EMC_SHIELD_TERM_360, 240e6, 0);
    double se_pigtail_10 = emc_shield_termination_se(
        EMC_SHIELD_TERM_PIGTAIL, 240e6, 10);
    printf("360-degree termination SE: %.1f dB\n", se_360);
    printf("10mm pigtail termination SE: %.1f dB\n", se_pigtail_10);
    printf("Pigtail penalty: %.1f dB\n", se_360 - se_pigtail_10);

    /* System-level EMC assessment */
    printf("\n--- System-Level I/O EMC Assessment ---\n");
    emc_io_filter_t dplus_filter;
    emc_filter_design_rc(&dplus_filter, 500e6, 90, 90);
    emc_io_result_t result;
    emc_io_emc_assess(&conn, &dplus_filter, 240e6, &result);
    printf("Insertion loss: %.1f dB\n", result.insertion_loss_db);
    printf("CM rejection: %.1f dB\n", result.cm_rejection_db);
    printf("Pin crosstalk: %.1f dB\n", result.crosstalk_between_pins_db);
    printf("Filter effectiveness: %.0f%%\n",
           result.filter_effectiveness_pct * 100);
    printf("IEC 61000-4-6: %s\n",
           result.passes_iec_61000_4_6 ? "PASS" : "FAIL (needs improvement)");
    printf("Quality score: %.1f / 100\n", result.quality_score);

    /* Cable emission estimate */
    printf("\n--- Cable Emission Estimate ---\n");
    double emi_1m = emc_cable_emission_estimate(3.3, 240e6, 1.0, choke.cm_impedance_at_100mhz_ohm);
    double emi_3m = emc_cable_emission_estimate(3.3, 240e6, 3.0, choke.cm_impedance_at_100mhz_ohm);
    printf("1m cable: %.1f dBuV/m\n", emi_1m);
    printf("3m cable: %.1f dBuV/m\n", emi_3m);

    /* Edge stitching for connector area */
    printf("\n--- Board Edge Stitching near Connector ---\n");
    double edge_pitch = emc_edge_stitching_pitch(1e9, 4.2);
    printf("Edge via pitch at 1 GHz: %.2f mm\n", edge_pitch);
    int edge_vias = emc_edge_stitching_via_count(50, 1e9, 4.2);
    printf("Stitching vias for 50mm connector edge: %d\n", edge_vias);

    printf("\n=== Example complete ===\n");
    return 0;
}
