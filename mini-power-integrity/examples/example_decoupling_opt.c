/**
 * @example example_decoupling_opt.c
 * L6 Canonical Problem: Cost-Optimized Decoupling Selection
 *
 * Given a capacitor library, find the minimum-cost set of
 * decoupling capacitors that meets the target impedance.
 *
 * Demonstrates: Pareto front, Monte Carlo analysis, worst-case corners.
 */
#include <stdio.h>
#include <math.h>
#include "../include/pi_optimization.h"

int main(void) {
    printf("=== Decoupling Optimization Example ===\n\n");

    PiOptProblem prob;
    prob.num_candidates = 4;
    prob.C_values[0] = 100e-6;  prob.ESR_values[0] = 0.015; prob.ESL_values[0] = 20e-9; prob.costs[0] = 3.0;
    prob.C_values[1] = 10e-6;   prob.ESR_values[1] = 0.050; prob.ESL_values[1] = 5e-9;  prob.costs[1] = 1.0;
    prob.C_values[2] = 0.1e-6;  prob.ESR_values[2] = 0.020; prob.ESL_values[2] = 0.5e-9; prob.costs[2] = 0.2;
    prob.C_values[3] = 0.01e-6; prob.ESR_values[3] = 0.030; prob.ESL_values[3] = 0.3e-9; prob.costs[3] = 0.15;
    prob.Z_target = 0.020; /* 20 mOhm */
    prob.f_min = 100e3;
    prob.f_max = 500e6;
    prob.V_bias = 1.0;
    prob.max_total_caps = 30;
    prob.ESR_tolerance = 0.20;
    prob.C_tolerance = 0.15;
    prob.ESL_tolerance = 0.10;

    /* Pareto front */
    printf("Pareto Front (Cost vs. Performance):\n");
    PiParetoPoint pareto[30];
    int np = pi_opt_pareto_front(&prob, pareto, 20);
    printf("  %-10s %-12s %-10s\n", "Cost", "Z_max(mOhm)", "Total Caps");
    for (int i = 0; i < np && i < 10; i++) {
        printf("  %-10.1f %-12.2f %-10d\n",
               pareto[i].cost, pareto[i].Z_max * 1000.0, pareto[i].total_caps);
    }

    /* Monte Carlo */
    printf("\nMonte Carlo Analysis (1000 samples):\n");
    int indices[2] = {1, 2};
    int counts[2] = {5, 10};
    PiMCResult mc = pi_opt_monte_carlo_analysis(&prob, indices, counts, 2, 1000);
    printf("  Z_max mean:   %.2f mOhm\n", mc.Z_max_mean * 1000.0);
    printf("  Z_max stddev: %.2f mOhm\n", mc.Z_max_stddev * 1000.0);
    printf("  Z_max range:  [%.2f, %.2f] mOhm\n", mc.Z_max_min * 1000.0, mc.Z_max_max * 1000.0);
    printf("  Yield:        %.1f%%\n", mc.yield_pct);

    /* Worst case */
    double wc = pi_opt_worst_case_zmax(&prob, indices, counts, 2);
    printf("\nWorst-Case Z_max: %.2f mOhm\n", wc * 1000.0);

    /* Cost function */
    double cost = pi_opt_cost_function(&prob, indices, counts, 2, 1e6);
    printf("Cost (with penalty): %.2f\n", cost);

    printf("\n=== Optimization Complete ===\n");
    return 0;
}
