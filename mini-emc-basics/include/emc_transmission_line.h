/*
 * emc_transmission_line.h - Transmission Line Theory for EMC/SI (L3-L4)
 *
 * Transmission line analysis for signal integrity and EMC:
 *   - Telegrapher equations and RLCG parameters
 *   - Characteristic impedance and propagation constant
 *   - Reflection coefficient and VSWR
 *   - Time-Domain Reflectometry (TDR) principles
 *   - Termination strategies (series, parallel, Thevenin, AC)
 *   - Differential pair impedance
 *   - Lossy transmission line effects (skin effect, dielectric loss)
 *   - Eye diagram metrics for signal integrity
 *
 * Course: Stanford EE247 / Illinois ECE 451 / Georgia Tech ECE 6350
 * Textbook: Paul (2006) Ch.9; Johnson & Graham "High-Speed Digital Design" Ch.4
 *           Bogatin "Signal and Power Integrity Simplified" Ch.7-9
 */
#ifndef EMC_TRANSMISSION_LINE_H
#define EMC_TRANSMISSION_LINE_H

#include "emc_basics.h"

/* ===================================================================
 * L1: Transmission Line Type Definitions
 * =================================================================== */

typedef enum {
    EMC_TL_TYPE_MICROSTRIP        = 0,
    EMC_TL_TYPE_STRIPLINE         = 1,
    EMC_TL_TYPE_COPLANAR_WAVEGUIDE = 2,
    EMC_TL_TYPE_TWISTED_PAIR      = 3,
    EMC_TL_TYPE_COAXIAL           = 4
} emc_tl_type_t;

typedef enum {
    EMC_TL_TERMINATION_NONE        = 0,
    EMC_TL_TERMINATION_SERIES      = 1,
    EMC_TL_TERMINATION_PARALLEL    = 2,
    EMC_TL_TERMINATION_THEVENIN    = 3,
    EMC_TL_TERMINATION_AC          = 4
} emc_tl_termination_t;

/** RLCG parameters per unit length */
typedef struct {
    double resistance;     /* R (Ohm/m) */
    double inductance;     /* L (H/m) */
    double capacitance;    /* C (F/m) */
    double conductance;    /* G (S/m), dielectric loss */
} emc_tl_rlcg_t;

/** Complete transmission line description */
typedef struct {
    emc_tl_type_t    type;
    emc_tl_rlcg_t    rlcg;
    double           characteristic_impedance; /* Z0 (Ohm) */
    emc_length_t     length;                   /* Physical length (m) */
    double           propagation_velocity;     /* v_p (m/s) */
    emc_frequency_t  frequency;                /* Analysis frequency (Hz) */
    emc_impedance_t  source_impedance;
    emc_impedance_t  load_impedance;
    emc_tl_termination_t source_termination;
    emc_tl_termination_t load_termination;
} emc_transmission_line_t;

/* ===================================================================
 * L3: Characteristic Impedance Formulas
 * =================================================================== */

/**
 * Compute microstrip characteristic impedance.
 *
 * IPC-2141 formula:
 * For w/h <= 1:
 *   Z0 = (60/sqrt(er_eff)) * ln(8*h/w + w/(4*h))
 * For w/h > 1:
 *   Z0 = (120*pi/sqrt(er_eff)) / (w/h + 1.393 + 0.667*ln(w/h + 1.444))
 *
 * Effective dielectric constant:
 *   er_eff = (er+1)/2 + (er-1)/2 * 1/sqrt(1+12*h/w)
 *
 * @param er   substrate dielectric constant (FR4 ~ 4.5)
 * @param h    substrate height (m)
 * @param w    trace width (m)
 * @param t    copper thickness (m)
 * @return  characteristic impedance (Ohm)
 */
emc_impedance_t emc_microstrip_z0(double er, double h, double w, double t);

/**
 * Compute stripline characteristic impedance.
 *
 * Symmetric stripline:
 *   Z0 = (60/sqrt(er)) * ln(4*h / (0.67*pi*w*(0.8 + t/w)))
 * where h = total height between planes (cavity height)
 *
 * @param er   substrate dielectric constant
 * @param h    cavity height (m), distance between reference planes
 * @param w    trace width (m)
 * @param t    copper thickness (m)
 * @return  characteristic impedance (Ohm)
 */
emc_impedance_t emc_stripline_z0(double er, double h, double w, double t);

/**
 * Compute edge-coupled differential pair impedance.
 *
 * Z_diff = 2 * Z0_odd, where Z0_odd is the odd-mode impedance.
 * Simplified: Z_diff ? 2*Z0 * (1 - 0.48*exp(-0.96*s/h))
 *
 * where s = edge-to-edge spacing, h = substrate height
 *
 * @param z0_single   single-ended characteristic impedance (Ohm)
 * @param s            trace spacing edge-to-edge (m)
 * @param h            substrate height (m)
 * @return  differential impedance (Ohm)
 */
emc_impedance_t emc_differential_z0(emc_impedance_t z0_single,
                                      double s, double h);

/**
 * Compute twisted-pair characteristic impedance.
 *
 * Z0 ? (120/sqrt(er)) * arccosh(D/d)
 * where D = center-to-center spacing, d = wire diameter
 *
 * @param er   insulation dielectric constant (PVC ~ 3.5, PE ~ 2.3)
 * @param d    wire diameter (m)
 * @param D    center-to-center spacing (m), typically 2d to 3d
 * @return  characteristic impedance (Ohm)
 */
emc_impedance_t emc_twisted_pair_z0(double er, double d, double D);

/* ===================================================================
 * L3: Propagation Constant and Wave Parameters
 * =================================================================== */

/**
 * Compute the propagation constant gamma = alpha + j*beta.
 *
 * gamma = sqrt((R + j*omega*L) * (G + j*omega*C))
 *
 * @param tl      transmission line parameters
 * @param alpha   output: attenuation constant (Np/m), NULL to skip
 * @param beta    output: phase constant (rad/m), NULL to skip
 */
void emc_tl_propagation_constant(const emc_transmission_line_t *tl,
                                  double *alpha, double *beta);

/**
 * Compute wavelength on a transmission line.
 * lambda_tl = v_p / f = 2*pi / beta
 *
 * @param tl   transmission line
 * @return  wavelength on TL (m)
 */
emc_length_t emc_tl_wavelength(const emc_transmission_line_t *tl);

/**
 * Compute electrical length of a transmission line in degrees at frequency f.
 * theta = beta * length * 180/pi = 360 * length / lambda_tl
 *
 * @param tl   transmission line
 * @return  electrical length (degrees)
 */
double emc_tl_electrical_length_deg(const emc_transmission_line_t *tl);

/**
 * Compute propagation delay of a transmission line.
 * t_pd = length / v_p = length * sqrt(L*C)  (lossless)
 *
 * @param tl   transmission line
 * @return  propagation delay (s)
 */
emc_time_t emc_tl_propagation_delay(const emc_transmission_line_t *tl);

/* ===================================================================
 * L3: Reflection Coefficient and VSWR
 * =================================================================== */

/**
 * Compute the voltage reflection coefficient at the load.
 * Gamma_L = (Z_L - Z0) / (Z_L + Z0)
 *
 * Returns a complex number: real part + j*imaginary part.
 *
 * @param z_load   load impedance (Ohm)
 * @param z0       characteristic impedance (Ohm)
 * @param gamma_re output: real part of Gamma_L
 * @param gamma_im output: imaginary part of Gamma_L
 */
void emc_reflection_coefficient(emc_impedance_t z_load, emc_impedance_t z0,
                                 double *gamma_re, double *gamma_im);

/**
 * Compute the magnitude of the reflection coefficient.
 * |Gamma| = |(Z_L - Z0) / (Z_L + Z0)|
 */
double emc_reflection_magnitude(emc_impedance_t z_load, emc_impedance_t z0);

/**
 * Compute VSWR from reflection coefficient magnitude.
 * VSWR = (1 + |Gamma|) / (1 - |Gamma|)
 *
 * Perfect match: VSWR = 1
 * Open/short: VSWR ? infinity
 * Acceptable: VSWR < 2 (|Gamma| < 1/3, return loss > 10 dB)
 */
double emc_vswr(double gamma_magnitude);

/**
 * Compute return loss from reflection coefficient.
 * RL_dB = -20*log10(|Gamma|)
 *
 * Positive return loss = good (less reflection).
 */
emc_db_t emc_return_loss_db(double gamma_magnitude);

/**
 * Compute return loss from impedances directly.
 * RL_dB = -20*log10(|(Z_load - Z0)/(Z_load + Z0)|)
 */
emc_db_t emc_return_loss_from_impedance(emc_impedance_t z_load,
                                          emc_impedance_t z0);

/**
 * Compute mismatch loss (power lost due to reflection).
 * ML_dB = -10*log10(1 - |Gamma|^2)
 */
emc_db_t emc_mismatch_loss_db(double gamma_magnitude);

/* ===================================================================
 * L4: Input Impedance of Terminated Transmission Line
 * =================================================================== */

/**
 * Compute input impedance of a terminated lossless transmission line.
 * Z_in = Z0 * (Z_L + j*Z0*tan(beta*l)) / (Z0 + j*Z_L*tan(beta*l))
 *
 * Special cases:
 *   l = lambda/4: Z_in = Z0^2 / Z_L  (quarter-wave transformer)
 *   l = lambda/2: Z_in = Z_L        (half-wave repeater)
 *
 * @param z0       characteristic impedance (Ohm)
 * @param z_load   load impedance magnitude (Ohm)
 * @param beta_l   electrical length beta*l (radians)
 * @param z_in_re  output: real part of Z_in
 * @param z_in_im  output: imaginary part of Z_in
 */
void emc_tl_input_impedance(emc_impedance_t z0, emc_impedance_t z_load,
                              double beta_l,
                              double *z_in_re, double *z_in_im);

/**
 * Compute the impedance transformation ratio of a quarter-wave transformer.
 * Z0_transformer = sqrt(Z_source * Z_load)
 *
 * @param z_source   source impedance to match (Ohm)
 * @param z_load     load impedance to match (Ohm)
 * @return  required quarter-wave transformer Z0 (Ohm)
 */
emc_impedance_t emc_quarter_wave_transformer_z0(emc_impedance_t z_source,
                                                  emc_impedance_t z_load);

/* ===================================================================
 * L5: Time-Domain Reflectometry (TDR)
 * =================================================================== */

/**
 * TDR measurement parameters.
 */
typedef struct {
    emc_voltage_t  source_amplitude;  /* Step amplitude (V) */
    emc_time_t     rise_time;         /* Step rise time (s) */
    emc_impedance_t source_impedance;  /* TDR source Z (Ohm), typically 50 */
    emc_time_t     measurement_window; /* Total measurement time (s) */
    double          sampling_rate;     /* Samples per second */
} emc_tdr_config_t;

/**
 * Compute the reflection coefficient from TDR voltage measurement.
 * Gamma = (V_measured - V_incident) / V_incident
 *
 * V_incident = V_source * Z0 / (Z_source + Z0)
 *
 * @param v_measured    measured voltage at TDR (V)
 * @param v_source      TDR step amplitude (V)
 * @param z0            system characteristic impedance (Ohm)
 * @param z_source      TDR source impedance (Ohm)
 * @return  reflection coefficient (linear)
 */
double emc_tdr_reflection_from_voltage(emc_voltage_t v_measured,
                                        emc_voltage_t v_source,
                                        emc_impedance_t z0,
                                        emc_impedance_t z_source);

/**
 * Compute impedance from TDR reflection measurement.
 * Z = Z0 * (1 + Gamma) / (1 - Gamma)
 *
 * @param gamma    reflection coefficient (linear, -1 to +1)
 * @param z0       characteristic impedance (Ohm)
 * @return  impedance (Ohm)
 */
emc_impedance_t emc_tdr_impedance_from_gamma(double gamma,
                                               emc_impedance_t z0);

/**
 * Compute distance to fault from TDR round-trip time.
 * d = v_p * t / 2
 * where v_p is the propagation velocity and t is the round-trip time.
 *
 * @param v_prop       propagation velocity (m/s), typ 0.15-0.2 m/ns for FR4
 * @param round_trip_time time from step to reflected edge (s)
 * @return  distance to impedance discontinuity (m)
 */
emc_length_t emc_tdr_distance_to_fault(double v_prop, emc_time_t round_trip_time);

/* ===================================================================
 * L5: Termination Design
 * =================================================================== */

/**
 * Compute optimal parallel termination resistor value.
 * R_term = Z0 (for a simple parallel termination at load)
 */
emc_impedance_t emc_parallel_termination_r(emc_impedance_t z0);

/**
 * Compute optimal series termination resistor value.
 * R_series = Z0 - R_driver
 * where R_driver is the output impedance of the driver.
 *
 * Johnson & Graham "High-Speed Digital Design" ?4.3
 */
emc_impedance_t emc_series_termination_r(emc_impedance_t z0,
                                          emc_impedance_t r_driver);

/**
 * Compute Thevenin termination resistor values.
 * R1 || R2 = Z0  (parallel equivalent equals Z0)
 * R1/(R1+R2) = V_term / Vcc  (voltage divider sets termination voltage)
 *
 * @param z0      target termination impedance (Ohm)
 * @param vcc     supply voltage (V)
 * @param v_term  desired termination voltage (V), typ Vcc/2
 * @param r1_out  output: R1 (to Vcc) value (Ohm)
 * @param r2_out  output: R2 (to GND) value (Ohm)
 */
void emc_thevenin_termination(emc_impedance_t z0,
                               emc_voltage_t vcc, emc_voltage_t v_term,
                               double *r1_out, double *r2_out);

/**
 * Compute AC termination values.
 * R_ac = Z0  (resistor in series with capacitor to GND)
 * C_ac > 4 * (t_rise / Z0)  (capacitor large enough to look like short at edge freq)
 *
 * @param z0        characteristic impedance (Ohm)
 * @param tr        rise time (s)
 * @param r_ac_out  output: AC termination resistor (Ohm)
 * @param c_ac_out  output: AC termination capacitor (F)
 */
void emc_ac_termination(emc_impedance_t z0, emc_time_t tr,
                         double *r_ac_out, double *c_ac_out);

/* ===================================================================
 * L5: Signal Integrity Timing and Eye Diagrams
 * =================================================================== */

/**
 * Compute the maximum unterminated stub length (critical length rule).
 * L_critical = tr / (2 * t_pd) = tr * v_p / 2
 *
 * If a stub is longer than L_critical, it must be terminated.
 * This is the "1/6 rise time" rule in distance terms.
 *
 * @param tr        signal rise time (s)
 * @param v_prop    propagation velocity (m/s)
 * @return  critical length (m)
 */
emc_length_t emc_critical_stub_length(emc_time_t tr, double v_prop);

/**
 * Compute inter-symbol interference (ISI) voltage margin loss.
 * For a single reflection:
 *   V_margin_loss = V_swing * |Gamma| * (1 - exp(-2*td/tr))
 *
 * where td = one-way delay, tr = rise time.
 *
 * @param v_swing     signal swing voltage (V)
 * @param gamma_mag   reflection coefficient magnitude
 * @param td          one-way propagation delay (s)
 * @param tr          rise time (s)
 * @return  voltage margin loss (V)
 */
emc_voltage_t emc_isi_voltage_margin_loss(emc_voltage_t v_swing,
                                            double gamma_mag,
                                            emc_time_t td, emc_time_t tr);

/**
 * Compute eye height at receiver considering reflections.
 *
 * Eye_height = V_swing * (1 - ISI_loss_fraction) - noise_margin
 *
 * Johnson & Graham "High-Speed Digital Design" ?1.4
 *
 * @param v_swing              signal swing at driver (V)
 * @param attenuation_factor   line attenuation (0-1)
 * @param reflection_factor    worst-case reflection contribution (0-1)
 * @param noise_rms            RMS noise at receiver (V)
 * @return  eye opening voltage (V)
 */
emc_voltage_t emc_eye_height(emc_voltage_t v_swing,
                               double attenuation_factor,
                               double reflection_factor,
                               emc_voltage_t noise_rms);

/**
 * Compute maximum bit rate for a given channel bandwidth.
 * Simple RC model: f_max ? 0.35 / tr
 * NRZ signaling: R_max ? 0.5 / tr  (need tr < ~0.35 * bit_period)
 *
 * @param bandwidth_hz   channel bandwidth (Hz)
 * @return  maximum NRZ data rate (bps)
 */
double emc_max_data_rate_nrz(emc_frequency_t bandwidth_hz);

#endif /* EMC_TRANSMISSION_LINE_H */