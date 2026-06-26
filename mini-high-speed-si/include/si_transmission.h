/**
 * @file si_transmission.h
 * @brief Transmission Line Theory for High-Speed SI
 *
 * Reference: Stephen H. Hall, "Advanced Signal Integrity" (2009) — Chapters 3-6
 * Reference: Brian C. Wadell, "Transmission Line Design Handbook" (1991)
 *
 * Knowledge: L1-L4 — RLCG parameters, characteristic impedance, propagation constant,
 *   Telegrapher's equations, TDR impedance profiling, loss tangent modeling
 */

#ifndef SI_TRANSMISSION_H
#define SI_TRANSMISSION_H

#include <complex.h>
#include <stdint.h>

/* ============================================================================
 * L1: Transmission Line Structure Classification
 * ============================================================================ */

typedef enum {
    SI_TL_MICROSTRIP = 0,          /**< Microstrip: signal over ground plane */
    SI_TL_STRIPLINE,               /**< Stripline: signal between two planes */
    SI_TL_EMBEDDED_MICROSTRIP,     /**< Embedded microstrip: coated microstrip */
    SI_TL_COPLANAR_WAVEGUIDE,      /**< CPW: signal with adjacent ground */
    SI_TL_COPLANAR_STRIP,          /**< Differential coplanar strip */
    SI_TL_EDGE_COUPLED_MICROSTRIP, /**< Edge-coupled differential microstrip */
    SI_TL_BROADSIDE_COUPLED_STRIPLINE, /**< Broadside-coupled differential stripline */
    SI_TL_COAXIAL,                 /**< Coaxial cable model */
    SI_TL_TWISTED_PAIR             /**< Twisted pair cable */
} si_tl_type_t;

/* ============================================================================
 * L1: Per-Unit-Length RLCG Parameters
 *
 * Knowledge point: Transmission line is modeled by R, L, C, G per unit length.
 * Telegrapher's equations: dV/dz = -(R+jwL)*I, dI/dz = -(G+jwC)*V
 * ============================================================================ */

typedef struct {
    double r_per_m;                /**< Series resistance per meter (Ohm/m) */
    double l_per_m;                /**< Series inductance per meter (H/m) */
    double c_per_m;                /**< Shunt capacitance per meter (F/m) */
    double g_per_m;                /**< Shunt conductance per meter (S/m) */
} si_rlcg_t;

/* ============================================================================
 * L1: Board Stackup Geometry Parameters
 * ============================================================================ */

typedef struct {
    si_tl_type_t type;
    double trace_width_um;         /**< Trace width (um) */
    double trace_thickness_um;     /**< Trace thickness (um) */
    double dielectric_height_um;   /**< Height above reference plane (um) */
    double dielectric_height2_um;  /**< Height to second plane (stripline, um) */
    double trace_spacing_um;       /**< Edge-to-edge spacing (differential, um) */
    double dielectric_er;          /**< Dielectric constant er */
    double loss_tangent;           /**< Loss tangent tan_d */
    double copper_conductivity;    /**< Copper conductivity (S/m) */
    double surface_roughness_um;   /**< RMS surface roughness (um) */
    double solder_mask_thickness_um; /**< Solder mask thickness (um) */
    double solder_mask_er;         /**< Solder mask dielectric constant */
} si_tl_geometry_t;

/* ============================================================================
 * L2-L3: Characteristic Impedance & Propagation
 *
 * Z0 = sqrt((R+jwL)/(G+jwC))
 * For lossless line (R=0, G=0): Z0 = sqrt(L/C)
 * Propagation constant: gamma = alpha + j*beta = sqrt((R+jwL)*(G+jwC))
 * Phase velocity: vp = w / beta
 * Wavelength: lambda = 2*pi/beta
 * ============================================================================ */

typedef struct {
    double complex z0;             /**< Characteristic impedance (Ohms) */
    double complex gamma;          /**< Propagation constant (m^{-1}) */
    double alpha_np_per_m;         /**< Attenuation constant (Np/m) */
    double beta_rad_per_m;         /**< Phase constant (rad/m) */
    double alpha_db_per_m;         /**< Attenuation (dB/m) = 8.686 * alpha_np */
    double phase_velocity_mps;     /**< Phase velocity (m/s) */
    double wavelength_m;           /**< Wavelength at frequency (m) */
    double delay_per_meter_ns;     /**< Propagation delay per meter (ns/m) */
    double effective_er;           /**< Effective dielectric constant (er_eff) */
} si_tl_parameters_t;

/**
 * Compute characteristic impedance Z0 from RLCG.
 * @param rlcg Per-unit-length parameters
 * @param freq_hz Frequency (Hz)
 * @return Complex characteristic impedance
 */
double complex si_z0_from_rlcg(const si_rlcg_t *rlcg, double freq_hz);

/**
 * Compute propagation constant gamma from RLCG.
 * @param rlcg Per-unit-length parameters
 * @param freq_hz Frequency (Hz)
 * @return Complex propagation constant
 */
double complex si_gamma_from_rlcg(const si_rlcg_t *rlcg, double freq_hz);

/**
 * Compute all transmission line parameters from geometry.
 * Uses approximate closed-form formulas for microstrip and stripline.
 *
 * @param geom Transmission line geometry
 * @param freq_hz Frequency (Hz)
 * @param params Output: computed TL parameters
 * @return 0 on success, -1 on invalid geometry
 */
int si_tl_parameters_compute(const si_tl_geometry_t *geom,
                              double freq_hz, si_tl_parameters_t *params);

/* ============================================================================
 * L2: Microstrip Characteristic Impedance (Hammerstad & Jensen)
 *
 * For W/h <= 1:
 *   Z0 = (60/sqrt(er_eff)) * ln(8h/W + W/(4h))
 *   er_eff = (er+1)/2 + (er-1)/2 * [1/sqrt(1+12h/W) + 0.04*(1-W/h)^2]
 *
 * For W/h > 1:
 *   Z0 = (120*pi/sqrt(er_eff)) / (W/h + 1.393 + 0.667*ln(W/h + 1.444))
 *   er_eff = (er+1)/2 + (er-1)/2 * 1/sqrt(1+12h/W)
 *
 * Reference: E.O. Hammerstad, "Equations for Microstrip Circuit Design" (1975)
 * Reference: I.J. Bahl & R. Garg, "Microstrip Lines and Slotlines" (1979)
 * ============================================================================ */

/**
 * Compute microstrip characteristic impedance (lossless approximation).
 * @param w Width (um)
 * @param h Dielectric height (um)
 * @param t Trace thickness (um)
 * @param er Dielectric constant
 * @return Z0 in Ohms
 */
double si_microstrip_z0(double w, double h, double t, double er);

/**
 * Compute microstrip effective dielectric constant.
 * @param w Width (um)
 * @param h Dielectric height (um)
 * @param er Dielectric constant
 * @return er_eff
 */
double si_microstrip_er_eff(double w, double h, double er);

/**
 * Compute required microstrip width for target Z0.
 * Uses iterative Newton-Raphson approach.
 *
 * @param z0_target Target characteristic impedance (Ohms)
 * @param h Dielectric height (um)
 * @param t Trace thickness (um)
 * @param er Dielectric constant
 * @return Required trace width (um)
 */
double si_microstrip_width_for_z0(double z0_target, double h, double t, double er);

/* ============================================================================
 * L2: Stripline Characteristic Impedance
 *
 * For W/b < 0.35:  Z0 = (60/sqrt(er)) * ln(4b/(pi*W))
 * For W/b >= 0.35: Z0 = (94.15/sqrt(er)) / (W/b + 1/(pi)*ln...
 *
 * Reference: S.B. Cohn, "Characteristic Impedance of Shielded Strip Transmission Line" (1954)
 * ============================================================================ */

/**
 * Compute stripline characteristic impedance (symmetric).
 * @param w Trace width (um)
 * @param b Total dielectric thickness between planes (um)
 * @param t Trace thickness (um)
 * @param er Dielectric constant
 * @return Z0 in Ohms
 */
double si_stripline_z0(double w, double b, double t, double er);

/* ============================================================================
 * L2: Differential Pair Impedance
 *
 * Z_diff = 2*Z_odd  (differential impedance)
 * Z_comm = Z_even/2  (common-mode impedance)
 *
 * Odd-mode impedance for edge-coupled microstrip (approximate):
 * Z_odd ~ Z0 * sqrt((1 - k)/(1 + k))
 * where k is the coupling coefficient.
 * ============================================================================ */

/**
 * Compute odd-mode impedance for edge-coupled microstrip.
 * Uses Jansen/Kirschning approximations.
 *
 * @param w Trace width (um)
 * @param h Dielectric height (um)
 * @param s Edge-to-edge spacing (um)
 * @param er Dielectric constant
 * @return Z_odd in Ohms
 */
double si_odd_mode_z0(double w, double h, double s, double er);

/**
 * Compute even-mode impedance for edge-coupled microstrip.
 * @param w Trace width (um)
 * @param h Dielectric height (um)
 * @param s Edge-to-edge spacing (um)
 * @param er Dielectric constant
 * @return Z_even in Ohms
 */
double si_even_mode_z0(double w, double h, double s, double er);

/**
 * Compute differential impedance: Z_diff = 2 * Z_odd
 * @param z_odd Odd-mode impedance (Ohms)
 * @return Differential impedance (Ohms)
 */
double si_differential_z0(double z_odd);

/**
 * Compute common-mode impedance: Z_comm = Z_even / 2
 * @param z_even Even-mode impedance (Ohms)
 * @return Common-mode impedance (Ohms)
 */
double si_common_mode_z0(double z_even);

/* ============================================================================
 * L3: Frequency-Dependent Loss Modeling
 *
 * Total loss = conductor loss + dielectric loss + radiation loss
 * Conductor loss (skin effect): alpha_c ~ sqrt(f)
 * Dielectric loss: alpha_d ~ f * tan(d)
 *
 * For practical microstrip at high frequency, dielectric loss dominates.
 * ============================================================================ */

/**
 * Compute conductor loss (skin effect) for a microstrip.
 * Uses Wheeler's incremental inductance rule.
 *
 * @param w Trace width (um)
 * @param h Dielectric height (um)
 * @param t Trace thickness (um)
 * @param er Dielectric constant
 * @param sigma Conductivity (S/m)
 * @param z0 Characteristic impedance (Ohms)
 * @param freq_hz Frequency (Hz)
 * @return Alpha_c in dB/m
 */
double si_conductor_loss_microstrip(double w, double h, double t, double er,
                                     double sigma, double z0, double freq_hz);

/**
 * Compute dielectric loss.
 * alpha_d = (pi / lambda0) * er/sqrt(er_eff) * (er_eff-1)/(er-1) * tan_d
 *
 * @param er Dielectric constant
 * @param er_eff Effective dielectric constant
 * @param tan_d Loss tangent
 * @param freq_hz Frequency (Hz)
 * @return Alpha_d in dB/m
 */
double si_dielectric_loss(double er, double er_eff, double tan_d, double freq_hz);

/**
 * Compute total insertion loss including roughness penalty.
 *
 * @param geom Transmission line geometry
 * @param length_m Trace length (m)
 * @param freq_hz Frequency (Hz)
 * @return Insertion loss in dB (negative value)
 */
double si_insertion_loss(const si_tl_geometry_t *geom, double length_m,
                          double freq_hz);

/* ============================================================================
 * L3: Time-Domain Reflectometry (TDR)
 *
 * Knowledge point: TDR sends a fast step into a transmission line and
 * measures the reflected voltage. The impedance profile along the line
 * can be reconstructed from the reflection coefficient time series.
 * Z(t) = Z0 * (1 + Vreflected/Vincident) / (1 - Vreflected/Vincident)
 * ============================================================================ */

typedef struct {
    int num_samples;               /**< Number of TDR measurement points */
    double *time_ps;               /**< Time axis (ps) */
    double *voltage_reflected;     /**< Reflected voltage (V) */
    double *impedance_profile;     /**< Reconstructed Z(t) profile (Ohms) */
    double v_incident;             /**< Incident voltage step (V) */
    double z0_reference;           /**< Reference impedance (Ohms) */
} si_tdr_profile_t;

/**
 * Compute impedance profile from TDR reflected voltage waveform.
 * Z(t) = Z0 * (V_inc + V_ref(t)) / (V_inc - V_ref(t))
 *
 * @param tdr TDR profile structure (time and voltage filled by caller)
 * @return 0 on success, -1 on invalid input
 */
int si_tdr_impedance_profile(si_tdr_profile_t *tdr);

/**
 * Locate impedance discontinuities in a TDR profile.
 * Detects transitions where dZ/dt exceeds a threshold.
 *
 * @param tdr TDR profile with computed impedance
 * @param threshold_ohms_per_ps Threshold impedance slope (Ohms/ps)
 * @param positions_ps Output: discontinuity positions (ps)
 * @param max_discontinuities Max number of discontinuities to report
 * @return Number of discontinuities found
 */
int si_tdr_find_discontinuities(const si_tdr_profile_t *tdr,
                                 double threshold_ohms_per_ps,
                                 double *positions_ps, int max_discontinuities);

/* ============================================================================
 * L3: Telegrapher's Equations — Full Solution
 *
 * V(z) = V0+ * exp(-gamma*z) + V0- * exp(+gamma*z)
 * I(z) = (V0+/Z0) * exp(-gamma*z) - (V0-/Z0) * exp(+gamma*z)
 *
 * At load (z=l): V(l)/I(l) = ZL (boundary condition gives V0-/V0+)
 * ============================================================================ */

typedef struct {
    double complex v_forward;      /**< Forward wave amplitude V0+ (V) */
    double complex v_backward;     /**< Backward wave amplitude V0- (V) */
    double complex z_source;       /**< Source impedance (Ohms) */
    double complex z_load;         /**< Load impedance (Ohms) */
    double complex z0;             /**< Characteristic impedance (Ohms) */
    double complex gamma;          /**< Propagation constant (m^{-1}) */
    double length_m;               /**< Line length (m) */
} si_tl_solution_t;

/**
 * Compute the voltage and current at any point z along a terminated TL.
 * V(z) = V0+*exp(-gamma*z) + V0-*exp(+gamma*z)
 *
 * @param sol TL solution parameters (must have v_forward, v_backward, gamma)
 * @param z_m Distance from source end (m), 0 <= z <= length
 * @param v_out Output: complex voltage at position z
 * @param i_out Output: complex current at position z
 */
void si_tl_voltage_current_at(const si_tl_solution_t *sol, double z_m,
                               double complex *v_out, double complex *i_out);

/**
 * Compute the input impedance at distance l from the load.
 * Z_in(l) = Z0 * (ZL + Z0*tanh(gamma*l)) / (Z0 + ZL*tanh(gamma*l))
 *
 * @param z0 Characteristic impedance (Ohms)
 * @param zl Load impedance (Ohms)
 * @param gamma Propagation constant
 * @param length_m Distance from load (m)
 * @return Input impedance (Ohms, complex)
 */
double complex si_input_impedance(double complex z0, double complex zl,
                                   double complex gamma, double length_m);

/**
 * Compute the transfer function of a terminated transmission line.
 * H(jw) = V_load / V_source
 *
 * @param sol TL solution parameters
 * @param freq_hz Frequency (Hz)
 * @return Complex transfer function
 */
double complex si_tl_transfer_function(const si_tl_solution_t *sol,
                                        double freq_hz);

/* ============================================================================
 * L4: Time-Domain Step Response of Transmission Lines
 *
 * Knowledge point: A step edge propagating down a mismatched TL reflects
 * at discontinuities. The lattice diagram (bounce diagram) tracks all
 * reflections. For a lossless line with mismatched terminations, the
 * steady state may have large overshoot/undershoot.
 * ============================================================================ */

typedef struct {
    double *time_ns;               /**< Time axis (ns) */
    double *voltage_source;        /**< Voltage at source end (V) */
    double *voltage_load;          /**< Voltage at load end (V) */
    int num_bounces;               /**< Number of reflections computed */
    int num_samples;               /**< Number of time points */
    double td_ns;                  /**< One-way delay (ns) */
    double gamma_s;                /**< Source reflection coefficient */
    double gamma_l;                /**< Load reflection coefficient */
    double v_initial;              /**< Initial voltage step launched (V) */
} si_lattice_diagram_t;

/**
 * Compute the step response (lattice diagram) for a lossless TL.
 * Tracks multiple bounces until the voltage settles within tolerance.
 *
 * @param z0 Characteristic impedance (Ohms)
 * @param zs Source impedance (Ohms)
 * @param zl Load impedance (Ohms)
 * @param td_ns One-way delay (ns)
 * @param v_source Source voltage step (V)
 * @param risetime_ns Rise time (ns)
 * @param num_bounces Number of bounces to compute
 * @param lattice Output: lattice diagram result (caller allocates arrays)
 * @return 0 on success
 */
int si_step_response_lattice(double z0, double zs, double zl,
                              double td_ns, double v_source,
                              double risetime_ns, int num_bounces,
                              si_lattice_diagram_t *lattice);

/* ============================================================================
 * L6: ISI (Inter-Symbol Interference) Pulse Response
 *
 * Knowledge point: A single bit pulse traveling through a bandlimited
 * channel spreads into adjacent bit intervals causing ISI.
 * The impulse response h(t) of the channel determines the ISI pattern.
 * For a first-order RC channel: h(t) = (1/tau)*exp(-t/tau) for t >= 0.
 * ============================================================================ */

/**
 * Computes the pulse response of a lossy transmission line to a rectangular
 * pulse. Uses convolution of step responses.
 *
 * @param geom TL geometry
 * @param length_m Length (m)
 * @param pulse_width_ps Pulse width (ps)
 * @param time_ps Output time array (caller allocated, n samples)
 * @param response_v Output response voltage
 * @param n Number of time samples
 * @return 0 on success
 */
int si_pulse_response(const si_tl_geometry_t *geom, double length_m,
                       double pulse_width_ps, double *time_ps,
                       double *response_v, int n);

#endif /* SI_TRANSMISSION_H */
