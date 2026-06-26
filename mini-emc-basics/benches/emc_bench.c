/*
 * emc_bench.c - Performance Benchmark for EMC Functions
 *
 * Benchmarks key EMC computation paths for performance profiling.
 */
#include "emc_basics.h"
#include "emc_shielding.h"
#include "emc_coupling.h"
#include <stdio.h>
#include <time.h>

static double now_sec(void) {
    return (double)clock() / CLOCKS_PER_SEC;
}

int main(void) {
    const int N = 1000000;
    double start, elapsed;
    volatile double result = 0.0;

    printf("=== EMC Function Benchmarks (%d iterations each) ===\n\n", N);

    /* dB math */
    start = now_sec();
    for (int i = 0; i < N; i++) result += emc_watts_to_dbm(0.001);
    elapsed = now_sec() - start;
    printf("dB conversion:     %.3f s (%.1f Mops/s)\n", elapsed, N/elapsed/1e6);

    /* Wavelength */
    start = now_sec();
    for (int i = 0; i < N; i++) result += emc_wavelength(100e6);
    elapsed = now_sec() - start;
    printf("Wavelength:        %.3f s (%.1f Mops/s)\n", elapsed, N/elapsed/1e6);

    /* Trapezoidal harmonic */
    emc_digital_signal_t *sig = emc_digital_signal_create(10e6, 3.3, 1e-9, 0.5);
    double mag, phase;
    start = now_sec();
    for (int i = 0; i < N/10; i++) emc_trapezoidal_harmonic(sig, 5, &mag, &phase);
    elapsed = now_sec() - start;
    printf("Harmonic calc:     %.3f s (%.1f kops/s)\n", elapsed, (N/10)/elapsed/1e3);

    /* Shielding effectiveness */
    start = now_sec();
    for (int i = 0; i < N/10; i++)
        result += emc_shielding_effectiveness_plane_wave(100e6, EMC_SIGMA_COPPER, 1.0, 0.0001);
    elapsed = now_sec() - start;
    printf("SE computation:    %.3f s (%.1f kops/s)\n", elapsed, (N/10)/elapsed/1e3);

    /* Coupling voltage */
    start = now_sec();
    for (int i = 0; i < N; i++)
        result += emc_capacitive_coupling_voltage(5.0, 100e6, 1e-12, 1000.0);
    elapsed = now_sec() - start;
    printf("Capacitive coupling:%.3f s (%.1f Mops/s)\n", elapsed, N/elapsed/1e6);

    /* Microstrip Z0 */
    start = now_sec();
    for (int i = 0; i < N; i++) result += emc_microstrip_z0(4.5, 0.0016, 0.003, 0.000035);
    elapsed = now_sec() - start;
    printf("Microstrip Z0:     %.3f s (%.1f Mops/s)\n", elapsed, N/elapsed/1e6);

    emc_digital_signal_free(sig);
    printf("\n(Result accumulator: %.1f ? prevents optimization removal)\n", result);
    return 0;
}