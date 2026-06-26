#ifndef PI_ANALYSIS_H
#define PI_ANALYSIS_H

/**
 * @file pi_analysis.h
 * @brief PDN Frequency Analysis, S-Parameters, and Noise Coupling
 *
 * L2 Core Concepts:
 *   - S-parameter to impedance conversion (one-port and two-port)
 *   - PDN impedance from VNA measurements
 *   - Eye diagram analysis for power-induced jitter
 *
 * L3 Mathematical Structures:
 *   - S, Z, Y parameter matrices
 *   - Transfer function analysis
 *   - Complex eigenmode decomposition
 *
 * L5 Algorithms:
 *   - Impedance peak finding (gradient descent on frequency)
 *   - Resonance mode identification
 *   - Jitter estimation from power supply noise
 *
 * L6 Canonical Problems:
 *   - Simultaneous Switching Noise (SSN) analysis
 *   - Power-aware eye diagram prediction
 *   - Decoupling effectiveness metrics
 *
 * References:
 *   - Pozar "Microwave Engineering" (2012), Ch 4
 *   - Bogatin (2018), Ch 12 "S-Parameters for PDN"
 */

#include <stddef.h>
#include <complex.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PI_MAX_FREQ_POINTS  10000
#define PI_MAX_PEAKS        100
#define PI_MAX_MODES        20

/* ==========================================================================
 * L1: Data Types
 * ========================================================================== */

/**
 * @brief Two-Port S-Parameter Matrix
 *
 * L1 Definition: Scattering parameters describe the relationship
 * between incident and reflected waves at network ports.
 *
 * S11: Input reflection coefficient
 * S21: Forward transmission coefficient
 * S12: Reverse transmission coefficient
 * S22: Output reflection coefficient
 *
 * For PDN one-port measurement: Z_in = Z0 * (1+S11)/(1-S11)
 */
typedef struct {
    double frequency;           /* Frequency (Hz)                 */
    double complex S11;         /* Input reflection coefficient   */
    double complex S21;         /* Forward transmission           */
    double complex S12;         /* Reverse transmission           */
    double complex S22;         /* Output reflection coefficient  */
    double Z0;                  /* Reference impedance (Ohm)     */
} PiSParamPoint;

/**
 * @brief S-Parameter Sweep (Frequency-Domain)
 */
typedef struct {
    PiSParamPoint *points;     /* Array of S-param data points   */
    int num_points;            /* Number of frequency points     */
    double Z0;                 /* Reference impedance (Ohm)     */
    double f_start;            /* Start frequency (Hz)           */
    double f_stop;             /* Stop frequency (Hz)            */
} PiSParamSweep;

/**
 * @brief PDN Impedance Peak
 *
 * L3: A local maximum in the PDN impedance profile that
 * indicates a resonance or anti-resonance.
 */
typedef struct {
    double frequency;          /* Peak frequency (Hz)           */
    double Z_magnitude;        /* Peak impedance (Ohm)           */
    double Q_factor;           /* Quality factor estimate        */
    double width_3dB;          /* 3dB bandwidth (Hz)             */
    const char *cause;         /* Identified root cause          */
} PiImpedancePeak;

/**
 * @brief Simultaneous Switching Noise (SSN) Analysis
 *
 * L6 Canonical Problem: When multiple drivers switch simultaneously,
 * they draw current through shared PDN inductance, causing voltage
 * noise on the supply rail.
 */
typedef struct {
    int num_drivers;           /* Number of simultaneously switching drivers */
    double I_per_driver;       /* Current per driver (A)           */
    double tr_rise;            /* Rise time per driver (s)         */
    double L_effective;        /* Effective PDN inductance (H)     */
    double R_effective;        /* Effective PDN resistance (Ohm)   */
    double V_dd;               /* Supply voltage (V)               */
    double V_ssn_peak;         /* Computed: peak SSN voltage (V)   */
    double V_ssn_rms;          /* Computed: RMS SSN voltage (V)    */
    double timing_pushout;     /* Computed: timing push-out (s)    */
} PiSSNAnalysis;

/**
 * @brief Eye Diagram Metrics
 *
 * L6: Power supply noise causes eye closure through:
 *   1. Voltage noise -> reduced eye height
 *   2. Jitter (timing noise) -> reduced eye width
 */
typedef struct {
    double eye_height_V;       /* Eye opening height (V)           */
    double eye_width_UI;       /* Eye opening width (UI)           */
    double V_supply_ideal;     /* Ideal supply voltage (V)         */
    double V_noise_rms;        /* RMS supply noise (V)             */
    double jitter_rms_sec;     /* RMS jitter from power noise (s)  */
    double jitter_pp_sec;      /* Peak-to-peak jitter (s)          */
    double BER_estimate;       /* Estimated BER from eye closure   */
} PiEyeMetrics;

/* ==========================================================================
 * L3: S-Parameter Conversion
 * ========================================================================== */

/**
 * Convert S11 (one-port) to impedance.
 *
 * L3: Z_in = Z0 * (1 + S11) / (1 - S11)
 *
 * This is the fundamental equation for measuring PDN impedance
 * with a Vector Network Analyzer (VNA).
 *
 * Reference: Pozar (2012), Eq. 4.55
 */
double complex pi_sparam_s11_to_impedance(double complex S11, double Z0);

/**
 * Convert impedance to S11 (one-port).
 *
 * S11 = (Z_in - Z0) / (Z_in + Z0)
 */
double complex pi_impedance_to_sparam_s11(double complex Z, double Z0);

/**
 * Convert full two-port S-parameters to Z-parameters.
 *
 * L3: Z = Z0 * (I + S) * (I - S)^(-1)
 *
 * Used for multi-port PDN characterization.
 *
 * Complexity: O(1) for 2x2 matrices
 * Reference: Pozar (2012), Ch 4.4
 */
void pi_sparam_to_z_matrix(double complex S11, double complex S12,
                           double complex S21, double complex S22,
                           double Z0,
                           double complex *Z11, double complex *Z12,
                           double complex *Z21, double complex *Z22);

/**
 * Convert Z-parameters to S-parameters.
 *
 * S = (Z/Z0 - I) * (Z/Z0 + I)^(-1)
 */
void pi_z_to_sparam_matrix(double complex Z11, double complex Z12,
                           double complex Z21, double complex Z22,
                           double Z0,
                           double complex *S11, double complex *S12,
                           double complex *S21, double complex *S22);

/**
 * Cascade two 2-port S-parameter networks.
 *
 * L3: S_total = S_A * S_B (using signal flow graph algebra)
 *
 * For PDN: cascading VRM S-params with decoupling S-params.
 * Complexity: O(1)
 */
void pi_sparam_cascade(double complex S11a, double complex S12a,
                       double complex S21a, double complex S22a,
                       double complex S11b, double complex S12b,
                       double complex S21b, double complex S22b,
                       double complex *S11t, double complex *S12t,
                       double complex *S21t, double complex *S22t);

/* ==========================================================================
 * L5: Impedance Peak Analysis
 * ========================================================================== */

/**
 * Find impedance peaks in a profile using gradient-based search.
 *
 * L5: Scans for local maxima, computes Q and 3dB bandwidth for each.
 *
 * Complexity: O(N) where N = num_points
 */
int pi_find_impedance_peaks(const double *frequencies,
                            const double *Z_magnitudes,
                            int num_points,
                            PiImpedancePeak *peaks,
                            int max_peaks);

/**
 * Compute Q factor from a resonance peak using 3dB bandwidth method.
 *
 * L3: Q = f_resonance / (f_upper_3dB - f_lower_3dB)
 */
double pi_q_from_3dB_bandwidth(double f_resonance,
                                double f_lower_3dB,
                                double f_upper_3dB);

/* ==========================================================================
 * L6: SSN Analysis
 * ========================================================================== */

/**
 * Compute Simultaneous Switching Noise (SSN).
 *
 * L6 Canonical Problem: N drivers switching simultaneously draw
 * current through the shared PDN inductance:
 *
 *   V_SSN = N * L_eff * dI/dt
 *         = N * L_eff * I_per_driver / t_rise
 *
 * This is also known as "ground bounce" or "delta-I noise".
 *
 * Reference: Paul (2006), Ch 7; Bogatin (2018), Ch 9
 */
void pi_ssn_analyze(PiSSNAnalysis *ssn);

/**
 * Compute timing pushout due to SSN.
 *
 * L6: Supply voltage droop slows down gate switching:
 *   t_pd(V) = t_pd_nominal * V_nominal / V_actual
 *   delta_t = t_pd(V_droop) - t_pd_nominal
 *
 * @param ssn SSN analysis result (populated by pi_ssn_analyze)
 * @param t_pd_nominal Nominal propagation delay per gate (s)
 * @return Timing pushout in seconds
 */
double pi_ssn_timing_pushout(const PiSSNAnalysis *ssn, double t_pd_nominal);

/* ==========================================================================
 * L6: Eye Diagram Analysis
 * ========================================================================== */

/**
 * Estimate eye diagram closure from power supply noise.
 *
 * L6: Supply noise affects eye diagram through:
 *
 * Eye height reduction:
 *   EH = V_swing - 2 * V_noise_rms * sqrt(2)  (for Gaussian noise)
 *
 * Jitter from supply noise:
 *   t_jitter_rms = V_noise_rms / (dV/dt)
 *   where dV/dt ~ V_swing / t_rise
 *
 * @param V_swing    Signal swing voltage (V)
 * @param t_rise     Signal rise time (s)
 * @param V_noise_rms RMS power supply noise (V)
 * @param data_rate  Data rate (bps)
 * @param metrics    Output: eye diagram metrics
 */
void pi_eye_from_supply_noise(double V_swing, double t_rise,
                               double V_noise_rms, double data_rate,
                               PiEyeMetrics *metrics);

/**
 * Estimate BER from eye closure using Q-factor method.
 *
 * L6: BER ~ 0.5 * erfc(Q / sqrt(2))
 * where Q ~ eye_height / (2 * sigma_noise)
 *
 * For power supply noise dominant:
 *   sigma_total = sqrt(sigma_thermal^2 + sigma_supply^2)
 */
double pi_ber_from_eye_metrics(const PiEyeMetrics *metrics);

/* ==========================================================================
 * L5: Decoupling Effectiveness
 * ========================================================================== */

/**
 * Compute decoupling effectiveness metric.
 *
 * L5: Measures how well the decoupling network meets Z_target:
 *
 *   effectiveness = integral[Z_target > |Z(f)|] df / total_bandwidth
 *
 * or equivalently, the fraction of frequency band where Z < Z_target.
 *
 * @return Effectiveness ratio (0.0-1.0, 1.0 = fully compliant)
 */
double pi_decoupling_effectiveness(const double *frequencies,
                                    const double *Z_magnitudes,
                                    int num_points,
                                    double Z_target);

/**
 * Compute PDN Figure of Merit (FOM).
 *
 * L5: FOM = C_total / (L_total * R_total)
 * Higher FOM indicates better PDN design.
 *
 * This single number can be used to compare PDN designs.
 */
double pi_pdn_figure_of_merit(double C_total, double L_total, double R_total);

/* ==========================================================================
 * L8: Advanced ¡ª Stability & Modal Analysis
 * ========================================================================== */

/**
 * Check PDN stability margin using Middlebrook criterion.
 *
 * L8: For a cascaded PDN, the Middlebrook criterion ensures that
 * the impedance ratio between stages does not cause instability:
 *
 *   |Z_out_source| << |Z_in_load|  at all frequencies
 *
 * Returns the minimum ratio |Z_in_load| / |Z_out_source| in dB.
 * Values < 6 dB indicate potential stability issues.
 */
double pi_pdn_stability_margin(const double complex *Z_source,
                                const double complex *Z_load,
                                int num_points);

#ifdef __cplusplus
}
#endif

#endif /* PI_ANALYSIS_H */
