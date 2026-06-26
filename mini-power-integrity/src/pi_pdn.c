/**
 * @file pi_pdn.c
 * @brief Power Distribution Network Core Implementation
 *
 * Implements the fundamental PDN impedance model, target impedance
 * calculation, IR drop analysis, plane capacitance/inductance, resonance
 * analysis, and transient response estimation.
 *
 * Knowledge Coverage:
 *   L1: VRM model, Plane model, PDN stage/network structs
 *   L2: Multi-stage PDN impedance, resonance, anti-resonance
 *   L3: Complex impedance computation, frequency sweeps
 *   L4: Ohm's Law (IR drop), Target Impedance Law, Resonance formula
 *   L5: Frequency sweep algorithm, anti-resonance detection
 *   L6: Step response overshoot/settling time
 *
 * References:
 *   - Paul (2006) "Introduction to EMC", Ch 6
 *   - Smith & Bogatin (2017) "Principles of Power Integrity"
 *   - Bogatin (2018) "Signal and Power Integrity �� Simplified"
 *   - Erickson & Maksimovic (2001) "Fundamentals of Power Electronics"
 */

#include "pi_pdn.h"
#include <math.h>
#include <complex.h>
#include <float.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EPS0          8.854187817e-12  /* Vacuum permittivity (F/m) */
#define MU0           1.256637062e-6    /* Vacuum permeability (H/m) */
#define RHO_COPPER_20 1.72e-8           /* Copper resistivity at 20C */
#define ALPHA_COPPER  0.00393           /* Copper temp coefficient (/C) */
#define T0_REF        20.0              /* Reference temperature (C) */

/* ==========================================================================
 * L4: Target Impedance
 * ========================================================================== */

/**
 * Compute target impedance for a power rail.
 *
 * L4 Fundamental Law:
 *   Z_target = (V_supply * tolerance) / I_transient
 *
 * The safety_factor allows derating (0.5 for relaxed, 1.0 for conservative).
 *
 * Example: 1.0V supply, +/-5% tolerance, 10A transient
 *   Z_target = (1.0 * 0.05) / 10.0 = 0.005 Ohm = 5 mOhm
 *
 * Complexity: O(1)
 * Reference: Smith & Bogatin (2017), Eq. 2.1
 */
double pi_pdn_target_impedance(double V_supply, double tolerance,
                                double I_transient, double safety_factor)
{
    if (I_transient <= 0.0 || V_supply <= 0.0 || tolerance <= 0.0) {
        return 0.0;
    }
    if (safety_factor <= 0.0) safety_factor = 1.0;
    if (safety_factor > 1.0) safety_factor = 1.0;

    double delta_V = V_supply * tolerance;
    return (delta_V / I_transient) * safety_factor;
}

/**
 * Frequency-dependent target impedance.
 *
 * Above the break frequency, the on-die capacitance provides charge,
 * allowing the target impedance to rise linearly with frequency.
 * This prevents over-design of the high-frequency decoupling.
 *
 * Z_target(f) = Z_target_dc * max(1.0, f / f_break)
 *
 * Complexity: O(1)
 */
double pi_pdn_target_impedance_vs_freq(double Z_target_dc,
                                        double f, double f_break)
{
    if (f_break <= 0.0) return Z_target_dc;
    if (f <= f_break) return Z_target_dc;
    return Z_target_dc * (f / f_break);
}

/* ==========================================================================
 * L2 + L4: IR Drop Analysis
 * ========================================================================== */

/**
 * Temperature-dependent resistivity of copper.
 *
 * L4: rho(T) = rho0 * [1 + alpha * (T - T0)]
 *
 * @param T Temperature in Celsius
 * @return Resistivity in Ohm-m
 *
 * Reference: Paul (2006), Table 6-1
 */
static double copper_resistivity(double T)
{
    return RHO_COPPER_20 * (1.0 + ALPHA_COPPER * (T - T0_REF));
}

/**
 * Compute plane DC resistance.
 *
 * L4: Ohm's Law for a rectangular conductor:
 *   R = rho * length / (width * thickness)
 *
 * For a plane, we approximate length and width as sqrt(area),
 * which gives a first-order estimate. More accurate analysis uses
 * the actual current path length from VRM to load.
 *
 * Complexity: O(1)
 * Reference: Paul (2006), Ch 6.2
 */
double pi_pdn_plane_dc_resistance(const PiPlaneModel *plane,
                                   double temperature)
{
    if (!plane || plane->area <= 0.0 || plane->thickness <= 0.0) {
        return 0.0;
    }

    /* Approximate: treat plane as square sheet */
    double side = sqrt(plane->area);
    double rho = copper_resistivity(temperature);

    /* R = rho * length / (width * thickness)
     * For a square conductor: length = width = side, so R = rho / thickness */
    double R_sheet = rho / plane->thickness;

    /* For non-square: adjust by aspect ratio (side/side = 1 for square) */
    return R_sheet * (side / side); /* First-order: sheet resistance */
}

/**
 * Compute DC IR drop.
 *
 * L4: V_drop = I_load * R_plane (Ohm's Law)
 *
 * Also considers temperature effect on resistivity.
 *
 * Complexity: O(1)
 */
double pi_pdn_ir_drop(const PiPlaneModel *plane,
                       double I_load, double temperature)
{
    if (!plane) return 0.0;

    /* Account for plane spreading �� current does not flow uniformly */
    /* Insertion of one via-to-via hop approximation */
    double L_path = sqrt(plane->area) * 0.7; /* Typical current path */
    double W_path = sqrt(plane->area) * 0.5; /* Effective width */

    double rho = copper_resistivity(temperature);
    double R_effective = rho * L_path / (W_path * plane->thickness);

    return I_load * R_effective;
}

/* ==========================================================================
 * L2 + L4: Plane Capacitance & Inductance
 * ========================================================================== */

/**
 * Compute plane capacitance from Maxwell's equations.
 *
 * L4: C = eps0 * eps_r * A / d
 *
 * This is derived from Gauss's Law (one of Maxwell's equations):
 *   div(D) = rho_free -> Q = eps0 * eps_r * A * E
 *   V = E * d -> C = Q/V = eps0 * eps_r * A/d
 *
 * Complexity: O(1)
 * Reference: Paul (2006), Eq. 6.3; Ulaby & Ravaioli (2015), Ch 4.10
 */
void pi_pdn_plane_capacitance_compute(PiPlaneModel *plane)
{
    if (!plane || plane->thickness <= 0.0) return;

    plane->C_plane = EPS0 * plane->epsilon_r * plane->area / plane->thickness;
}

/**
 * Estimate spreading inductance between power/ground planes.
 *
 * L2 + L4: Current injected into a plane pair spreads out radially,
 * creating an effective inductance given by:
 *
 *   L_spread = (mu0 * h / (2*pi)) * ln(r_via + h / r_via)
 *
 * More precisely, from the magnetic field of a radial current sheet:
 *   L_spread = (mu0 * h / (2*pi)) * ln(h / r_via)
 *
 * where h = dielectric thickness, r_via = via radius.
 *
 * This inductance is critical because it creates a series impedance
 * that limits the effectiveness of decoupling capacitors at high
 * frequencies.
 *
 * Complexity: O(1)
 * Reference: Smith & Bogatin (2017), Ch 6.4
 */
double pi_pdn_spreading_inductance(const PiPlaneModel *plane,
                                    double via_radius, double via_spacing)
{
    if (!plane || via_radius <= 0.0) return 0.0;

    /* Effective radius for spreading: dielectric thickness */
    double h = plane->thickness;
    if (h <= 0.0) return 0.0;

    /* The spreading inductance formula from radial transmission line theory */
    /* L_spread ~ (mu0 * h / (2*pi)) * ln(r_outer / r_inner) */

    double r_inner = via_radius;
    double r_outer = via_spacing * 0.5; /* Half the via spacing */
    if (r_outer <= r_inner) r_outer = r_inner * 2.0;
    if (r_outer <= r_inner) return 0.0;

    return (MU0 * h / (2.0 * M_PI)) * log(r_outer / r_inner);
}

/**
 * Compute total loop inductance.
 *
 * Sums contributions from:
 *   - Interconnect (traces, wires): L_interconnect
 *   - Vias: L_via
 *   - Plane spreading: L_spread
 *   - Capacitor ESL: L_esl
 *
 * Complexity: O(1)
 */
double pi_pdn_loop_inductance(double L_interconnect, double L_via,
                               double L_spread, double L_esl)
{
    return L_interconnect + L_via + L_spread + L_esl;
}

/* ==========================================================================
 * L3: Complex Impedance Computation
 * ========================================================================== */

/**
 * RLC series impedance.
 *
 * L3 Mathematical Structure:
 *   Z(f) = R + j*X(f)
 *   where X(f) = 2*pi*f*L - 1/(2*pi*f*C)
 *
 * At low frequencies, capacitive reactance dominates (X < 0).
 * At high frequencies, inductive reactance dominates (X > 0).
 * At resonance f0 = 1/(2*pi*sqrt(L*C)), X = 0 and Z = R (purely resistive).
 *
 * Complexity: O(1)
 * Reference: Oppenheim & Willsky (1997), Ch 3.3
 */
double complex pi_pdn_rlc_series_impedance(double R, double L,
                                             double C, double frequency)
{
    if (frequency <= 0.0) {
        /* DC: capacitor is open circuit -> infinite impedance */
        /* Return a very large impedance */
        return 1e12 + 0.0 * I;
    }

    double omega = 2.0 * M_PI * frequency;
    double X = omega * L - 1.0 / (omega * C);

    return R + X * I;
}

/**
 * RLC parallel impedance.
 *
 * L3: Three admittances in parallel:
 *   Y_R = 1/R, Y_L = 1/(j*omega*L), Y_C = j*omega*C
 *   Y_total = 1/R + 1/(j*omega*L) + j*omega*C
 *   Z_parallel = 1 / Y_total
 *
 * At DC: inductor short, Z -> 0
 * At resonance f0 = 1/(2*pi*sqrt(L*C)): Z = R (maximum)
 * At high freq: capacitor short, Z -> 0
 *
 * Complexity: O(1)
 */
double complex pi_pdn_rlc_parallel_impedance(double R, double L,
                                               double C, double frequency)
{
    if (frequency <= 0.0) {
        /* DC: inductor is short -> zero impedance */
        return 0.0 + 0.0 * I;
    }

    if (R <= 0.0) return 0.0;

    double omega = 2.0 * M_PI * frequency;
    double complex Y_R = 1.0 / R;
    double complex Y_L = 1.0 / (omega * L * I);
    double complex Y_C = omega * C * I;

    double complex Y_total = Y_R + Y_L + Y_C;
    return 1.0 / Y_total;
}

/**
 * Multi-stage PDN impedance at a specific frequency.
 *
 * L2 + L3: Models each PDN stage as a series RLC branch and sums
 * their impedances. This is the series-pass approximation widely
 * used in PDN design.
 *
 * The physical justification: each stage (VRM, bulk cap, ceramic cap,
 * plane, on-die cap) presents its impedance in series with the load.
 *
 * Z_total(f) = sum_i [ R_i + j*(2*pi*f*L_i - 1/(2*pi*f*C_i)) ]
 *
 * Complexity: O(N) where N = number of stages
 * Reference: Smith & Bogatin (2017), Ch 3.7
 */
double complex pi_pdn_impedance_at_freq(const PiPDNModel *pdn, double frequency)
{
    if (!pdn || pdn->num_stages <= 0) return 0.0;

    double complex Z_total = 0.0;
    for (int i = 0; i < pdn->num_stages; i++) {
        PiPDNStage *s = (PiPDNStage *)&pdn->stages[i];
        double complex Z_stage = pi_pdn_rlc_series_impedance(
            s->R_series, s->L_series, s->C_shunt, frequency);
        Z_total += Z_stage;
    }
    return Z_total;
}

/**
 * Compute full PDN impedance profile across a frequency sweep.
 *
 * L3: Log-spaced frequency sweep implementing the industry-standard
 * PDN impedance profile plot. This is the single most important
 * analysis in power integrity design.
 *
 * Algorithm:
 *   1. Generate K log-spaced frequency points from f_start to f_stop
 *   2. For each frequency, compute Z_total and compare to Z_target
 *   3. Log points where Z > Z_target (design violation)
 *
 * Complexity: O(N*K) where N = stages, K = num_points
 */
void pi_pdn_impedance_profile(const PiPDNModel *pdn,
                               double f_start, double f_stop,
                               int num_points,
                               PiPDNProfilePoint *profile)
{
    if (!pdn || !profile || num_points <= 0) return;
    if (f_start <= 0.0 || f_stop <= f_start) return;

    double log_f_start = log10(f_start);
    double log_f_stop = log10(f_stop);
    double log_step = (log_f_stop - log_f_start) / (double)(num_points - 1);

    for (int i = 0; i < num_points; i++) {
        double f = pow(10.0, log_f_start + log_step * (double)i);
        double complex Z = pi_pdn_impedance_at_freq(pdn, f);

        profile[i].frequency = f;
        profile[i].Z_complex = Z;
        profile[i].Z_magnitude = cabs(Z);
        profile[i].Z_phase_rad = carg(Z);
        profile[i].is_above_target = (profile[i].Z_magnitude > pdn->Z_target) ? 1 : 0;
        profile[i].is_resonant = 0; /* Marked by post-analysis */
    }

    /* Post-process: find resonance peaks (local maxima in Z) */
    for (int i = 1; i < num_points - 1; i++) {
        if (profile[i].Z_magnitude > profile[i-1].Z_magnitude &&
            profile[i].Z_magnitude > profile[i+1].Z_magnitude) {
            profile[i].is_resonant = 1;
        }
    }
}

/* ==========================================================================
 * L2 + L4: Resonance & Q Factor
 * ========================================================================== */

/**
 * Series resonance frequency.
 *
 * L4: At resonance, inductive and capacitive reactances cancel:
 *   omega*L = 1/(omega*C)
 *   omega_0 = 1/sqrt(L*C)
 *   f_res = omega_0 / (2*pi) = 1 / (2*pi*sqrt(L*C))
 *
 * Complexity: O(1)
 * Reference: Paul (2006), Eq. 4.30
 */
double pi_pdn_series_resonance(double L, double C)
{
    if (L <= 0.0 || C <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * sqrt(L * C));
}

/**
 * Quality factor for series RLC.
 *
 * L3: Q quantifies the sharpness of resonance �� ratio of stored energy
 * to dissipated energy per cycle.
 *
 * Q_series = (1/R) * sqrt(L/C)
 *          = omega_0 * L / R
 *          = 1 / (omega_0 * C * R)
 *
 * High Q (>5): sharp resonance peak, significant overshoot, ringing
 * Low Q (<0.5): overdamped, no ringing, fast settling
 *
 * For PDN: Low Q is desirable (flat impedance profile).
 *
 * Complexity: O(1)
 * Reference: Oppenheim & Willsky (1997), Ch 4.5
 */
double pi_pdn_q_factor_series(double R, double L, double C)
{
    if (R <= 0.0 || L <= 0.0 || C <= 0.0) {
        return 0.0;
    }
    return (1.0 / R) * sqrt(L / C);
}

/**
 * Quality factor for parallel RLC.
 *
 * Q_parallel = R * sqrt(C/L)
 *            = R / (omega_0 * L)
 *            = omega_0 * C * R
 *
 * For parallel resonance: High Q gives high impedance at resonance,
 * which is useful for bandpass filters but problematic in PDN
 * (creates anti-resonance peaks).
 *
 * Complexity: O(1)
 */
double pi_pdn_q_factor_parallel(double R, double L, double C)
{
    if (R <= 0.0 || L <= 0.0 || C <= 0.0) {
        return 0.0;
    }
    return R * sqrt(C / L);
}

/**
 * Damping factor for RLC circuit.
 *
 * L3: zeta characterizes the transient response:
 *
 *   zeta = (R/2) * sqrt(C/L)
 *
 *   zeta > 1: Overdamped  �� exponential decay, no oscillation
 *   zeta = 1: Critically damped �� fastest settling without overshoot
 *   0 < zeta < 1: Underdamped �� oscillatory with exponential envelope
 *   zeta = 0: Undamped �� sustained oscillation
 *
 * For PDN transient response: zeta >= 1 is ideal.
 *
 * Complexity: O(1)
 * Reference: Oppenheim & Willsky (1997), Ch 4.5
 */
double pi_pdn_damping_factor(double R, double L, double C)
{
    if (R <= 0.0 || L <= 0.0 || C <= 0.0) {
        return 0.0;
    }
    return (R / 2.0) * sqrt(C / L);
}

/**
 * Find anti-resonance peak between two PDN stages.
 *
 * L2 Core Concept: When two capacitor stages with different SRFs are
 * placed in parallel, the inductance of one stage resonates with the
 * capacitance of the other, creating a high-impedance anti-resonance peak.
 *
 * Example: A 10uF bulk cap (ESL=5nH) and a 0.1uF ceramic (ESL=0.5nH):
 *   L_bulk resonates with C_ceramic at:
 *   f_anti = 1/(2*pi*sqrt(5e-9 * 0.1e-6)) ~ 7.1 MHz
 *
 * The peak impedance is approximated by the parallel combination of
 * the resistances at resonance, amplified by the Q:
 *   Z_peak ~ (R1 * R2) / (R1 + R2) + Q * sqrt(L1/C2)
 *
 * Complexity: O(1)
 * Reference: Smith & Bogatin (2017), Ch 7.3
 */
void pi_pdn_anti_resonance(double R1, double L1, double C1,
                            double R2, double L2, double C2,
                            double *f_anti, double *Z_peak) {
    (void)C1; (void)L2;  /* Parameters reserved for future use */
    if (!f_anti || !Z_peak) return;

    /* Anti-resonance between L of first stage and C of second stage */
    if (L1 <= 0.0 || C2 <= 0.0) {
        *f_anti = 0.0;
        *Z_peak = 0.0;
        return;
    }

    *f_anti = 1.0 / (2.0 * M_PI * sqrt(L1 * C2));

    /* Peak impedance �� at anti-resonance, the reactive parts cancel */
    /* leaving the series resistances to set the peak */
    if (R1 + R2 > 0.0) {
        double omega = 2.0 * M_PI * (*f_anti);
        double Q_anti = omega * L1 / (R1 + R2);
        *Z_peak = (R1 + R2) * sqrt(1.0 + Q_anti * Q_anti);
    } else {
        *Z_peak = 1e12; /* Infinite Q */
    }
}

/* ==========================================================================
 * L2 + L4: Voltage Ripple & Transient Response
 * ========================================================================== */

/**
 * Compute steady-state voltage ripple from periodic current draw.
 *
 * L2: A digital load switching at frequency f_clk with peak current
 * I_pulse creates voltage ripple across the PDN impedance:
 *
 *   V_ripple = I_pulse * |Z_pdn(f_clk)| * correction_factor
 *
 * The correction factor accounts for the harmonic content of the
 * current waveform. For a square wave with duty cycle D:
 *   Fundamental amplitude = I_pulse * sin(pi*D) / pi
 *
 * We use the 3rd harmonic as well for better accuracy.
 *
 * Complexity: O(N)
 */
double pi_pdn_voltage_ripple(const PiPDNModel *pdn, double I_pulse,
                              double f_clk, double duty)
{
    if (!pdn) return 0.0;
    if (duty <= 0.0) duty = 0.01;
    if (duty >= 1.0) duty = 0.99;

    /* Fundamental component of square wave */
    double I_fund = I_pulse * sin(M_PI * duty) / M_PI;
    double complex Z_fund = pi_pdn_impedance_at_freq(pdn, f_clk);

    /* Third harmonic */
    double I_3rd = I_pulse * sin(3.0 * M_PI * duty) / (3.0 * M_PI);
    double complex Z_3rd = pi_pdn_impedance_at_freq(pdn, 3.0 * f_clk);

    /* Voltage ripple is sum of absolute harmonic contributions.
     * Harmonic current can be negative depending on phase, but the
     * voltage ripple magnitude is the absolute value of each term. */
    double V_ripple = fabs(I_fund) * cabs(Z_fund) + fabs(I_3rd) * cabs(Z_3rd);
    return V_ripple;
}

/**
 * Compute transient voltage droop.
 *
 * L2 + L4: When the load current steps, the voltage droops because
 * the PDN inductance opposes instantaneous current change.
 *
 * First-order model:
 *   delta_V = I_step * (R_eff + L_eff / t_rise)
 *
 * where R_eff is the total ESR of the PDN stages and
 * L_eff is the total ESL.
 *
 * Complexity: O(N)
 */
double pi_pdn_transient_droop(const PiPDNModel *pdn, double I_step,
                               double tr_rise)
{
    if (!pdn || tr_rise <= 0.0) return 0.0;

    /* Sum effective R and L from all stages */
    double R_total = 0.0;
    double L_total = 0.0;
    for (int i = 0; i < pdn->num_stages; i++) {
        R_total += pdn->stages[i].R_series;
        L_total += pdn->stages[i].L_series;
    }

    return I_step * (R_total + L_total / tr_rise);
}

/**
 * Estimate charge support from plane capacitance.
 *
 * L2: During the first nanoseconds of a current transient, before
 * the VRM or even the decoupling capacitors respond, the plane
 * capacitance provides charge:
 *
 *   Q = C * delta_V
 *   t_support = Q / I_step
 *
 * The plane capacitance must hold the voltage within tolerance
 * until the next-fastest PDN stage responds.
 *
 * Complexity: O(1)
 */
double pi_pdn_plane_charge_support(const PiPlaneModel *plane,
                                    double V_nominal, double I_step)
{
    if (!plane || I_step <= 0.0) return 0.0;

    double C = plane->C_plane;
    if (C <= 0.0) {
        /* Compute if not already done */
        PiPlaneModel *mutable_plane = (PiPlaneModel *)plane;
        pi_pdn_plane_capacitance_compute(mutable_plane);
        C = mutable_plane->C_plane;
    }

    if (C <= 0.0) return 0.0;

    /* Allowable droop: typically 5% of nominal */
    double delta_V_allowed = V_nominal * 0.05;
    double Q_available = C * delta_V_allowed;
    return Q_available / I_step;
}

/* ==========================================================================
 * L6: Canonical Problem �� Step Response
 * ========================================================================== */

/**
 * Compute peak overshoot percentage for a second-order system.
 *
 * L6 Canonical Problem: RLC step response characterization.
 *
 * For an underdamped system (zeta < 1):
 *   overshoot_pct = 100 * exp(-pi * zeta / sqrt(1 - zeta^2))
 *
 * This is derived from the time-domain solution of the second-order
 * differential equation:
 *   d^2v/dt^2 + 2*zeta*omega0*dv/dt + omega0^2*v = omega0^2*v_in
 *
 * Complexity: O(1)
 * Reference: Oppenheim & Willsky (1997), Ch 4.5
 */
double pi_pdn_overshoot_percent(double R, double L, double C)
{
    if (R <= 0.0 || L <= 0.0 || C <= 0.0) return 100.0;

    double zeta = pi_pdn_damping_factor(R, L, C);

    if (zeta >= 1.0) {
        /* Critically damped or overdamped: no overshoot */
        return 0.0;
    }

    if (zeta <= 0.0) {
        /* Undamped: 100% overshoot */
        return 100.0;
    }

    double exponent = -M_PI * zeta / sqrt(1.0 - zeta * zeta);
    return 100.0 * exp(exponent);
}

/**
 * Compute 2% settling time for a second-order system.
 *
 * L6: Settling time is the time required for the response to stay
 * within 2% of the final value.
 *
 * For an underdamped system (zeta < 1):
 *   t_settle(2%) ~ 4 / (zeta * omega0)
 *
 * For an overdamped system (zeta > 1):
 *   t_settle(2%) ~ 4 * zeta / omega0
 *
 * where omega0 = 1/sqrt(LC) is the natural frequency.
 *
 * Complexity: O(1)
 */
double pi_pdn_settling_time(double R, double L, double C)
{
    if (R <= 0.0 || L <= 0.0 || C <= 0.0) {
        return DBL_MAX;
    }

    double omega0 = 1.0 / sqrt(L * C);
    double zeta = pi_pdn_damping_factor(R, L, C);

    if (zeta <= 0.0) {
        return DBL_MAX; /* Never settles */
    }

    if (zeta < 1.0) {
        /* Underdamped */
        return 4.0 / (zeta * omega0);
    } else {
        /* Overdamped or critically damped */
        return 4.0 * zeta / omega0;
    }
}
