/**
 * @example example_fpga_pdn.c
 * L6 Canonical Problem: FPGA Core Voltage PDN Design
 *
 * Design a PDN for an FPGA core supply:
 *   V_core = 1.0V, tolerance = +/-3%
 *   I_max = 20A, I_transient = 15A (step)
 *   f_max = 500 MHz
 *
 * Demonstrates: target impedance calculation, PDN stage construction,
 * impedance profile computation, and decoupling capacitor selection.
 */
#include <stdio.h>
#include <math.h>
#include <complex.h>
#include "../include/pi_pdn.h"
#include "../include/pi_decoupling.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int main(void) {
    printf("=== FPGA Core PDN Design Example ===\n\n");

    /* Step 1: Compute target impedance */
    double Z_target = pi_pdn_target_impedance(1.0, 0.03, 15.0, 0.8);
    printf("Target Impedance: %.3f mOhm\n\n", Z_target * 1000.0);

    /* Step 2: Build PDN model (4 stages) */
    PiPDNModel pdn;
    pdn.num_stages = 4;
    pdn.stages[0] = (PiPDNStage){0.001, 100e-9, 2000e-6, 0, 1e3, "VRM"};
    pdn.stages[1] = (PiPDNStage){0.008, 5e-9, 220e-6, 1e3, 1e6, "Bulk Cap Bank"};
    pdn.stages[2] = (PiPDNStage){0.015, 0.5e-9, 10e-6, 1e6, 100e6, "Ceramic Cap Bank"};
    pdn.stages[3] = (PiPDNStage){0.025, 0.1e-9, 0.05e-6, 100e6, 500e6, "On-Package/On-Die"};
    pdn.V_supply = 1.0;
    pdn.V_tolerance = 0.03;
    pdn.Z_target = Z_target;
    pdn.I_transient = 15.0;
    pdn.f_max = 500e6;

    /* Step 3: Compute impedance profile */
    printf("Frequency (Hz)    |Z| (Ohm)    Phase(deg)  Status\n");
    printf("-------------------------------------------------\n");

    double freqs[] = {1e3, 1e4, 1e5, 1e6, 10e6, 100e6, 500e6};
    for (int i = 0; i < 7; i++) {
        double complex Z = pi_pdn_impedance_at_freq(&pdn, freqs[i]);
        double Zmag = cabs(Z);
        double phase = carg(Z) * 180.0 / M_PI;
        const char *status = (Zmag <= Z_target) ? "OK" : "FAIL";
        printf("%-16.0f %-12.6f %-12.1f %s\n", freqs[i], Zmag, phase, status);
    }

    printf("\n");

    /* Step 4: Anti-resonance check */
    printf("Anti-Resonance Analysis:\n");
    double f_anti, Z_peak;
    pi_pdn_anti_resonance(0.008, 5e-9, 220e-6,
                          0.015, 0.5e-9, 10e-6,
                          &f_anti, &Z_peak);
    printf("  Bulk-Ceramic anti-resonance at %.2f MHz\n", f_anti / 1e6);
    printf("  Peak impedance: %.3f Ohm %s\n", Z_peak,
           (Z_peak > Z_target) ? "(EXCEEDS TARGET!)" : "(OK)");

    /* Step 5: Transient droop estimate */
    double droop = pi_pdn_transient_droop(&pdn, 15.0, 1e-9);
    printf("\nTransient Analysis:\n");
    printf("  Voltage droop for 15A/1ns step: %.1f mV\n", droop * 1000.0);
    printf("  Percentage of 1.0V supply: %.2f%%\n", droop * 100.0 / 1.0);

    printf("\n=== FPGA PDN Design Complete ===\n");
    return 0;
}
