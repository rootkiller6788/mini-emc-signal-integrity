/**
 * @file example_faraday_cage.c
 * @brief Faraday cage shielding design — evaluate enclosure SE with
 *        apertures, seams, and resonance warnings.
 *
 * This example demonstrates:
 *   1. Material selection (steel vs. aluminum vs. copper)
 *   2. Schelkunoff SE computation
 *   3. Aperture leakage analysis
 *   4. Seam/fastener spacing for effective shielding
 *   5. Cavity resonance warning
 *   6. Cost-effectiveness trade-off
 *
 * Reference: MIL-STD-285, IEEE Std 299.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "shielding_core.h"
#include "shielding_methods.h"
#include "emc_ground_shield.h"

int main(void) {
    printf("\n============================================\n");
    printf("  Faraday Cage Shielding Design\n");
    printf("============================================\n\n");

    /* Design: 50cm x 50cm x 50cm enclosure with access panel */
    double L = 0.5, W = 0.5, H = 0.5;
    double thickness = 0.0015;  /* 1.5 mm */

    /* Evaluate 3 materials */
    int materials[] = {0, 2, 1};  /* Copper, Steel, Aluminum */
    const char *mat_names[] = {"Copper", "Steel", "Aluminum"};

    printf("Enclosure: %.2f x %.2f x %.2f m, t=%.1f mm\n",
           L, W, H, thickness * 1000.0);
    printf("Frequency sweep: 100 kHz — 1 GHz\n\n");

    for (int m = 0; m < 3; m++) {
        printf("--- %s shield (%d) ---\n", mat_names[m], materials[m]);

        /* Compute SE frequency sweep */
        shield_material_props_t mat;
        shield_material_init(&mat, materials[m]);

        se_frequency_sweep_t sweep;
        se_frequency_sweep_init(&sweep, 100e3, 1e9, 20);
        se_frequency_sweep_compute(&sweep, &mat, thickness, 1.0);

        printf("  [SE vs. Frequency]\n");
        printf("  %12s  %10s\n", "Frequency", "SE [dB]");
        for (int i = 0; i < sweep.num_frequencies; i += 4) {
            printf("  %9.1f Hz  %8.1f dB\n",
                   sweep.frequencies_hz[i], sweep.se_db[i]);
        }

        /* Aperture analysis */
        aperture_params_t ap;
        aperture_parameters_init(&ap, 0.15, 0.003, 1);  /* 15cm slot */
        aperture_se_t ap_res;
        aperture_se_calculate(&ap, &ap_res);
        printf("\n  Aperture (%.1f cm slot): SE = %.1f dB @ 1 GHz\n",
               ap.aperture_length_m * 100.0, ap_res.aperture_se_db);

        /* Seam analysis */
        seam_config_t seam;
        memset(&seam, 0, sizeof(seam));
        seam.seam_length_m = 2.0;
        seam.seam_gap_mm = 0.1;
        seam.num_screws = 20;
        seam.screw_spacing_mm = 100.0;
        seam.contact_resistance_per_point_mohm = 2.0;
        seam_leakage_calculate(&seam, 100e6);
        printf("  Seam gap %.1f mm, %d screws: SE = %.1f dB @ 100 MHz\n",
               seam.seam_gap_mm, seam.num_screws, seam.leakage_attenuation_db);

        /* Enclosure composite SE */
        enclosure_config_t enc;
        enclosure_config_init(&enc, L, W, H, thickness, materials[m]);
        enc.num_apertures = 2;
        enc.total_aperture_area_m2 = 0.0005;
        enc.num_seams = 4;
        enc.seam_gap_m = 0.0001;

        enclosure_se_result_t enc_res;
        enclosure_se_compute(&enc, 100e6, &enc_res);
        printf("  Composite enclosure SE: %.1f dB @ 100 MHz\n", enc_res.total_se_db);
        if (enc_res.resonance_warning)
            printf("  WARNING: Near cavity resonance!\n");

        /* Material cost estimate */
        material_optimization_t opt;
        memset(&opt, 0, sizeof(opt));
        opt.material = mat;
        opt.required_se_db = 60.0;
        opt.frequency_hz = 100e6;
        material_optimization_calculate(&opt);
        printf("  Required thickness: %.2f mm, Cost: $%.2f/m^2\n\n",
               opt.computed_thickness_mm, opt.cost_per_sq_m);

        se_frequency_sweep_free(&sweep);
    }

    printf("============================================\n");
    printf("  Key Findings:\n");
    printf("  1. Copper: best high-frequency SE, most expensive\n");
    printf("  2. Steel: best low-frequency magnetic shielding\n");
    printf("  3. Aluminum: good compromise (weight/cost/SE)\n");
    printf("  4. Apertures and seams dominate SE at high freq\n");
    printf("  5. Screw spacing < lambda/20 for effective seal\n");
    printf("============================================\n\n");

    return 0;
}
