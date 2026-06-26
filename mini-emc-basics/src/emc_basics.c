/*
 * emc_basics.c - Core EMC Functions Implementation (L1-L2)
 *
 * Implements fundamental EMC computations:
 *   - Decibel mathematics (dB/dBm/dBuV/dBuA conversions)
 *   - Wavelength and field region determination
 *   - Digital signal spectrum analysis (trapezoidal waveform)
 *   - Bandwidth estimation rules
 *   - Common impedance coupling
 *   - Antenna factor and crosstalk basics
 *
 * Textbook: Paul (2006) Ch.1-3; Ott (2009) Ch.1-2
 */
#include "emc_basics.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ===================================================================
 * L1: Decibel Mathematics
 * =================================================================== */

emc_db_t emc_db_power_ratio(double p1, double p2)
{
    if (p1 <= 0.0 || p2 <= 0.0) return 0.0;
    return 10.0 * log10(p1 / p2);
}

emc_db_t emc_db_amplitude_ratio(double a1, double a2)
{
    if (a1 <= 0.0 || a2 <= 0.0) return 0.0;
    return 20.0 * log10(a1 / a2);
}

double emc_db_to_linear_power(emc_db_t db)
{
    return pow(10.0, db / 10.0);
}

double emc_db_to_linear_amplitude(emc_db_t db)
{
    return pow(10.0, db / 20.0);
}

emc_db_t emc_watts_to_dbm(emc_power_t p_watts)
{
    if (p_watts <= 0.0) return -200.0;  /* Below noise floor */
    return 10.0 * log10(p_watts / 1e-3);
}

emc_power_t emc_dbm_to_watts(emc_db_t dbm)
{
    return 0.001 * pow(10.0, dbm / 10.0);
}

emc_db_t emc_voltage_to_dbuv(emc_voltage_t v)
{
    if (v <= 0.0) return -200.0;
    return 20.0 * log10(v / 1e-6);
}

emc_voltage_t emc_dbuv_to_voltage(emc_db_t dbuv)
{
    return 1e-6 * pow(10.0, dbuv / 20.0);
}

emc_db_t emc_current_to_dbua(emc_current_t i)
{
    if (i <= 0.0) return -200.0;
    return 20.0 * log10(i / 1e-6);
}

emc_current_t emc_dbua_to_current(emc_db_t dbua)
{
    return 1e-6 * pow(10.0, dbua / 20.0);
}

emc_db_t emc_field_to_dbuv_per_m(emc_field_e_t e)
{
    if (e <= 0.0) return -200.0;
    return 20.0 * log10(e / 1e-6);
}

emc_field_e_t emc_dbuv_per_m_to_field(emc_db_t dbuv_m)
{
    return 1e-6 * pow(10.0, dbuv_m / 20.0);
}

/*
 * dBm to dBuV conversion across impedance Z.
 * P(dBm) = V^2/(8*Z) referenced to 1mW gives:
 * V(dBuV) = P(dBm) + 10*log10(Z) + 90
 *
 * Derivation:
 *   dBm = 10*log10(P/1e-3), P = V^2/Z
 *   dBuV = 20*log10(V/1e-6)
 *   dBuV = dBm + 10*log10(Z) + 90
 *
 * Paul (2006) ?2.5.2
 */
emc_db_t emc_dbm_to_dbuv(emc_db_t dbm, emc_impedance_t z)
{
    if (z <= 0.0) return -200.0;
    return dbm + 10.0 * log10(z) + 90.0;
}

emc_db_t emc_dbuv_to_dbm(emc_db_t dbuv, emc_impedance_t z)
{
    if (z <= 0.0) return -200.0;
    return dbuv - 10.0 * log10(z) - 90.0;
}

/* ===================================================================
 * L1: Wavelength and Field Region Calculations
 * =================================================================== */

emc_length_t emc_wavelength(emc_frequency_t f)
{
    if (f <= 0.0) return 0.0;
    return EMC_SPEED_OF_LIGHT / f;
}

emc_frequency_t emc_frequency_from_wavelength(emc_length_t lambda)
{
    if (lambda <= 0.0) return 0.0;
    return EMC_SPEED_OF_LIGHT / lambda;
}

/*
 * Reactive near-field boundary: r = lambda / (2*pi)
 * Inside this region, E and H fields are out of phase and
 * field impedance deviates significantly from 377 Ohm.
 * Paul (2006) ?4.1.3
 */
emc_length_t emc_reactive_near_field_boundary(emc_frequency_t f)
{
    double lambda = emc_wavelength(f);
    if (lambda <= 0.0) return 0.0;
    return lambda / (2.0 * M_PI);
}

/*
 * Far-field (Fraunhofer) boundary: r = 2 * D^2 / lambda
 * where D is the maximum antenna dimension.
 *
 * Three conditions for far field:
 * 1. r > 2*D^2/lambda
 * 2. r >> D
 * 3. r >> lambda
 *
 * For D < lambda/2, use r = lambda/(2*pi) as minimum.
 */
emc_length_t emc_far_field_boundary(emc_frequency_t f, emc_length_t d_max)
{
    double lambda = emc_wavelength(f);
    double r_far;
    if (lambda <= 0.0) return 0.0;
    r_far = 2.0 * d_max * d_max / lambda;
    /* For small sources, at least one wavelength away */
    if (r_far < lambda) r_far = lambda;
    return r_far;
}

emc_field_region_t emc_determine_field_region(emc_frequency_t f,
                                               emc_length_t r,
                                               emc_length_t d_max)
{
    double r_reactive, r_far;
    if (f <= 0.0 || r <= 0.0) return EMC_FIELD_REGION_FAR;
    r_reactive = emc_reactive_near_field_boundary(f);
    r_far = emc_far_field_boundary(f, d_max);
    if (r < r_reactive) return EMC_FIELD_REGION_REACTIVE_NEAR;
    if (r < r_far)      return EMC_FIELD_REGION_RADIATING_NEAR;
    return EMC_FIELD_REGION_FAR;
}

/*
 * Wave impedance in the near field.
 *
 * For an electric (high-impedance) source:
 *   |Zw| / eta0 ? sqrt(1 + 1/(kr)^2 + 1/(kr)^4) / sqrt(1 + 1/(kr)^2)
 *
 * For a magnetic (low-impedance) source:
 *   |Zw| / eta0 ? sqrt(1 + 1/(kr)^2) / sqrt(1 + 1/(kr)^2 + 1/(kr)^4)
 *
 * where k = 2*pi/lambda is the wave number, r is distance.
 *
 * In the far field (kr >> 1): |Zw| ? eta0 = 377 Ohm for both types.
 * In the reactive near field (kr << 1):
 *   Electric source: |Zw| >> eta0 (high impedance, E-dominated)
 *   Magnetic source: |Zw| << eta0 (low impedance, H-dominated)
 *
 * Paul (2006) ?4.1.5
 */
emc_impedance_t emc_wave_impedance_near_field(emc_frequency_t f,
                                               emc_length_t r,
                                               int is_electric)
{
    double lambda, k, kr, kr2, kr4, num, den;
    if (f <= 0.0 || r <= 0.0) return EMC_ETA_0;
    lambda = emc_wavelength(f);
    if (lambda <= 0.0) return EMC_ETA_0;
    k = 2.0 * M_PI / lambda;
    kr = k * r;
    kr2 = kr * kr;
    kr4 = kr2 * kr2;

    if (is_electric) {
        num = sqrt(1.0 + 1.0/kr2 + 1.0/kr4);
        den = sqrt(1.0 + 1.0/kr2);
    } else {
        num = sqrt(1.0 + 1.0/kr2);
        den = sqrt(1.0 + 1.0/kr2 + 1.0/kr4);
    }
    if (den <= 0.0) return EMC_ETA_0;
    return EMC_ETA_0 * num / den;
}

/* ===================================================================
 * L2: Bandwidth Estimation Rules
 * =================================================================== */

/*
 * Bandwidth from rise time: BW = 0.35 / tr
 *
 * This is the -3dB bandwidth for a single-pole RC system.
 * Derived from: BW = 1/(2*pi*RC) and tr = 2.2*RC
 * Therefore: BW = 0.35 / tr
 *
 * Johnson & Graham (1993) "High-Speed Digital Design" Ch.1, Eq.1.1
 */
emc_frequency_t emc_bandwidth_from_rise_time_035(emc_time_t tr)
{
    if (tr <= 0.0) return 0.0;
    return 0.35 / tr;
}

/*
 * Conservative bandwidth estimate: BW = 0.5 / tr
 * Used for worst-case EMC analysis.
 * Johnson & Graham ?1.3
 */
emc_frequency_t emc_bandwidth_from_rise_time_05(emc_time_t tr)
{
    if (tr <= 0.0) return 0.0;
    return 0.5 / tr;
}

/*
 * Knee frequency: Fknee = 0.5 / tr
 *
 * Above Fknee, harmonic amplitudes roll off at -40 dB/decade
 * and can usually be ignored for EMC purposes.
 *
 * Johnson & Graham "High-Speed Digital Design" Ch.1
 * Paul (2006) ?3.2.2
 */
emc_frequency_t emc_knee_frequency(emc_time_t tr)
{
    return emc_bandwidth_from_rise_time_05(tr);
}

/*
 * Maximum harmonic to consider for EMC analysis.
 * N_max = floor(Fknee / Fclock)
 */
int emc_max_harmonic_index(emc_frequency_t f_clock, emc_frequency_t f_knee)
{
    if (f_clock <= 0.0) return 0;
    return (int)(f_knee / f_clock);
}

/* ===================================================================
 * L2: Fourier Spectrum of Trapezoidal Digital Signal
 * =================================================================== */

/*
 * Compute the n-th harmonic coefficient for a trapezoidal waveform.
 *
 * The trapezoidal waveform models a realistic digital clock with
 * finite rise/fall time tr. Its Fourier series is:
 *
 * x(t) = A0 + SUM_{n=1}^{inf} Cn * cos(2*pi*n*f0*t + phi_n)
 *
 * where (assuming symmetric, tr = tf):
 *
 * Cn = 2A * (tau/T) * sinc(n*pi*tau/T) * sinc(n*pi*tr/T)
 *
 * sinc(x) = sin(x)/x  (with sinc(0) = 1)
 *
 * A = amplitude, tau = pulse width, T = period
 *
 * Paul (2006) ?3.2.1 Eq.(3.12)
 */
void emc_trapezoidal_harmonic(const emc_digital_signal_t *sig,
                               int n,
                               double *cn_mag,
                               double *cn_phase)
{
    double T, tau, tr, A, arg1, arg2, sinc1, sinc2;
    if (!sig || n < 1) {
        if (cn_mag) *cn_mag = 0.0;
        if (cn_phase) *cn_phase = 0.0;
        return;
    }
    A = sig->amplitude;
    T = 1.0 / sig->clock_freq;
    tau = sig->pulse_width;
    tr = sig->rise_time;

    /* sinc(n*pi*tau/T) */
    arg1 = n * M_PI * tau / T;
    sinc1 = (fabs(arg1) < 1e-12) ? 1.0 : sin(arg1) / arg1;

    /* sinc(n*pi*tr/T) */
    arg2 = n * M_PI * tr / T;
    sinc2 = (fabs(arg2) < 1e-12) ? 1.0 : sin(arg2) / arg2;

    if (cn_mag) *cn_mag = fabs(2.0 * A * (tau / T) * sinc1 * sinc2);
    if (cn_phase) *cn_phase = (sinc1 * sinc2 >= 0) ? 0.0 : M_PI;
}

/*
 * Spectral envelope (bounding curve) for trapezoidal waveform.
 *
 * The envelope has three distinct regions:
 * 1. f < 1/(pi*tau): flat at 2*A*tau/T
 * 2. 1/(pi*tau) ? f ? 1/(pi*tr): -20 dB/decade roll-off
 * 3. f > 1/(pi*tr): -40 dB/decade roll-off
 *
 * The breakpoints are:
 * f1 = 1/(pi * tau)  (pulse-width breakpoint)
 * f2 = 1/(pi * tr)   (rise-time breakpoint)
 *
 * Paul (2006) ?3.2.1 Fig.3.2
 * Ott (2009) ?2.2
 */
double emc_trapezoidal_spectral_envelope(const emc_digital_signal_t *sig,
                                          emc_frequency_t freq)
{
    double A, T, tau, tr, f1, f2, envelope;
    if (!sig || freq <= 0.0) return 0.0;
    A = sig->amplitude;
    T = 1.0 / sig->clock_freq;
    tau = sig->pulse_width;
    tr = sig->rise_time;
    if (T <= 0.0 || tau <= 0.0 || tr <= 0.0) return 0.0;

    /* DC component */
    envelope = 2.0 * A * (tau / T);

    /* First breakpoint: pulse width effect */
    f1 = 1.0 / (M_PI * tau);
    /* Second breakpoint: rise time effect */
    f2 = 1.0 / (M_PI * tr);
    /* Ensure f1 < f2 for typical duty cycles */
    if (f1 > f2) { double tmp = f1; f1 = f2; f2 = tmp; }

    if (freq < f1) {
        /* Region 1: flat */
    } else if (freq < f2) {
        /* Region 2: -20 dB/decade */
        envelope = (2.0 * A) / (M_PI * freq * T);
    } else {
        /* Region 3: -40 dB/decade */
        envelope = (2.0 * A) / (M_PI * M_PI * freq * freq * tr * T);
    }
    return envelope;
}

emc_db_t emc_spectral_envelope_dbuv(const emc_digital_signal_t *sig,
                                     emc_frequency_t freq)
{
    double envelope_v;
    envelope_v = emc_trapezoidal_spectral_envelope(sig, freq);
    if (envelope_v <= 0.0) return -200.0;
    return emc_voltage_to_dbuv(envelope_v);
}

/* ===================================================================
 * L1-L2: Memory Management
 * =================================================================== */

emc_emission_spectrum_t *emc_spectrum_alloc(size_t num_points)
{
    emc_emission_spectrum_t *s;
    if (num_points == 0) return NULL;
    s = (emc_emission_spectrum_t *)malloc(sizeof(emc_emission_spectrum_t));
    if (!s) return NULL;
    s->points = (emc_spectrum_point_t *)calloc(num_points, sizeof(emc_spectrum_point_t));
    if (!s->points) { free(s); return NULL; }
    s->num_points = num_points;
    s->mode = EMC_EMISSION_RADIATED;
    s->f_start = 0.0;
    s->f_stop = 0.0;
    s->resolution_bw = 0.0;
    return s;
}

void emc_spectrum_free(emc_emission_spectrum_t *s)
{
    if (!s) return;
    free(s->points);
    free(s);
}

emc_digital_signal_t *emc_digital_signal_create(emc_frequency_t fclk,
                                                  emc_voltage_t amp,
                                                  emc_time_t tr,
                                                  emc_time_t duty)
{
    emc_digital_signal_t *sig;
    sig = (emc_digital_signal_t *)malloc(sizeof(emc_digital_signal_t));
    if (!sig) return NULL;
    sig->clock_freq = fclk;
    sig->amplitude = amp;
    sig->rise_time = tr;
    sig->fall_time = tr;  /* Assume symmetric */
    sig->duty_cycle = duty;
    sig->pulse_width = duty / fclk;
    sig->edge_model = EMC_EDGE_TRAPEZOIDAL;
    return sig;
}

void emc_digital_signal_free(emc_digital_signal_t *s)
{
    free(s);
}

/* ===================================================================
 * L2: Common Impedance Coupling
 * =================================================================== */

/*
 * V_noise = I_interferer * Z_common
 *
 * This is the fundamental equation for common-impedance coupling.
 * When two circuits share a return path, current from one circuit
 * creates a voltage drop across the shared impedance that appears
 * as noise in the other circuit.
 *
 * Paul (2006) ?3.1.1 Eq.(3.2)
 */
emc_voltage_t emc_common_impedance_noise(emc_current_t i_interferer,
                                          emc_impedance_t z_common)
{
    return i_interferer * z_common;
}

/*
 * Ground loop current driven by a potential difference.
 * I_loop = V_diff / (Z_source + Z_load + Z_ground)
 *
 * Ground potential differences arise from:
 * - Different ground rod potentials (earth resistance variation)
 * - Induced currents in ground conductors
 * - Return currents in power distribution
 *
 * Paul (2006) ?3.1.2
 */
emc_current_t emc_ground_loop_current(emc_voltage_t v_diff,
                                       emc_impedance_t z_source,
                                       emc_impedance_t z_load,
                                       emc_impedance_t z_ground)
{
    emc_impedance_t z_total;
    z_total = z_source + z_load + z_ground;
    if (z_total <= 0.0) return 0.0;
    return v_diff / z_total;
}

/*
 * Cable shield transfer impedance:
 * ZT = V_inner / I_outer  (Ohm/m)
 *
 * This quantifies how much of the shield outer surface current
 * couples to the inner conductor as voltage.
 *
 * For solid shields below the cutoff frequency:
 * ZT ? R_dc / sinh((1+j)*t/delta)  (diffusion model)
 *
 * For braided shields above ~100 kHz:
 * ZT ? R_dc + j*omega*L_transfer  (leakage inductance dominates)
 *
 * Paul (2006) ?8.2
 */
emc_impedance_t emc_transfer_impedance(emc_voltage_t v_inner,
                                        emc_current_t i_outer)
{
    if (fabs(i_outer) < 1e-12) return 0.0;
    return v_inner / i_outer;
}

/* ===================================================================
 * L2: Antenna Factor
 * =================================================================== */

/*
 * Antenna Factor for a half-wave dipole (G ~ 2.15 dBi):
 *
 * AF(dB/m) = 20*log10(f_MHz) - 29.77 - G_dBi
 *
 * For half-wave dipole: AF ? 20*log10(f_MHz) - 31.92
 *
 * Derivation from:
 * E = V_rec * AF
 * AF = E / V_rec = 9.73 / (lambda * sqrt(G))
 * Convert to dB: AF_dB = 20*log10(9.73) - 20*log10(lambda) - 10*log10(G)
 *              = 19.76 - 20*log10(300/f_MHz) - 10*log10(G)
 *              = 19.76 - 20*log10(300) + 20*log10(f_MHz) - 10*log10(G)
 *              = 19.76 - 49.54 + 20*log10(f_MHz) - G_dBi
 *              = 20*log10(f_MHz) - 29.78 - G_dBi
 *
 * Paul (2006) ?10.2.3
 */
emc_db_t emc_antenna_factor_db(emc_frequency_t f_mhz, double gain_dbi)
{
    if (f_mhz <= 0.0) return 0.0;
    return 20.0 * log10(f_mhz) - 29.77 - gain_dbi;
}

/* ===================================================================
 * L2: Crosstalk Basics
 * =================================================================== */

/*
 * Capacitive crosstalk coefficient:
 * K_C = C_m / (C_m + C_g)
 *
 * C_m = mutual capacitance between aggressor and victim
 * C_g = self-capacitance of victim to ground
 *
 * For typical PCB traces: K_C ? 0.05 - 0.2
 */
double emc_capacitive_crosstalk_coeff(double c_mutual, double c_self)
{
    double denom = c_mutual + c_self;
    if (denom <= 0.0) return 0.0;
    return c_mutual / denom;
}

/*
 * Inductive crosstalk coefficient:
 * K_L = L_m / L_s
 *
 * L_m = mutual inductance between aggressor and victim
 * L_s = self-inductance of victim
 *
 * For typical PCB traces: K_L ? 0.05 - 0.3
 */
double emc_inductive_crosstalk_coeff(double l_mutual, double l_self)
{
    if (l_self <= 0.0) return 0.0;
    return l_mutual / l_self;
}

/*
 * Near-End Crosstalk (NEXT) voltage for matched loads.
 *
 * V_NEXT = (1/4) * (K_C + K_L) * V_source
 *
 * For matched terminations, NEXT is independent of coupled length
 * for electrically long lines. Capacitive and inductive coupling
 * add constructively at the near end.
 *
 * Ott (2009) ?4.1
 */
emc_voltage_t emc_next_voltage(double k_c, double k_l, emc_voltage_t v_source)
{
    return 0.25 * (k_c + k_l) * v_source;
}

/*
 * Far-End Crosstalk (FEXT) voltage for matched loads.
 *
 * V_FEXT = (1/2) * (K_C - K_L) * V_source * (length / tr / v_prop)
 *
 * For homogeneous dielectric (stripline), K_C ? K_L and FEXT ? 0.
 * For inhomogeneous dielectric (microstrip), K_C ? K_L and FEXT is nonzero.
 *
 * FEXT increases with coupled length and decreases with shorter rise time.
 *
 * Ott (2009) ?4.2
 */
emc_voltage_t emc_fext_voltage(double k_c, double k_l,
                                emc_voltage_t v_source,
                                emc_length_t length,
                                emc_time_t tr,
                                double v_prop)
{
    double delta_k, scale;
    if (tr <= 0.0 || v_prop <= 0.0) return 0.0;
    delta_k = k_c - k_l;
    scale = length / (tr * v_prop);
    return 0.5 * delta_k * v_source * scale;
}