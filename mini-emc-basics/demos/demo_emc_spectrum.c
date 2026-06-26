/*
 * demo_emc_spectrum.c - Demo: Visualize trapezoidal clock spectrum
 *
 * Generates CSV data for plotting the spectral envelope of a digital clock.
 * Output: frequency (Hz), harmonic amplitude (V), envelope (V), envelope (dBuV)
 */
#include "emc_basics.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    emc_digital_signal_t *sig = emc_digital_signal_create(10e6, 3.3, 1e-9, 0.5);
    if (!sig) return 1;

    double fknee = emc_knee_frequency(sig->rise_time);
    int nmax = emc_max_harmonic_index(sig->clock_freq, fknee);

    printf("# EMC Spectrum Demo: %.0f MHz clock, %.1f ns rise time\n",
           sig->clock_freq/1e6, sig->rise_time*1e9);
    printf("# Fknee = %.0f MHz, harmonics to consider = %d\n", fknee/1e6, nmax);
    printf("# freq_hz, harmonic_v, envelope_v, envelope_dbuv\n");

    for (int n = 1; n <= nmax && n <= 100; n++) {
        double freq = n * sig->clock_freq;
        double mag, phase;
        emc_trapezoidal_harmonic(sig, n, &mag, &phase);
        double env_v = emc_trapezoidal_spectral_envelope(sig, freq);
        double env_dbuv = emc_spectral_envelope_dbuv(sig, freq);
        printf("%.0f,%.6e,%.6e,%.1f\n", freq, mag, env_v, env_dbuv);
    }

    emc_digital_signal_free(sig);
    return 0;
}