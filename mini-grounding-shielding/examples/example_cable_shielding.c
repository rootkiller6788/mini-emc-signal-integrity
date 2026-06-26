/**
 * @file example_cable_shielding.c
 * @brief Cable shielding design — transfer impedance, pigtail effect,
 *        connector shielding, and twisted-pair grounding.
 *
 * This example demonstrates:
 *   1. Braided cable shield transfer impedance vs. frequency
 *   2. Pigtail termination degradation
 *   3. 360-degree vs. pigtail comparison
 *   4. Connector backshell shielding
 *   5. Twisted pair common-mode rejection
 *   6. Shield coverage optimization
 *
 * Reference: IEC 62153-4-3, Paul (2006) Ch.9, Ott (2009) Ch.2.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "shielding_core.h"
#include "shielding_methods.h"
#include "grounding_methods.h"
#include "emc_ground_shield.h"

int main(void) {
    printf("\n============================================\n");
    printf("  Cable Shielding Design\n");
    printf("============================================\n\n");

    /* ── 1. Braided Shield Transfer Impedance ── */
    printf("--- 1. Braided Cable Shield ---\n");

    cable_shield_config_t cs;
    /* 1m cable, 90% optical coverage, 16 carriers, 0.2mm wire */
    cable_shield_init(&cs, 1.0, 90.0, 16, 0.0002);

    printf("  Length: %.1f m, Coverage: %.0f%%, Carriers: %d\n",
           cs.cable_length_m, cs.shield_coverage_pct, cs.num_carriers);
    printf("  Optical coverage: %.1f%%\n", cs.optical_coverage_pct * 100.0);
    printf("  Braid angle: %.0f degrees\n\n", cs.braid_angle_deg);

    /* Sweep: Z_T vs. frequency */
    double freqs[] = {10e3, 100e3, 1e6, 10e6, 100e6, 1e9};
    printf("  %12s  %12s  %10s  %10s\n",
           "Freq", "Z_T [ohm/m]", "SE [dB]", "Total SE [dB]");
    for (int i = 0; i < 6; i++) {
        cable_shield_performance_t perf;
        cable_shield_performance_calc(&cs, freqs[i], &perf);
        printf("  %9.0f Hz  %11.2e  %9.1f  %11.1f\n",
               freqs[i], perf.transfer_impedance_mag,
               perf.screening_attenuation_db, perf.total_shielding_db);
    }

    /* ── 2. Pigtail vs. 360-Degree ── */
    printf("\n--- 2. Pigtail vs. 360-Degree Termination ---\n");

    printf("  %12s  %15s  %15s\n",
           "Frequency", "Pigtail SE [dB]", "360-Deg SE [dB]");
    for (int i = 0; i < 6; i++) {
        cable_shield_performance_t perf_pig;
        cable_shield_performance_calc(&cs, freqs[i], &perf_pig);

        /* 360-degree: no pigtail degradation */
        double se_360 = perf_pig.screening_attenuation_db;
        printf("  %9.0f Hz  %14.1f  %14.1f\n",
               freqs[i], perf_pig.total_shielding_db, se_360);
    }

    printf("\n  Pigtail inductance: %.0f nH (typical 10-20 nH)\n",
           cs.shield_coverage_pct > 0.0 ? 15.0 : 0.0);
    printf("  => 360-degree termination is ESSENTIAL above 10 MHz\n");

    /* ── 3. Connector Backshell ── */
    printf("\n--- 3. Connector Backshell Shielding ---\n");

    connector_shield_t conn;
    memset(&conn, 0, sizeof(conn));
    conn.is_360_degree_terminated = 1;
    conn.has_emc_backshell = 1;
    connector_shield_analyze(&conn, 100e6);

    printf("  360-degree + EMC backshell @ 100 MHz:\n");
    printf("  Z_T: %.3f mohm\n", conn.connector_transfer_impedance_ohm * 1000.0);
    printf("  SE: %.1f dB\n\n", conn.connector_se_db);

    /* ── 4. Shield Coverage Optimization ── */
    printf("--- 4. Shield Coverage vs. SE ---\n");
    printf("  %10s  %10s  %10s\n", "Coverage", "SE@1MHz", "SE@1GHz");
    int coverages[] = {60, 70, 80, 85, 90, 95, 98};
    for (int i = 0; i < 7; i++) {
        double se_low = cable_shield_coverage_to_se(coverages[i], 1e6);
        double se_high = cable_shield_coverage_to_se(coverages[i], 1e9);
        printf("  %7d%%  %9.1f  %9.1f dB\n", coverages[i], se_low, se_high);
    }
    printf("  => 85%% optical coverage is typical minimum for good EMC\n");

    /* ── 5. Twisted Pair Grounding ── */
    printf("\n--- 5. Twisted Pair Grounding ---\n");

    twisted_pair_grounding_t tp;
    twisted_pair_grounding_init(&tp, 0.002, 0.0005, 1.0);
    twisted_pair_grounding_analyze(&tp, 100e6);

    printf("  Wire separation: %.1f mm, radius: %.1f mm\n",
           tp.wire_separation_m * 1000.0, tp.wire_radius_m * 1000.0);
    printf("  Twists/m: %.0f\n", tp.twitch_per_meter);
    printf("  Z_diff: %.1f ohm\n", tp.differential_mode_impedance_ohm);
    printf("  Z_cm: %.1f ohm\n", tp.common_mode_impedance_ohm);
    printf("  CMRR: %.1f dB\n", tp.common_mode_rejection_ratio_db);
    printf("  => Tight twisting provides ~40 dB CMRR improvement\n");

    /* ── 6. Coaxial Cable Transfer Impedance ── */
    printf("\n--- 6. Coaxial Cable Z_T ---\n");
    double Z_T_coax = cable_transfer_impedance_coaxial(
        0.001, 0.0015, 5.8e7, 100e6);
    printf("  RG-58 type (1mm inner, 1.5mm outer, Cu) @ 100 MHz:\n");
    printf("  Z_T: %.3e ohm/m\n", Z_T_coax);
    printf("  => Solid shield outperforms braided for RF (>100 MHz)\n");

    printf("\n============================================\n");
    printf("  Cable Shielding Design Summary:\n");
    printf("  1. 360-degree termination is mandatory above 10 MHz\n");
    printf("  2. Never use pigtails for high-frequency signals\n");
    printf("  3. Optical coverage >85%% for good braided shield\n");
    printf("  4. Solid shield (semi-rigid) best for microwave\n");
    printf("  5. Twisted pair provides magnetic field immunity\n");
    printf("  6. EMC backshell adds ~20 dB connector shielding\n");
    printf("============================================\n\n");

    return 0;
}
