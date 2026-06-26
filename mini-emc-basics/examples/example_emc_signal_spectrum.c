/*
 * example_emc_signal_spectrum.c - L6: Trapezoidal Clock Spectrum Analysis
 *
 * Demonstrates Fourier analysis of a digital clock signal for EMC.
 * Computes harmonic amplitudes and compares with FCC emission limits.
 * This is a canonical EMC problem: predicting emission spectrum from
 * digital signal parameters.
 */
#include "emc_basics.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    /* 10 MHz clock, 3.3V, 1 ns rise time, 50% duty cycle */
    emc_digital_signal_t *sig = emc_digital_signal_create(10e6, 3.3, 1e-9, 0.5);
    if (!sig) { printf("Failed to create signal\n"); return 1; }

    printf("=== Digital Clock Spectrum Analysis for EMC ===\n");
    printf("Clock: %.1f MHz, Amplitude: %.1f V, Rise time: %.1f ns, Duty: %.0f%%\n",
            sig->clock_freq/1e6, sig->amplitude, sig->rise_time*1e9, sig->duty_cycle*100);

    /* Bandwidth estimates */
    double bw_035 = emc_bandwidth_from_rise_time_035(sig->rise_time);
    double fknee = emc_knee_frequency(sig->rise_time);
    int nmax = emc_max_harmonic_index(sig->clock_freq, fknee);

    printf("\nBandwidth Estimates:\n");
    printf("  BW (0.35/tr) = %.1f MHz\n", bw_035/1e6);
    printf("  Fknee = %.1f MHz\n", fknee/1e6);
    printf("  Harmonics to consider: %d\n\n", nmax);

    /* Harmonic spectrum */
    printf("Harmonic Spectrum (dBuV into 50 Ohm):\n");
    printf("  n | Freq (MHz) | Amplitude (V) | Level (dBuV) | Envelope (dBuV)\n");
    printf("  --|------------|--------------|-------------|---------------\n");

    for (int n = 1; n <= 15 && n <= nmax; n++) {
        double freq = n * sig->clock_freq;
        double mag, phase;
        emc_trapezoidal_harmonic(sig, n, &mag, &phase);
        double level_dbuv = emc_voltage_to_dbuv(mag);
        double env_dbuv = emc_spectral_envelope_dbuv(sig, freq);

        printf("  %2d | %10.1f | %12.6f | %11.1f | %13.1f\n",
               n, freq/1e6, mag, level_dbuv, env_dbuv);

        if (n == 1) {
            printf("      |            |              | (fundamental) |\n");
        } else if (n == 3 || n == 5) {
            printf("      |            |              | (odd harmonic) |\n");
        }
    }

    /* Key EMC insight: the envelope predicts worst-case emission at any frequency */
    printf("\nKey EMC Insight:\n");
    printf("  - Fundamental at %d MHz is the strongest emission source.\n", 10);
    printf("  - Odd harmonics are the primary concern.\n");
    printf("  - Above Fknee (%.0f MHz), harmonics roll off at -40 dB/decade.\n", fknee/1e6);
    printf("  - Reducing rise time reduces high-frequency emissions.\n");

    emc_digital_signal_free(sig);
    return 0;
}