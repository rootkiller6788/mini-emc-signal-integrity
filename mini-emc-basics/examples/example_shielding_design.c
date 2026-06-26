/*
 * example_shielding_design.c - L6: Enclosure Shielding Design
 *
 * Canonical EMC problem: design a shielding enclosure for a product.
 * Evaluates material choices and aperture effects.
 * Demonstrates SE = R + A + B decomposition and aperture leakage.
 */
#include "emc_shielding.h"
#include "emc_basics.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    printf("=== EMC Enclosure Shielding Design ===\n\n");

    /* Product: digital device with 100 MHz clock, needs FCC Class B compliance */
    double freq_mid = 100e6;  /* Fundamental zone */

    /* Material comparison */
    printf("Material Comparison at 100 MHz (0.1 mm thickness):\n");
    printf("  Material   | R (dB) | A (dB) | B (dB) | SE_total (dB)\n");
    printf("  -----------|--------|--------|--------|-------------\n");

    const emc_shielding_material_t materials[] = {
        EMC_MATERIAL_COPPER, EMC_MATERIAL_ALUMINUM, EMC_MATERIAL_STEEL, EMC_MATERIAL_MU_METAL
    };
    const char *mat_names[] = {"Copper", "Aluminum", "Steel", "Mu-metal"};

    for (int i = 0; i < 4; i++) {
        double sigma, mur;
        emc_material_get_properties(materials[i], &sigma, &mur);
        double r = emc_shielding_reflection_loss(freq_mid, sigma, mur);
        double a = emc_shielding_absorption_loss(freq_mid, sigma, mur, 0.0001);
        double b = emc_shielding_multiple_reflection(freq_mid, sigma, mur, 0.0001);
        double se = emc_shielding_effectiveness_plane_wave(freq_mid, sigma, mur, 0.0001);
        printf("  %-10s | %6.1f | %6.1f | %6.1f | %11.1f\n", mat_names[i], r, a, b, se);
    }

    /* Frequency dependence for copper */
    printf("\nCopper SE vs Frequency (0.1mm):\n");
    printf("  Freq (MHz) | SE_plane (dB) | SE_E-near (dB) | SE_H-near (dB)\n");
    printf("  -----------|---------------|---------------|---------------\n");

    double freqs[] = {1.0, 10.0, 100.0, 500.0, 1000.0};
    double sigma_cu, mur_cu;
    emc_material_get_properties(EMC_MATERIAL_COPPER, &sigma_cu, &mur_cu);

    for (int i = 0; i < 5; i++) {
        double f = freqs[i] * 1e6;
        double se_plane = emc_shielding_effectiveness_plane_wave(f, sigma_cu, mur_cu, 0.0001);
        double se_e = emc_shielding_effectiveness_e_field(f, sigma_cu, mur_cu, 0.0001, 1.0);
        double se_h = emc_shielding_effectiveness_h_field(f, sigma_cu, mur_cu, 0.0001, 1.0);
        printf("  %10.0f | %13.1f | %13.1f | %13.1f\n", freqs[i], se_plane, se_e, se_h);
    }

    /* Aperture analysis */
    printf("\nAperture Leakage Analysis at 100 MHz:\n");
    double slot_lengths[] = {0.01, 0.05, 0.1, 0.5};
    for (int i = 0; i < 4; i++) {
        double se_slot = emc_aperture_se_slot(100e6, slot_lengths[i]);
        printf("  Slot %.2f m: SE = %.1f dB\n", slot_lengths[i], se_slot);
    }

    /* Enclosure design conclusion */
    printf("\n=== Design Recommendation ===\n");
    double se_wall = emc_shielding_effectiveness_plane_wave(100e6, sigma_cu, mur_cu, 0.0005);
    emc_db_t se_apertures[] = { emc_aperture_se_slot(100e6, 0.02) };
    double se_enclosure = emc_enclosure_se_combined(se_wall, se_apertures, 1);
    printf("Enclosure: 0.5mm copper, 2cm max aperture\n");
    printf("  Wall SE: %.1f dB\n", se_wall);
    printf("  Aperture SE: %.1f dB\n", se_apertures[0]);
    printf("  Combined SE: %.1f dB\n", se_enclosure);
    printf("  Adequate for commercial EMC? %s\n", se_enclosure > 40.0 ? "YES" : "Needs improvement");

    /* Cavity resonance check */
    double f_res = emc_cavity_resonant_frequency(0.3, 0.2, 0.1, 1, 0, 1);
    printf("  Lowest cavity resonance: %.1f MHz\n", f_res/1e6);
    if (f_res/1e6 < 1000.0) {
        printf("  WARNING: Cavity may resonate within product frequency range!\n");
        printf("  Consider adding absorber or subdividing enclosure.\n");
    }

    return 0;
}