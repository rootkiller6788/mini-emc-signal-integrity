/*
 * example_conducted_emission.c - L7: Conducted Emission Compliance Check
 *
 * Application: verify conducted emissions against FCC Part 15 Class B limits.
 * Demonstrates: LISN measurement chain, limit line checking, margin analysis.
 */
#include "emc_measurement.h"
#include "emc_basics.h"
#include "emc_filtering.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    printf("=== FCC Part 15 Conducted Emission Compliance Check ===\n");
    printf("Product: DC-DC converter, 12V input, 5V/3A output\n");
    printf("Standard: FCC Part 15 Class B (residential)\n\n");

    /* Simulated measurement data (pre-compliance scan) */
    struct { double freq_hz; double measured_dbm; double cable_loss_db; } measurements[] = {
        { 150e3,  -55.0, 0.5 },
        { 200e3,  -50.0, 0.5 },
        { 300e3,  -52.0, 0.6 },
        { 500e3,  -58.0, 0.7 },
        { 700e3,  -62.0, 0.8 },
        { 1e6,    -65.0, 0.9 },
        { 2e6,    -70.0, 1.0 },
        { 5e6,    -75.0, 1.2 },
        { 10e6,   -80.0, 1.5 },
        { 20e6,   -85.0, 2.0 },
        { 30e6,   -90.0, 2.5 },
    };
    int n_meas = sizeof(measurements) / sizeof(measurements[0]);

    printf("Conducted Emission Scan Results:\n");
    printf("  Freq      | SA (dBm) | Cable (dB) | Measured (dBuV) | QP Limit | Margin | Status\n");
    printf("  ----------|----------|------------|----------------|----------|--------|-------\n");

    int pass_count = 0, fail_count = 0;

    for (int i = 0; i < n_meas; i++) {
        double freq = measurements[i].freq_hz;
        double sa_dbm = measurements[i].measured_dbm;
        double cable = measurements[i].cable_loss_db;

        /* Convert SA reading to conducted emission level */
        double level_dbuv = emc_sa_to_conducted_emission(sa_dbm, cable, 1.0);

        /* Get limit */
        double qp_limit = emc_conducted_emission_limit(
            EMC_LIMIT_FCC_PART15_CLASS_B, freq, EMC_DETECTOR_QUASI_PEAK);

        /* Margin to QP limit */
        double margin = emc_conducted_margin(
            EMC_LIMIT_FCC_PART15_CLASS_B, freq, level_dbuv, EMC_DETECTOR_QUASI_PEAK);

        const char *status = margin >= 0.0 ? "PASS" : "FAIL";
        if (margin >= 0.0) pass_count++; else fail_count++;

        printf("  %8.0f kHz | %8.1f | %9.1f | %14.1f | %7.1f | %5.1f | %s\n",
               freq/1e3, sa_dbm, cable, level_dbuv, qp_limit, margin, status);
    }

    printf("\n  Result: %d PASS, %d FAIL\n", pass_count, fail_count);

    if (fail_count > 0) {
        printf("\n=== Mitigation Recommendations ===\n");

        /* Identify worst failing frequency */
        double worst_freq = 0.0, worst_margin = 999.0;
        for (int i = 0; i < n_meas; i++) {
            double level_dbuv = emc_sa_to_conducted_emission(
                measurements[i].measured_dbm, measurements[i].cable_loss_db, 1.0);
            double margin = emc_conducted_margin(
                EMC_LIMIT_FCC_PART15_CLASS_B, measurements[i].freq_hz,
                level_dbuv, EMC_DETECTOR_QUASI_PEAK);
            if (margin < worst_margin) {
                worst_margin = margin;
                worst_freq = measurements[i].freq_hz;
            }
        }
        printf("  Worst emission at %.0f kHz (margin: %.1f dB)\n",
               worst_freq/1e3, worst_margin);

        /* Filter design recommendation */
        printf("\n  Recommended filter for failing frequencies:\n");

        /* Design LC filter with fc well below problematic frequency */
        double fc = worst_freq / 10.0;  /* One decade below */
        double l_val = 47e-6;  /* 47 uH */
        double c_val = 1.0 / (4.0 * M_PI * M_PI * fc * fc * l_val);
        printf("  - LC filter: L = %.0f uH, C = %.1f nF\n",
               l_val*1e6, c_val*1e9);
        printf("  - Cutoff frequency: %.1f kHz\n", fc/1e3);
        printf("  - Expected attenuation at %.0f kHz: ~40 dB\n", worst_freq/1e3);
        printf("  - Also consider: common-mode choke on input, ferrite bead\n");
    }

    /* CISPR RBW check */
    printf("\nCISPR 16 Measurement Parameters:\n");
    double rbw = emc_cispr_rbw(150e3);
    printf("  Band A (9-150 kHz): RBW = %.0f Hz\n", rbw);
    rbw = emc_cispr_rbw(1e6);
    printf("  Band B (150k-30MHz): RBW = %.1f kHz\n", rbw/1e3);

    /* Pre-compliance margin note */
    printf("\nPre-compliance Note:\n");
    printf("  Add 6 dB uncertainty margin for full compliance confidence.\n");

    return (fail_count == 0) ? 0 : 1;
}