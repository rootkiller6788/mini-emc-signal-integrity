/**
 * @file pi_optimization.c
 * @brief PDN Optimization Algorithms
 *
 * Implements genetic algorithm for capacitor selection, gradient descent
 * for impedance optimization, Monte Carlo tolerance analysis, sensitivity
 * analysis, Pareto front generation, and worst-case analysis.
 *
 * Knowledge Coverage:
 *   L5: Genetic algorithm, gradient descent, cost functions
 *   L8: Monte Carlo analysis, Pareto multi-objective optimization,
 *        stochastic PDN analysis, worst-case corner analysis
 *
 * References:
 *   - Haupt & Haupt "Practical Genetic Algorithms" (2004)
 *   - Smith & Bogatin (2017), Ch 8 "PDN Design Methodology"
 *   - Press et al. "Numerical Recipes", Ch 7 (Random Numbers)
 *   - Box & Muller (1958) "A Note on the Generation of Random Normal Deviates"
 */

#include "pi_optimization.h"
#include <math.h>
#include <complex.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ==========================================================================
 * Internal Helpers
 * ========================================================================== */

/**
 * Simple pseudo-random number generator (LCG).
 *
 * L5: Linear Congruential Generator:
 *   X_{n+1} = (a * X_n + c) mod m
 *
 * Parameters from Numerical Recipes: a=1664525, c=1013904223, m=2^32
 */
static unsigned int rand_state = 123456789;

static void rand_seed(unsigned int seed)
{
    rand_state = seed;
}

static double rand_uniform(void)
{
    rand_state = rand_state * 1664525 + 1013904223;
    return (double)(rand_state & 0x7FFFFFFF) / (double)0x7FFFFFFF;
}

/**
 * Box-Muller transform: Generate Gaussian random number.
 *
 * L8: Box-Muller method converts two uniform [0,1] random numbers
 * into two independent standard normal (mu=0, sigma=1) random numbers.
 *
 *   z1 = sqrt(-2*ln(u1)) * cos(2*pi*u2)
 *   z2 = sqrt(-2*ln(u1)) * sin(2*pi*u2)
 *
 * Complexity: O(1)
 * Reference: Box & Muller (1958)
 */
static double rand_gaussian(double mean, double stddev)
{
    double u1 = rand_uniform();
    double u2 = rand_uniform();

    /* Avoid log(0) */
    if (u1 < 1e-10) u1 = 1e-10;

    double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
    return mean + stddev * z;
}

/**
 * Evaluate impedance magnitude for a given RLC at frequency f.
 */
static double eval_impedance(double R, double L, double C, double f)
{
    double omega = 2.0 * M_PI * f;
    double X = omega * L - 1.0 / (omega * C);
    return sqrt(R * R + X * X);
}

/* ==========================================================================
 * L5: Genetic Algorithm for Capacitor Selection
 * ========================================================================== */

/**
 * Evaluate fitness of a candidate configuration.
 *
 * Fitness = 1.0 / (cost + penalty * max(0, Z_max - Z_target))
 *
 * Higher fitness is better.
 */
static double evaluate_fitness(const PiOptProblem *problem,
                                const int *indices, const int *counts,
                                int num_types)
{
    if (num_types <= 0) return 0.0;

    double total_cost = 0.0;
    for (int i = 0; i < num_types; i++) {
        int idx = indices[i];
        if (idx >= 0 && idx < problem->num_candidates) {
            total_cost += counts[i] * problem->costs[idx];
        }
    }

    /* Approximate Z_max ¡ª worst case is ESR_sum_min at the SRF dip
     * followed by the ESL-dominated rise at high frequency */
    double R_parallel = 0.0;
    double L_parallel = 0.0;
    double C_total = 0.0;
    double count_total = 0.0;

    for (int i = 0; i < num_types; i++) {
        int idx = indices[i];
        if (idx >= 0 && idx < problem->num_candidates && counts[i] > 0) {
            /* N caps in parallel: R/N, L/N, C*N */
            double n = (double)counts[i];
            R_parallel += problem->ESR_values[idx] / n;
            L_parallel += problem->ESL_values[idx] / n;
            C_total += problem->C_values[idx] * n;
            count_total += n;
        }
    }

    if (count_total <= 0.0) return 0.0;

    /* Estimate Z_max from the worst of:
     *   1. DC resistance
     *   2. Impedance at anti-resonance (L_parallel with C_total)
     *   3. High-frequency inductive rise */
    double Z_dc = R_parallel;
    double f_anti = 1.0 / (2.0 * M_PI * sqrt(L_parallel * C_total / count_total));
    double Z_anti = eval_impedance(R_parallel, L_parallel, C_total, f_anti);
    double Z_hf = 2.0 * M_PI * problem->f_max * L_parallel;

    double Z_max = Z_dc;
    if (Z_anti > Z_max) Z_max = Z_anti;
    if (Z_hf > Z_max) Z_max = Z_hf;

    /* Fitness: higher is better */
    double penalty = (Z_max > problem->Z_target) ? (Z_max - problem->Z_target) * 1e6 : 0.0;
    double fitness = 1.0 / (total_cost + 0.001 + penalty);

    return fitness;
}

/**
 * Genetic algorithm for capacitor selection.
 *
 * L5 Algorithm:
 *   1. Initialize population: Random capacitor selections
 *   2. Evaluate fitness of each candidate
 *   3. Selection: Tournament selection (k=3)
 *   4. Crossover: Uniform crossover with probability 0.8
 *   5. Mutation: Add/remove/change caps with probability 0.1
 *   6. Elitism: Keep best candidate
 *   7. Repeat for max_generations
 *
 * Complexity: O(G * P * F * N)
 * Reference: Haupt & Haupt (2004), Ch 3
 */
PiOptCandidate pi_opt_genetic_select(const PiOptProblem *problem,
                                      int max_generations,
                                      int population_size)
{
    PiOptCandidate best;
    PiOptCandidate population[PI_OPT_POPULATION_SIZE];
    memset(&best, 0, sizeof(PiOptCandidate));
    best.feasible = 0;
    best.Z_max = DBL_MAX;

    if (!problem || problem->num_candidates <= 0) return best;
    if (population_size > PI_OPT_POPULATION_SIZE) population_size = PI_OPT_POPULATION_SIZE;
    if (population_size < 4) population_size = 4;
    if (max_generations > PI_OPT_MAX_GENERATIONS) max_generations = PI_OPT_MAX_GENERATIONS;

    int nc = problem->num_candidates;
    rand_seed((unsigned int)time(NULL));

    /* Initialize population */
    for (int p = 0; p < population_size; p++) {
        memset(&population[p], 0, sizeof(PiOptCandidate));

        /* Random number of cap types (1 to min(nc, 4)) */
        int nt = 1 + (int)(rand_uniform() * (nc < 4 ? nc - 1 : 3));
        for (int i = 0; i < nt && i < PI_OPT_MAX_CANDIDATES; i++) {
            population[p].cap_indices[i] = (int)(rand_uniform() * nc);
            population[p].cap_counts[i] = 1 + (int)(rand_uniform() * problem->max_total_caps / nt);
            if (population[p].cap_counts[i] < 1) population[p].cap_counts[i] = 1;
        }
        population[p].num_types = nt;
        population[p].fitness = evaluate_fitness(problem,
            population[p].cap_indices, population[p].cap_counts, nt);
    }

    for (int gen = 0; gen < max_generations; gen++) {
        /* Find and preserve elite */
        int elite_idx = 0;
        double elite_fitness = population[0].fitness;
        for (int p = 1; p < population_size; p++) {
            if (population[p].fitness > elite_fitness) {
                elite_fitness = population[p].fitness;
                elite_idx = p;
            }
        }
        PiOptCandidate elite = population[elite_idx];

        /* Create new population */
        PiOptCandidate new_pop[PI_OPT_POPULATION_SIZE];
        new_pop[0] = elite; /* Elitism */

        for (int p = 1; p < population_size; p++) {
            /* Tournament selection: pick two parents */
            int parent1 = (int)(rand_uniform() * population_size);
            int parent2 = (int)(rand_uniform() * population_size);

            /* Crossover */
            PiOptCandidate child;
            memset(&child, 0, sizeof(PiOptCandidate));

            int nt = (population[parent1].num_types + population[parent2].num_types) / 2;
            if (nt < 1) nt = 1;
            if (nt > PI_OPT_MAX_CANDIDATES) nt = PI_OPT_MAX_CANDIDATES;

            child.num_types = nt;
            for (int i = 0; i < nt; i++) {
                /* Uniform crossover: randomly choose from either parent */
                int src = (rand_uniform() < 0.5) ? parent1 : parent2;
                int ti = (int)(rand_uniform() * population[src].num_types);
                if (ti >= 0 && ti < population[src].num_types) {
                    child.cap_indices[i] = population[src].cap_indices[ti];
                    child.cap_counts[i] = population[src].cap_counts[ti];
                } else {
                    child.cap_indices[i] = (int)(rand_uniform() * nc);
                    child.cap_counts[i] = 1 + (int)(rand_uniform() * 5);
                }
            }

            /* Mutation */
            if (rand_uniform() < 0.1) {
                /* Change one capacitor type */
                int mi = (int)(rand_uniform() * nt);
                child.cap_indices[mi] = (int)(rand_uniform() * nc);
            }
            if (rand_uniform() < 0.1) {
                /* Change count */
                int mi = (int)(rand_uniform() * nt);
                child.cap_counts[mi] = 1 + (int)(rand_uniform() * problem->max_total_caps);
            }

            child.fitness = evaluate_fitness(problem,
                child.cap_indices, child.cap_counts, child.num_types);
            new_pop[p] = child;
        }

        /* Replace population */
        for (int p = 0; p < population_size; p++) {
            population[p] = new_pop[p];
        }
    }

    /* Find best in final population */
    best = population[0];
    for (int p = 1; p < population_size; p++) {
        if (population[p].fitness > best.fitness) {
            best = population[p];
        }
    }

    /* Estimate final Z_max and cost */
    double R_par = 0.0, L_par = 0.0, C_tot = 0.0, cnt = 0.0;
    for (int i = 0; i < best.num_types; i++) {
        int idx = best.cap_indices[i];
        if (idx >= 0 && idx < nc && best.cap_counts[i] > 0) {
            double n = (double)best.cap_counts[i];
            R_par += problem->ESR_values[idx] / n;
            L_par += problem->ESL_values[idx] / n;
            C_tot += problem->C_values[idx] * n;
            cnt += n;
        }
    }
    best.Z_max = eval_impedance(R_par, L_par, C_tot, problem->f_max);
    best.feasible = (best.Z_max <= problem->Z_target) ? 1 : 0;

    double cost = 0.0;
    for (int i = 0; i < best.num_types; i++) {
        int idx = best.cap_indices[i];
        if (idx >= 0 && idx < nc) {
            cost += best.cap_counts[i] * problem->costs[idx];
        }
    }
    best.total_cost = cost;

    return best;
}

/* ==========================================================================
 * L5: Gradient Descent for Impedance Minimization
 * ========================================================================== */

/**
 * Gradient descent for single-frequency impedance minimization.
 *
 * L5: Minimize |Z(f)| = sqrt(R^2 + X^2) where X = omega*L - 1/(omega*C)
 *
 * Gradients:
 *   d|Z|/dR = R / |Z| = cos(phi)
 *   d|Z|/dL = X * omega / |Z| = sin(phi) * omega
 *   d|Z|/dC = X / (omega * C^2 * |Z|) = -sin(phi) / (omega * C^2)
 *
 * where phi = atan2(X, R) is the impedance phase angle.
 *
 * Update rule (gradient descent):
 *   R = R - lr * d|Z|/dR
 *   L = L - lr * d|Z|/dL
 *   C = C - lr * d|Z|/dC  (note: decreasing C increases |Z| if X<0)
 *
 * Complexity: O(iterations)
 */
double pi_opt_gradient_descent_impedance(double *R, double *L, double *C,
                                          double frequency,
                                          double learning_rate,
                                          int iterations)
{
    if (!R || !L || !C || frequency <= 0.0 || iterations <= 0) return DBL_MAX;

    double omega = 2.0 * M_PI * frequency;

    for (int iter = 0; iter < iterations; iter++) {
        double X = omega * (*L) - 1.0 / (omega * (*C));
        double Z_mag = sqrt((*R) * (*R) + X * X);

        if (Z_mag < 1e-15) break; /* Already at minimum */

        double cos_phi = (*R) / Z_mag;
        double sin_phi = X / Z_mag;

        /* Gradient descent updates */
        double dZ_dR = cos_phi;
        double dZ_dL = sin_phi * omega;
        double dZ_dC = -sin_phi / (omega * (*C) * (*C));

        double new_R = *R - learning_rate * dZ_dR;
        double new_L = *L - learning_rate * dZ_dL;
        double new_C = *C - learning_rate * dZ_dC;

        /* Enforce physical constraints */
        if (new_R < 1e-6) new_R = 1e-6;  /* Minimum resistance */
        if (new_L < 1e-12) new_L = 1e-12; /* Minimum inductance */
        if (new_C < 1e-12) new_C = 1e-12; /* Minimum capacitance */
        if (new_C > 1e-3) new_C = 1e-3;   /* Maximum capacitance */

        /* Check for convergence */
        if (fabs(new_R - *R) < 1e-9 && fabs(new_L - *L) < 1e-15 &&
            fabs(new_C - *C) < 1e-12) {
            *R = new_R; *L = new_L; *C = new_C;
            break;
        }

        *R = new_R; *L = new_L; *C = new_C;
    }

    double X_final = omega * (*L) - 1.0 / (omega * (*C));
    return sqrt((*R) * (*R) + X_final * X_final);
}

/* ==========================================================================
 * L8: Monte Carlo Analysis
 * ========================================================================== */

/**
 * Monte Carlo tolerance analysis for PDN impedance.
 *
 * L8: Randomly varies C, ESR, and ESL within specified tolerances
 * using Gaussian distributions, recomputes Z_max, and aggregates
 * yield statistics.
 *
 * Algorithm:
 *   For each sample:
 *     1. Perturb each capacitor parameter: p' = p_nom * (1 + sigma * N(0,1))
 *     2. Compute Z_max across frequency band
 *     3. Check if Z_max <= Z_target (pass/fail)
 *   Aggregate: mean, stddev, min, max, yield%
 *
 * Complexity: O(M * K) where M=samples, K=freq points
 */
PiMCResult pi_opt_monte_carlo_analysis(const PiOptProblem *problem,
                                        const int *cap_indices,
                                        const int *cap_counts,
                                        int num_types,
                                        int num_samples)
{
    PiMCResult result;
    memset(&result, 0, sizeof(PiMCResult));

    if (!problem || !cap_indices || !cap_counts || num_types <= 0) return result;
    if (num_samples > PI_OPT_MAX_MC_SAMPLES) num_samples = PI_OPT_MAX_MC_SAMPLES;
    if (num_samples <= 0) return result;

    rand_seed(42); /* Deterministic seed for reproducibility */

    double sum_Z_max = 0.0;
    double sum_Z_max_sq = 0.0;
    double min_Z_max = DBL_MAX;
    double max_Z_max = -DBL_MAX;
    int pass_count = 0;

    for (int sample = 0; sample < num_samples; sample++) {
        /* Perturb components */
        double C_total = 0.0;
        double R_parallel = 0.0;
        double L_parallel = 0.0;

        for (int i = 0; i < num_types; i++) {
            int idx = cap_indices[i];
            if (idx < 0 || idx >= problem->num_candidates) continue;

            double C_nom = problem->C_values[idx];
            double ESR_nom = problem->ESR_values[idx];
            double ESL_nom = problem->ESL_values[idx];
            int cnt = cap_counts[i];

            /* Gaussian perturbation */
            double C_pert = C_nom * (1.0 + rand_gaussian(0.0, problem->C_tolerance));
            double ESR_pert = ESR_nom * (1.0 + rand_gaussian(0.0, problem->ESR_tolerance));
            double ESL_pert = ESL_nom * (1.0 + rand_gaussian(0.0, problem->ESL_tolerance));

            if (C_pert <= 0.0) C_pert = C_nom * 0.1;
            if (ESR_pert <= 0.0) ESR_pert = ESR_nom * 0.1;
            if (ESL_pert <= 0.0) ESL_pert = ESL_nom * 0.1;

            C_total += C_pert * cnt;
            R_parallel += ESR_pert / cnt;
            L_parallel += ESL_pert / cnt;
        }

        if (C_total <= 0.0) continue;

        /* Compute Z_max at f_max (typically worst case) */
        double Z_max_sample = eval_impedance(R_parallel, L_parallel, C_total, problem->f_max);

        /* Also check at f_min */
        double Z_min_sample = eval_impedance(R_parallel, L_parallel, C_total, problem->f_min);
        if (Z_min_sample > Z_max_sample) Z_max_sample = Z_min_sample;

        sum_Z_max += Z_max_sample;
        sum_Z_max_sq += Z_max_sample * Z_max_sample;

        if (Z_max_sample < min_Z_max) min_Z_max = Z_max_sample;
        if (Z_max_sample > max_Z_max) max_Z_max = Z_max_sample;

        if (Z_max_sample <= problem->Z_target) pass_count++;
    }

    result.num_samples = num_samples;
    result.Z_max_mean = sum_Z_max / num_samples;
    result.Z_max_stddev = sqrt(sum_Z_max_sq / num_samples - result.Z_max_mean * result.Z_max_mean);
    result.Z_max_min = min_Z_max;
    result.Z_max_max = max_Z_max;
    result.yield_pct = 100.0 * (double)pass_count / (double)num_samples;

    return result;
}

/* ==========================================================================
 * L5: Sensitivity Analysis
 * ========================================================================== */

/**
 * Compute sensitivity of max impedance to each component parameter.
 *
 * L5: dZ_max / d(param_i) using central finite difference:
 *   sensitivity = (Z_max(p_i + delta) - Z_max(p_i - delta)) / (2 * delta)
 *
 * where delta = tolerance * p_i_nominal * 0.1 (10% of tolerance range)
 *
 * Complexity: O(2*N*K)
 */
PiSensitivityResult pi_opt_sensitivity_analysis(const PiOptProblem *problem,
                                                 const int *cap_indices,
                                                 const int *cap_counts,
                                                 int num_types)
{
    PiSensitivityResult result;
    memset(&result, 0, sizeof(PiSensitivityResult));
    result.most_sensitive_idx = -1;
    result.max_sensitivity = 0.0;

    if (!problem || !cap_indices || !cap_counts || num_types <= 0) return result;

    /* Compute nominal Z_max */
    double C_nom_total[PI_OPT_MAX_CANDIDATES] = {0};
    double R_nom_total[PI_OPT_MAX_CANDIDATES] = {0};
    double L_nom_total[PI_OPT_MAX_CANDIDATES] = {0};

    for (int i = 0; i < num_types; i++) {
        int idx = cap_indices[i];
        if (idx >= 0 && idx < problem->num_candidates) {
            C_nom_total[i] = problem->C_values[idx] * cap_counts[i];
            R_nom_total[i] = problem->ESR_values[idx] / cap_counts[i];
            L_nom_total[i] = problem->ESL_values[idx] / cap_counts[i];
        }
    }

    /* Sensitivity to each capacitor's C, ESR, ESL */
    for (int i = 0; i < num_types; i++) {
        int idx = cap_indices[i];
        if (idx < 0 || idx >= problem->num_candidates) continue;

        /* C sensitivity */
        double delta_C = problem->C_values[idx] * 0.01;
        if (delta_C < 1e-12) delta_C = 1e-12;

        double C_save = C_nom_total[i];
        C_nom_total[i] += delta_C;
        double R_par = 0.0, L_par = 0.0, C_tot = 0.0;
        for (int j = 0; j < num_types; j++) {
            R_par += R_nom_total[j];
            L_par += L_nom_total[j];
            C_tot += C_nom_total[j];
        }
        double Z_plus = eval_impedance(R_par, L_par, C_tot, problem->f_max);

        C_nom_total[i] = C_save - delta_C;
        if (C_nom_total[i] < 0.0) C_nom_total[i] = 0.0;
        C_tot = 0.0;
        for (int j = 0; j < num_types; j++) C_tot += C_nom_total[j];
        double Z_minus = eval_impedance(R_par, L_par, C_tot, problem->f_max);

        C_nom_total[i] = C_save;
        result.dZ_dC[i] = (Z_plus - Z_minus) / (2.0 * delta_C);

        /* ESR sensitivity */
        double delta_ESR = problem->ESR_values[idx] * 0.01;
        if (delta_ESR < 1e-9) delta_ESR = 1e-9;
        double R_save = R_nom_total[i];

        R_nom_total[i] += delta_ESR;
        R_par = 0.0; L_par = 0.0; C_tot = 0.0;
        for (int j = 0; j < num_types; j++) {
            R_par += R_nom_total[j]; L_par += L_nom_total[j]; C_tot += C_nom_total[j];
        }
        Z_plus = eval_impedance(R_par, L_par, C_tot, problem->f_max);

        R_nom_total[i] = R_save - delta_ESR;
        if (R_nom_total[i] < 0.0) R_nom_total[i] = 0.0;
        R_par = 0.0;
        for (int j = 0; j < num_types; j++) R_par += R_nom_total[j];
        Z_minus = eval_impedance(R_par, L_par, C_tot, problem->f_max);

        R_nom_total[i] = R_save;
        result.dZ_dESR[i] = (Z_plus - Z_minus) / (2.0 * delta_ESR);

        /* ESL sensitivity */
        double delta_ESL = problem->ESL_values[idx] * 0.01;
        if (delta_ESL < 1e-15) delta_ESL = 1e-15;
        double L_save = L_nom_total[i];

        L_nom_total[i] += delta_ESL;
        R_par = 0.0; L_par = 0.0; C_tot = 0.0;
        for (int j = 0; j < num_types; j++) {
            R_par += R_nom_total[j]; L_par += L_nom_total[j]; C_tot += C_nom_total[j];
        }
        Z_plus = eval_impedance(R_par, L_par, C_tot, problem->f_max);

        L_nom_total[i] = L_save - delta_ESL;
        if (L_nom_total[i] < 0.0) L_nom_total[i] = 0.0;
        L_par = 0.0;
        for (int j = 0; j < num_types; j++) L_par += L_nom_total[j];
        Z_minus = eval_impedance(R_par, L_par, C_tot, problem->f_max);

        L_nom_total[i] = L_save;
        result.dZ_dESL[i] = (Z_plus - Z_minus) / (2.0 * delta_ESL);

        /* Track most sensitive parameter */
        double max_sens = fabs(result.dZ_dC[i]);
        if (fabs(result.dZ_dESR[i]) > max_sens) max_sens = fabs(result.dZ_dESR[i]);
        if (fabs(result.dZ_dESL[i]) > max_sens) max_sens = fabs(result.dZ_dESL[i]);

        if (max_sens > result.max_sensitivity) {
            result.max_sensitivity = max_sens;
            result.most_sensitive_idx = idx;
        }
    }

    return result;
}

/* ==========================================================================
 * L8: Pareto Front
 * ========================================================================== */

/**
 * Generate Pareto front for cost vs. impedance performance.
 *
 * L8: Multi-objective optimization. A solution dominates another
 * if it is better in at least one objective and no worse in all others.
 *
 * The Pareto front consists of all non-dominated solutions.
 *
 * Algorithm:
 *   1. Generate candidate configurations by varying capacitor counts
 *   2. For each, compute (cost, Z_max)
 *   3. Filter: remove dominated points
 *   4. Sort by cost (ascending)
 *
 * Complexity: O(M^2) where M = combinations considered
 */
int pi_opt_pareto_front(const PiOptProblem *problem,
                         PiParetoPoint *pareto_points,
                         int max_points)
{
    if (!problem || !pareto_points || max_points <= 0) return 0;

    /* Generate sample points by varying capacitor counts */
    int nc = problem->num_candidates;
    int total_combos = 0;
    PiParetoPoint raw[PI_OPT_MAX_PARETO * 4];

    for (int i = 0; i < nc && total_combos < PI_OPT_MAX_PARETO * 4; i++) {
        for (int count = 1; count <= 10 && total_combos < PI_OPT_MAX_PARETO * 4; count++) {
            double R = problem->ESR_values[i] / count;
            double L = problem->ESL_values[i] / count;
            double C = problem->C_values[i] * count;

            double Z_max = eval_impedance(R, L, C, problem->f_max);
            double cost = count * problem->costs[i];

            raw[total_combos].cost = cost;
            raw[total_combos].Z_max = Z_max;
            raw[total_combos].cap_types = 1;
            raw[total_combos].total_caps = count;
            total_combos++;
        }
    }

    /* Also add two-type combinations */
    for (int i = 0; i < nc && total_combos < PI_OPT_MAX_PARETO * 4; i++) {
        for (int j = i + 1; j < nc && total_combos < PI_OPT_MAX_PARETO * 4; j++) {
            for (int ci = 1; ci <= 5 && total_combos < PI_OPT_MAX_PARETO * 4; ci++) {
                for (int cj = 1; cj <= 5 && total_combos < PI_OPT_MAX_PARETO * 4; cj++) {
                    double R = problem->ESR_values[i] / ci + problem->ESR_values[j] / cj;
                    double L = problem->ESL_values[i] / ci + problem->ESL_values[j] / cj;
                    double C = problem->C_values[i] * ci + problem->C_values[j] * cj;

                    double Z_max = eval_impedance(R, L, C, problem->f_max);
                    double cost = ci * problem->costs[i] + cj * problem->costs[j];

                    raw[total_combos].cost = cost;
                    raw[total_combos].Z_max = Z_max;
                    raw[total_combos].cap_types = 2;
                    raw[total_combos].total_caps = ci + cj;
                    total_combos++;
                }
            }
        }
    }

    /* Find non-dominated points (Pareto front) */
    int is_dominated[PI_OPT_MAX_PARETO * 4] = {0};

    for (int m = 0; m < total_combos; m++) {
        for (int n = 0; n < total_combos; n++) {
            if (m == n) continue;
            /* n dominates m if cost_n <= cost_m AND Z_n <= Z_m AND at least one strict */
            if (raw[n].cost <= raw[m].cost && raw[n].Z_max <= raw[m].Z_max) {
                if (raw[n].cost < raw[m].cost || raw[n].Z_max < raw[m].Z_max) {
                    is_dominated[m] = 1;
                    break;
                }
            }
        }
    }

    /* Collect non-dominated points, limited to max_points */
    int num_pareto = 0;
    for (int m = 0; m < total_combos && num_pareto < max_points; m++) {
        if (!is_dominated[m]) {
            pareto_points[num_pareto] = raw[m];
            num_pareto++;
        }
    }

    /* Sort by cost (simple bubble sort, small N) */
    for (int i = 0; i < num_pareto - 1; i++) {
        for (int j = i + 1; j < num_pareto; j++) {
            if (pareto_points[j].cost < pareto_points[i].cost) {
                PiParetoPoint temp = pareto_points[i];
                pareto_points[i] = pareto_points[j];
                pareto_points[j] = temp;
            }
        }
    }

    return num_pareto;
}

/**
 * Compute cost function for a capacitor configuration.
 *
 * L5: cost = sum(count_i * unit_cost_i)
 *
 * Penalty for impedance target violation:
 *   penalty = max(0, Z_max - Z_target) * penalty_weight
 *
 * Complexity: O(N)
 */
double pi_opt_cost_function(const PiOptProblem *problem,
                            const int *cap_indices,
                            const int *cap_counts,
                            int num_types,
                            double penalty_weight)
{
    if (!problem || !cap_indices || !cap_counts || num_types <= 0) return DBL_MAX;

    double cost = 0.0;
    double R_par = 0.0, L_par = 0.0, C_tot = 0.0;

    for (int i = 0; i < num_types; i++) {
        int idx = cap_indices[i];
        if (idx >= 0 && idx < problem->num_candidates && cap_counts[i] > 0) {
            double n = (double)cap_counts[i];
            cost += cap_counts[i] * problem->costs[idx];
            R_par += problem->ESR_values[idx] / n;
            L_par += problem->ESL_values[idx] / n;
            C_tot += problem->C_values[idx] * n;
        }
    }

    double Z_max = eval_impedance(R_par, L_par, C_tot, problem->f_max);
    double penalty = 0.0;
    if (Z_max > problem->Z_target) {
        penalty = (Z_max - problem->Z_target) * penalty_weight;
    }

    return cost + penalty;
}

/* ==========================================================================
 * L8: Worst-Case Analysis
 * ========================================================================== */

/**
 * Compute worst-case Z_max across process corners.
 *
 * L8: Corner analysis:
 *   - Fast corner: minimum ESR, minimum ESL, maximum C
 *   - Slow corner: maximum ESR, maximum ESL, minimum C
 *
 * Returns the worst (maximum) Z_max across all corners.
 *
 * Complexity: O(K * corners) where K = 2
 */
double pi_opt_worst_case_zmax(const PiOptProblem *problem,
                               const int *cap_indices,
                               const int *cap_counts,
                               int num_types)
{
    if (!problem || !cap_indices || !cap_counts || num_types <= 0) return DBL_MAX;

    int nc = problem->num_candidates;
    double worst_Z = 0.0;

    /* Fast corner: min ESR, min ESL, max C */
    {
        double R_par = 0.0, L_par = 0.0, C_tot = 0.0;
        for (int i = 0; i < num_types; i++) {
            int idx = cap_indices[i];
            if (idx >= 0 && idx < nc && cap_counts[i] > 0) {
                double n = (double)cap_counts[i];
                double factor = 1.0 - problem->ESR_tolerance;
                R_par += problem->ESR_values[idx] * factor / n;
                factor = 1.0 - problem->ESL_tolerance;
                L_par += problem->ESL_values[idx] * factor / n;
                factor = 1.0 + problem->C_tolerance;
                C_tot += problem->C_values[idx] * factor * n;
            }
        }
        double Z_fast = eval_impedance(R_par, L_par, C_tot, problem->f_max);
        if (Z_fast > worst_Z) worst_Z = Z_fast;
    }

    /* Slow corner: max ESR, max ESL, min C */
    {
        double R_par = 0.0, L_par = 0.0, C_tot = 0.0;
        for (int i = 0; i < num_types; i++) {
            int idx = cap_indices[i];
            if (idx >= 0 && idx < nc && cap_counts[i] > 0) {
                double n = (double)cap_counts[i];
                double factor = 1.0 + problem->ESR_tolerance;
                R_par += problem->ESR_values[idx] * factor / n;
                factor = 1.0 + problem->ESL_tolerance;
                L_par += problem->ESL_values[idx] * factor / n;
                factor = 1.0 - problem->C_tolerance;
                if (factor < 0.1) factor = 0.1;
                C_tot += problem->C_values[idx] * factor * n;
            }
        }
        double Z_slow = eval_impedance(R_par, L_par, C_tot, problem->f_max);
        if (Z_slow > worst_Z) worst_Z = Z_slow;
    }

    /* Nominal corner */
    {
        double R_par = 0.0, L_par = 0.0, C_tot = 0.0;
        for (int i = 0; i < num_types; i++) {
            int idx = cap_indices[i];
            if (idx >= 0 && idx < nc && cap_counts[i] > 0) {
                double n = (double)cap_counts[i];
                R_par += problem->ESR_values[idx] / n;
                L_par += problem->ESL_values[idx] / n;
                C_tot += problem->C_values[idx] * n;
            }
        }
        double Z_nom = eval_impedance(R_par, L_par, C_tot, problem->f_max);
        if (Z_nom > worst_Z) worst_Z = Z_nom;
    }

    return worst_Z;
}
