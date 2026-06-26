/**
 * @file pi_decoupling.c
 * @brief Decoupling Capacitor Models and Selection Algorithms
 *
 * Implements the capacitor model, impedance computation, mounting inductance
 * estimation, capacitor bank analysis, and selection algorithms.
 *
 * Knowledge Coverage:
 *   L1: Capacitor model (C, ESR, ESL), SRF, mounting inductance
 *   L2: Decoupling hierarchy, capacitor banks, anti-resonance
 *   L3: Complex impedance, parallel combinations
 *   L4: SRF formula, Q factor for capacitors
 *   L5: Brute-force enumeration, greedy selection, FOM computation
 *   L6: Capacitor bank design for FPGA/ASIC PDN
 *
 * References:
 *   - Smith & Bogatin (2017), Ch 7
 *   - Paul (2006), Ch 6
 *   - Bogatin (2018), Ch 8 "Decoupling"
 */

#include "pi_decoupling.h"
#include "pi_optimization.h"  /* for PI_OPT_MAX_CANDIDATES */
#include <math.h>
#include <complex.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MU0 1.256637062e-6  /* Vacuum permeability (H/m) */

/* ==========================================================================
 * L2: Capacitor Impedance & SRF
 * ========================================================================== */

/**
 * Compute capacitor impedance at frequency f with DC bias derating.
 *
 * L3: Z(f) = ESR + j*(omega*ESL - 1/(omega*C_eff))
 *
 * The effective capacitance C_eff accounts for DC bias derating,
 * which is critical for ceramic capacitors (X5R, X7R).
 *
 * Complexity: O(1)
 */
double complex pi_cap_impedance(const PiCapacitorModel *cap,
                                 double frequency, double V_bias)
{
    (void)V_bias;
    if (!cap) return 0.0;

    double C_eff = pi_cap_effective_capacitance(cap, V_bias);
    if (C_eff <= 0.0) return DBL_MAX + 0.0 * I;

    if (frequency <= 0.0) {
        /* DC: open circuit for ideal capacitor */
        return 1e12 + 0.0 * I;
    }

    double omega = 2.0 * M_PI * frequency;
    double X = omega * cap->ESL - 1.0 / (omega * C_eff);

    return cap->ESR + X * I;
}

/**
 * Compute Self-Resonant Frequency.
 *
 * L4: SRF = 1/(2*pi*sqrt(ESL*C))
 *
 * At this frequency, the capacitive and inductive reactances
 * cancel, leaving only ESR. This is the frequency of minimum
 * impedance for the capacitor.
 *
 * Complexity: O(1)
 * Reference: Smith & Bogatin (2017), Eq. 7.1
 */
double pi_cap_srf(const PiCapacitorModel *cap)
{
    if (!cap || cap->C_nominal <= 0.0 || cap->ESL <= 0.0) {
        return 0.0;
    }
    return 1.0 / (2.0 * M_PI * sqrt(cap->ESL * cap->C_nominal));
}

/**
 * Compute effective capacitance under DC bias.
 *
 * L2: Multilayer ceramic capacitors (MLCC) ¡ª especially X5R and X7R
 * types ¡ª can lose 30-80% of nominal capacitance at rated DC bias
 * voltage due to the voltage-dependent dielectric constant of
 * barium titanate (BaTiO3).
 *
 * Simplified model:
 *   C_eff = C_nom * (1 - V_derating_k * V_bias / V_rated)
 *
 * For X7R: V_derating_k ~ 0.5 (50% loss at rated voltage)
 * For X5R: V_derating_k ~ 0.7 (70% loss at rated voltage)
 * For NP0/C0G: V_derating_k ~ 0.0 (negligible derating)
 *
 * Complexity: O(1)
 * Reference: Murata application notes on DC bias characteristics
 */
double pi_cap_effective_capacitance(const PiCapacitorModel *cap,
                                     double V_bias)
{
    if (!cap) return 0.0;

    double V_ratio = V_bias / cap->V_rated;
    if (V_ratio > 1.0) V_ratio = 1.0;
    if (V_ratio < 0.0) V_ratio = 0.0;

    double derating = 1.0 - cap->V_derating_k * V_ratio;
    if (derating < 0.1) derating = 0.1; /* Minimum 10% of nominal */

    return cap->C_nominal * derating;
}

/**
 * Temperature derating of capacitance.
 *
 * L2: Capacitance varies with temperature according to the dielectric
 * classification. X7R: +/-15% over -55C to +125C.
 *
 * Linear approximation:
 *   C_eff(T) = C_nom * (1 + TC * (T - 25.0) / 1e6)
 *
 * where TC is temperature coefficient in ppm/C.
 *
 * Complexity: O(1)
 */
double pi_cap_temperature_derating(const PiCapacitorModel *cap,
                                    double temperature)
{
    if (!cap) return 0.0;

    double delta_T = temperature - 25.0;
    double factor = 1.0 + (cap->temp_coeff * delta_T / 1.0e6);

    if (factor < 0.3) factor = 0.3;  /* Cap worst-case derating */
    if (factor > 1.2) factor = 1.2;  /* Cap worst-case increase */

    return cap->C_nominal * factor;
}

/* ==========================================================================
 * L2: Mounting & Via Inductance
 * ========================================================================== */

/**
 * Estimate mounting inductance for SMD capacitor.
 *
 * L2: The PCB mounting geometry adds inductance in series with the
 * capacitor's internal ESL. This is often the dominant inductance
 * at high frequencies and limits decoupling effectiveness.
 *
 * Models:
 *   End-to-end vias: L_mount ~ (mu0 * h * L_pad) / (5 * W_pad)
 *   Side-by-side vias: L_mount ~ (mu0 * h * L_pad) / (10 * W_pad)
 *
 * Side-by-side vias provide ~50% lower mounting inductance.
 *
 * @param via_config 0=end-to-end, 1=side-by-side
 *
 * Complexity: O(1)
 * Reference: Smith & Bogatin (2017), Ch 7.3 "Mounting Inductance"
 */
double pi_cap_mounting_inductance(double pad_length, double pad_width,
                                   double height_to_plane, int via_config)
{
    if (pad_length <= 0.0 || pad_width <= 0.0 || height_to_plane <= 0.0) {
        return 0.0;
    }

    double factor = (via_config == 0) ? 5.0 : 10.0;
    return MU0 * height_to_plane * pad_length / (factor * pad_width);
}

/**
 * Estimate via partial inductance.
 *
 * L2: A via connecting a surface pad to an internal plane has
 * partial self-inductance given by:
 *
 *   L_via = (mu0 * h / (2*pi)) * [ln(2*h/r) + 0.5*(r/h)^2 - 0.75]
 *
 * where h = via barrel length, r = via radius.
 *
 * For typical PCB vias (h=1.6mm, r=0.15mm):
 *   L_via ~ 1.0 nH
 *
 * Complexity: O(1)
 * Reference: Paul (2006), Eq. 4.105; Bogatin (2018), Ch 9.2
 */
double pi_cap_via_inductance(double via_length, double via_radius)
{
    if (via_length <= 0.0 || via_radius <= 0.0) return 0.0;

    double ratio = 2.0 * via_length / via_radius;
    if (ratio <= 1.0) ratio = 1.1; /* Avoid log(<=1) */

    double r_over_h = via_radius / via_length;
    double bracket = log(ratio) + 0.5 * r_over_h * r_over_h - 0.75;

    return (MU0 * via_length / (2.0 * M_PI)) * bracket;
}

/**
 * Total loop inductance for a mounted capacitor.
 *
 * L2: L_total = ESL + L_mount + L_via
 *
 * This total inductance determines the high-frequency impedance
 * and the effective frequency range of the capacitor.
 *
 * Complexity: O(1)
 */
double pi_cap_total_inductance(const PiCapacitorModel *cap,
                                double L_mount, double L_via)
{
    if (!cap) return 0.0;
    return cap->ESL + L_mount + L_via;
}

/* ==========================================================================
 * L5: Capacitor Bank Analysis
 * ========================================================================== */

/**
 * Compute parallel impedance of a capacitor bank.
 *
 * L5 Algorithm: For N capacitors (possibly of different types)
 * in parallel, the total admittance is:
 *
 *   Y_total = sum_i(1/Z_i)
 *   Z_bank = 1 / Y_total
 *
 * This correctly captures anti-resonance:
 * when Z_1 = -Z_2 at some frequency, the parallel impedance peaks.
 *
 * Complexity: O(N) where N = total capacitors in bank
 * Reference: Smith & Bogatin (2017), Eq. 7.8
 */
double complex pi_cap_bank_impedance(const PiCapBank *bank, double frequency,
                                      double V_bias)
{
    if (!bank || bank->num_capacitors <= 0) return DBL_MAX + 0.0 * I;

    double complex Y_total = 0.0;

    for (int i = 0; i < bank->num_capacitors; i++) {
        if (bank->counts[i] <= 0) continue;

        double complex Z_single = pi_cap_impedance(
            &bank->capacitors[i], frequency, V_bias);

        if (cabs(Z_single) < 1e-15) continue;

        /* N identical caps in parallel: Y_total += N / Z_single */
        double complex Y_single = (double)bank->counts[i] / Z_single;
        Y_total += Y_single;
    }

    if (cabs(Y_total) < 1e-15) return DBL_MAX + 0.0 * I;

    return 1.0 / Y_total;
}

/**
 * Impedance profile of capacitor bank over frequency.
 *
 * L5: Computes |Z(f)| at log-spaced frequency points and stores
 * the profile as interleaved [f, |Z|, phase] triplets.
 *
 * Complexity: O(N * K) where N=caps, K=points
 */
void pi_cap_bank_impedance_profile(const PiCapBank *bank, double V_bias,
                                    double f_start, double f_stop,
                                    int num_points, double *profile)
{
    if (!bank || !profile || num_points <= 0) return;
    if (f_start <= 0.0) f_start = 100.0;  /* Default: 100 Hz */
    if (f_stop <= f_start) return;

    double log_start = log10(f_start);
    double log_stop = log10(f_stop);
    double log_step = (log_stop - log_start) / (double)(num_points - 1);

    for (int i = 0; i < num_points; i++) {
        double f = pow(10.0, log_start + log_step * (double)i);
        double complex Z = pi_cap_bank_impedance(bank, f, V_bias);

        profile[i * 3 + 0] = f;
        profile[i * 3 + 1] = cabs(Z);
        profile[i * 3 + 2] = carg(Z);
    }
}

/**
 * Find anti-resonance peaks in capacitor bank impedance profile.
 *
 * L5: Scans the impedance profile for local maxima exceeding a
 * threshold. Anti-resonance peaks occur where inductive and
 * capacitive admittances of different capacitor types cancel.
 *
 * Algorithm: Three-point peak detection:
 *   If Z[i] > Z[i-1] AND Z[i] > Z[i+1] AND Z[i] > threshold
 *   then report peak at frequency f[i].
 *
 * Complexity: O(K) where K = num_points
 */
void pi_cap_bank_find_peaks(const PiCapBank *bank, double V_bias,
                             double f_start, double f_stop,
                             int num_points, double threshold,
                             double *peaks, int max_peaks, int *num_found)
{
    if (!bank || !peaks || !num_found || num_points < 3) {
        if (num_found) *num_found = 0;
        return;
    }

    /* Generate profile inline */
    double log_start = log10(f_start);
    double log_stop = log10(f_stop);
    double log_step = (log_stop - log_start) / (double)(num_points - 1);

    double prev_Z = 1e12;
    double curr_f = 0.0, curr_Z = 1e12;

    *num_found = 0;

    for (int i = 0; i < num_points && *num_found < max_peaks; i++) {
        double f = pow(10.0, log_start + log_step * (double)i);
        double complex Z = pi_cap_bank_impedance(bank, f, V_bias);
        double Z_mag = cabs(Z);

        /* Three-point peak detection (delayed by 1 sample) */
        if (i >= 2) {
            double prev_prev_Z = prev_Z;
            double prev_f = curr_f;
            prev_Z = curr_Z;
            curr_f = f;
            curr_Z = Z_mag;

            if (prev_Z > prev_prev_Z && prev_Z > curr_Z && prev_Z > threshold) {
                peaks[(*num_found) * 2 + 0] = prev_f;
                peaks[(*num_found) * 2 + 1] = prev_Z;
                (*num_found)++;
            }
        } else if (i == 0) {
            curr_f = f;
            curr_Z = Z_mag;
            prev_Z = 1e12;
        } else {
            prev_Z = curr_Z;
            curr_f = f;
            curr_Z = Z_mag;
        }
    }
}

/* ==========================================================================
 * L5: Capacitor Selection Algorithms
 * ========================================================================== */

/**
 * Estimate required number of identical capacitors.
 *
 * L5 Heuristic: At the SRF of a capacitor, its impedance is ESR.
 * N identical caps in parallel divide the impedance by N:
 *   |Z_near_SRF| = ESR / N
 *
 * To meet Z_target:
 *   ESR / N <= Z_target -> N >= ESR / Z_target
 *
 * Add margin for off-SRF frequencies (factor 2-3).
 *
 * Complexity: O(1)
 */
int pi_cap_count_estimate(const PiCapacitorModel *cap, double Z_target,
                           double V_bias)
{
    (void)V_bias;
    if (!cap || Z_target <= 0.0) return 0;

    /* At SRF, impedance is ESR */
    double Z_min = cap->ESR;

    if (Z_min > Z_target) {
        /* Single cap cannot meet target at SRF */
        int N = (int)ceil(Z_min / Z_target);
        /* Add margin for off-SRF operation */
        return N * 3;
    } else {
        return 1; /* One cap sufficient at SRF */
    }
}

/**
 * Compute figure of merit for a capacitor.
 *
 * L5: FoM captures the capacitor's effectiveness across frequency.
 *
 *   FoM = 1 / (ESR * ESL) at the SRF
 *
 * Rationale:
 *   - Low ESR: less impedance at SRF (good)
 *   - Low ESL: maintains low impedance to higher frequencies (good)
 *
 * Higher FoM indicates a better decoupling capacitor for PDN.
 *
 * Complexity: O(1)
 */
double pi_cap_figure_of_merit(const PiCapacitorModel *cap)
{
    if (!cap || cap->ESR <= 0.0 || cap->ESL <= 0.0) return 0.0;
    return 1.0 / (cap->ESR * cap->ESL);
}

/**
 * Evaluate the maximum impedance of a capacitor configuration
 * across a frequency band.
 *
 * Helper function for selection algorithms.
 *
 * Complexity: O(N * K) where N=caps, K=freq points
 */
static double evaluate_config_zmax(const PiCapacitorModel *candidates,
                                    int num_candidates,
                                    const int *indices, const int *counts,
                                    int num_types,
                                    double f_min, double f_max, int num_f_points,
                                    double V_bias)
{
    if (num_types <= 0 || !indices || !counts) return DBL_MAX;

    /* Build a temporary bank */
    PiCapBank bank;
    bank.capacitors = (PiCapacitorModel *)candidates;
    bank.num_capacitors = num_candidates;
    bank.counts = (int *)calloc(num_candidates, sizeof(int));
    if (!bank.counts) return DBL_MAX;

    for (int i = 0; i < num_types; i++) {
        if (indices[i] >= 0 && indices[i] < num_candidates) {
            bank.counts[indices[i]] = counts[i];
        }
    }

    double Z_max = 0.0;
    double log_start = log10(f_min);
    double log_stop = log10(f_max);
    double log_step = (log_stop - log_start) / (double)(num_f_points - 1);

    for (int k = 0; k < num_f_points; k++) {
        double f = pow(10.0, log_start + log_step * (double)k);
        double complex Z = pi_cap_bank_impedance(&bank, f, V_bias);
        double Z_mag = cabs(Z);
        if (Z_mag > Z_max) Z_max = Z_mag;
    }

    free(bank.counts);
    return Z_max;
}

/**
 * Brute-force capacitor selection.
 *
 * L5 Algorithm: Enumerates all combinations of capacitor types
 * (limited to prevent combinatorial explosion) to find the
 * minimum-cost configuration meeting Z_target.
 *
 * Search space limitation: For M candidate types, each with up to
 * K units, the total combinations could be K^M. We limit using:
 *   - Max candidates: PI_OPT_MAX_CANDIDATES
 *   - Max per type: max_per_type (typically 10)
 *   - Early termination when cost exceeds best known
 *
 * Complexity: O(K^M * F) worst case; practical for M<=6, K<=10
 */
PiCapSelection pi_cap_select_brute_force(
    const PiCapacitorModel *candidates, int num_candidates,
    double Z_target, double f_min, double f_max,
    double V_bias, int max_per_type)
{
    PiCapSelection best;
    memset(&best, 0, sizeof(PiCapSelection));
    best.feasible = 0;
    best.Z_max_achieved = DBL_MAX;
    best.total_cost = DBL_MAX;

    if (!candidates || num_candidates <= 0 || num_candidates > PI_OPT_MAX_CANDIDATES) {
        return best;
    }

    int nc = num_candidates;
    if (max_per_type <= 0) max_per_type = 10;
    if (max_per_type > 15) max_per_type = 15;

    /* Use a recursive enumeration strategy */
    /* For simplicity, enumerate up to 3 capacitor types from the library */
    int max_types = (nc < 4) ? nc : 3;

    for (int t1 = 0; t1 < nc && max_types >= 1; t1++) {
        for (int c1 = 0; c1 <= max_per_type; c1++) {
            int indices[4] = {t1, -1, -1, -1};
            int counts[4] = {c1, 0, 0, 0};
            int nt = (c1 > 0) ? 1 : 0;

            double Z_max = DBL_MAX;
            if (nt > 0) {
                Z_max = evaluate_config_zmax(candidates, nc,
                    indices, counts, nt, f_min, f_max, 100, V_bias);
            }

            double cost = 0.0;
            for (int i = 0; i < nt; i++) cost += counts[i] * candidates[indices[i]].cost;

            if (nt > 0 && Z_max <= Z_target && cost < best.total_cost) {
                best.num_selected = nt;
                for (int i = 0; i < nt; i++) {
                    best.selected_indices[i] = indices[i];
                    best.selected_counts[i] = counts[i];
                }
                best.Z_max_achieved = Z_max;
                best.total_cost = cost;
                best.feasible = 1;
                if (nt == 1) {
                    best.BOM_count = c1;
                }
            }

            /* Try 2-type combinations */
            if (max_types < 2) continue;
            for (int t2 = 0; t2 < nc; t2++) {
                if (t2 == t1) continue;
                for (int c2 = 0; c2 <= max_per_type; c2++) {
                    indices[1] = t2; counts[1] = c2;
                    nt = 0;
                    if (c1 > 0) nt++;
                    if (c2 > 0) nt++;

                    if (nt < 1) continue;

                    /* Compact indices/counts */
                    int cidx[4] = {-1,-1,-1,-1};
                    int ccnt[4] = {0,0,0,0};
                    int ci = 0;
                    if (c1 > 0) { cidx[ci] = t1; ccnt[ci] = c1; ci++; }
                    if (c2 > 0) { cidx[ci] = t2; ccnt[ci] = c2; ci++; }

                    Z_max = evaluate_config_zmax(candidates, nc,
                        cidx, ccnt, ci, f_min, f_max, 100, V_bias);
                    cost = 0.0;
                    for (int i = 0; i < ci; i++) cost += ccnt[i] * candidates[cidx[i]].cost;

                    if (Z_max <= Z_target && cost < best.total_cost) {
                        best.num_selected = ci;
                        best.BOM_count = 0;
                        for (int i = 0; i < ci; i++) {
                            best.selected_indices[i] = cidx[i];
                            best.selected_counts[i] = ccnt[i];
                            best.BOM_count += ccnt[i];
                        }
                        best.Z_max_achieved = Z_max;
                        best.total_cost = cost;
                        best.feasible = 1;
                    }
                }
            }
        }
    }

    return best;
}

/**
 * Greedy capacitor selection algorithm.
 *
 * L5 Algorithm: Iteratively selects the capacitor that provides
 * the greatest impedance reduction at the worst-case frequency.
 *
 * Pseudo-code:
 *   1. Start with empty bank
 *   2. While Z_max > Z_target and budget remains:
 *      a. Find frequency f_worst where |Z(f)| is maximum
 *      b. For each candidate capacitor, compute |Z(f_worst)| if added
 *      c. Choose the one giving greatest reduction
 *      d. Add it to the bank
 *   3. Return selection
 *
 * This is not globally optimal but converges quickly and is
 * the industry-standard approach for PDN design.
 *
 * Complexity: O(K * N * M) where K=freq points, N=iterations, M=candidates
 * Reference: Smith & Bogatin (2017), Ch 7.5 "PDN Design Procedure"
 */
PiCapSelection pi_cap_select_greedy(
    const PiCapacitorModel *candidates, int num_candidates,
    double Z_target, double f_min, double f_max,
    double V_bias, int max_total_caps)
{
    PiCapSelection result;
    memset(&result, 0, sizeof(PiCapSelection));
    result.feasible = 0;
    result.Z_max_achieved = DBL_MAX;

    if (!candidates || num_candidates <= 0 || Z_target <= 0.0) {
        return result;
    }

    /* Frequency sampling */
    const int NF = 200;
    int current_counts[20] = {0};
    int current_indices[20] = {0};
    int num_selected = 0;

    /* Start with capacitor that has highest FoM */
    double best_fom = -1.0;
    int best_idx = -1;
    for (int i = 0; i < num_candidates; i++) {
        double fom = pi_cap_figure_of_merit(&candidates[i]);
        if (fom > best_fom) {
            best_fom = fom;
            best_idx = i;
        }
    }

    if (best_idx >= 0) {
        current_indices[0] = best_idx;
        current_counts[0] = 1;
        num_selected = 1;
    }

    int total_caps_used = 1;

    for (int iter = 0; iter < max_total_caps && total_caps_used < max_total_caps; iter++) {
        /* Evaluate current Z_max */
        double Z_max = evaluate_config_zmax(candidates, num_candidates,
            current_indices, current_counts, num_selected,
            f_min, f_max, NF, V_bias);

        if (Z_max <= Z_target) {
            /* Feasible! */
            result.feasible = 1;
            result.Z_max_achieved = Z_max;
            break;
        }

        /* Try adding one more of each candidate type */
        double best_improvement = 0.0;
        int add_idx = -1;
        double new_Z_max_best = Z_max;
        (void)new_Z_max_best;

        for (int i = 0; i < num_candidates; i++) {
            /* Temporarily add one of this type */
            int found = -1;
            for (int j = 0; j < num_selected; j++) {
                if (current_indices[j] == i) { found = j; break; }
            }

            if (found >= 0) {
                current_counts[found]++;
            } else if (num_selected < 20) {
                current_indices[num_selected] = i;
                current_counts[num_selected] = 1;
                num_selected++;
                found = num_selected - 1;
            } else {
                continue;
            }

            double new_Z = evaluate_config_zmax(candidates, num_candidates,
                current_indices, current_counts, num_selected,
                f_min, f_max, NF, V_bias);

            /* Restore */
            if (found < num_selected - 1 || (found == num_selected - 1 && current_counts[found] == 1)) {
                if (current_counts[found] == 1) num_selected--;
                else current_counts[found]--;
            } else {
                current_counts[found]--;
            }

            double improvement = Z_max - new_Z;
            if (improvement > best_improvement) {
                best_improvement = improvement;
                add_idx = i;
                new_Z_max_best = new_Z;
            }
        }

        if (add_idx < 0) break; /* No improvement possible */

        /* Commit the addition */
        int found = -1;
        for (int j = 0; j < num_selected; j++) {
            if (current_indices[j] == add_idx) { found = j; break; }
        }
        if (found >= 0) {
            current_counts[found]++;
        } else if (num_selected < 20) {
            current_indices[num_selected] = add_idx;
            current_counts[num_selected] = 1;
            num_selected++;
        }
        total_caps_used++;
    }

    /* Final evaluation */
    double final_Z_max = evaluate_config_zmax(candidates, num_candidates,
        current_indices, current_counts, num_selected,
        f_min, f_max, NF, V_bias);

    result.num_selected = num_selected;
    result.Z_max_achieved = final_Z_max;
    result.feasible = (final_Z_max <= Z_target) ? 1 : 0;

    double total_cost = 0.0;
    double total_count = 0.0;
    for (int i = 0; i < num_selected; i++) {
        result.selected_indices[i] = current_indices[i];
        result.selected_counts[i] = current_counts[i];
        total_cost += current_counts[i] * candidates[current_indices[i]].cost;
        total_count += current_counts[i];
    }
    result.total_cost = total_cost;
    result.BOM_count = total_count;

    return result;
}
