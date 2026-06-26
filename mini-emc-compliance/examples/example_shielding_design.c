/**
 * @example example_shielding_design.c
 * @brief Shielding Effectiveness Calculator for EMI Enclosure Design
 *
 * Demonstrates:
 *   - Skin depth calculation for various materials
 *   - Absorption and reflection loss computation
 *   - Total shielding effectiveness vs frequency
 *   - Material comparison for shielding (Cu, Al, steel, mu-metal)
 *
 * Knowledge Levels: L4, L6
 * Course Mapping: MIT 6.630, Berkeley EE117
 */

#include <stdio.h>
#include <math.h>
#include "../include/emc_compliance.h"

typedef struct {
    const char *name;
    double mu_r;
    double sigma_r;
} shield_material_t;

int main(void)
{
    printf("===========================================\n");
    printf(" EMC Shielding Effectiveness Calculator\n");
    printf("===========================================\n\n");

    /* Common shielding materials */
    shield_material_t materials[] = {
        {"Copper",        1.0,    1.000},
        {"Aluminum",      1.0,    0.610},
        {"Steel (low-C)", 100.0,  0.100},
        {"Mu-metal",      50000.0, 0.030},
        {"Silver",        1.0,    1.050},
        {"Tin",           1.0,    0.151}
    };
    int n_materials = sizeof(materials) / sizeof(materials[0]);

    double thickness_mm = 1.0;
    double thickness_m  = thickness_mm / 1000.0;
    double distance_m   = 1.0;  /* 1m from source */

    double freq_points[] = {
        10e3, 100e3, 1e6, 10e6, 100e6, 1e9
    };
    int n_freqs = sizeof(freq_points) / sizeof(freq_points[0]);

    printf("Shield thickness: %.1f mm\n", thickness_mm);
    printf("Distance from source: %.1f m\n\n", distance_m);

    /* Header */
    printf("%-18s", "Material");
    for (int f = 0; f < n_freqs; f++) {
        printf("  %8s", freq_points[f] >= 1e6 ?
               (freq_points[f] >= 1e9 ? "1.0 GHz" :
                freq_points[f] >= 100e6 ? "100 MHz" :
                freq_points[f] >= 10e6 ? "10 MHz" : "1 MHz") :
               (freq_points[f] >= 100e3 ? "100 kHz" : "10 kHz"));
    }
    printf("\n");

    for (int i = 0; i < 18; i++) printf("-");
    for (int f = 0; f < n_freqs; f++) printf("  %8s", "--------");
    printf("\n");

    /* SE for each material at each frequency */
    for (int i = 0; i < n_materials; i++) {
        printf("%-18s", materials[i].name);
        for (int f = 0; f < n_freqs; f++) {
            double SE = emc_shielding_effectiveness(thickness_m, freq_points[f],
                                                     materials[i].mu_r,
                                                     materials[i].sigma_r,
                                                     distance_m, 0);
            printf("  %7.1f", SE);
        }
        printf("  dB\n");
    }

    printf("\nDetailed Analysis for 1mm Copper Shield:\n");
    printf("%-12s  %-12s  %-12s  %-12s  %-12s\n",
           "Frequency", "SkinDepth", "Absorption", "Reflection", "Total SE");
    printf("%-12s  %-12s  %-12s  %-12s  %-12s\n",
           "----------", "----------", "----------", "----------", "----------");

    for (int f = 0; f < n_freqs; f++) {
        double delta = emc_skin_depth(freq_points[f], 1.0, 1.0);
        double A = emc_shielding_absorption_loss(thickness_m, freq_points[f],
                                                  1.0, 1.0);
        double R = emc_shielding_reflection_plane(freq_points[f], 1.0, 1.0);
        double SE = A + R;  /* B ≈ 0 for A > 10 */

        printf("%-12s  %8.1f um  %10.1f dB  %10.1f dB  %10.1f dB\n",
               freq_points[f] >= 1e6 ? (freq_points[f] >= 1e9 ? "1.0 GHz" :
                freq_points[f] >= 100e6 ? "100 MHz" :
                freq_points[f] >= 10e6 ? "10 MHz" : "1 MHz") :
               (freq_points[f] >= 100e3 ? "100 kHz" : "10 kHz"),
               delta * 1e6, A, R, SE);
    }

    printf("\nKey Observations:\n");
    printf("  - At low frequencies: Reflection loss dominates (surface impedance mismatch)\n");
    printf("  - At high frequencies: Absorption loss dominates (skin depth << thickness)\n");
    printf("  - Magnetic materials (steel, mu-metal): Better at low f but lower sigma\n");
    printf("  - Copper/Aluminum: Best broadband shielding (high sigma, low mu)\n");
    printf("  - For magnetic fields: Use mu-metal or multi-layer shields\n");

    printf("\nReference: Paul Ch.5, Ott Ch.6, Schelkunoff (1943)\n");

    return 0;
}
