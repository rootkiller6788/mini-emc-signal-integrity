/**
 * @file pdn_profile_demo.c
 * @brief Interactive PDN impedance profile demonstration
 *
 * Generates a frequency sweep of a 3-stage PDN and
 * prints the impedance profile to stdout.
 */
#include <stdio.h>
#include <math.h>
#include <complex.h>
#include "../include/pi_pdn.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int main(void) {
    printf("PDN Impedance Profile Demo\n");
    printf("===========================\n\n");

    PiPDNModel pdn;
    pdn.num_stages = 3;
    pdn.stages[0] = (PiPDNStage){0.005, 80e-9, 1500e-6, 0, 1e3, "VRM Module"};
    pdn.stages[1] = (PiPDNStage){0.010, 5e-9, 47e-6, 1e3, 10e6, "Bulk 47uF x2"};
    pdn.stages[2] = (PiPDNStage){0.020, 0.5e-9, 1.0e-6, 10e6, 500e6, "Ceramic 0.1uF x10"};
    pdn.V_supply = 1.2;
    pdn.V_tolerance = 0.05;
    pdn.Z_target = pi_pdn_target_impedance(1.2, 0.05, 10.0, 0.8);
    pdn.I_transient = 10.0;

    printf("V_supply = %.1f V, tolerance = %.0f%%, I_transient = %.1f A\n",
           1.2, 5.0, 10.0);
    printf("Z_target = %.3f mOhm\n\n", pdn.Z_target * 1000.0);

    int npts = 50;
    PiPDNProfilePoint profile[50];
    pi_pdn_impedance_profile(&pdn, 1e3, 500e6, npts, profile);

    printf("  Freq(Hz)       |Z|(Ohm)    Phase(deg)  Above Target?\n");
    printf("  --------------------------------------------------\n");
    for (int i = 0; i < npts; i += 5) {
        printf("  %-14.2e %-11.6f %-12.1f %s\n",
               profile[i].frequency,
               profile[i].Z_magnitude,
               profile[i].Z_phase_rad * 180.0 / M_PI,
               profile[i].is_above_target ? "YES ***" : "no");
    }

    printf("\nResonance peaks:\n");
    for (int i = 0; i < npts; i++) {
        if (profile[i].is_resonant) {
            printf("  Peak at %.2e Hz: Z = %.4f Ohm\n",
                   profile[i].frequency, profile[i].Z_magnitude);
        }
    }

    return 0;
}
