/* example_pdn_decap_placement.c
 * End-to-end example: PDN decoupling design and placement for a 32-bit MCU
 * Demonstrates decap selection, placement radius, and ground bounce analysis.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "emc_layout_placement.h"
#include "emc_layout_ground.h"

int main(void) {
    printf("=== PDN Decoupling Design for 32-bit MCU at 200 MHz ===\n\n");

    /* Define MCU component */
    emc_component_t mcu;
    emc_component_init(&mcu, EMC_COMP_NOISY_DIGITAL, "U1-STM32H7", 12, 12);
    mcu.pos_x_mm = 50; mcu.pos_y_mm = 50;
    mcu.max_frequency_hz = 200e6;
    printf("MCU: %s, fmax=%.0f MHz, noise=%.0f dBuV\n",
           mcu.designator, mcu.max_frequency_hz/1e6,
           mcu.noise_emission_dbuv);

    /* Define decoupling capacitors */
    emc_decap_t decaps[6];
    /* Bulk: 10uF tantalum for low-frequency */
    emc_decap_init(&decaps[0], EMC_DECAP_TANTALUM, 10e-6, "1206");
    decaps[0].pos_x_mm = 45; decaps[0].pos_y_mm = 45;

    /* Mid-frequency: 1uF, 0.1uF MLCC */
    emc_decap_init(&decaps[1], EMC_DECAP_CERAMIC_MLCC, 1e-6, "0603");
    decaps[1].pos_x_mm = 48; decaps[1].pos_y_mm = 48;
    emc_decap_init(&decaps[2], EMC_DECAP_CERAMIC_MLCC, 0.1e-6, "0402");
    decaps[2].pos_x_mm = 50; decaps[2].pos_y_mm = 48;

    /* High-frequency: 10nF, 1nF MLCC close to pins */
    emc_decap_init(&decaps[3], EMC_DECAP_CERAMIC_MLCC, 10e-9, "0402");
    decaps[3].pos_x_mm = 52; decaps[3].pos_y_mm = 50;
    emc_decap_init(&decaps[4], EMC_DECAP_CERAMIC_MLCC, 1e-9, "0201");
    decaps[4].pos_x_mm = 52; decaps[4].pos_y_mm = 52;

    /* Additional 0.1uF for extra margin */
    emc_decap_init(&decaps[5], EMC_DECAP_CERAMIC_MLCC, 0.1e-6, "0402");
    decaps[5].pos_x_mm = 50; decaps[5].pos_y_mm = 52;

    /* Decap analysis */
    printf("\n--- Decoupling Capacitor Analysis ---\n");
    printf("%-8s %-10s %-12s %-8s %-6s %-10s\n",
           "Package", "C", "SRF(MHz)", "ESL(nH)", "ESR(ohm)", "Dist(mm)");
    for (int i = 0; i < 6; i++) {
        double dx = decaps[i].pos_x_mm - mcu.pos_x_mm;
        double dy = decaps[i].pos_y_mm - mcu.pos_y_mm;
        double dist = sqrt(dx*dx + dy*dy);
        printf("%-8s %-10s %-12.1f %-8.2f %-6.3f %-10.1f\n",
               decaps[i].package_code,
               decaps[i].capacitance_f > 1e-6 ?
                   "bulk" : (decaps[i].capacitance_f > 1e-9 ?
                   "mid" : "HF"),
               decaps[i].self_resonant_freq_hz/1e6,
               decaps[i].esl_nh,
               decaps[i].esr_ohm,
               dist);
    }

    /* Effective radius check */
    double r_eff = emc_decap_effective_radius(200e6, 4.2, 0.1, 100);
    printf("\nEffective decap radius at 200 MHz: %.1f mm\n", r_eff);

    printf("Decap placement check:\n");
    for (int i = 0; i < 6; i++) {
        double dx = decaps[i].pos_x_mm - mcu.pos_x_mm;
        double dy = decaps[i].pos_y_mm - mcu.pos_y_mm;
        double dist = sqrt(dx*dx + dy*dy);
        printf("  %s: %.1f mm %s\n",
               decaps[i].package_code, dist,
               dist <= r_eff ? "OK" : "TOO FAR!");
    }

    /* Ground bounce estimation */
    printf("\n--- Ground Bounce Analysis ---\n");
    emc_ground_bounce_t gb;
    emc_ground_bounce_calc(32, 3.0, 2.0, &gb);
    printf("32-bit bus switching @ 2 mA/ns, Lgnd=3nH:\n");
    printf("  Ground bounce: %.0f mV\n", gb.ground_bounce_v * 1000);
    printf("  SSN: %.0f mV\n", gb.ssn_v * 1000);
    printf("  Quiet output noise: %.0f mV\n", gb.quiet_output_noise_v * 1000);
    printf("  Bounce duration: %.0f ps\n", gb.bounce_duration_ps);

    /* Minimum ground vias */
    int min_vias = emc_min_ground_vias(32, 0.5, 2.0, 0.05);
    printf("\nMinimum ground vias for 50mV limit: %d\n", min_vias);

    /* Optimal decap count */
    int opt_decap = emc_optimal_decap_count(0.1, 3.0, 200e6);
    printf("Optimal decap count for Ztarget=0.1 ohm: %d\n", opt_decap);

    /* Loop area estimate */
    double loop = emc_loop_area_mm2(15, 0.2);
    printf("\nEstimated power loop area: %.1f mm2\n", loop);
    double e_field = emc_radiation_from_loop(loop*1e-6, 0.05, 200e6, 3);
    double e_dbuv = 20.0 * log10(e_field * 1e6);
    printf("Estimated radiated field at 3m: %.1f dBuV/m\n", e_dbuv);

    /* Distance penalty */
    double penalty = emc_decap_distance_penalty_db(30, r_eff);
    printf("\nDecap distance penalty at 30mm: %.1f dB\n", penalty);

    printf("\n=== Example complete ===\n");
    return 0;
}
