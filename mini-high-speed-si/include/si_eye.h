/**
 * @file si_eye.h
 * @brief Eye Diagram Construction and Analysis
 *
 * Reference: M. P. Li, "Jitter, Noise, and Signal Integrity at High-Speed" (2008)
 * Reference: Maxim Integrated, "HFAN-4.5.0: An Introduction to Eye Diagrams" (2017)
 *
 * L1: Eye height, eye width, eye amplitude, mask testing
 * L5: Eye diagram construction from PRBS, statistical eye
 * L6: Eye mask compliance testing for standards (PCIe, USB, DDR)
 */

#ifndef SI_EYE_H
#define SI_EYE_H

#include <stdint.h>

/* ============================================================================
 * L1: Eye Diagram Parameters
 *
 * Knowledge point: Eye diagram overlays all bit intervals of a serial data
 * stream. Key metrics:
 *   Eye Height: vertical opening at sampling point
 *   Eye Width: horizontal opening at decision threshold
 *   Eye Amplitude: difference between logic 1 and 0 levels
 *   Crossing Percentage: position where rising/falling edges cross
 * ============================================================================ */

typedef struct {
    double eye_height_v;           /**< Eye opening height at center (V) */
    double eye_width_ps;           /**< Eye opening width at 50% (ps) */
    double eye_amplitude_v;        /**< Peak-to-peak amplitude (V) */
    double crossing_percent;       /**< Crossing point as % of amplitude */
    double crossing_time_offset_ps;/**< Crossing time offset from center (ps) */
    double one_level_mean_v;       /**< Mean voltage for logic '1' (V) */
    double one_level_sigma_v;      /**< Std dev of logic '1' level (V) */
    double zero_level_mean_v;      /**< Mean voltage for logic '0' (V) */
    double zero_level_sigma_v;     /**< Std dev of logic '0' level (V) */
    double rise_time_20_80_ps;     /**< 20-80% rise time from eye (ps) */
    double fall_time_20_80_ps;     /**< 20-80% fall time from eye (ps) */
    double snr_db;                 /**< Signal-to-noise ratio at sampling (dB) */
    double q_factor;               /**< Q-factor from eye statistics */
} si_eye_metrics_t;

/* ============================================================================
 * L1: Eye Mask Definition
 *
 * Knowledge point: Standards define polygon masks that the eye opening
 * must not intersect. Common masks: PCIe, USB 3.0, XAUI, SATA.
 * ============================================================================ */

/** A single point in a mask polygon */
typedef struct {
    double time_fraction;          /**< Time position (0.0 to 1.0 UI) */
    double voltage_v;              /**< Voltage level (V) */
} si_mask_point_t;

/** Eye mask polygon */
typedef struct {
    si_mask_point_t *points;       /**< Array of polygon vertices */
    int num_points;                /**< Number of vertices */
    double center_voltage_v;       /**< Decision threshold (V) */
    int is_differential;           /**< 1 if differential mask */
    const char *standard_name;     /**< Standard this mask belongs to */
} si_eye_mask_t;

/* ============================================================================
 * L5: Eye Diagram Accumulation Buffer
 *
 * Knowledge point: An eye diagram is created by partitioning a waveform
 * into unit-interval segments and overlaying them. For a good eye, all
 * traces pass through a clear "open" region.
 * ============================================================================ */

typedef struct {
    double **matrix;               /**< 2D histogram [time_bins][voltage_bins] */
    int num_time_bins;             /**< Number of time bins per UI */
    int num_voltage_bins;          /**< Number of voltage bins */
    double time_range_min_ps;      /**< Min time in UI (ps) */
    double time_range_max_ps;      /**< Max time in UI (ps) */
    double voltage_min_v;          /**< Min voltage bin center (V) */
    double voltage_max_v;          /**< Max voltage bin center (V) */
    int num_hits;                  /**< Total number of waveform points */
    int num_saturated_bins;        /**< Bins exceeding max count */
} si_eye_diagram_t;

/**
 * Allocate eye diagram accumulation buffer.
 * @param num_time_bins Resolution in time domain
 * @param num_voltage_bins Resolution in voltage domain
 * @param voltage_min Minimum voltage (V)
 * @param voltage_max Maximum voltage (V)
 * @return Allocated eye diagram or NULL on failure
 */
si_eye_diagram_t *si_eye_create(int num_time_bins, int num_voltage_bins,
                                 double voltage_min, double voltage_max);

/**
 * Free eye diagram buffer.
 */
void si_eye_free(si_eye_diagram_t *eye);

/**
 * Accumulate a single waveform sample into the eye diagram.
 * The sample is mapped to the appropriate time bin based on its
 * position within the unit interval.
 *
 * @param eye Eye diagram buffer
 * @param time_ps Absolute time of sample (ps)
 * @param voltage_v Voltage value (V)
 * @param unit_interval_ps Unit interval (ps)
 */
void si_eye_accumulate_sample(si_eye_diagram_t *eye, double time_ps,
                               double voltage_v, double unit_interval_ps);

/**
 * Accumulate an entire waveform into the eye diagram.
 * @param eye Eye diagram buffer
 * @param time_ps Time axis array (ps)
 * @param voltage_v Voltage waveform array (V)
 * @param num_samples Number of samples
 * @param unit_interval_ps Unit interval (ps)
 */
void si_eye_accumulate_waveform(si_eye_diagram_t *eye,
                                 const double *time_ps,
                                 const double *voltage_v,
                                 int num_samples, double unit_interval_ps);

/**
 * Normalize the eye diagram (convert counts to probability density).
 */
void si_eye_normalize(si_eye_diagram_t *eye);

/* ============================================================================
 * L5: Eye Metric Extraction
 *
 * Knowledge point: Extracting quantitative metrics from an accumulated
 * eye diagram allows automated pass/fail testing against standards.
 * ============================================================================ */

/**
 * Extract comprehensive eye metrics from the accumulated eye diagram.
 * Uses statistical methods:
 *   Eye height: vertical distance between 1 and 0 level distributions
 *               at the optimal sampling time.
 *   Eye width: horizontal timing margin at the optimal decision threshold.
 *
 * @param eye Normalized eye diagram
 * @param metrics Output eye metrics
 * @return 0 on success, -1 if eye is too closed
 */
int si_eye_extract_metrics(const si_eye_diagram_t *eye,
                            si_eye_metrics_t *metrics);

/**
 * Find the optimal sampling point (center of eye opening).
 * @param eye Eye diagram
 * @param best_time_frac Output: optimal sampling time (0-1 UI)
 * @param best_voltage_v Output: optimal decision threshold (V)
 */
void si_eye_find_best_sampling_point(const si_eye_diagram_t *eye,
                                      double *best_time_frac,
                                      double *best_voltage_v);

/* ============================================================================
 * L5: Eye Mask Testing
 *
 * Knowledge point: Mask testing ensures the eye opening meets specifications.
 * The mask is a keep-out region. Any waveform trace crossing into the mask
 * region represents a violation.
 * ============================================================================ */

/** Result of mask testing */
typedef struct {
    int passed;                    /**< 1 if mask passes, 0 if violations */
    int num_violations;            /**< Number of mask hits */
    int num_hits_tested;           /**< Total number of trace points tested */
    double worst_margin_v;         /**< Worst-case voltage margin (V) */
    double worst_margin_ps;        /**< Worst-case timing margin (ps) */
} si_mask_result_t;

/**
 * Test an eye diagram against a specified mask.
 * For each populated bin in the eye diagram, checks if it falls within
 * the mask keep-out region.
 *
 * @param eye Eye diagram
 * @param mask Eye mask definition
 * @return Mask test result
 */
si_mask_result_t si_eye_test_mask(const si_eye_diagram_t *eye,
                                   const si_eye_mask_t *mask);

/**
 * Create standard eye mask.
 * Supported standards: "PCIe3", "PCIe4", "USB3", "SATA3", "XAUI", "10GBASE-KR"
 *
 * @param standard_name Standard identifier string
 * @param voltage_swing_v Peak-to-peak voltage swing (V)
 * @param ui_ps Unit interval (ps)
 * @return Allocated mask (caller must free the points array)
 */
si_eye_mask_t *si_eye_create_standard_mask(const char *standard_name,
                                            double voltage_swing_v,
                                            double ui_ps);

/* ============================================================================
 * L5: Statistical Eye from S-Parameters
 *
 * Knowledge point: Instead of simulating millions of bits, a statistical eye
 * can be constructed from the channel's single-bit response (SBR/pulse response).
 * The superposition of ISI contributions is computed via peak distortion
 * analysis or statistical convolution.
 *
 * Reference: B. K. Casper et al., "An Accurate and Efficient Analysis Method
 *   for Multi-Gb/s Chip-to-Chip Signaling Schemes" (IEEE TVLSI 2002)
 * ============================================================================ */

/**
 * Compute a statistical eye diagram from a single-bit response.
 * Uses worst-case peak distortion analysis for the outer eye contour
 * and Gaussian RJ convolution for the inner contour.
 *
 * @param pulse_response Array of pulse response samples (V)
 * @param pulse_length Number of samples in pulse response
 * @param samples_per_ui UI resolution
 * @param cursor_pos Index of main cursor in pulse response
 * @param rj_sigma_rms RMS random jitter (UIs)
 * @param voltage_noise_sigma RMS voltage noise (V)
 * @param eye Output eye diagram (pre-allocated)
 * @return 0 on success
 */
int si_statistical_eye_from_sbr(const double *pulse_response,
                                 int pulse_length, int samples_per_ui,
                                 int cursor_pos, double rj_sigma_rms,
                                 double voltage_noise_sigma,
                                 si_eye_diagram_t *eye);

/* ============================================================================
 * L6: Eye Diagram Generation from PRBS
 *
 * Knowledge point: PRBS (Pseudo-Random Bit Sequence) patterns simulate
 * real data traffic. PRBS7 = 2^7-1 bits, PRBS15 = 2^15-1, etc.
 * The channel response is convoluted with the bit pattern, including
 * rise/fall time effects and ISI.
 * ============================================================================ */

typedef enum {
    SI_PRBS7  = 7,                 /**< PRBS7:  2^7-1  = 127  bits */
    SI_PRBS9  = 9,                 /**< PRBS9:  2^9-1  = 511  bits */
    SI_PRBS11 = 11,                /**< PRBS11: 2^11-1 = 2047 bits */
    SI_PRBS15 = 15,                /**< PRBS15: 2^15-1 = 32767 bits */
    SI_PRBS23 = 23,                /**< PRBS23: 2^23-1 ~ 8.4M bits */
    SI_PRBS31 = 31                 /**< PRBS31: 2^31-1 ~ 2.1G bits */
} si_prbs_order_t;

/**
 * Generate PRBS bit sequence using LFSR (Linear Feedback Shift Register).
 * PRBS7 polynomial: x^7 + x^6 + 1
 * PRBS15 polynomial: x^15 + x^14 + 1
 *
 * @param order PRBS order
 * @param bits Output bit array (caller allocated, at least 2^order-1)
 * @param max_bits Max bits to generate
 * @return Number of bits generated
 */
int si_prbs_generate(si_prbs_order_t order, int *bits, int max_bits);

/**
 * Simulate eye diagram from PRBS pattern through a channel.
 * @param bits PRBS bit sequence
 * @param num_bits Number of bits
 * @param samples_per_bit Oversampling ratio
 * @param rise_time_ps Rise time (ps)
 * @param fall_time_ps Fall time (ps)
 * @param voltage_swing_v Voltage swing (V)
 * @param unit_interval_ps Unit interval (ps)
 * @param eye Output eye diagram
 * @param time_ps Output time array
 * @param voltage_v Output voltage array
 * @param max_samples Max output samples
 * @return Number of waveform samples generated
 */
int si_eye_from_prbs(const int *bits, int num_bits, int samples_per_bit,
                      double rise_time_ps, double fall_time_ps,
                      double voltage_swing_v, double unit_interval_ps,
                      si_eye_diagram_t *eye, double *time_ps,
                      double *voltage_v, int max_samples);

#endif /* SI_EYE_H */
