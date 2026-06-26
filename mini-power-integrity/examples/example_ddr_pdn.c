/**
 * @example example_ddr_pdn.c
 * L6 Canonical Problem: DDR4 Memory PDN Design
 *
 * DDR4 VDD = 1.2V, VDDQ termination supply
 * Target: Z < 10 mOhm from 100 kHz to 200 MHz
 *
 * Demonstrates: Decoupling capacitor selection,
 * capacitor bank analysis, and SSN estimation.
 */
#include <stdio.h>
#include <math.h>
#include <complex.h>
#include "../include/pi_pdn.h"
#include "../include/pi_decoupling.h"
#include "../include/pi_analysis.h"

int main(void) {
    printf("=== DDR4 Memory PDN Design ===\n\n");

    /* DDR4 specifications */
    double Vdd = 1.2;
    double tolerance = 0.03; /* 3% */
    double I_transient = 5.0; /* 5A step */
    double Z_target = pi_pdn_target_impedance(Vdd, tolerance, I_transient, 0.8);
    printf("Target Impedance: %.1f mOhm\n\n", Z_target * 1000.0);

    /* Capacitor library */
    PiCapacitorModel caps[] = {
        {330e-6, 0.015, 15e-9, 6.3, 0.6, -2500, 0, "bulk", "D", 3.0, 0},
        {47e-6,  0.030, 8e-9,  10,  0.4, -2000, 0, "ceramic", "1210", 1.5, 0},
        {10e-6,  0.050, 5e-9,  10,  0.5, -2000, 0, "ceramic", "0805", 1.0, 0},
        {0.1e-6, 0.020, 0.5e-9, 10,  0.3, -1000, 0, "ceramic", "0402", 0.2, 0},
        {0.01e-6,0.030, 0.3e-9, 16,  0.2, -500,  0, "ceramic", "0201", 0.15, 0},
    };
    int num_caps = 5;

    printf("Capacitor Library:\n");
    printf("  Type      C(uF)    ESR(mOhm)  ESL(nH)   Cost\n");
    for (int i = 0; i < num_caps; i++) {
        printf("  %-8s %-8.1f %-10.0f %-9.2f %-5.1f\n",
               caps[i].type, caps[i].C_nominal * 1e6,
               caps[i].ESR * 1000.0, caps[i].ESL * 1e9, caps[i].cost);
    }

    /* Greedy selection */
    printf("\nGreedy Decoupling Selection:\n");
    PiCapSelection sel = pi_cap_select_greedy(caps, num_caps,
        Z_target, 100e3, 200e6, Vdd * 0.8, 20);
    printf("  Feasible: %s\n", sel.feasible ? "YES" : "NO");
    printf("  Max Z achieved: %.3f mOhm\n", sel.Z_max_achieved * 1000.0);
    printf("  Selected capacitors:\n");
    for (int i = 0; i < sel.num_selected; i++) {
        int idx = sel.selected_indices[i];
        printf("    %dx %s (%.1fuF)\n", sel.selected_counts[i],
               caps[idx].type, caps[idx].C_nominal * 1e6);
    }
    printf("  BOM count: %.0f, Total cost: %.1f\n", sel.BOM_count, sel.total_cost);

    /* SSN analysis for 32 DQ lines */
    printf("\nSSN Analysis (32 DQ drivers):\n");
    PiSSNAnalysis ssn = {32, 0.04, 0.3e-9, 0.5e-9, 0.010, Vdd, 0, 0, 0};
    pi_ssn_analyze(&ssn);
    printf("  V_SSN peak: %.1f mV\n", ssn.V_ssn_peak * 1000.0);
    printf("  V_SSN RMS:  %.1f mV\n", ssn.V_ssn_rms * 1000.0);
    printf("  Timing pushout: %.1f ps\n", ssn.timing_pushout * 1e12);

    printf("\n=== DDR4 PDN Design Complete ===\n");
    return 0;
}
