/**
 * @file si_power_integrity.h
 * @brief Power Distribution Network Analysis and Decoupling Design
 *
 * Reference: Larry D. Smith & Eric Bogatin, "Principles of Power Integrity for PDN Design" (2017)
 * Reference: Istvan Novak, "Power Distribution Network Design Methodologies" (2008)
 *
 * L1: PDN impedance, target impedance, VRM, decoupling capacitors
 * L2: Power plane resonance, simultaneous switching noise (SSN)
 * L3: Multi-stage decoupling network analysis
 * L5: PDN impedance profile computation
 * L6: Decoupling capacitor selection and placement
 * L7: DDR4 PDN design, FPGA core power delivery
 */

#ifndef SI_POWER_INTEGRITY_H
#define SI_POWER_INTEGRITY_H

#include <complex.h>
#include <stdint.h>

/* ============================================================================
 * L1: PDN Target Impedance
 *
 * Knowledge point: The PDN must maintain its impedance below a target value
 * across all frequencies from DC to the maximum transient frequency.
 *
 * Z_target = (Vdd * ripple_percent) / (I_transient * 0.5)
 *
 * For a 1.2V rail with 5% ripple and 10A transient:
 * Z_target = (1.2 * 0.05) / 5 = 12 mOhms
 *
 * Reference: L. Smith, "Power Distribution System Design Methodology" (1999)
 * ============================================================================ */

typedef struct {
    double nominal_voltage_v;      /**< Nominal rail voltage (V) */
    double ripple_tolerance_percent; /**< Allowed voltage ripple (%) */
    double max_current_a;          /**< Max DC current (A) */
    double max_transient_current_a; /**< Worst-case transient current step (A) */
    double transient_rise_time_ns; /**< Transient current rise time (ns) */
    double target_impedance_ohm;   /**< Computed Z_target (Ohms) */
    double f_max_mhz;              /**< Max frequency of interest (MHz) */
    const char *rail_name;         /**< Voltage rail identifier */
} si_pdn_spec_t;

/**
 * Compute PDN target impedance.
 * Z_target = Vdd * ripple% / (I_transient * 0.5)
 * f_max = 0.35 / tr (max frequency of interest)
 *
 * @param spec PDN specification (ripple, current, transient filled)
 */
void si_pdn_target_impedance(si_pdn_spec_t *spec);

/* ============================================================================
 * L1: Decoupling Capacitor Model
 *
 * Knowledge point: Real capacitors have parasitic ESL and ESR that limit
 * their high-frequency performance. The capacitor impedance is:
 * Z_cap(f) = ESR + j*2*pi*f*ESL + 1/(j*2*pi*f*C)
 *
 * The self-resonant frequency (SRF) is where the inductive and capacitive
 * reactances cancel: f_SRF = 1/(2*pi*sqrt(ESL*C))
 *
 * Below SRF: capacitive, above SRF: inductive (useless for decoupling!)
 * ============================================================================ */

typedef struct {
    double capacitance_f;          /**< Nominal capacitance (F) */
    double esr_ohm;                /**< Equivalent Series Resistance (Ohms) */
    double esl_h;                  /**< Equivalent Series Inductance (H) */
    double srf_hz;                 /**< Self-Resonant Frequency (Hz) */
    double voltage_rating_v;       /**< Rated voltage (V) */
    double temp_coefficient;       /**< Temperature coefficient (ppm/C) */
    const char *package_type;      /**< Package size (e.g., "0402", "0603", "0805") */
    const char *dielectric_type;   /**< Dielectric type (X5R, X7R, NP0, etc.) */
    double mounted_inductance_h;   /**< Mounted inductance including vias (H) */
} si_capacitor_model_t;

/**
 * Compute capacitor impedance at a given frequency.
 * Z_c = ESR + j*w*ESL - j/(w*C)
 *
 * @param cap Capacitor model
 * @param freq_hz Frequency (Hz)
 * @return Complex impedance (Ohms)
 */
double complex si_cap_impedance(const si_capacitor_model_t *cap, double freq_hz);

/**
 * Compute capacitor self-resonant frequency.
 * f_SRF = 1/(2*pi*sqrt(ESL*C))
 *
 * @param cap Capacitor model
 * @return SRF in Hz (computed if srf_hz is 0)
 */
double si_cap_srf(const si_capacitor_model_t *cap);

/**
 * Estimate mounted inductance for a capacitor based on geometry.
 * Includes via inductance + spreading inductance.
 * Typical values: 0402 ~ 0.5-0.8 nH, 0603 ~ 0.7-1.0 nH, 0805 ~ 1.0-1.5 nH
 *
 * @param package_type Package size string
 * @param via_length_mm Via length from cap pad to plane (mm)
 * @param num_vias Number of vias per terminal
 * @return Estimated mounted inductance (H)
 */
double si_mounted_inductance_estimate(const char *package_type,
                                       double via_length_mm, int num_vias);

/* ============================================================================
 * L3: PDN Impedance Profile
 *
 * Knowledge point: The PDN impedance profile shows impedance vs frequency
 * from DC to hundreds of MHz. Key regions:
 *   1. VRM region (DC to ~10 kHz): Low impedance from feedback loop
 *   2. Bulk capacitor region (~10 kHz to ~1 MHz): Electrolytic/tantalum caps
 *   3. MLCC region (~1 MHz to ~100 MHz): Ceramic chip capacitors
 *   4. Package/on-die region (>100 MHz): Inter-plane capacitance, on-die decap
 *
 * Anti-resonance peaks occur between capacitor banks + plane capacitance.
 * ============================================================================ */

typedef struct {
    double *freq_hz;               /**< Frequency axis (Hz) */
    double *impedance_ohm;         /**< PDN impedance |Z(f)| (Ohms) */
    int num_points;                /**< Number of frequency points */
    double target_impedance_ohm;   /**< Z_target line (Ohms) */
    double vrm_impedance_ohm;      /**< VRM model impedance (Ohms) */
    int num_capacitors;            /**< Number of decoupling capacitors */
} si_pdn_profile_t;

/**
 * Allocate PDN profile.
 */
si_pdn_profile_t *si_pdn_profile_allocate(int num_points);

/**
 * Free PDN profile.
 */
void si_pdn_profile_free(si_pdn_profile_t *pdn);

/**
 * Analyze a simple single-capacitor PDN.
 * Z_PDN = Z_VRM || Z_plane || Z_cap
 *
 * @param spec PDN specification
 * @param cap Decoupling capacitor model
 * @param plane_capacitance_f Plane capacitance (F)
 * @param plane_esl_h Plane spreading inductance (H)
 * @param plane_esr_ohm Plane ESR (Ohms)
 * @param f_min_hz Minimum frequency (Hz)
 * @param f_max_hz Maximum frequency (Hz)
 * @param points_per_decade Points per frequency decade
 * @param pdn Output PDN profile
 */
void si_pdn_single_cap_analysis(const si_pdn_spec_t *spec,
                                 const si_capacitor_model_t *cap,
                                 double plane_capacitance_f,
                                 double plane_esl_h, double plane_esr_ohm,
                                 double f_min_hz, double f_max_hz,
                                 int points_per_decade,
                                 si_pdn_profile_t *pdn);

/* ============================================================================
 * L5: Multi-Capacitor PDN Optimization
 *
 * Knowledge point: A well-designed PDN uses multiple capacitor types:
 * - Bulk capacitors (100-470 uF electrolytic/tantalum): low frequency
 * - Mid-frequency MLCCs (1-10 uF): mid frequency
 * - High-frequency MLCCs (0.01-0.1 uF): high frequency
 *
 * The parallel combination creates a low impedance across a wide band.
 * Anti-resonance between different capacitor values must be managed.
 * ============================================================================ */

typedef struct {
    si_capacitor_model_t *capacitors; /**< Array of capacitor models */
    int num_capacitors;            /**< Number of capacitors in bank */
    int *quantity;                 /**< Number of each capacitor type */
    double *mounting_inductance_h; /**< Per-cap mounting inductance */
} si_capacitor_bank_t;

/**
 * Compute the equivalent impedance of a capacitor bank.
 * All capacitors are in parallel: 1/Z_eq = sum(1/Z_i)
 *
 * @param bank Capacitor bank
 * @param freq_hz Frequency (Hz)
 * @return Complex equivalent impedance (Ohms)
 */
double complex si_capacitor_bank_impedance(const si_capacitor_bank_t *bank,
                                            double freq_hz);

/**
 * Analyze full multi-stage PDN impedance profile.
 * Includes VRM model + bulk caps + ceramic caps + plane capacitance.
 *
 * @param bank Capacitor bank
 * @param vrm_r_ohm VRM DC resistance (Ohms)
 * @param vrm_l_h VRM output inductance (H)
 * @param plane_c_f Plane capacitance (F)
 * @param plane_esl_h Plane inductance (H)
 * @param plane_esr_ohm Plane ESR (Ohms)
 * @param f_min_hz Start frequency (Hz)
 * @param f_max_hz End frequency (Hz)
 * @param points_per_decade Frequency resolution
 * @param pdn Output PDN profile (pre-allocated)
 */
void si_pdn_full_analysis(const si_capacitor_bank_t *bank,
                           double vrm_r_ohm, double vrm_l_h,
                           double plane_c_f, double plane_esl_h,
                           double plane_esr_ohm,
                           double f_min_hz, double f_max_hz,
                           int points_per_decade, si_pdn_profile_t *pdn);

/* ============================================================================
 * L5: Decoupling Capacitor Selection Algorithm
 *
 * Knowledge point: Given a target impedance, select minimum cost capacitor
 * combination to keep Z_PDN below Z_target from f_min to f_max.
 *
 * Simple greedy approach:
 *   1. Start with VRM + plane capacitance
 *   2. Find highest impedance peak above Z_target
 *   3. Add capacitor with SRF near the peak frequency
 *   4. Recompute impedance, repeat until all peaks below target
 * ============================================================================ */

typedef struct {
    si_capacitor_model_t *available; /**< Available capacitor types */
    int num_available;             /**< Number of available types */
    int *selected_quantity;        /**< Selected quantity for each type */
    int *selected_index;           /**< Indices of selected types */
    int num_selected;              /**< Number of distinct types selected */
    double cost;                   /**< Total BOM cost (arbitrary units) */
    double peak_impedance_ohm;     /**< Worst-case PDN impedance achieved */
    int converged;                 /**< 1 if target impedance met */
} si_decap_selection_t;

/**
 * Select decoupling capacitors to meet PDN target impedance.
 * Greedy algorithm adding capacitors at the worst impedance peak.
 *
 * @param spec PDN specification
 * @param available Array of available capacitor models
 * @param num_available Number of available types
 * @param max_capacitors Max total capacitors allowed
 * @param plane_c_f Plane capacitance (F)
 * @param result Output selection result
 * @return 0 on success, -1 if unable to meet target
 */
int si_decap_select(const si_pdn_spec_t *spec,
                     const si_capacitor_model_t *available,
                     int num_available, int max_capacitors,
                     double plane_c_f, si_decap_selection_t *result);

/* ============================================================================
 * L6: Plane Capacitance and Inductance
 *
 * Knowledge point: The power-ground plane pair forms a parallel-plate
 * capacitor with distributed inductance.
 *
 * C_plane = er * e0 * A / d  (plane capacitance)
 * L_spreading ~ mu0 * d * ln(W/d) / (2*pi)  (spreading inductance from a point)
 *
 * For a 10cm x 10cm board with 0.2mm separation and er=4.5:
 * C_plane ~ 4.5 * 8.85e-12 * 0.01 / 0.0002 ~ 2 nF (very small!)
 * ============================================================================ */

/**
 * Compute plane capacitance.
 * C = er * e0 * (width * height) / separation
 *
 * @param er Dielectric constant
 * @param area_m2 Plane overlap area (m^2)
 * @param separation_m Dielectric thickness (m)
 * @return Plane capacitance (F)
 */
double si_plane_capacitance(double er, double area_m2, double separation_m);

/**
 * Estimate spreading inductance from a capacitor mounting point.
 * L_spread ~ (mu0 * h / (2*pi)) * ln(R2/R1)
 * where h is plane separation, R2 is distance to plane edge, R1 is via radius.
 *
 * @param separation_m Plane separation (m)
 * @param via_radius_m Via radius (m)
 * @param distance_to_edge_m Distance to plane edge (m)
 * @return Spreading inductance (H)
 */
double si_spreading_inductance(double separation_m, double via_radius_m,
                                double distance_to_edge_m);

/**
 * Compute plane resonant frequency.
 * f_res = 1/(2*pi*sqrt(L_spread * C_plane))
 *
 * @param c_plane Plane capacitance (F)
 * @param l_spread Spreading inductance (H)
 * @return Resonant frequency (Hz)
 */
double si_plane_resonant_frequency(double c_plane, double l_spread);

/* ============================================================================
 * L6: Simultaneous Switching Noise (SSN / Ground Bounce)
 *
 * Knowledge point: When multiple drivers switch simultaneously, the
 * current surge through the PDN inductance causes voltage noise:
 * V_noise = N * L_eff * dI/dt
 *
 * where N is the number of simultaneous switching outputs (SSO),
 * L_eff is the effective PDN inductance, and dI/dt is the slew rate.
 *
 * For a 32-bit bus with 2.5V swing, 50 Ohm lines, 0.5ns rise time:
 * I_per_driver = 2.5/50 = 50 mA
 * dI/dt ~ 50 mA / 0.5 ns = 100 MA/s per driver
 * Total dI/dt = 32 * 100e6 = 3200 MA/s
 * With L_eff = 1 nH: V_noise = 1e-9 * 3.2e9 = 3.2 V !!!
 * ============================================================================ */

typedef struct {
    int num_switching_outputs;     /**< Number of simultaneous switching drivers */
    double voltage_swing_v;        /**< Output voltage swing (V) */
    double output_impedance_ohm;   /**< Driver output impedance (Ohms) */
    double rise_time_ps;           /**< Rise/fall time (ps) */
    double effective_inductance_h; /**< Effective PDN loop inductance (H) */
    double vrm_bandwidth_hz;       /**< VRM bandwidth (Hz) — above this, caps handle */
    double on_die_capacitance_f;   /**< On-die decoupling capacitance (F) */
    double package_inductance_h;   /**< Package lead inductance (H) */
} si_ssn_params_t;

typedef struct {
    double voltage_droop_v;        /**< DC/AC voltage droop (V) */
    double ground_bounce_v;        /**< Ground bounce amplitude (V) */
    double peak_noise_v;           /**< Worst-case peak noise (V) */
    double resonance_freq_hz;      /**< PDN resonant frequency (Hz) */
    double damping_factor;         /**< RLC damping factor (0=undamped) */
    int    is_within_spec;         /**< 1 if noise < specified limit */
} si_ssn_result_t;

/**
 * Analyze simultaneous switching noise for a parallel bus.
 * V_noise = N * L_eff * (V_swing / Z_out) / t_rise
 *
 * @param params SSN parameters
 * @param noise_limit_v Maximum allowed noise (V)
 * @return SSN analysis result
 */
si_ssn_result_t si_ssn_analyze(const si_ssn_params_t *params,
                                double noise_limit_v);

/**
 * Compute maximum allowed simultaneous switching outputs.
 * N_max = floor( V_noise_max * t_rise / (L_eff * I_per_driver) )
 *
 * @param params SSN parameters
 * @param noise_limit_v Max allowed ground bounce (V)
 * @return Max number of simultaneously switching outputs
 */
int si_ssn_max_outputs(const si_ssn_params_t *params, double noise_limit_v);

/**
 * Estimate effective PDN inductance from geometry.
 * L_eff ~ L_vias + L_planes + L_package
 *
 * @param num_power_vias Number of power vias
 * @param num_ground_vias Number of ground vias
 * @param via_length_mm Via length (mm)
 * @param via_radius_mm Via radius (mm)
 * @param board_thickness_mm Board thickness (mm)
 * @param package_inductance_nh Package inductance (nH)
 * @return Total effective inductance (H)
 */
double si_estimate_pdn_inductance(int num_power_vias, int num_ground_vias,
                                   double via_length_mm, double via_radius_mm,
                                   double board_thickness_mm,
                                   double package_inductance_nh);

#endif /* SI_POWER_INTEGRITY_H */
