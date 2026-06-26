/**
 * @file si_equalization.h
 * @brief Equalization Techniques for High-Speed Serial Links
 *
 * Reference: B. Razavi, "Design of Integrated Circuits for Optical Communications" (2nd Ed, 2012)
 * Reference: J. Liu & X. Lin, "Equalization for High-Speed SerDes" (IEEE TCAS-I, 2004)
 * Reference: PCI Express Base Specification 5.0 — CTLE, DFE requirements
 * Reference: IEEE 802.3bj — Clause 92/93 equalization
 *
 * L1: FFE, CTLE, DFE definitions
 * L5: LMS adaptation for FFE/DFE tap weights
 * L5: ZF (Zero-Forcing) equalizer design
 * L6: SerDes link equalization, adaptive algorithms
 * L8: PAM4 equalization, multi-level DFE
 */

#ifndef SI_EQUALIZATION_H
#define SI_EQUALIZATION_H

#include <complex.h>
#include <stdint.h>

/* ============================================================================
 * L1: Equalizer Types
 *
 * Knowledge point: Three main equalizer architectures in high-speed links:
 *   1. FFE (Feed-Forward Equalizer) — TX side, FIR filter on transmitted data
 *   2. CTLE (Continuous-Time Linear Equalizer) — RX analog filter
 *   3. DFE (Decision-Feedback Equalizer) — RX side, feedback of detected bits
 * ============================================================================ */

typedef enum {
    SI_EQ_FFE = 0,                 /**< Feed-Forward Equalizer (TX) */
    SI_EQ_CTLE,                    /**< Continuous-Time Linear Equalizer (RX) */
    SI_EQ_DFE,                     /**< Decision-Feedback Equalizer (RX) */
    SI_EQ_FFE_DFE                  /**< Combined FFE + DFE */
} si_equalizer_type_t;

/* ============================================================================
 * L5: Feed-Forward Equalizer (FFE)
 *
 * Knowledge point: An N-tap FIR filter at the transmitter pre-distorts the
 * signal to compensate for channel ISI. Also called "pre-emphasis" or
 * "de-emphasis" when using a 2-tap or 3-tap structure.
 *
 * y[n] = sum_{k=0}^{N-1} c[k] * x[n-k]
 *
 * 3-tap FFE (most common): coefficients c[-1] (pre-cursor), c[0] (main cursor),
 *                           c[1] (post-cursor)
 *
 * Constraint: sum |c[k]| = 1 (to maintain constant output swing)
 * Typically: c[-1] + c[0] + c[1] = 1 with c[0] > 0
 * ============================================================================ */

typedef struct {
    int num_taps;                  /**< Number of FIR taps */
    double *coefficients;          /**< Tap weights c[0]..c[num_taps-1] */
    double *tap_delay_registers;   /**< Internal delay line registers */
    int    pre_cursor_count;       /**< Number of pre-cursor taps */
    int    post_cursor_count;      /**< Number of post-cursor taps */
    int    main_cursor_index;      /**< Index of main tap (typically pre_cursor_count) */
    double output_swing_v;         /**< Output voltage swing constraint (V) */
    int    is_adaptive;            /**< 1 if coefficients are adapted */
} si_ffe_t;

/**
 * Initialize an FFE (FIR) equalizer.
 * @param num_taps Total number of taps
 * @param pre_cursor_count Number of pre-cursor taps
 * @return Allocated FFE structure
 */
si_ffe_t *si_ffe_create(int num_taps, int pre_cursor_count);

/**
 * Free FFE equalizer.
 */
void si_ffe_free(si_ffe_t *ffe);

/**
 * Process one sample through the FFE.
 * y = sum(c[k] * x[n-k])
 *
 * @param ffe FFE equalizer
 * @param input Sample value (usually -1, 0, or +1 for NRZ)
 * @return Equalized output
 */
double si_ffe_process(si_ffe_t *ffe, double input);

/**
 * Set FFE coefficients directly.
 * Normalizes to unit sum of absolute values.
 *
 * @param ffe FFE equalizer
 * @param coef Coefficient array (length = num_taps)
 */
void si_ffe_set_coefficients(si_ffe_t *ffe, const double *coef);

/**
 * Compute standard 3-tap FFE coefficients from de-emphasis specification.
 * de-emphasis dB = 20*log10(c[0] / (c[0] + |c[-1]| + |c[1]|))
 *
 * @param de_emphasis_db De-emphasis level (dB), typically 3-6 dB
 * @param pre_cursor_ratio Pre-cursor relative to main cursor (e.g., -0.1)
 * @param post_cursor_ratio Post-cursor relative to main cursor (e.g., -0.2)
 * @param coef Output: 3 coefficients (pre, main, post)
 */
void si_ffe_deemphasis_coefficients(double de_emphasis_db,
                                     double pre_cursor_ratio,
                                     double post_cursor_ratio,
                                     double *coef);

/* ============================================================================
 * L5: Continuous-Time Linear Equalizer (CTLE)
 *
 * Knowledge point: CTLE is an analog filter that provides frequency-dependent
 * gain to compensate for channel loss. It boosts high frequencies relative
 * to low frequencies.
 *
 * A first-order CTLE transfer function:
 *   H(s) = (1 + s/wz) / (1 + s/wp)   where wz < wp (high-pass boost)
 *
 * DC gain = 0 dB, high-frequency gain = wp/wz = G_boost
 * Peak frequency: f_peak = sqrt(wz*wp) / (2*pi)
 * Boost in dB = 20*log10(wp/wz)
 * ============================================================================ */

typedef struct {
    double dc_gain_db;             /**< DC gain (dB), typically 0 */
    double peak_gain_db;           /**< Maximum boost (dB) */
    double f_zero_hz;              /**< Zero frequency (Hz) */
    double f_pole_hz;              /**< Pole frequency (Hz) */
    double f_peak_hz;              /**< Peak frequency f_peak = sqrt(fz*fp) (Hz) */
    int    num_stages;             /**< Number of cascaded CTLE stages */
} si_ctle_t;

/**
 * Design a CTLE with specified boost and peak frequency.
 *
 * @param dc_gain_db DC gain (dB)
 * @param peak_gain_db Boost gain at high frequency (dB)
 * @param f_peak_hz Peak frequency (Hz)
 * @param num_stages Number of cascaded stages
 * @return Configured CTLE
 */
si_ctle_t si_ctle_design(double dc_gain_db, double peak_gain_db,
                          double f_peak_hz, int num_stages);

/**
 * Compute CTLE frequency response at a given frequency.
 * H(f) = [(1 + j*f/fz) / (1 + j*f/fp)]^N
 *
 * @param ctle CTLE configuration
 * @param freq_hz Frequency (Hz)
 * @return Complex transfer function
 */
double complex si_ctle_transfer_function(const si_ctle_t *ctle, double freq_hz);

/**
 * Compute CTLE magnitude response.
 * @param ctle CTLE configuration
 * @param freq_hz Frequency (Hz)
 * @return Gain in dB
 */
double si_ctle_gain_db(const si_ctle_t *ctle, double freq_hz);

/**
 * Compute the required CTLE boost to compensate channel loss at Nyquist.
 * Required boost = |S21(f_Nyquist)|_dB
 *
 * @param channel_loss_at_nyquist_db Channel insertion loss at Nyquist (dB, negative)
 * @param margin_db Additional margin (dB)
 * @return Required CTLE boost (dB)
 */
double si_ctle_required_boost(double channel_loss_at_nyquist_db,
                               double margin_db);

/* ============================================================================
 * L5: Decision-Feedback Equalizer (DFE)
 *
 * Knowledge point: DFE cancels post-cursor ISI by feeding back previously
 * detected bits through a weighted sum.
 *
 * y_dfe[n] = y_in[n] - sum_{k=1}^{M} dfe[k] * d[n-k]
 *
 * where d[n-k] are the previously decided bits (+1 or -1 for NRZ),
 * dfe[k] are the DFE tap weights, and M is the number of taps.
 *
 * Key difference from FFE: DFE does NOT amplify noise (unlike FFE which
 * boosts high-frequency noise). DFE only subtracts ISI.
 * DFE limitation: error propagation — one wrong decision corrupts subsequent bits.
 * ============================================================================ */

typedef struct {
    int num_taps;                  /**< Number of DFE taps */
    double *coefficients;          /**< Tap weights dfe[1]..dfe[num_taps] */
    double *decision_history;      /**< Previous decisions d[n-1]..d[n-num_taps] */
    double decision_threshold;     /**< Decision threshold (0 for differential) */
    int    history_index;          /**< Current write position in history ring */
} si_dfe_t;

/**
 * Initialize a DFE.
 * @param num_taps Number of feedback taps
 * @return Allocated DFE structure
 */
si_dfe_t *si_dfe_create(int num_taps);

/**
 * Free DFE.
 */
void si_dfe_free(si_dfe_t *dfe);

/**
 * Process one sample through the DFE — make decision with ISI cancellation.
 *
 * @param dfe DFE equalizer
 * @param input Raw sample value before decision
 * @return Decided bit (+1.0 or -1.0)
 */
double si_dfe_decide(si_dfe_t *dfe, double input);

/**
 * Compute DFE error signal (for adaptation).
 * e[n] = d[n] - y_in[n] + sum(dfe[k]*d[n-k])
 *
 * @param dfe DFE equalizer
 * @param input Sampled input
 * @param ideal_decision Ideal decision (known during training)
 * @return Error signal
 */
double si_dfe_error(const si_dfe_t *dfe, double input, double ideal_decision);

/**
 * Set DFE tap coefficients.
 * @param dfe DFE equalizer
 * @param coef Tap weight array (length = num_taps)
 */
void si_dfe_set_coefficients(si_dfe_t *dfe, const double *coef);

/* ============================================================================
 * L5: Zero-Forcing (ZF) Equalizer Design
 *
 * Knowledge point: Zero-Forcing equalizer computes FFE/DFE tap weights to
 * force the combined channel + equalizer impulse response to zero at
 * sampling times (except the main cursor).
 *
 * Given channel pulse response h[k], find FFE taps c[k] such that:
 *   (h * c)[k] = 1 for k = 0, 0 for k != 0  (for k in [-L, +M])
 *
 * Matrix formulation: H * c = e_main
 * where H is the Toeplitz matrix of the pulse response, and e_main is the
 * desired response (1 at main cursor, 0 elsewhere).
 *
 * For a 3-tap ZF equalizer with pre-cursor tap:
 *   [h0   h-1  h-2] [c_{-1}]   [0]
 *   [h1   h0   h-1] [c_0  ] = [1]
 *   [h2   h1   h0  ] [c_{1}]   [0]
 *
 * Reference: J. Proakis, "Digital Communications" (5th Ed), Chapter 10
 * ============================================================================ */

typedef struct {
    int num_taps;                  /**< Number of FFE taps */
    int pre_cursor;                /**< Pre-cursor tap count */
    int post_cursor;               /**< Post-cursor tap count */
    double *pulse_response;        /**< Channel pulse response samples */
    int pulse_length;              /**< Length of pulse response */
    int main_cursor_index;         /**< Index of main cursor in pulse response */
    double *zfe_coefficients;      /**< Computed ZF equalizer coefficients */
    double residual_isi;           /**< Residual ISI after ZF (should be ~0) */
    int    is_invertible;          /**< 1 if Toeplitz matrix was invertible */
} si_zf_equalizer_t;

/**
 * Design a Zero-Forcing linear equalizer.
 * Solves the Toeplitz system using Levinson-Durbin algorithm.
 *
 * @param pulse_response Channel pulse/impulse response
 * @param pulse_length Length of pulse response
 * @param main_cursor Index of main cursor
 * @param num_taps Number of equalizer taps
 * @param pre_cursor Pre-cursor count
 * @return ZF equalizer design (caller must free using si_zf_free)
 */
si_zf_equalizer_t *si_zf_design(const double *pulse_response,
                                 int pulse_length, int main_cursor,
                                 int num_taps, int pre_cursor);

/**
 * Free ZF equalizer.
 */
void si_zf_free(si_zf_equalizer_t *zf);

/**
 * Apply ZF equalizer to a pulse response.
 * y[n] = sum(c[k] * h[n-k])
 *
 * @param zf ZF equalizer
 * @param pulse_response Channel pulse response
 * @param pulse_length Length of pulse response
 * @param output Output: equalized pulse response (caller allocated)
 * @param output_length Length of output array
 */
void si_zf_apply(const si_zf_equalizer_t *zf,
                  const double *pulse_response, int pulse_length,
                  double *output, int output_length);

/* ============================================================================
 * L5: LMS Adaptive Equalization
 *
 * Knowledge point: LMS (Least Mean Squares) algorithm adaptively adjusts
 * equalizer tap weights to minimize mean squared error between the
 * equalizer output and a training sequence or decision-directed estimate.
 *
 * LMS update:
 *   w[n+1] = w[n] + mu * e[n] * x[n]
 * where w = tap weights, mu = step size, e[n] = error, x[n] = regressor
 *
 * Convergence requires: 0 < mu < 2 / (N * E[x^2])
 * ============================================================================ */

typedef struct {
    int num_taps;                  /**< Number of adaptive taps */
    double *weights;               /**< Current tap weights */
    double mu;                     /**< Adaptation step size */
    double *regressor;             /**< Input regressor (delay line) */
    double leakage_factor;         /**< Leakage factor (1.0 = no leakage) */
    int iterations;                /**< Number of LMS iterations performed */
    double mse;                    /**< Current mean squared error */
    int    converged;              /**< 1 if weights have converged */
} si_lms_equalizer_t;

/**
 * Initialize LMS adaptive equalizer.
 * @param num_taps Number of taps
 * @param mu Step size
 * @return Allocated LMS equalizer
 */
si_lms_equalizer_t *si_lms_create(int num_taps, double mu);

/**
 * Free LMS equalizer.
 */
void si_lms_free(si_lms_equalizer_t *lms);

/**
 * Perform one LMS iteration.
 * w[k] = w[k] + mu * error * x[n-k]  for k = 0..num_taps-1
 *
 * @param lms LMS equalizer
 * @param input Current input sample
 * @param desired Desired output (training signal or decision)
 * @return Equalized output before error calculation
 */
double si_lms_iterate(si_lms_equalizer_t *lms, double input, double desired);

/**
 * Reset LMS equalizer to initial state.
 */
void si_lms_reset(si_lms_equalizer_t *lms);

/**
 * Check LMS convergence.
 * @param lms LMS equalizer
 * @param mse_threshold MSE threshold for convergence
 * @param mse_window Window size for MSE averaging
 * @return 1 if converged
 */
int si_lms_check_convergence(const si_lms_equalizer_t *lms,
                              double mse_threshold, int mse_window);

/* ============================================================================
 * L5: Combined FFE + DFE Optimization (MMSE Criterion)
 *
 * Knowledge point: Under the MMSE (Minimum Mean Square Error) criterion,
 * the FFE and DFE tap weights can be jointly optimized.
 *
 * The combined system:
 *   z[n] = sum_{k=-L1}^{L2} ffe[k] * r[n-k] - sum_{k=1}^{M} dfe[k] * d[n-k]
 * where r[n] is the received signal and d[n] are past decisions.
 *
 * MMSE solution for DFE: Given FFE taps, DFE taps should cancel post-cursor ISI.
 *   dfe[k] = sum_{i} ffe[i] * h[k - i + D]  for k=1..M
 * where D is the decision delay.
 * ============================================================================ */

typedef struct {
    si_ffe_t *ffe;                 /**< FFE portion */
    si_dfe_t *dfe;                 /**< DFE portion */
    double decision_delay;         /**< Decision delay in symbol periods */
    double snr_at_decision;        /**< SNR at decision point (dB) */
    double ber_estimate;           /**< Estimated BER */
} si_ffe_dfe_t;

/**
 * Initialize combined FFE+DFE equalizer.
 * @param ffe_taps Number of FFE taps
 * @param dfe_taps Number of DFE taps
 * @param pre_cursor FFE pre-cursor count
 * @return Allocated combined equalizer
 */
si_ffe_dfe_t *si_ffe_dfe_create(int ffe_taps, int dfe_taps, int pre_cursor);

/**
 * Free FFE+DFE combined equalizer.
 */
void si_ffe_dfe_free(si_ffe_dfe_t *eq);

/**
 * Process through combined FFE+DFE.
 * @param eq Combined equalizer
 * @param input Received sample
 * @return Equalized decision (+1.0 or -1.0)
 */
double si_ffe_dfe_process(si_ffe_dfe_t *eq, double input);

/**
 * Jointly optimize FFE + DFE taps given channel pulse response.
 * Uses MMSE criterion.
 *
 * @param eq Combined equalizer
 * @param pulse_response Channel pulse response
 * @param pulse_length Pulse response length
 * @param main_cursor Main cursor index
 * @param noise_sigma RMS noise (V)
 * @return 0 on success
 */
int si_ffe_dfe_optimize_mmse(si_ffe_dfe_t *eq,
                              const double *pulse_response,
                              int pulse_length, int main_cursor,
                              double noise_sigma);

/**
 * Estimate BER for FFE+DFE output at given SNR.
 * Assumes residual ISI + noise is approximately Gaussian.
 *
 * @param eq Combined equalizer (must have been optimized)
 * @param snr_db Signal-to-noise ratio (dB)
 * @return Estimated BER
 */
double si_ffe_dfe_estimate_ber(const si_ffe_dfe_t *eq, double snr_db);

/* ============================================================================
 * L8: PAM4 Equalization
 *
 * Knowledge point: PAM4 (4-level Pulse Amplitude Modulation) transmits
 * 2 bits per symbol, requiring 3 decision thresholds instead of 1.
 * Eye height of PAM4 is 1/3 of NRZ eye for the same swing, making it
 * more sensitive to noise and requiring more sophisticated equalization.
 *
 * PAM4 levels: -1, -1/3, +1/3, +1 (for normalized swing)
 * MSB and LSB have different BER characteristics.
 * ============================================================================ */

typedef enum {
    SI_PAM4_LSB = 0,               /**< Least Significant Bit (lower eye) */
    SI_PAM4_MSB = 1                /**< Most Significant Bit (upper eye) */
} si_pam4_bit_t;

/**
 * Compute PAM4 decision thresholds.
 * Thresholds at -2/3, 0, +2/3 for normalized levels -1,-1/3,+1/3,+1.
 *
 * @param full_scale_v Full-scale voltage (V)
 * @param thresholds Output: 3 decision thresholds
 */
void si_pam4_thresholds(double full_scale_v, double *thresholds);

/**
 * Compute PAM4 BER from SNR (approximate, Gray coded).
 * For equal level spacing: BER ~ (3/4) * Q(sqrt(SNR/5))
 *
 * @param snr_db SNR per symbol (dB)
 * @return Estimated PAM4 BER
 */
double si_pam4_ber(double snr_db);

/**
 * Required SNR for PAM4 vs NRZ at same BER.
 * SNR penalty ~ 9.5 dB for PAM4 vs NRZ at same data rate.
 * (at same baud rate, PAM4 has 2x bandwidth efficiency)
 *
 * @param target_ber Target BER
 * @return SNR penalty of PAM4 over NRZ (dB)
 */
double si_pam4_snr_penalty(double target_ber);

/**
 * Compute PAM4 DFE tap adaptation.
 * Uses a multi-threshold LMS variant.
 *
 * @param dfe DFE equalizer
 * @param input Received sample
 * @param target_level One of {-1, -1/3, +1/3, +1}
 * @param mu_step Adaptation step size
 * @return Decided level
 */
double si_pam4_dfe_adapt(si_dfe_t *dfe, double input, double target_level,
                          double mu_step);

#endif /* SI_EQUALIZATION_H */
