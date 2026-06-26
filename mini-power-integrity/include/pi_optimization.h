#ifndef PI_OPTIMIZATION_H
#define PI_OPTIMIZATION_H

/**
 * @file pi_optimization.h
 * @brief PDN Optimization Algorithms
 *
 * L5 Algorithms:
 *   - Genetic algorithm for capacitor selection
 *   - Gradient descent for impedance optimization
 *   - Monte Carlo tolerance analysis
 *   - Sensitivity analysis
 *   - Pareto front generation (cost vs. performance)
 *
 * L8 Advanced Topics:
 *   - Stochastic PDN analysis
 *   - Multi-objective optimization
 *   - Robust design under component variation
 *
 * References:
 *   - Haupt & Haupt "Practical Genetic Algorithms" (2004)
 *   - Smith & Bogatin (2017), Ch 8 "PDN Design Methodology"
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PI_OPT_MAX_CANDIDATES   20
#define PI_OPT_MAX_GENERATIONS  100
#define PI_OPT_POPULATION_SIZE  50
#define PI_OPT_MAX_PARETO       30
#define PI_OPT_MAX_MC_SAMPLES   10000

/* ==========================================================================
 * L1: Data Types
 * ========================================================================== */

/**
 * @brief Optimization Candidate (Capacitor Configuration)
 *
 * L5: Represents one potential decoupling solution as a chromosome
 * in the genetic algorithm.
 */
typedef struct {
    int cap_indices[PI_OPT_MAX_CANDIDATES];   /* Selected capacitor types */
    int cap_counts[PI_OPT_MAX_CANDIDATES];    /* Count of each type       */
    int num_types;                             /* Number of distinct types */
    double fitness;                            /* Fitness score (higher=better) */
    double Z_max;                              /* Max impedance in band    */
    double total_cost;                         /* Normalized total cost    */
    int feasible;                              /* 1 if meets Z_target      */
} PiOptCandidate;

/**
 * @brief Optimization Problem Definition
 *
 * L5: Defines the search space, constraints, and objectives
 * for PDN decoupling optimization.
 */
typedef struct {
    /* Candidate capacitor library */
    double C_values[PI_OPT_MAX_CANDIDATES];    /* Capacitance (F)         */
    double ESR_values[PI_OPT_MAX_CANDIDATES];  /* ESR (Ohm)               */
    double ESL_values[PI_OPT_MAX_CANDIDATES];  /* ESL (H)                 */
    double costs[PI_OPT_MAX_CANDIDATES];       /* Unit cost (normalized)  */
    int num_candidates;                        /* Number in library       */

    /* Design constraints */
    double Z_target;                           /* Target impedance (Ohm)  */
    double f_min;                              /* Minimum frequency (Hz)  */
    double f_max;                              /* Maximum frequency (Hz)  */
    double V_bias;                             /* DC bias voltage (V)     */
    int max_total_caps;                        /* Max total capacitors    */

    /* Monte Carlo parameters */
    double ESR_tolerance;                      /* ESR variation (+/- fraction) */
    double C_tolerance;                        /* C variation (+/- fraction)   */
    double ESL_tolerance;                      /* ESL variation (+/- fraction) */
} PiOptProblem;

/**
 * @brief Pareto Front Point
 *
 * L8: Multi-objective optimization: trade cost vs performance.
 */
typedef struct {
    double cost;              /* Total cost                 */
    double Z_max;             /* Max impedance (performance) */
    int cap_types;            /* Number of capacitor types   */
    int total_caps;           /* Total capacitor count       */
} PiParetoPoint;

/**
 * @brief Monte Carlo Analysis Result
 */
typedef struct {
    double Z_max_mean;        /* Mean of max impedance       */
    double Z_max_stddev;      /* Std dev of max impedance    */
    double Z_max_min;         /* Minimum max impedance       */
    double Z_max_max;         /* Maximum max impedance       */
    double yield_pct;         /* Yield: % meeting Z_target   */
    int num_samples;          /* Number of MC samples        */
} PiMCResult;

/**
 * @brief Sensitivity Analysis Result
 */
typedef struct {
    double dZ_dC[PI_OPT_MAX_CANDIDATES];   /* dZ_max / dC_i         */
    double dZ_dESR[PI_OPT_MAX_CANDIDATES]; /* dZ_max / dESR_i       */
    double dZ_dESL[PI_OPT_MAX_CANDIDATES]; /* dZ_max / dESL_i       */
    int most_sensitive_idx;                /* Index of most sensitive parameter */
    double max_sensitivity;                /* Maximum sensitivity value          */
} PiSensitivityResult;

/* ==========================================================================
 * L5: Optimization Algorithms
 * ========================================================================== */

/**
 * Genetic algorithm for capacitor selection.
 *
 * L5: Evolutionary optimization for PDN decoupling:
 *   1. Initialize random population
 *   2. Evaluate fitness (lower Z_max, lower cost -> higher fitness)
 *   3. Select parents (tournament selection)
 *   4. Crossover (uniform crossover of capacitor selections)
 *   5. Mutate (add/remove/change capacitor values)
 *   6. Repeat until convergence or max generations
 *
 * Complexity: O(G * P * F * N) where G=generations, P=population,
 *             F=freq points, N=candidates
 *
 * Reference: Haupt & Haupt (2004), Ch 3
 */
PiOptCandidate pi_opt_genetic_select(const PiOptProblem *problem,
                                      int max_generations,
                                      int population_size);

/**
 * Gradient-based optimization for single-stage impedance minimization.
 *
 * L5: Minimizes PDN impedance by adjusting R, L, C using
 * gradient descent on the impedance magnitude:
 *
 *   d|Z|/dR = cos(phi)       where phi = atan2(X, R)
 *   d|Z|/dL = sin(phi) * omega
 *   d|Z|/dC = -sin(phi) / (omega * C^2)
 *
 * @param R, L, C Starting values (updated in-place)
 * @param frequency Target frequency for minimization (Hz)
 * @param learning_rate Gradient descent step size
 * @param iterations Number of iterations
 * @return Final |Z| achieved
 */
double pi_opt_gradient_descent_impedance(double *R, double *L, double *C,
                                          double frequency,
                                          double learning_rate,
                                          int iterations);

/* ==========================================================================
 * L8: Monte Carlo Analysis
 * ========================================================================== */

/**
 * Monte Carlo tolerance analysis for PDN.
 *
 * L8: Randomly varies component values within specified tolerances
 * and computes the resulting impedance profile. Aggregates statistics
 * to assess design robustness.
 *
 * Uses Box-Muller transform for Gaussian-distributed variations.
 *
 * Complexity: O(M * K) where M=samples, K=freq points
 */
PiMCResult pi_opt_monte_carlo_analysis(const PiOptProblem *problem,
                                        const int *cap_indices,
                                        const int *cap_counts,
                                        int num_types,
                                        int num_samples);

/* ==========================================================================
 * L5: Sensitivity Analysis
 * ========================================================================== */

/**
 * Compute sensitivity of max impedance to each component parameter.
 *
 * L5: d|Z_max| / d(param_i) using finite difference.
 *
 * For each parameter p_i:
 *   sensitivity_i = (Z_max(p_i + delta) - Z_max(p_i - delta)) / (2*delta)
 *
 * Complexity: O(2*N * K) where N=num_types, K=freq points
 */
PiSensitivityResult pi_opt_sensitivity_analysis(const PiOptProblem *problem,
                                                 const int *cap_indices,
                                                 const int *cap_counts,
                                                 int num_types);

/* ==========================================================================
 * L8: Pareto Front
 * ========================================================================== */

/**
 * Generate Pareto front for cost vs. impedance performance.
 *
 * L8: Multi-objective optimization ¡ª finds non-dominated solutions
 * where no solution is better in both cost and performance.
 *
 * Algorithm:
 *   1. Enumerate feasible capacitor combinations (greedy heuristic)
 *   2. Sort by cost
 *   3. Filter non-dominated points
 *
 * Complexity: O(M * log M) where M = combinations tested
 */
int pi_opt_pareto_front(const PiOptProblem *problem,
                         PiParetoPoint *pareto_points,
                         int max_points);

/**
 * Compute cost function for a capacitor configuration.
 *
 * L5: cost = sum(count_i * unit_cost_i)
 * Penalty for exceeding Z_target:
 *   cost_penalty = max(0, Z_max - Z_target) * penalty_weight
 */
double pi_opt_cost_function(const PiOptProblem *problem,
                            const int *cap_indices,
                            const int *cap_counts,
                            int num_types,
                            double penalty_weight);

/* ==========================================================================
 * L8: Worst-Case Analysis
 * ========================================================================== */

/**
 * Worst-case corner analysis.
 *
 * L8: Computes PDN impedance at extreme process corners:
 *   - Fast corner: min ESR, min ESL, max C
 *   - Slow corner: max ESR, max ESL, min C
 *
 * Returns the worst-case Z_max across all corners.
 */
double pi_opt_worst_case_zmax(const PiOptProblem *problem,
                               const int *cap_indices,
                               const int *cap_counts,
                               int num_types);

#ifdef __cplusplus
}
#endif

#endif /* PI_OPTIMIZATION_H */
