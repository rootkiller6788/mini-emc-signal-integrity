#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <complex.h>
#include "../include/pi_pdn.h"

int main(void) {
    printf("PDN Impedance Computation Benchmark\n");
    printf("===================================\n\n");

    PiPDNModel pdn;
    pdn.num_stages = 5;
    for (int i = 0; i < 5; i++) {
        pdn.stages[i] = (PiPDNStage){0.01*(i+1), 1e-9*(5-i), 100e-6/(i+1),
                                      pow(10,i), pow(10,i+3), "stage"};
    }

    int iterations = 100000;
    clock_t start = clock();
    double sum = 0.0;
    for (int i = 0; i < iterations; i++) {
        double f = 1e3 + (double)i * 1e3;
        double complex Z = pi_pdn_impedance_at_freq(&pdn, f);
        sum += cabs(Z);
    }
    clock_t end = clock();

    double elapsed = (double)(end - start) / CLOCKS_PER_SEC;
    printf("  Iterations: %d\n", iterations);
    printf("  Total time: %.3f s\n", elapsed);
    printf("  Per call:   %.1f us\n", elapsed * 1e6 / iterations);
    printf("  Check sum:  %.6f (ignore)\n", sum);

    return 0;
}
