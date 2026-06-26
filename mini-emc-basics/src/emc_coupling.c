/*
 * emc_coupling.c - EMC Coupling Mechanism Implementations (L2-L4)
 *
 * Implements all four fundamental coupling paths:
 *   - Capacitive coupling (electric field)
 *   - Inductive coupling (magnetic field)
 *   - Conductive coupling (common impedance)
 *   - Radiative coupling (far field)
 *
 * Plus differential-mode/common-mode decomposition and crosstalk.
 *
 * Textbook: Paul (2006) Ch.4-5, 8; Ott (2009) Ch.3-4
 */
#include "emc_coupling.h"
#include <stdlib.h>
#include <math.h>

/* ===================================================================
 * L2: Capacitive (Electric Field) Coupling
 * =================================================================== */

/*
 * Mutual capacitance between two parallel cylindrical conductors.
 *
 * Using the method of images for conductors above a ground plane:
 * Cm ? (pi * epsilon0 * epsilon_r * length) / arccosh(d / (2r))
 *
 * For conductors far from ground plane (h >> d), this simplifies to
 * the free-space two-wire formula.
 *
 * For PCB traces, a simpler empirical formula is often used:
 * Cm ? 0.07 * er_eff * (t/h) * (w/d) pF/cm
 *
 * Paul (2006) ?4.2.1
 */
double emc_mutual_capacitance_parallel_wires(emc_length_t length,
                                              emc_length_t separation,
                                              emc_length_t radius,
                                              emc_length_t height,
                                              double er)
{
    double arccosh_arg;
    (void)height;  /* Height above ground plane — used in 3D two-wire model */
    if (length <= 0.0 || separation <= 0.0 || radius <= 0.0) return 0.0;
    if (radius * 2.0 >= separation) return 0.0;

    /* arccosh(x) = ln(x + sqrt(x^2 - 1)) for x >= 1 */
    arccosh_arg = separation / (2.0 * radius);
    if (arccosh_arg < 1.0) arccosh_arg = 1.0001;  /* Prevent domain error */
    return M_PI * EMC_EPSILON_0 * er * length / acosh(arccosh_arg);
}

/*
 * Capacitively coupled noise voltage for electrically short line.
 *
 * Equivalent circuit: V_source ? C_m ? R_load (victim load to ground)
 * V_noise = V_source * j*omega*Cm*R_load / (1 + j*omega*Cm*R_load)
 *
 * |V_noise| = V_source * omega*Cm*R_load / sqrt(1 + (omega*Cm*R_load)^2)
 *
 * For omega*Cm*R_load << 1 (electrically short):
 * |V_noise| ? V_source * 2*pi*f*Cm*R_load
 *
 * Paul (2006) ?4.2.2 Eq.(4.10)
 */
emc_voltage_t emc_capacitive_coupling_voltage(emc_voltage_t v_source,
                                               emc_frequency_t freq,
                                               double c_mutual,
                                               emc_impedance_t r_load)
{
    double omega, omega_rc;
    if (r_load <= 0.0) return 0.0;
    omega = 2.0 * M_PI * freq;
    omega_rc = omega * c_mutual * r_load;
    return v_source * omega_rc / sqrt(1.0 + omega_rc * omega_rc);
}

/*
 * Capacitive shielding factor with a grounded shield.
 *
 * When a conductive shield grounded at one point is placed between
 * source and victim, the mutual capacitance is dramatically reduced.
 *
 * S = V_shielded / V_unshielded = C_shield_to_ground / (C_m + C_shield_to_ground)
 *   ? C_sg / C_m  when C_sg << C_m (typical for good shield)
 *
 * Paul (2006) ?4.2.3
 */
double emc_capacitive_shield_factor(double c_mutual, double c_shield_to_ground)
{
    double denom = c_mutual + c_shield_to_ground;
    if (denom <= 0.0) return 1.0;
    /* Lower factor = better shielding (0 = perfect, 1 = no shield) */
    return c_shield_to_ground / denom;
}

/* ===================================================================
 * L2: Inductive (Magnetic Field) Coupling
 * =================================================================== */

/*
 * Mutual inductance between two parallel wires.
 *
 * For l >> d (long, closely-spaced wires):
 * M ? (mu0 * l / (2*pi)) * [ln(2*l/d) - 1]
 *
 * Exact formula for filamentary parallel wires:
 * M = (mu0 * l / (2*pi)) * [ln((l + sqrt(l^2 + d^2))/d) - sqrt(1 + d^2/l^2) + d/l]
 *
 * Paul (2006) ?4.3.1 Eq.(4.15)
 */
double emc_mutual_inductance_parallel_wires(emc_length_t length,
                                              emc_length_t separation)
{
    double ratio;
    if (length <= 0.0 || separation <= 0.0) return 0.0;
    ratio = length / separation;
    if (ratio < 0.1) return 0.0;
    return (EMC_MU_0 * length / (2.0 * M_PI)) * (log(2.0 * ratio) - 1.0);
}

/*
 * Inductively coupled noise voltage.
 *
 * V_noise = j*omega*M*I_source
 * |V_noise| = 2*pi*f*M*I_source
 *
 * This assumes the victim loop is open-circuited.
 * If the victim is loaded, the coupled voltage is divided.
 *
 * Paul (2006) ?4.3.2 Eq.(4.18)
 */
emc_voltage_t emc_inductive_coupling_voltage(emc_current_t i_source,
                                              emc_frequency_t freq,
                                              double m_mutual)
{
    return 2.0 * M_PI * freq * m_mutual * fabs(i_source);
}

/*
 * Faraday law: V = -dPhi/dt = -A_loop * dB/dt
 *
 * For sinusoidal B = B_peak * sin(omega*t):
 * |V| = omega * A_loop * B_peak = 2*pi*f * A_loop * B_peak
 *
 * This is the fundamental equation for magnetic field pickup
 * in signal loops. Reducing loop area is the primary mitigation.
 *
 * Paul (2006) ?4.3
 */
emc_voltage_t emc_loop_induced_voltage(emc_frequency_t freq,
                                        emc_flux_density_b_t b_peak,
                                        double area_loop)
{
    return 2.0 * M_PI * freq * b_peak * area_loop;
}

/*
 * Magnetic field shielding via eddy currents in a non-magnetic conductor.
 *
 * A time-varying magnetic field induces eddy currents in the shield,
 * which produce an opposing magnetic field that cancels the incident
 * field inside the shield (Lenz law).
 *
 * SE_H_dB ? 20*log10(1 + sigma*t*pi*f*mu0*D/2)
 *
 * This effect is most effective at high frequencies.
 * At low frequencies (<1 kHz), non-magnetic shields provide almost
 * no magnetic shielding.
 *
 * For magnetic shielding at low frequencies, use high-permeability
 * materials (mu-metal, steel).
 *
 * Paul (2006) ?6.4.2
 */
emc_db_t emc_magnetic_shield_effectiveness_eddy(double conductivity,
                                                  double thickness,
                                                  emc_frequency_t freq,
                                                  double diameter)
{
    double factor;
    if (conductivity <= 0.0 || thickness <= 0.0 || freq <= 0.0 || diameter <= 0.0)
        return 0.0;
    factor = conductivity * thickness * M_PI * freq * EMC_MU_0 * diameter / 2.0;
    return 20.0 * log10(1.0 + factor);
}

/* ===================================================================
 * L2: Conductive (Common Impedance) Coupling
 * =================================================================== */

/*
 * Sum of noise voltages from multiple current sources sharing
 * a common impedance.
 *
 * V_noise = Z_common * SUM(I_i)
 *
 * Worst-case: all currents in phase ? arithmetic sum.
 * RMS (uncorrelated): V = Z_common * sqrt(SUM(I_i^2))
 *
 * Paul (2006) ?3.1.1
 */
emc_voltage_t emc_conductive_coupling_voltage(const emc_current_t *currents,
                                               int num_currents,
                                               emc_impedance_t z_common)
{
    double total_current = 0.0;
    int i;
    if (!currents || num_currents <= 0) return 0.0;
    for (i = 0; i < num_currents; i++) {
        total_current += currents[i];
    }
    return fabs(total_current) * z_common;
}

/*
 * Microstrip characteristic impedance (IPC-2141 formula).
 *
 * For w/h <= 1 (narrow trace):
 *   Z0 = (60/sqrt(er_eff)) * ln(8*h/w + w/(4*h))
 *
 * For w/h > 1 (wide trace):
 *   Z0 = (120*pi/sqrt(er_eff)) / (w/h + 1.393 + 0.667*ln(w/h + 1.444))
 *
 * er_eff = (er+1)/2 + (er-1)/2 * 1/sqrt(1 + 12*h/w)
 *
 * This formula is accurate to within ?5% for most PCB geometries.
 * Paul (2006) ?9.2.1
 */
emc_impedance_t emc_microstrip_impedance(double er, double h, double w, double t)
{
    double wh, er_eff;
    if (h <= 0.0 || w <= 0.0) return 0.0;
    /* Effective width accounting for trace thickness */
    if (t > 0.0 && w/h < 1.0/(2.0*M_PI)) {
        w = w + t/M_PI * (1.0 + log(2.0*h/t));
    }
    wh = w / h;
    er_eff = (er + 1.0)/2.0 + (er - 1.0)/2.0 * 1.0/sqrt(1.0 + 12.0*h/w);
    if (wh <= 1.0) {
        return (60.0/sqrt(er_eff)) * log(8.0/wh + wh/4.0);
    } else {
        return (120.0*M_PI/sqrt(er_eff)) / (wh + 1.393 + 0.667*log(wh + 1.444));
    }
}

/*
 * PCB trace AC resistance including skin effect.
 *
 * R_dc = rho * length / (width * thickness)
 *
 * Skin depth: delta = sqrt(rho / (pi * f * mu0))
 *
 * Approximate AC resistance:
 * R_ac ? R_dc * sqrt(1 + (f / f_skin)^2)
 * where f_skin is frequency where skin depth = thickness
 *
 * For copper (rho=1.68e-8) with 35um thickness: f_skin ? 3.5 MHz
 *
 * Paul (2006) ?2.4.2
 */
emc_impedance_t emc_trace_ac_resistance(double resistivity,
                                         emc_length_t length,
                                         double width,
                                         double thickness,
                                         emc_frequency_t freq)
{
    double r_dc, f_skin, ratio;
    if (length <= 0.0 || width <= 0.0 || thickness <= 0.0) return 0.0;
    r_dc = resistivity * length / (width * thickness);
    if (freq <= 0.0) return r_dc;

    /* f_skin where skin depth delta = thickness */
    f_skin = resistivity / (M_PI * EMC_MU_0 * thickness * thickness);
    ratio = freq / f_skin;
    /* Approximate R_ac = R_dc * sqrt(1 + ratio^2) */
    return r_dc * sqrt(1.0 + ratio * ratio);
}

/*
 * PCB trace self-inductance (microstrip).
 *
 * L ? 5.08 * h * ln(2*h/(w+t) + 0.5)  (nH/cm)
 *
 * This formula is valid for typical PCB geometries.
 * A typical 5 mil wide trace over a 5 mil FR4 substrate has
 * L ? 5-10 nH/cm.
 *
 * Ground plane inductance is much smaller (typically <1 nH/cm).
 *
 * Paul (2006) ?9.2.2
 */
double emc_trace_inductance(double h, double w, double t, double length_cm)
{
    double ratio;
    if (h <= 0.0 || (w + t) <= 0.0) return 0.0;
    ratio = 2.0 * h / (w + t);
    /* nH/cm */
    return 5.08 * h * log(ratio + 0.5) * length_cm * 1e-9;  /* Convert nH to H */
}

/*
 * Simultaneous switching noise (SSN) / ground bounce.
 *
 * V_gb = L_eff * N * dI/dt
 *
 * L_eff = effective inductance from die to PCB ground (package + bond wire)
 * N = number of simultaneously switching outputs
 * dI/dt = current slew rate per driver
 *
 * Typical values:
 * L_eff = 1-10 nH (package dependent)
 * dI/dt = 1-10 mA/ps for modern CMOS
 * N = 32-64 for wide buses
 *
 * This can easily cause >1V ground bounce, exceeding noise margins!
 *
 * Mitigation: reduce N (staggered switching), reduce L_eff (better package,
 * more ground pins), reduce dI/dt (controlled edge rates).
 *
 * Ott (2009) ?11.3; Johnson & Graham ?3.2
 */
emc_voltage_t emc_ground_bounce_voltage(double l_eff,
                                         int n_switching,
                                         double di_dt)
{
    return l_eff * (double)n_switching * di_dt;
}

/* ===================================================================
 * L2-L3: Differential Mode / Common Mode Decomposition
 * =================================================================== */

void emc_dm_cm_decompose_current(emc_current_t i1, emc_current_t i2,
                                  emc_current_t *i_dm, emc_current_t *i_cm)
{
    if (i_dm) *i_dm = (i1 - i2) / 2.0;
    if (i_cm) *i_cm = (i1 + i2) / 2.0;
}

void emc_dm_cm_decompose_voltage(emc_voltage_t v1, emc_voltage_t v2,
                                  emc_voltage_t *v_dm, emc_voltage_t *v_cm)
{
    if (v_dm) *v_dm = v1 - v2;
    if (v_cm) *v_cm = (v1 + v2) / 2.0;
}

/*
 * Common-mode radiation from a cable.
 *
 * A cable carrying common-mode current acts as a monopole antenna.
 * Even small common-mode currents (uA) can cause significant
 * radiated emissions because the cable is an efficient radiator.
 *
 * For a short dipole (L << lambda):
 * E_max (V/m) = (eta0 * I_cm * L) / (2 * lambda * r)
 *             ? 1.257e-6 * f_MHz * L_m * I_cm / r_m
 *
 * Example: I_cm = 5 uA, L = 1m, f = 100 MHz, r = 3m
 * E_max = 1.257e-6 * 100 * 1.0 * 5e-6 / 3.0 = 2.095e-10?
 *
 * Wait, let me re-derive:
 * E = (60*pi*I*L)/(lambda*r) for L << lambda
 * = (60*pi*I*L*f)/(c*r)
 * = (60*pi*I*L*f)/(3e8*r)
 * = 6.283e-7 * I * L * f / r
 * In MHz and uA: E(V/m) = 6.283e-7 * I_uA*1e-6 * L_m * f_MHz*1e6 / r_m
 * = 6.283e-7 * I_uA * L_m * f_MHz / r_m
 *
 * Using the simplified coefficient from Paul:
 *
 * Paul (2006) ?5.3.1 Eq.(5.15)
 */
emc_field_e_t emc_cm_radiation_field(double freq_mhz,
                                      double length_m,
                                      emc_current_t i_cm,
                                      double distance_m)
{
    if (distance_m <= 0.0) return 0.0;
    /* Far-field electric field magnitude for short dipole
     * E = (60*pi * I * L) / (lambda * r) */
    double lambda_m = EMC_SPEED_OF_LIGHT / (freq_mhz * 1e6);
    if (lambda_m <= 0.0) return 0.0;
    return (60.0 * M_PI * fabs(i_cm) * length_m) / (lambda_m * distance_m);
}

/*
 * Differential-mode radiation from a small loop.
 *
 * A signal-current loop acts as a magnetic dipole radiator.
 * DM radiation is proportional to loop area and frequency squared.
 *
 * For a small loop (A << lambda^2):
 * E_max (V/m) = (eta0 * pi * I_dm * A) / (lambda^2 * r)
 *             ? 2.632e-14 * f_MHz^2 * A_cm2 * I_dm / r_m
 *
 * Example: I_dm = 20 mA, A = 10 cm^2, f = 100 MHz, r = 3m
 * E_max = 2.632e-14 * 10000 * 10 * 0.02 / 3.0
 *       = 2.632e-14 * 10000 * 10 * 0.00667
 *       = 1.755e-8 V/m = 25 dBuV/m
 * This is well below FCC Class B limit (40 dBuV/m at 100 MHz).
 *
 * Paul (2006) ?5.3.2 Eq.(5.17)
 */
emc_field_e_t emc_dm_radiation_field(double freq_mhz,
                                      double area_m2,
                                      emc_current_t i_dm,
                                      double distance_m)
{
    double lambda_m;
    if (distance_m <= 0.0) return 0.0;
    lambda_m = EMC_SPEED_OF_LIGHT / (freq_mhz * 1e6);
    if (lambda_m <= 0.0) return 0.0;
    return (EMC_ETA_0 * M_PI * fabs(i_dm) * area_m2) / (lambda_m * lambda_m * distance_m);
}

/* ===================================================================
 * L3-L4: Crosstalk on Transmission Lines
 * =================================================================== */

double emc_xtalk_capacitive_coefficient(const emc_crosstalk_params_t *p)
{
    if (!p) return 0.0;
    return emc_capacitive_crosstalk_coeff(p->c_mutual, p->c_self);
}

double emc_xtalk_inductive_coefficient(const emc_crosstalk_params_t *p)
{
    if (!p) return 0.0;
    return emc_inductive_crosstalk_coeff(p->l_mutual, p->l_self);
}

/*
 * NEXT voltage for weak coupling on matched lines.
 *
 * V_NEXT = V_s/4 * (K_L + K_C) * (1 - exp(-2*(alpha+j*beta)*l))
 *
 * For lossless lines and l > lambda/4:
 * V_NEXT_max ? V_s/4 * (K_L + K_C)
 *
 * NEXT saturates for long coupled lengths (the near-end crosstalk
 * from the far end of the coupled region arrives much later and
 * does not add coherently at high frequencies).
 *
 * Paul (2006) ?9.3.1
 */
emc_voltage_t emc_next_voltage_freq(const emc_crosstalk_params_t *p,
                                     emc_voltage_t v_source,
                                     emc_frequency_t freq)
{
    double k_c, k_l, beta, l_elec;
    if (!p || freq <= 0.0) return 0.0;
    k_c = emc_xtalk_capacitive_coefficient(p);
    k_l = emc_xtalk_inductive_coefficient(p);
    beta = 2.0 * M_PI * freq / p->velocity;
    l_elec = beta * p->length;

    /* For long lines, |1-exp(-2j*beta*l)| = |2*sin(beta*l)| ? 2 */
    /* Use the envelope: V_NEXT_max = V_s/4 * |K_L+K_C| */
    (void)l_elec; /* Electrical length used for phase info, not needed for envelope */
    return fabs(0.25 * (k_c + k_l) * v_source);
}

/*
 * FEXT voltage for weak coupling on matched lines.
 *
 * V_FEXT = V_s/2 * (K_C - K_L) * (l/v) * omega * exp(-j*beta*l)
 *
 * For lossless lines:
 * |V_FEXT| = V_s/2 * |K_C - K_L| * 2*pi*f * l / v
 *
 * Key observation: for homogeneous dielectric (stripline):
 * K_C = K_L ? V_FEXT = 0!
 *
 * For microstrip (inhomogeneous): K_C ? K_L ? V_FEXT ? 0
 *
 * Paul (2006) ?9.3.2
 */
emc_voltage_t emc_fext_voltage_freq(const emc_crosstalk_params_t *p,
                                     emc_voltage_t v_source,
                                     emc_frequency_t freq)
{
    double k_c, k_l, omega;
    if (!p) return 0.0;
    k_c = emc_xtalk_capacitive_coefficient(p);
    k_l = emc_xtalk_inductive_coefficient(p);
    omega = 2.0 * M_PI * freq;
    return fabs(0.5 * (k_c - k_l) * v_source * omega * p->length / p->velocity);
}

emc_db_t emc_next_db(const emc_crosstalk_params_t *p,
                      emc_voltage_t v_source,
                      emc_frequency_t freq)
{
    double v_next = emc_next_voltage_freq(p, v_source, freq);
    if (v_source <= 0.0 || v_next <= 0.0) return -200.0;
    return 20.0 * log10(v_next / v_source);
}

emc_db_t emc_fext_db(const emc_crosstalk_params_t *p,
                      emc_voltage_t v_source,
                      emc_frequency_t freq)
{
    double v_fext = emc_fext_voltage_freq(p, v_source, freq);
    if (v_source <= 0.0 || v_fext <= 0.0) return -200.0;
    return 20.0 * log10(v_fext / v_source);
}

/* ===================================================================
 * L4: Radiative Coupling
 * =================================================================== */

/*
 * Free-Space Path Loss (FSPL).
 *
 * FSPL_dB = 20*log10(4*pi*d/lambda) = 20*log10(d) + 20*log10(f_MHz) + 32.44
 *
 * Derivation:
 * FSPL = (4*pi*d/lambda)^2
 * FSPL_dB = 20*log10(4*pi*d/lambda)
 *         = 20*log10(4*pi*d) - 20*log10(c/f)
 *         = 20*log10(4*pi*d*f/c)
 *         = 20*log10(4*pi*d*f*1e6/3e8)
 *         = 20*log10(4*pi/300 * d * f_MHz)
 *         = 20*log10(d) + 20*log10(f_MHz) + 20*log10(4*pi/300)
 *         = 20*log10(d) + 20*log10(f_MHz) + 20*log10(0.041888)
 *         = 20*log10(d) + 20*log10(f_MHz) - 27.55... wait
 *
 * Let me redo: 4*pi/300 = 0.041888
 * 20*log10(0.041888) = -27.55
 * But standard formula is +32.44
 *
 * Ah, the standard formula uses d in km and f in MHz:
 * FSPL_dB = 20*log10(d_km) + 20*log10(f_MHz) + 32.44
 *
 * For d in meters: FSPL_dB = 20*log10(d_m) + 20*log10(f_MHz) - 27.56
 *
 * I'll implement the version with d in meters.
 * FSPL_dB = 20*log10(d_m) + 20*log10(f_MHz) - 27.55
 */
emc_db_t emc_free_space_path_loss(double distance_m, double freq_mhz)
{
    if (distance_m <= 0.0 || freq_mhz <= 0.0) return 0.0;
    /* FSPL = 20*log10(4*pi*d*f_MHz*1e6/c) */
    return 20.0 * log10(4.0 * M_PI * distance_m * freq_mhz * 1e6 / EMC_SPEED_OF_LIGHT);
}

/*
 * Friis transmission equation: received power.
 *
 * Pr = Pt * Gt * Gr * (lambda/(4*pi*d))^2
 *
 * This assumes far-field, free-space, matched polarization, and
 * no multipath. For EMC, this is a starting point for estimating
 * interference power at a victim receiver.
 */
emc_power_t emc_friis_received_power(emc_power_t pt_watts,
                                       double gt_linear,
                                       double gr_linear,
                                       double distance_m,
                                       emc_frequency_t freq_hz)
{
    double lambda, fspl_linear;
    if (distance_m <= 0.0 || freq_hz <= 0.0) return 0.0;
    lambda = EMC_SPEED_OF_LIGHT / freq_hz;
    fspl_linear = (lambda / (4.0 * M_PI * distance_m));
    fspl_linear = fspl_linear * fspl_linear;
    return pt_watts * gt_linear * gr_linear * fspl_linear;
}

/*
 * Near-field electric field from a short dipole.
 *
 * For r < lambda/(2*pi) (reactive near field):
 * |E| ? (eta0 * I * l) / (2*pi * r^2)  (quasi-static electric dipole)
 *
 * This decays as 1/r^2 (near field) rather than 1/r (far field).
 *
 * Paul (2006) ?4.1.4
 */
emc_field_e_t emc_near_field_electric_dipole(emc_current_t i,
                                              double dipole_length_m,
                                              double distance_m)
{
    if (distance_m <= 0.0) return 0.0;
    return (EMC_ETA_0 * fabs(i) * dipole_length_m) / (2.0 * M_PI * distance_m * distance_m);
}

/*
 * Near-field magnetic field from a small loop.
 *
 * For r < lambda/(2*pi) (reactive near field):
 * |H| ? (I * A) / (2*pi * r^3)  (quasi-static magnetic dipole)
 *
 * This decays as 1/r^3 (near field), much steeper than far field.
 *
 * Paul (2006) ?4.1.4
 */
emc_field_h_t emc_near_field_magnetic_loop(emc_current_t i,
                                            double loop_area_m2,
                                            double distance_m)
{
    if (distance_m <= 0.0) return 0.0;
    return (fabs(i) * loop_area_m2) / (2.0 * M_PI * distance_m * distance_m * distance_m);
}