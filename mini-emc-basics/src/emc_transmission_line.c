/*
 * emc_transmission_line.c - Transmission Line Implementations (L3-L5)
 *
 * Implements transmission line analysis for EMC and signal integrity:
 *   - Characteristic impedance (microstrip, stripline, diff pair, twisted pair)
 *   - Propagation constant and wave parameters
 *   - Reflection coefficient, VSWR, return loss
 *   - Input impedance of terminated lines
 *   - TDR (Time-Domain Reflectometry)
 *   - Termination strategies
 *   - Signal integrity timing metrics
 *
 * Textbook: Paul (2006) Ch.9; Johnson & Graham Ch.4
 *           Bogatin "Signal and Power Integrity Simplified" Ch.7-9
 */
#include "emc_transmission_line.h"
#include <stdlib.h>
#include <math.h>

/* ===================================================================
 * L3: Characteristic Impedance Calculations
 * =================================================================== */

/*
 * Microstrip Z0 using IPC-2141 formula.
 *
 * Narrow trace (w/h <= 1):
 * Z0 = (60/sqrt(er_eff)) * ln(8*h/w + w/(4*h))
 *
 * Wide trace (w/h > 1):
 * Z0 = (120*pi/sqrt(er_eff)) / (w/h + 1.393 + 0.667*ln(w/h + 1.444))
 *
 * Effective dielectric constant:
 * er_eff = (er+1)/2 + (er-1)/2 * 1/sqrt(1 + 12*h/w)
 *
 * Reference: IPC-2141; Johnson & Graham ?4.1
 */
emc_impedance_t emc_microstrip_z0(double er, double h, double w, double t)
{
    double wh, er_eff, w_eff;
    if (h <= 0.0 || w <= 0.0) return 0.0;

    /* Correct width for trace thickness */
    w_eff = w;
    if (t > 0.0 && w/h < 1.0/(2.0*M_PI)) {
        w_eff = w + (t / M_PI) * (1.0 + log(2.0 * h / t));
    }

    wh = w_eff / h;
    er_eff = (er + 1.0) / 2.0 + (er - 1.0) / 2.0 * 1.0 / sqrt(1.0 + 12.0 * h / w_eff);

    if (wh <= 1.0) {
        return (60.0 / sqrt(er_eff)) * log(8.0 / wh + wh / 4.0);
    } else {
        return (120.0 * M_PI / sqrt(er_eff)) /
               (wh + 1.393 + 0.667 * log(wh + 1.444));
    }
}

/*
 * Stripline Z0 (symmetric).
 *
 * Z0 = (60/sqrt(er)) * ln(1.9*(2*h+t) / (0.8*w+t))
 *
 * Simplified: Z0 ? (60/sqrt(er)) * ln(4*h / (0.67*pi*w*(0.8+t/w)))
 *
 * For FR4 (er?4.5), a typical 50-ohm stripline has w/h ? 0.3-0.5.
 *
 * Johnson & Graham ?4.2
 */
emc_impedance_t emc_stripline_z0(double er, double h, double w, double t)
{
    double effective_h, ratio;
    if (er <= 0.0 || h <= 0.0 || w <= 0.0) return 0.0;

    /* For symmetric stripline, h is half the cavity height */
    effective_h = h;
    if (t > 0.0) {
        effective_h = h - t/2.0;
    }
    if (effective_h <= 0.0) return 0.0;

    ratio = (1.9 * (2.0*effective_h + t)) / (0.8*w + t);
    if (ratio <= 1.0) ratio = 1.001;
    return (60.0 / sqrt(er)) * log(ratio);
}

/*
 * Edge-coupled differential pair impedance.
 *
 * Odd-mode impedance determines Z_diff:
 * Z_diff = 2 * Z0_odd
 *
 * Simplified formula for loose coupling:
 * Z_diff ? 2 * Z0 * (1 - 0.48 * exp(-0.96 * s/h))
 *
 * where s = edge-to-edge spacing, h = substrate height.
 *
 * For tight coupling (s << h):
 * Z_diff ? 2 * Z0 * (1 - 0.48) ? 1.04 * Z0 (minimal, near single-ended)
 *
 * For loose coupling (s >> h):
 * Z_diff ? 2 * Z0
 *
 * Typical USB/HDMI diff pairs: Z_diff = 90-100 Ohm
 * Typical LVDS: Z_diff = 100 Ohm
 * Typical PCIe: Z_diff = 85-100 Ohm
 *
 * Johnson & Graham ?5.3
 */
emc_impedance_t emc_differential_z0(emc_impedance_t z0_single,
                                      double s, double h)
{
    double factor;
    if (h <= 0.0) return 2.0 * z0_single;
    factor = 1.0 - 0.48 * exp(-0.96 * s / h);
    return 2.0 * z0_single * factor;
}

/*
 * Twisted pair characteristic impedance.
 *
 * Z0 ? (120 / sqrt(er)) * arccosh(D/d)
 *
 * where D = center-to-center spacing, d = wire diameter.
 *
 * For PVC-insulated twisted pair (er?3.5, D/d?2):
 * Z0 ? (120/1.871) * arccosh(2) ? 64.1 * 1.317 ? 84 Ohm
 *
 * For PE-insulated twisted pair (er?2.3, D/d?2.5):
 * Z0 ? (120/1.517) * arccosh(2.5) ? 79.1 * 1.567 ? 124 Ohm
 *
 * Ethernet (Cat5/6): Z0 = 100 ? 15 Ohm
 */
emc_impedance_t emc_twisted_pair_z0(double er, double d, double D)
{
    if (er <= 0.0 || d <= 0.0 || D <= d) return 0.0;
    /* arccosh(x) = ln(x + sqrt(x*x - 1)) */
    double ratio = D / d;
    return (120.0 / sqrt(er)) * log(ratio + sqrt(ratio*ratio - 1.0));
}

/* ===================================================================
 * L3: Propagation Constant and Wave Parameters
 * =================================================================== */

/*
 * Propagation constant: gamma = alpha + j*beta
 * gamma = sqrt((R + j*w*L) * (G + j*w*C))
 *
 * Low-loss approximation (R << wL, G << wC):
 * alpha ? (R/(2*Z0)) + (G*Z0/2)
 * beta ? w * sqrt(L*C) = w / v_p
 *
 * Paul (2006) ?9.1.2
 */
void emc_tl_propagation_constant(const emc_transmission_line_t *tl,
                                  double *alpha, double *beta)
{
    double omega, r, l, c, g, z0;
    if (!tl) {
        if (alpha) *alpha = 0.0;
        if (beta) *beta = 0.0;
        return;
    }
    omega = 2.0 * M_PI * tl->frequency;
    r = tl->rlcg.resistance;
    l = tl->rlcg.inductance;
    c = tl->rlcg.capacitance;
    g = tl->rlcg.conductance;
    z0 = tl->characteristic_impedance;
    if (z0 <= 0.0) z0 = sqrt(l / c);  /* Lossless approximation */

    /* Low-loss approximation */
    if (alpha) {
        *alpha = r/(2.0*z0) + g*z0/2.0;  /* Np/m */
    }
    if (beta) {
        *beta = omega * sqrt(l * c);  /* rad/m */
    }
}

/*
 * Wavelength on a transmission line.
 * lambda_TL = v_p / f
 *
 * In FR4 microstrip (v_p ? 0.15 m/ns):
 * At 1 GHz: lambda ? 0.15 m = 15 cm
 * A quarter-wave stub is only 3.75 cm!
 */
emc_length_t emc_tl_wavelength(const emc_transmission_line_t *tl)
{
    if (!tl || tl->frequency <= 0.0 || tl->propagation_velocity <= 0.0)
        return 0.0;
    return tl->propagation_velocity / tl->frequency;
}

/*
 * Electrical length in degrees.
 * theta = beta * l = (2*pi/lambda) * l = 360? * l/lambda
 *
 * A trace is "electrically long" when theta > 30? (l > lambda/12)
 * A trace is "electrically short" when theta < 5? (l < lambda/72)
 */
double emc_tl_electrical_length_deg(const emc_transmission_line_t *tl)
{
    double lambda;
    if (!tl) return 0.0;
    lambda = emc_tl_wavelength(tl);
    if (lambda <= 0.0) return 0.0;
    return 360.0 * tl->length / lambda;
}

/*
 * Propagation delay: t_pd = l / v_p
 *
 * For FR4 microstrip: v_p ? 0.15 m/ns = 15 cm/ns
 * t_pd ? 6.7 ps/mm ? 67 ps/cm ? 170 ps/inch
 *
 * For FR4 stripline: v_p ? 0.142 m/ns
 * t_pd ? 7.0 ps/mm ? 178 ps/inch
 */
emc_time_t emc_tl_propagation_delay(const emc_transmission_line_t *tl)
{
    if (!tl || tl->propagation_velocity <= 0.0) return 0.0;
    return tl->length / tl->propagation_velocity;
}

/* ===================================================================
 * L3: Reflection Coefficient and VSWR
 * =================================================================== */

/*
 * Complex reflection coefficient at load.
 * Gamma = (Z_L - Z0) / (Z_L + Z0)
 *
 * For real Z_L:
 * Gamma = (R_L - Z0) / (R_L + Z0)  [purely real]
 * |Gamma| = |R_L - Z0| / (R_L + Z0)
 *
 * For complex Z_L = R_L + j*X_L:
 * Gamma_re = (R_L^2 - Z0^2 + X_L^2) / ((R_L+Z0)^2 + X_L^2)
 * Gamma_im = (2*Z0*X_L) / ((R_L+Z0)^2 + X_L^2)
 *
 * Paul (2006) ?9.1.3
 */
void emc_reflection_coefficient(emc_impedance_t z_load, emc_impedance_t z0,
                                 double *gamma_re, double *gamma_im)
{
    double denom;
    if (z0 <= 0.0) {
        if (gamma_re) *gamma_re = (z_load > 0.0) ? 1.0 : -1.0;
        if (gamma_im) *gamma_im = 0.0;
        return;
    }
    denom = z_load + z0;
    if (fabs(denom) < 1e-12) {
        if (gamma_re) *gamma_re = -1.0;  /* Short circuit */
        if (gamma_im) *gamma_im = 0.0;
        return;
    }
    /* Real Z_L case (most common in practice) */
    if (gamma_re) *gamma_re = (z_load - z0) / denom;
    if (gamma_im) *gamma_im = 0.0;  /* Real Z_L yields real Gamma */
}

double emc_reflection_magnitude(emc_impedance_t z_load, emc_impedance_t z0)
{
    double gamma_re, gamma_im;
    emc_reflection_coefficient(z_load, z0, &gamma_re, &gamma_im);
    return sqrt(gamma_re*gamma_re + gamma_im*gamma_im);
}

/*
 * VSWR = (1 + |Gamma|) / (1 - |Gamma|)
 *
 * |Gamma| = 0 (perfect match) ? VSWR = 1
 * |Gamma| = 0.333 (return loss 10 dB) ? VSWR = 2
 * |Gamma| = 0.5 (return loss 6 dB) ? VSWR = 3
 * |Gamma| = 1 (total reflection) ? VSWR ? infinity
 */
double emc_vswr(double gamma_magnitude)
{
    if (gamma_magnitude >= 1.0) return 1e9;  /* Total reflection */
    if (gamma_magnitude < 0.0) gamma_magnitude = fabs(gamma_magnitude);
    return (1.0 + gamma_magnitude) / (1.0 - gamma_magnitude);
}

/*
 * Return Loss: RL_dB = -20*log10(|Gamma|)
 *
 * RL > 0 means some energy returns (mismatch)
 * RL = infinite means perfect match (no reflection, |Gamma|=0)
 * RL = 0 means total reflection (|Gamma|=1, open/short)
 *
 * Good: RL > 20 dB (|Gamma| < 0.1)
 * Acceptable: RL > 10 dB (|Gamma| < 0.316)
 * Poor: RL < 6 dB (|Gamma| > 0.5)
 */
emc_db_t emc_return_loss_db(double gamma_magnitude)
{
    if (gamma_magnitude <= 1e-15) return 200.0;  /* Near-perfect match */
    if (gamma_magnitude >= 1.0) return 0.0;      /* Total reflection */
    return -20.0 * log10(gamma_magnitude);
}

emc_db_t emc_return_loss_from_impedance(emc_impedance_t z_load,
                                          emc_impedance_t z0)
{
    double gamma_mag = emc_reflection_magnitude(z_load, z0);
    return emc_return_loss_db(gamma_mag);
}

/*
 * Mismatch Loss (power lost due to reflection):
 * ML_dB = -10*log10(1 - |Gamma|^2)
 *
 * This is the power that does NOT reach the load because it is
 * reflected back toward the source.
 *
 * |Gamma|=0.1: ML ? 0.04 dB (negligible)
 * |Gamma|=0.316: ML ? 0.5 dB
 * |Gamma|=0.5: ML ? 1.25 dB
 * |Gamma|=0.707: ML ? 3 dB (half power!)
 */
emc_db_t emc_mismatch_loss_db(double gamma_magnitude)
{
    double reflected_power;
    if (gamma_magnitude >= 1.0) return 200.0;  /* All power reflected */
    reflected_power = 1.0 - gamma_magnitude * gamma_magnitude;
    if (reflected_power <= 1e-15) return 150.0;
    return -10.0 * log10(reflected_power);
}

/* ===================================================================
 * L4: Input Impedance of Terminated Line
 * =================================================================== */

/*
 * Z_in = Z0 * (Z_L + j*Z0*tan(beta*l)) / (Z0 + j*Z_L*tan(beta*l))
 *
 * Special cases:
 * beta*l = pi/2 (quarter-wave): Z_in = Z0^2 / Z_L
 * beta*l = pi (half-wave): Z_in = Z_L
 * Z_L = 0 (short): Z_in = j*Z0*tan(beta*l)
 * Z_L = infinity (open): Z_in = -j*Z0*cot(beta*l)
 *
 * Paul (2006) ?9.2.3
 */
void emc_tl_input_impedance(emc_impedance_t z0, emc_impedance_t z_load,
                              double beta_l,
                              double *z_in_re, double *z_in_im)
{
    double tan_bl, denom_re, denom_im, num_re, num_im;
    double denom_mag2;
    tan_bl = tan(beta_l);

    /* Numerator: Z_L + j*Z0*tan(beta*l) */
    num_re = z_load;
    num_im = z0 * tan_bl;

    /* Denominator: Z0 + j*Z_L*tan(beta*l) */
    denom_re = z0;
    denom_im = z_load * tan_bl;

    denom_mag2 = denom_re*denom_re + denom_im*denom_im;
    if (denom_mag2 <= 0.0) {
        if (z_in_re) *z_in_re = 0.0;
        if (z_in_im) *z_in_im = 0.0;
        return;
    }

    /* Z_in = Z0 * Num / Denom */
    if (z_in_re) *z_in_re = z0 * (num_re*denom_re + num_im*denom_im) / denom_mag2;
    if (z_in_im) *z_in_im = z0 * (num_im*denom_re - num_re*denom_im) / denom_mag2;
}

/*
 * Quarter-wave transformer: Z0_t = sqrt(Z_s * Z_L)
 *
 * At the quarter-wave frequency:
 * Z_in = Z0_t^2 / Z_L = Z_s  ? (matched!)
 *
 * Bandwidth of quarter-wave transformer is limited.
 * Fractional BW ? (4/pi) * |Gamma_max| * sqrt(Z_s/Z_L) / (1 - Z_s/Z_L)
 */
emc_impedance_t emc_quarter_wave_transformer_z0(emc_impedance_t z_source,
                                                  emc_impedance_t z_load)
{
    if (z_source <= 0.0 || z_load <= 0.0) return 0.0;
    return sqrt(z_source * z_load);
}

/* ===================================================================
 * L5: Time-Domain Reflectometry
 * =================================================================== */

/*
 * Compute reflection coefficient from TDR voltage.
 * The incident step voltage after source division:
 * V_incident = V_source * Z0 / (Z_source + Z0)
 *
 * At an impedance discontinuity:
 * V_reflected = Gamma * V_incident
 * V_measured = V_incident + V_reflected = V_incident * (1 + Gamma)
 *
 * Therefore: Gamma = (V_measured - V_incident) / V_incident
 *
 * Johnson & Graham ?6.4
 */
double emc_tdr_reflection_from_voltage(emc_voltage_t v_measured,
                                        emc_voltage_t v_source,
                                        emc_impedance_t z0,
                                        emc_impedance_t z_source)
{
    double v_incident;
    if ((z0 + z_source) <= 0.0) return 0.0;
    v_incident = v_source * z0 / (z0 + z_source);
    if (fabs(v_incident) < 1e-12) return 0.0;
    return (v_measured - v_incident) / v_incident;
}

/*
 * Compute impedance from reflection coefficient:
 * Z = Z0 * (1 + Gamma) / (1 - Gamma)
 *
 * From Gamma = (Z - Z0) / (Z + Z0), solve for Z:
 * Gamma*(Z+Z0) = Z-Z0
 * Gamma*Z + Gamma*Z0 = Z - Z0
 * Z*(1-Gamma) = Z0*(1+Gamma)
 * Z = Z0 * (1+Gamma) / (1-Gamma)
 */
emc_impedance_t emc_tdr_impedance_from_gamma(double gamma, emc_impedance_t z0)
{
    if (gamma >= 1.0) return 1e9;  /* Open circuit (Z ? ?) */
    if (gamma <= -1.0) return 0.0; /* Short circuit (Z ? 0) */
    return z0 * (1.0 + gamma) / (1.0 - gamma);
}

/*
 * Distance to fault from TDR round-trip time.
 *
 * The TDR step travels to the discontinuity and reflects back.
 * Round-trip time: t_rt = 2 * d / v_p
 * Therefore: d = v_p * t_rt / 2
 *
 * For FR4 (v_p ? 0.15 m/ns): 1 ns round-trip ? d ? 0.075 m = 7.5 cm
 */
emc_length_t emc_tdr_distance_to_fault(double v_prop, emc_time_t round_trip_time)
{
    if (v_prop <= 0.0) return 0.0;
    return v_prop * round_trip_time / 2.0;
}

/* ===================================================================
 * L5: Termination Strategies
 * =================================================================== */

emc_impedance_t emc_parallel_termination_r(emc_impedance_t z0)
{
    return z0;  /* Simplest: R = Z0 at load */
}

emc_impedance_t emc_series_termination_r(emc_impedance_t z0,
                                          emc_impedance_t r_driver)
{
    double r = z0 - r_driver;
    return (r > 0.0) ? r : 0.0;
}

/*
 * Thevenin termination:
 * R1 (to Vcc) and R2 (to GND) such that:
 * R1 || R2 = Z0
 * V_term = Vcc * R2 / (R1 + R2)
 *
 * Solve:
 * R1 * R2 / (R1 + R2) = Z0
 * R2 / (R1 + R2) = V_term / Vcc = k
 *
 * From second: R2 = k*(R1+R2) ? R2*(1-k) = k*R1 ? R1 = R2*(1-k)/k
 * From first: R1*R2/(R1+R2) = Z0
 * Substitute: (R2*(1-k)/k)*R2 / (R2*(1-k)/k + R2) = Z0
 *
 * Better approach:
 * R2 = Z0 / k (where k = V_term/Vcc)
 * R1 = Z0 / (1 - k)
 */
void emc_thevenin_termination(emc_impedance_t z0,
                               emc_voltage_t vcc, emc_voltage_t v_term,
                               double *r1_out, double *r2_out)
{
    double k;
    if (vcc <= 0.0 || z0 <= 0.0) {
        if (r1_out) *r1_out = 0.0;
        if (r2_out) *r2_out = 0.0;
        return;
    }
    k = v_term / vcc;
    if (k <= 0.0 || k >= 1.0) {
        if (r1_out) *r1_out = z0;
        if (r2_out) *r2_out = z0;
        return;
    }
    if (r2_out) *r2_out = z0 / k;
    if (r1_out) *r1_out = z0 / (1.0 - k);
}

/*
 * AC termination: series R + C to GND.
 * R_ac = Z0 (damping resistor)
 * C_ac ? 4 * t_rise / Z0 (looks like short at signal edge frequencies)
 *
 * This combines the benefits of parallel termination (no DC power)
 * with good high-frequency matching.
 *
 * Johnson & Graham ?4.3.4
 */
void emc_ac_termination(emc_impedance_t z0, emc_time_t tr,
                         double *r_ac_out, double *c_ac_out)
{
    if (r_ac_out) *r_ac_out = z0;
    if (c_ac_out) {
        if (z0 > 0.0) {
            *c_ac_out = 4.0 * tr / z0;
        } else {
            *c_ac_out = 0.0;
        }
    }
}

/* ===================================================================
 * L5: Signal Integrity Metrics
 * =================================================================== */

/*
 * Critical stub length (maximum unterminated stub).
 *
 * If a stub is longer than L_crit, the reflection from the stub end
 * arrives after the signal has transitioned, causing a visible
 * "shelf" or "plateau" in the waveform.
 *
 * L_crit = tr * v_p / 6  (conservative: reflection within 1/6 of edge)
 * L_crit = tr * v_p / 2  (aggressive: reflection during entire edge)
 *
 * For tr = 1 ns, v_p = 0.15 m/ns: L_crit ? 2.5 cm (conservative)
 *
 * Johnson & Graham ?4.4.2
 */
emc_length_t emc_critical_stub_length(emc_time_t tr, double v_prop)
{
    if (v_prop <= 0.0) return 0.0;
    return tr * v_prop / 2.0;  /* Aggressive rule */
}

/*
 * ISI voltage margin loss from a single reflection.
 *
 * When a reflection arrives at the receiver during the signal
 * transition, it adds or subtracts from the signal amplitude,
 * effectively reducing the eye opening.
 *
 * For a single reflection from a stub or impedance discontinuity:
 * V_ISI_loss ? V_swing * |Gamma| * (1 - exp(-2*td/tr))
 *
 * where td = one-way delay to discontinuity.
 *
 * If td >> tr (reflection arrives after transition): full Gamma effect
 * If td << tr (reflection during transition): partial Gamma effect
 *
 * Johnson & Graham ?1.4
 */
emc_voltage_t emc_isi_voltage_margin_loss(emc_voltage_t v_swing,
                                            double gamma_mag,
                                            emc_time_t td, emc_time_t tr)
{
    double factor;
    if (tr <= 0.0) return v_swing * gamma_mag;  /* Infinitely fast edge */
    factor = 1.0 - exp(-2.0 * td / tr);
    return v_swing * gamma_mag * factor;
}

/*
 * Eye height at receiver:
 *
 * Eye_height = V_swing * (1 - attenuation) * (1 - reflection_factor) - noise
 *
 * Additionally, ISI from previous bits further closes the eye.
 * For a first-order system with time constant tau = 1/(2*pi*BW):
 * ISI_component ? V_swing * exp(-T_bit / tau)
 *
 * Effective eye = Eye_height - ISI_component
 */
emc_voltage_t emc_eye_height(emc_voltage_t v_swing,
                               double attenuation_factor,
                               double reflection_factor,
                               emc_voltage_t noise_rms)
{
    double eye;
    if (attenuation_factor < 0.0) attenuation_factor = 0.0;
    if (attenuation_factor > 1.0) attenuation_factor = 1.0;
    if (reflection_factor < 0.0) reflection_factor = 0.0;
    if (reflection_factor > 1.0) reflection_factor = 1.0;

    eye = v_swing * (1.0 - attenuation_factor) * (1.0 - reflection_factor)
          - 3.0 * noise_rms;  /* 3-sigma noise margin */
    return (eye > 0.0) ? eye : 0.0;  /* Closed eye */
}

/*
 * Maximum NRZ data rate for a given bandwidth.
 *
 * For NRZ signaling, the fundamental frequency is R/2 (1010... pattern).
 * The channel must pass at least up to the 3rd harmonic (R*1.5) for
 * acceptable signal integrity, or the 5th harmonic for clean edges.
 *
 * Conservative: R_max = BW / 3 (passes fundamental + 3rd harmonic)
 * Optimistic: R_max = 0.7 * BW
 * Low-loss: R_max = BW / 1.5
 *
 * Johnson & Graham ?1.3
 */
double emc_max_data_rate_nrz(emc_frequency_t bandwidth_hz)
{
    /* Conservative estimate: need to pass fundamental + 3rd harmonic */
    /* Fundamental = R/2, 3rd harmonic = 3R/2 */
    /* If BW passes fundamental only: R_max ? 2*BW */
    /* If BW passes to 3rd harmonic: R_max ? 2*BW/3 */
    return bandwidth_hz / 1.5;  /* Moderate: pass ~2nd harmonic */
}