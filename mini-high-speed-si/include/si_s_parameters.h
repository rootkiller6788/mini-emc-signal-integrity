/**
 * @file si_s_parameters.h
 * @brief S-Parameter Computation, Conversion, and Channel Analysis
 *
 * Reference: David M. Pozar, "Microwave Engineering" (4th Ed, 2012) — Chapters 4-5
 * Reference: Brian Young, "Digital Signal Integrity: Modeling and Simulation with Interconnects and Packages" (2001)
 *
 * L1: S, Z, Y, ABCD, T parameters definitions
 * L3: Multi-port matrix algebra
 * L5: S-to-T, S-to-Z parameter conversions
 * L6: Cascade analysis of multiple channel segments
 * L6: Mixed-mode S-parameters for differential channels
 */

#ifndef SI_S_PARAMETERS_H
#define SI_S_PARAMETERS_H

#include <complex.h>
#include <stdint.h>

/* ============================================================================
 * L1: S-Parameter Matrix Definition
 *
 * Knowledge point: S-parameters describe the linear behavior of an N-port
 * network in terms of incident (a) and reflected (b) wave amplitudes.
 * b = S * a, where S is the NxN scattering matrix.
 *
 * S_ij = b_i / a_j |_{a_k=0 for all k!=j}
 *   = reflection from port i when incident at port j (all other ports terminated)
 *
 * S_ii = reflection coefficient at port i
 * S_ij = transmission from port j to port i
 * ============================================================================ */

typedef struct {
    int num_ports;                 /**< Number of ports */
    int num_freq_points;           /**< Number of frequency points */
    double *freq_hz;               /**< Frequency array (Hz) */
    double complex **s_matrix;     /**< S-parameter matrices [freq][i*N+j] */
    double z0;                     /**< Reference impedance (Ohms) */
    const char *description;       /**< Description of the network */
} si_s_params_t;

/**
 * Allocate S-parameter data structure.
 * @param num_ports Number of ports
 * @param num_freq Number of frequency points
 * @param z0 Reference impedance (Ohms)
 * @return Allocated S-parameter structure
 */
si_s_params_t *si_s_params_allocate(int num_ports, int num_freq, double z0);

/**
 * Free S-parameter data structure.
 */
void si_s_params_free(si_s_params_t *s);

/**
 * Get S_ij at a specific frequency index.
 * @param s S-parameter data
 * @param freq_idx Frequency index
 * @param i Port i (0-based: output port)
 * @param j Port j (0-based: input port)
 * @return Complex S_ij value
 */
double complex si_s_params_get(const si_s_params_t *s, int freq_idx,
                                int i, int j);

/**
 * Set S_ij at a specific frequency index.
 */
void si_s_params_set(si_s_params_t *s, int freq_idx, int i, int j,
                      double complex value);

/* ============================================================================
 * L3: S-Parameter Matrix Operations
 *
 * Knowledge point: S-parameter matrices can be concatenated, converted
 * to other representations, and used to compute channel responses.
 * ============================================================================ */

/**
 * Compute insertion loss IL = -20*log10(|S21|) at each frequency.
 * @param s 2-port S-parameters
 * @param il_db Output insertion loss array (dB)
 * @return 0 on success, -1 if not 2-port
 */
int si_insertion_loss_from_s(const si_s_params_t *s, double *il_db);

/**
 * Compute return loss RL = -20*log10(|S11|) at each frequency.
 * @param s S-parameters (any N-port, returns RL at port 1)
 * @param rl_db Output return loss array (dB)
 */
void si_return_loss_from_s(const si_s_params_t *s, double *rl_db);

/**
 * Compute group delay from S21 phase.
 * tau_g(f) = -d(phase)/d(omega) = -(1/(2*pi)) * d(phase)/df
 *
 * @param s 2-port S-parameters
 * @param group_delay_s Output group delay array (seconds)
 * @return 0 on success
 */
int si_group_delay_from_s(const si_s_params_t *s, double *group_delay_s);

/* ============================================================================
 * L5: S-Parameter to T-Parameter Conversion
 *
 * Knowledge point: T-parameters (Transfer scattering parameters) allow
 * cascading of two-port networks via matrix multiplication.
 * T_total = T1 * T2 * ... * Tn
 *
 * S to T (for Z0-referenced 2-port):
 *   T11 = 1/S21
 *   T12 = -S22/S21
 *   T21 = S11/S21
 *   T22 = S12 - S11*S22/S21  = -(det(S))/S21
 *
 * T to S:
 *   S11 = T21/T11
 *   S12 = det(T)/T11
 *   S21 = 1/T11
 *   S22 = -T12/T11
 * ============================================================================ */

typedef struct {
    double complex t11, t12, t21, t22; /**< T-matrix elements */
} si_t_matrix_t;

/**
 * Convert 2-port S to T-parameters.
 * @param s11, s12, s21, s22 S-parameters at one frequency
 * @return T-matrix
 */
si_t_matrix_t si_s_to_t(double complex s11, double complex s12,
                          double complex s21, double complex s22);

/**
 * Convert T to 2-port S-parameters.
 * @param t T-matrix
 * @param s11, s12, s21, s22 Output S-parameters
 */
void si_t_to_s(si_t_matrix_t t, double complex *s11, double complex *s12,
                double complex *s21, double complex *s22);

/**
 * Cascade two T-matrices: T_out = T1 * T2
 * @param t1 First network (closer to source)
 * @param t2 Second network (closer to load)
 * @return Cascaded T-matrix
 */
si_t_matrix_t si_t_cascade(si_t_matrix_t t1, si_t_matrix_t t2);

/**
 * Cascade an entire chain of networks represented by S-parameters.
 * All networks must be 2-port at the same frequencies.
 *
 * @param segments Array of S-parameter data (each a 2-port)
 * @param num_segments Number of segments to cascade
 * @param result Output: cascaded S-parameters
 * @return 0 on success
 */
int si_s_params_cascade(const si_s_params_t **segments, int num_segments,
                         si_s_params_t *result);

/* ============================================================================
 * L5: S-Parameter to Z-Parameter Conversion
 *
 * Knowledge point: Z-parameters (impedance parameters) relate voltages
 * and currents: V = Z * I.
 *
 * Conversion (for Z0-referenced S):
 *   Z = Z0 * (I + S) * (I - S)^{-1}
 *   S = (Z/Z0 - I) * (Z/Z0 + I)^{-1}
 *
 * For 2-port:
 *   Z11 = Z0 * ((1+S11)*(1-S22)+S12*S21) / delta
 *   Z12 = Z0 * 2*S12 / delta
 *   Z21 = Z0 * 2*S21 / delta
 *   Z22 = Z0 * ((1-S11)*(1+S22)+S12*S21) / delta
 *   where delta = (1-S11)*(1-S22) - S12*S21
 * ============================================================================ */

/**
 * Convert 2-port S to Z-parameters at one frequency.
 * @param s11, s12, s21, s22 S-parameters
 * @param z0 Reference impedance (Ohms)
 * @param z11, z12, z21, z22 Output Z-parameters
 */
void si_s_to_z_2port(double complex s11, double complex s12,
                      double complex s21, double complex s22,
                      double z0, double complex *z11, double complex *z12,
                      double complex *z21, double complex *z22);

/**
 * Convert 2-port Z to S-parameters at one frequency.
 */
void si_z_to_s_2port(double complex z11, double complex z12,
                      double complex z21, double complex z22,
                      double z0, double complex *s11, double complex *s12,
                      double complex *s21, double complex *s22);

/* ============================================================================
 * L6: Mixed-Mode S-Parameters for Differential Signaling
 *
 * Knowledge point: A 4-port single-ended S-matrix can be transformed to
 * mixed-mode representation separating differential and common-mode behavior.
 *
 * Port mapping: physical ports (1,2,3,4) -> mixed-mode (D1, D2, C1, C2)
 * Differential port 1: physical ports 1 and 3 (with 3 as inverted)
 * Differential port 2: physical ports 2 and 4 (with 4 as inverted)
 *
 * Transformation matrix M:
 *   M = (1/sqrt(2)) * [ 1  -1   0   0 ]   <- diff
 *                       [ 0   0   1  -1 ]
 *                       [ 1   1   0   0 ]   <- common
 *                       [ 0   0   1   1 ]
 *
 *   S_mm = M * S_se * M^{-1} = M * S_se * M^T  (since M is orthogonal)
 *
 * SDD21: Differential insertion loss
 * SDD11: Differential return loss
 * SCC21: Common-mode insertion loss (should be high loss = good rejection)
 * SCD21: Common-to-differential mode conversion (mode conversion = EMI/EMC risk)
 * ============================================================================ */

typedef enum {
    SI_MM_DD = 0,                  /**< Differential -> Differential */
    SI_MM_DC,                      /**< Common -> Differential (conversion) */
    SI_MM_CD,                      /**< Differential -> Common (conversion) */
    SI_MM_CC                       /**< Common -> Common */
} si_mixed_mode_t;

/**
 * Convert 4-port single-ended S-parameters to mixed-mode S-parameters.
 * Assumes ports are ordered as: P1(+), P3(-) for diff port 1, P2(+), P4(-) for diff port 2.
 *
 * @param s_se 4-port single-ended S-parameters (at one freq, interleaved: [i*4+j])
 * @param s_mm Output: 4x4 mixed-mode S-matrix (D1, D2, C1, C2 order)
 */
void si_single_ended_to_mixed_mode(const double complex *s_se,
                                    double complex *s_mm);

/**
 * Extract a specific mixed-mode S-parameter from the mixed-mode matrix.
 * SDD21 = differential insertion loss (most important for SI)
 * SCD21 = common-to-differential conversion (should be -30dB or better)
 *
 * @param s_mm 4x4 mixed-mode S-matrix
 * @param mode Which mixed-mode S-parameter
 * @param input_port Input port (1 or 2)
 * @param output_port Output port (1 or 2)
 * @return S-parameter value
 */
double complex si_mixed_mode_extract(const double complex *s_mm,
                                      si_mixed_mode_t mode,
                                      int input_port, int output_port);

/**
 * Compute mode conversion (SCD21 magnitude in dB).
 * This indicates how much common-mode noise converts to differential signal.
 *
 * @param s_mm Mixed-mode S-matrix (at a single frequency)
 * @return SCD21 magnitude in dB
 */
double si_mode_conversion_db(const double complex *s_mm);

/* ============================================================================
 * L5: S-Parameter Interpolation and Resampling
 *
 * Knowledge point: S-parameters are measured at discrete frequencies.
 * Interpolation is needed for time-domain simulation (e.g., rational
 * function fitting). Linear, spline, or vector fitting methods are used.
 * ============================================================================ */

/**
 * Linearly interpolate S-parameters to a new frequency.
 * @param s S-parameter data
 * @param freq_hz Target frequency (Hz)
 * @param s_interp Output: interpolated S-matrix (caller allocates N*N complex)
 * @return 0 if freq is within range, -1 if extrapolation would be needed
 */
int si_s_params_interpolate(const si_s_params_t *s, double freq_hz,
                             double complex *s_interp);

/**
 * Compute the DC (f=0) S-parameters by extrapolation.
 * For a physically realizable passive network, S at DC should be:
 *   S11 = (R11 - Z0)/(R11 + Z0)  (real-valued)
 *   S21 = 2*sqrt(R11*R22)/(R11+R22) for series R
 * Uses low-frequency asymptotic extrapolation.
 *
 * @param s S-parameter data (must have at least 2 frequency points)
 * @param s_dc Output: DC S-matrix
 * @return 0 on success
 */
int si_s_params_extrapolate_dc(const si_s_params_t *s, double complex *s_dc);

/* ============================================================================
 * L6: Channel Operating Margin (COM) — IEEE 802.3
 *
 * Knowledge point: COM is a figure of merit for high-speed serial links
 * defined in IEEE 802.3bj/bm/bs. It combines insertion loss, crosstalk,
 * and jitter into a single dB value representing the signal-to-noise ratio
 * at the receiver decision point. COM >= 3 dB = passing.
 * ============================================================================ */

typedef struct {
    double com_db;                 /**< Channel Operating Margin (dB) */
    double signal_level_v;         /**< Signal amplitude (V) */
    double noise_total_v;          /**< Total noise at decision point (V) */
    double noise_isi_v;            /**< ISI noise component (V) */
    double noise_xtalk_v;          /**< Crosstalk noise component (V) */
    double noise_jitter_v;         /**< Jitter-induced noise (V) */
    int    passes;                 /**< 1 if COM >= target */
    double target_com_db;          /**< Target COM threshold (dB) */
} si_com_result_t;

/**
 * Compute Channel Operating Margin (simplified model).
 * COM = 20*log10( |As| / (sigma_ISI + sigma_XT + sigma_J + sigma_N) )
 *
 * @param s_channel Channel S-parameters (2-port or 4-port)
 * @param target_ber Target BER for COM computation
 * @param data_rate_gbps Data rate (Gbps)
 * @param tx_voltage_v TX differential voltage swing (V)
 * @return COM result structure
 */
si_com_result_t si_compute_com(const si_s_params_t *s_channel,
                                double target_ber, double data_rate_gbps,
                                double tx_voltage_v);

#endif /* SI_S_PARAMETERS_H */
