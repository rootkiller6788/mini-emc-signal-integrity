/**
 * @file si_jitter.h
 * @brief Jitter Measurement, Decomposition, and BER Extrapolation
 *
 * Reference: M. P. Li, "Jitter, Noise, and Signal Integrity at High-Speed" (2008)
 * Reference: Fibre Channel MJSQ methodology
 * Reference: JEDEC JESD204B/C jitter specs
 *
 * L1: RJ, DJ, PJ, DDJ, DCD definitions
 * L3: Statistical models of jitter distribution
 * L5: Jitter decomposition algorithms (tailfit, spectral, time-lag correlation)
 * L5: Bathtub curve construction from jitter PDF
 */

#ifndef SI_JITTER_H
#define SI_JITTER_H

#include <stdint.h>

/* ============================================================================
 * L1: TIE (Time Interval Error) Measurement
 *
 * Knowledge point: TIE is the difference between an actual edge crossing
 * time and its ideal position. TIE(t) = t_actual(n) - t_ideal(n).
 * TIE is the fundamental measurement from which all jitter metrics derive.
 * ============================================================================ */

typedef struct {
    double *tie_ps;                /**< Time interval error array (ps) */
    double *time_ps;               /**< Time axis for each TIE sample (ps) */
    int num_samples;               /**< Number of TIE samples */
    double data_rate_gbps;         /**< Data rate used for measurement (Gbps) */
    double unit_interval_ps;       /**< UI = 1/data_rate (ps) */
    int    is_clock;               /**< 1 = clock TIE, 0 = data TIE */
} si_tie_measurement_t;

/**
 * Compute TIE from edge crossing timestamps.
 * TIE(n) = t_actual(n) - n*UI (for clock) or t_actual(n) - n_bit*UI (for data).
 *
 * @param edges_ps Array of actual edge crossing times (ps)
 * @param num_edges Number of edges
 * @param ui_ps Unit interval (ps)
 * @param tie Output TIE measurement (caller allocates arrays)
 */
void si_tie_from_edges(const double *edges_ps, int num_edges,
                        double ui_ps, si_tie_measurement_t *tie);

/**
 * Compute basic TIE statistics: mean, RMS, min, max, peak-to-peak.
 */
typedef struct {
    double mean_ps;                /**< Mean TIE (ps) */
    double rms_ps;                 /**< RMS TIE (ps) */
    double std_dev_ps;             /**< Standard deviation (ps) */
    double min_ps;                 /**< Minimum TIE (ps) */
    double max_ps;                 /**< Maximum TIE (ps) */
    double peak_to_peak_ps;        /**< Peak-to-peak (max - min) (ps) */
    double median_ps;              /**< Median TIE (ps) */
} si_tie_statistics_t;

void si_tie_statistics_compute(const si_tie_measurement_t *tie,
                                si_tie_statistics_t *stats);

/* ============================================================================
 * L3: Jitter Probability Density Function
 *
 * Knowledge point: The total jitter PDF is the convolution of RJ (Gaussian)
 * and DJ (bounded) distributions:
 *   PDF_TJ(t) = PDF_RJ(t) * PDF_DJ(t)
 * where * denotes convolution.
 *
 * For Dual-Dirac model: DJ is modeled as two delta functions at +/- DJ/2.
 *   PDF_DJ(t) = 0.5*d(t - DJ/2) + 0.5*d(t + DJ/2)
 *   PDF_TJ(t) = 0.5*N(DJ/2, sigma^2) + 0.5*N(-DJ/2, sigma^2)
 * ============================================================================ */

/**
 * Evaluate the jitter PDF at a given time offset.
 * Uses Dual-Dirac model with Gaussian RJ.
 *
 * @param t_ps Time offset (ps)
 * @param rj_sigma_ps RJ RMS value (ps)
 * @param dj_pp_ps DJ peak-to-peak (ps)
 * @return PDF value (probability density per ps)
 */
double si_jitter_pdf_dual_dirac(double t_ps, double rj_sigma_ps,
                                 double dj_pp_ps);

/**
 * Evaluate the jitter CDF (cumulative distribution function).
 * CDF_TJ(t) = 0.5*Phi((t-DJ/2)/sigma) + 0.5*Phi((t+DJ/2)/sigma)
 * where Phi is the standard normal CDF.
 *
 * @param t_ps Time offset (ps)
 * @param rj_sigma_ps RJ RMS (ps)
 * @param dj_pp_ps DJ p-p (ps)
 * @return CDF value
 */
double si_jitter_cdf_dual_dirac(double t_ps, double rj_sigma_ps,
                                 double dj_pp_ps);

/* ============================================================================
 * L5: Bathtub Curve Construction
 *
 * Knowledge point: A bathtub curve plots BER vs sampling position within
 * the UI. The curve gets its name from its characteristic bathtub shape:
 * flat bottom (low BER at center of eye) with steep walls.
 *
 * BER(t) = 0.5 * [erfc((t + DJ/2)/(sigma*sqrt(2))) + erfc((DJ/2 - t)/(sigma*sqrt(2)))]
 * (for sampling time t relative to the center of the eye)
 * ============================================================================ */

typedef struct {
    double *sampling_offset_ps;    /**< Sampling offset from center (ps) */
    double *ber;                   /**< Bit error rate at each offset */
    int num_points;                /**< Number of points on curve */
    double ui_ps;                  /**< Unit interval (ps) */
    double rj_sigma_ps;            /**< RJ sigma used (ps) */
    double dj_pp_ps;               /**< DJ p-p used (ps) */
} si_bathtub_curve_t;

/**
 * Generate a bathtub curve for given jitter parameters.
 *
 * @param rj_sigma_ps RJ RMS (ps)
 * @param dj_pp_ps DJ p-p (ps)
 * @param ui_ps Unit interval (ps)
 * @param num_points Number of curve points (at least 100)
 * @param curve Output bathtub curve (caller allocates arrays)
 */
void si_bathtub_curve_generate(double rj_sigma_ps, double dj_pp_ps,
                                double ui_ps, int num_points,
                                si_bathtub_curve_t *curve);

/**
 * Estimate the eye opening at a target BER from a bathtub curve.
 * Interpolates the curve to find the time offset where BER crosses target.
 *
 * @param curve Bathtub curve
 * @param target_ber Target BER (e.g., 1e-12)
 * @return Eye width at target BER (ps)
 */
double si_bathtub_extract_eye_width(const si_bathtub_curve_t *curve,
                                     double target_ber);

/* ============================================================================
 * L5: Spectral Jitter Analysis
 *
 * Knowledge point: Periodic jitter (PJ) manifests as spurs in the jitter
 * spectrum. The spectral analysis of TIE reveals PJ frequencies and amplitudes.
 * A DFT of the TIE sequence can identify PJ components above the RJ noise floor.
 * ============================================================================ */

typedef struct {
    double freq_mhz;               /**< Spur frequency (MHz) */
    double amplitude_ps;           /**< Spur amplitude (ps, peak) */
    double phase_rad;              /**< Spur phase (rad) */
} si_pj_spur_t;

/**
 * Detect periodic jitter (PJ) spurs in a TIE measurement using spectral
 * analysis. Uses peak detection on the magnitude spectrum.
 *
 * @param tie TIE measurement
 * @param spurs Output array of detected spurs (caller allocated)
 * @param max_spurs Max number of spurs to detect
 * @param threshold_ps Amplitude threshold for detection (ps)
 * @return Number of spurs detected
 */
int si_jitter_detect_pj(const si_tie_measurement_t *tie,
                         si_pj_spur_t *spurs, int max_spurs,
                         double threshold_ps);

/* ============================================================================
 * L5: Jitter Decomposition — Tail-Fit Method
 *
 * Knowledge point: The tail-fit method separates RJ from DJ by fitting
 * Gaussian distributions to the tails of the jitter histogram.
 * The left and right tails of the combined jitter PDF are dominated by
 * the RJ convolved with the left and right Dirac components of DJ.
 * 
 * Algorithm:
 *   1. Build a TIE histogram
 *   2. Fit Gaussian to left tail (mu_L, sigma_L)
 *   3. Fit Gaussian to right tail (mu_R, sigma_R)
 *   4. sigma_RJ = (sigma_L + sigma_R)/2
 *   5. DJ_pp = |mu_R - mu_L|
 * ============================================================================ */

typedef struct {
    double rj_sigma_ps;            /**< Extracted RJ sigma (ps) */
    double dj_pp_ps;               /**< Extracted DJ p-p (ps) */
    double mu_left_ps;             /**< Left Gaussian mean (ps) */
    double sigma_left_ps;          /**< Left Gaussian sigma (ps) */
    double mu_right_ps;            /**< Right Gaussian mean (ps) */
    double sigma_right_ps;         /**< Right Gaussian sigma (ps) */
    int    num_bins;               /**< Histogram bins used */
    double bin_width_ps;           /**< Bin width (ps) */
    int    *histogram;             /**< TIE histogram counts */
    int    converged;              /**< 1 if fit converged successfully */
} si_jitter_decomposition_t;

/**
 * Perform jitter decomposition using the tail-fit method.
 *
 * @param tie TIE measurement
 * @param num_histogram_bins Number of histogram bins
 * @param tail_fraction Fraction of samples in each tail (e.g., 0.1)
 * @param decomp Output decomposition
 * @return 0 on success, -1 if decomposition fails
 */
int si_jitter_decompose_tailfit(const si_tie_measurement_t *tie,
                                 int num_histogram_bins,
                                 double tail_fraction,
                                 si_jitter_decomposition_t *decomp);

/**
 * Free decomposition histogram memory.
 */
void si_jitter_decomposition_free(si_jitter_decomposition_t *decomp);

/* ============================================================================
 * L5: Data-Dependent Jitter (DDJ) Extraction
 *
 * Knowledge point: DDJ is caused by ISI — the channel memory causes the
 * edge position to depend on the previous bit pattern. DDJ can be extracted
 * by averaging TIE for each possible predecessor bit pattern.
 *
 * Common DDJ patterns:
 *   - 010 vs 101 edges (different transition speeds)
 *   - Long run of 0s followed by 1 (low-frequency pattern)
 *   - 110 vs 001 (different starting points)
 * ============================================================================ */

typedef struct {
    int pattern_length;            /**< Length of predecessor pattern */
    int *pattern;                  /**< Bit pattern [0..pattern_length-1] */
    double mean_tie_ps;            /**< Mean TIE for this pattern (ps) */
    double sigma_tie_ps;           /**< TIE sigma for this pattern (ps) */
    int count;                     /**< Number of occurrences */
} si_ddj_pattern_t;

/**
 * Extract DDJ by computing conditional TIE mean for each predecessor pattern.
 * For pattern length L, there are 2^L possible patterns.
 *
 * @param tie TIE measurement
 * @param bits The recovered bit sequence
 * @param num_bits Number of bits
 * @param pattern_length Number of precursor bits to consider
 * @param patterns Output array of pattern statistics (caller allocates 2^L)
 */
void si_jitter_extract_ddj(const si_tie_measurement_t *tie,
                            const int *bits, int num_bits,
                            int pattern_length,
                            si_ddj_pattern_t *patterns);

/**
 * Estimate DDJ peak-to-peak from extracted patterns.
 * @param patterns Array of DDJ pattern statistics
 * @param num_patterns Number of patterns (should be 2^L)
 * @return DJ peak-to-peak due to DDJ (ps)
 */
double si_ddj_peak_to_peak(const si_ddj_pattern_t *patterns,
                            int num_patterns);

/* ============================================================================
 * L5: Clock Jitter Analysis
 *
 * Knowledge point: Clock jitter metrics differ from data jitter:
 *   Period jitter: J_per(n) = T_n - T_avg
 *   Cycle-to-cycle jitter: J_cc(n) = T_n - T_{n-1}
 *   N-cycle jitter: J_N(n) = cumulative period over N cycles
 *   Phase jitter: J_phase(n) = cumulative sum of period jitter
 * ============================================================================ */

typedef struct {
    double *period_jitter_ps;      /**< Period jitter (ps) */
    double *cycle_to_cycle_ps;     /**< Cycle-to-cycle jitter (ps) */
    double *n_cycle_jitter_ps;     /**< N-cycle jitter (ps) */
    double *phase_jitter_ps;       /**< Accumulated phase jitter (ps) */
    int num_cycles;                /**< Number of clock cycles */
    double avg_period_ps;          /**< Average period (ps) */
    double period_jitter_rms_ps;   /**< RMS period jitter (ps) */
    double cycle_to_cycle_rms_ps;  /**< RMS cycle-to-cycle jitter (ps) */
    double n_cycle_rms_ps;         /**< RMS N-cycle jitter (ps) */
    int n_cycles;                  /**< N for N-cycle jitter */
} si_clock_jitter_t;

/**
 * Compute all clock jitter metrics from a period measurement array.
 *
 * @param periods_ps Array of measured clock periods (ps)
 * @param num_cycles Number of clock cycles
 * @param n_cycles N for N-cycle jitter
 * @param cj Output clock jitter analysis (caller allocates arrays)
 * @return 0 on success
 */
int si_clock_jitter_analyze(const double *periods_ps, int num_cycles,
                             int n_cycles, si_clock_jitter_t *cj);

/**
 * Free clock jitter arrays.
 */
void si_clock_jitter_free(si_clock_jitter_t *cj);

/* ============================================================================
 * L5: Phase Noise to Jitter Conversion
 *
 * Knowledge point: Phase noise L(f) in dBc/Hz can be integrated over a
 * frequency range to compute RMS jitter.
 *
 * Jitter_RMS = (1/(2*pi*fc)) * sqrt(2 * integral_{f1}^{f2} 10^{L(f)/10} df)
 *
 * For discrete phase noise data, use trapezoidal integration.
 * ============================================================================ */

/**
 * Convert phase noise data to RMS jitter.
 * Uses trapezoidal integration of the single-sideband phase noise.
 *
 * @param offset_freq_hz Array of offset frequencies (Hz)
 * @param phase_noise_dbc_hz Array of phase noise values (dBc/Hz)
 * @param num_points Number of data points
 * @param carrier_freq_hz Carrier frequency (Hz)
 * @param f_min_hz Integration lower limit (Hz)
 * @param f_max_hz Integration upper limit (Hz)
 * @return RMS jitter in seconds
 */
double si_phase_noise_to_jitter(const double *offset_freq_hz,
                                 const double *phase_noise_dbc_hz,
                                 int num_points, double carrier_freq_hz,
                                 double f_min_hz, double f_max_hz);

/**
 * Convert RMS jitter to phase noise approximation at a single offset.
 * Simple model: jitter translates to noise floor.
 *
 * @param jitter_rms_s RMS jitter (seconds)
 * @param carrier_freq_hz Carrier frequency (Hz)
 * @param offset_freq_hz Offset frequency (Hz)
 * @return Approximate phase noise at offset (dBc/Hz)
 */
double si_jitter_to_phase_noise(double jitter_rms_s, double carrier_freq_hz,
                                 double offset_freq_hz);

#endif /* SI_JITTER_H */
