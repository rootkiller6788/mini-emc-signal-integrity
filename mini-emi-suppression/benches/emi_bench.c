#include "emi_suppression_basis.h"
#include "emi_filter_core.h"
#include <stdio.h>
#include <time.h>
int main(void) {
    printf("=== EMI Suppression Benchmarks ===
");
    clock_t start = clock();
    double sum = 0.0;
    for (int i = 0; i < 100000; i++) sum += emi_dBuV_to_volts(60.0);
    clock_t end = clock();
    printf("dBuV conv x100k: %.3f ms
", 1000.0*(end-start)/CLOCKS_PER_SEC);
    start = clock();
    for (int i = 0; i < 100000; i++) sum += emi_insertion_loss_LC(1e6,10e-6,1e-6,50,50);
    end = clock();
    printf("InsertionLoss x100k: %.3f ms
", 1000.0*(end-start)/CLOCKS_PER_SEC);
    printf("Done (%.0f)
", sum);
    return 0;
}
