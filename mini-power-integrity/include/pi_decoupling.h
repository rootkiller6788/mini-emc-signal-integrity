#ifndef PI_DECOUPLING_H
#define PI_DECOUPLING_H

/**
 * @file pi_decoupling.h
 * @brief Decoupling Capacitor Models and Selection
 *
 * L1 Definitions:
 *   - Decoupling Capacitor
 *   - Effective Series Resistance (ESR)
 *   - Effective Series Inductance (ESL)
 *   - Self-Resonant Frequency (SRF)
 *   - Mounting Inductance
 *   - Via Inductance
 *
 * L2 Core Concepts:
 *   - Decoupling hierarchy (bulk / ceramic / on-die)
 *   - Capacitor bank impedance
 *   - Anti-resonance between parallel capacitors
 *   - Capacitor derating (DC bias, temperature)
 *
 * References:
 *   - Smith & Bogatin (2017), Ch 7 "Decoupling"
 *   - Paul (2006), Ch 6
 */

#include <stddef.h>
#include <complex.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * L1: Capacitor Model
 * ========================================================================== */

/**
 * @brief Decoupling Capacitor Model
 *
 * L1 Definition: A real capacitor is modeled as an ideal capacitance C
 * in series with Effective Series Resistance (ESR) and Effective Series
 * Inductance (ESL).
 *
 * The impedance is: Z_cap = ESR + j*(omega*ESL - 1/(omega*C))
 *
 * Self-Resonant Frequency: SRF = 1/(2*pi*sqrt(ESL*C))
 * Below SRF: capacitive (Z decreases with f)
 * At SRF: resistive (Z = ESR, minimum)
 * Above SRF: inductive (Z increases with f)
 */
typedef struct {
    double C_nominal;       /* Nominal capacitance (F)                */
    double ESR;             /* Effective Series Resistance (Ohm)     */
    double ESL;             /* Effective Series Inductance (H)       */
    double V_rated;         /* Rated DC voltage (V)                  */
    double V_derating_k;    /* DC bias derating coefficient          */
    double temp_coeff;      /* Temperature coefficient (ppm/C)       */
    double SRF;             /* Computed Self-Resonant Frequency (Hz)  */
    const char *type;       /* "bulk", "ceramic", "tantalum", etc.   */
    const char *package;    /* "0603", "0805", "1210", etc.          */
    double cost;            /* Relative cost (normalized)            */
    double Z_min;           /* Minimum impedance at SRF (Ohm)        */
} PiCapacitorModel;

/**
 * @brief Capacitor Bank Configuration
 *
 * L2 Concept: Multiple capacitors in parallel form a bank that provides
 * low impedance over a wider frequency range than a single capacitor.
 */
typedef struct {
    PiCapacitorModel *capacitors; /* Array of capacitor models       */
    int num_capacitors;           /* Number of capacitor types       */
    int *counts;                  /* Quantity of each type           */
    double Z_target;              /* Target impedance for bank (Ohm)  */
    double f_min;                 /* Minimum frequency of interest   */
    double f_max;                 /* Maximum frequency of interest   */
} PiCapBank;

/**
 * @brief Capacitor Selection Result
 *
 * L5 Algorithm Output: Result of an automated decoupling
 * capacitor selection optimization.
 */
typedef struct {
    int selected_indices[20];  /* Indices of selected caps           */
    int selected_counts[20];   /* Count of each selected cap         */
    int num_selected;          /* Number of distinct capacitor types */
    double Z_max_achieved;     /* Maximum impedance in target band   */
    double total_cost;         /* Total normalized cost              */
    double BOM_count;          /* Total number of capacitors         */
    int feasible;              /* 1 if Z_target met, 0 otherwise     */
} PiCapSelection;

/* ==========================================================================
 * L2: Capacitor Impedance & SRF
 * ========================================================================== */

/**
 * Compute capacitor impedance at a given frequency.
 *
 * Z_cap(f) = ESR + j*(2*pi*f*ESL - 1/(2*pi*f*C_eff))
 * where C_eff includes DC bias derating.
 */
double complex pi_cap_impedance(const PiCapacitorModel *cap,
                                 double frequency, double V_bias);

/**
 * Compute Self-Resonant Frequency.
 * SRF = 1/(2*pi*sqrt(ESL*C))
 */
double pi_cap_srf(const PiCapacitorModel *cap);

/**
 * Compute effective capacitance under DC bias.
 *
 * L2: Ceramic capacitors (X5R, X7R) lose significant capacitance
 * under DC bias. Typical derating: 20-80% loss at rated voltage.
 *
 * Simplified model: C_eff = C_nominal * (1 - k * V_bias/V_rated)
 * where k is material-dependent (0.2-0.8 for X5R/X7R).
 */
double pi_cap_effective_capacitance(const PiCapacitorModel *cap,
                                     double V_bias);

/**
 * Temperature derating of capacitance.
 * C_eff(T) = C_nominal * (1 + temp_coeff * (T - 25C) / 1e6)
 */
double pi_cap_temperature_derating(const PiCapacitorModel *cap,
                                    double temperature);

/* ==========================================================================
 * L2: Mounting & Via Inductance
 * ========================================================================== */

/**
 * Estimate mounting inductance for a surface-mount capacitor.
 *
 * The mounting inductance depends on:
 *   - Pad geometry (length, width)
 *   - Distance to power/ground planes
 *   - Via placement (end-to-end vs. side-by-side)
 *
 * Approximate formula:
 *   L_mount ~ (mu0 * h * length) / (5 * width)  [H]
 *
 * @param pad_length   Pad length (m)
 * @param pad_width    Pad width (m)
 * @param height_to_plane Dielectric height to reference plane (m)
 * @param via_config   0=end-to-end, 1=side-by-side
 */
double pi_cap_mounting_inductance(double pad_length, double pad_width,
                                   double height_to_plane, int via_config);

/**
 * Estimate via partial inductance.
 *
 * L_via ~ (mu0 * h / (2*pi)) * [ln(2h/r) + 0.5 * (r/h)^2 - 0.75]
 *
 * @param via_length   Via barrel length (m)
 * @param via_radius   Via barrel radius (m)
 */
double pi_cap_via_inductance(double via_length, double via_radius);

/**
 * Compute total loop inductance for a mounted capacitor.
 * L_total = ESL + L_mount + L_via
 */
double pi_cap_total_inductance(const PiCapacitorModel *cap,
                                double L_mount, double L_via);

/* ==========================================================================
 * L5: Capacitor Bank Analysis
 * ========================================================================== */

/**
 * Compute parallel impedance of a capacitor bank at a given frequency.
 *
 * L5 Algorithm: For N capacitors in parallel:
 *   Z_bank = 1 / sum_i(1/Z_i)
 *
 * This accounts for anti-resonance between caps with different SRFs.
 *
 * Complexity: O(N)
 */
double complex pi_cap_bank_impedance(const PiCapBank *bank, double frequency,
                                      double V_bias);

/**
 * Compute impedance profile of a capacitor bank over frequency.
 *
 * Stores results in an array of {frequency, Z_magnitude, Z_phase}.
 *
 * @param profile Array of [3*num_points] doubles: [f0, Z0, phase0, f1, ...]
 */
void pi_cap_bank_impedance_profile(const PiCapBank *bank, double V_bias,
                                    double f_start, double f_stop,
                                    int num_points, double *profile);

/**
 * Find anti-resonance peaks in a capacitor bank.
 *
 * L5: Scans the impedance profile to find local maxima where
 * the impedance exceeds a threshold.
 *
 * @param peaks Array of [max_peaks] {frequency, Z} pairs
 * @param num_found Output: number of peaks found
 */
void pi_cap_bank_find_peaks(const PiCapBank *bank, double V_bias,
                             double f_start, double f_stop,
                             int num_points, double threshold,
                             double *peaks, int max_peaks, int *num_found);

/* ==========================================================================
 * L5: Capacitor Selection Algorithms
 * ========================================================================== */

/**
 * Brute-force enumeration of capacitor combinations.
 *
 * L5 Algorithm: Enumerates feasible capacitor selections (limited to
 * small search spaces ¡ª max ~10 million combinations) to find the
 * minimum-cost solution that satisfies Z_target across the frequency band.
 *
 * Complexity: O(M^N) worst case, practical for M<10, N<6
 */
PiCapSelection pi_cap_select_brute_force(
    const PiCapacitorModel *candidates, int num_candidates,
    double Z_target, double f_min, double f_max,
    double V_bias, int max_per_type);

/**
 * Greedy capacitor selection algorithm.
 *
 * L5 Algorithm: Iteratively adds the capacitor that provides the
 * greatest impedance reduction at the most problematic frequency.
 * Converges to a feasible (but not necessarily optimal) solution.
 *
 * Reference: Smith & Bogatin (2017), Ch 7.5
 *
 * Complexity: O(K*N*M) where K=iterations, N=freq points, M=candidates
 */
PiCapSelection pi_cap_select_greedy(
    const PiCapacitorModel *candidates, int num_candidates,
    double Z_target, double f_min, double f_max,
    double V_bias, int max_total_caps);

/**
 * Estimate the number of identical capacitors needed to achieve Z_target.
 *
 * L5 Heuristic: Z_target defines the maximum impedance. For a given
 * capacitor type, N capacitors in parallel divide the impedance by N
 * at the SRF (ignoring anti-resonance effects).
 *
 * N_est >= ESR / Z_target (at SRF)
 */
int pi_cap_count_estimate(const PiCapacitorModel *cap, double Z_target,
                           double V_bias);

/**
 * Compute figure of merit for a capacitor.
 *
 * L5: FoM = 1 / (ESR * ESL) ¡ª higher is better for PDN.
 * This captures both low-frequency and high-frequency effectiveness.
 */
double pi_cap_figure_of_merit(const PiCapacitorModel *cap);

#ifdef __cplusplus
}
#endif

#endif /* PI_DECOUPLING_H */
