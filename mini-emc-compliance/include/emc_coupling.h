/**
 * @file emc_coupling.h
 * @brief EMI Coupling Mechanisms — Conductive, Capacitive, Inductive, Radiative
 *
 * References:
 *   - Paul, C.R. "Introduction to EMC" Ch.5-6 (2006)
 *   - Ott, H.W. "EMC Engineering" Ch.2-3 (2009)
 *   - Morrison, R. "Grounding and Shielding" (5th Ed, 2007)
 *
 * Knowledge Levels:
 *   L1: Four coupling mechanism definitions
 *   L2: Near-field vs far-field coupling regimes
 *   L3: Mutual capacitance/inductance matrices; Maxwell coupling
 *   L4: Crosstalk equations (NEXT, FEXT)
 *   L5: Coupling reduction algorithms
 */

#ifndef EMC_COUPLING_H
#define EMC_COUPLING_H

#include "emc_compliance.h"

/* ============================================================================
 * L1: Definitions — Four Coupling Mechanisms
 * ============================================================================
 *
 * 1. Conductive (Galvanic) Coupling:
 *    - Disturbance conducted through shared impedance (wires, PCB traces,
 *      ground planes)
 *    - Primary concern in power distribution networks (PDNs)
 *
 * 2. Capacitive (Electric-Field) Coupling:
 *    - Coupling through mutual capacitance C_m between conductors
 *    - Dominant at high impedance, high frequency, in near field
 *    - V_noise = j*omega*C_m*Z_load*V_source (for Z_load << Z_source)
 *
 * 3. Inductive (Magnetic-Field) Coupling:
 *    - Coupling through mutual inductance M between current loops
 *    - Dominant at low impedance, high di/dt
 *    - V_noise = j*omega*M*I_source (transformer action)
 *    - M falls off as 1/r^3 in near field
 *
 * 4. Radiative (Electromagnetic) Coupling:
 *    - Coupling through propagating EM waves
 *    - Dominant in far field (r > lambda/(2*pi))
 *    - Governed by Friis transmission equation and antenna theory
 */

/**
 * @brief Coupling type enumeration
 */
typedef enum {
    EMC_COUPLING_CONDUCTIVE = 0,
    EMC_COUPLING_CAPACITIVE = 1,
    EMC_COUPLING_INDUCTIVE = 2,
    EMC_COUPLING_RADIATIVE  = 3
} emc_coupling_type_t;

/* ============================================================================
 * L3: Mathematical Structures — Conductive (Common Impedance) Coupling
 * ============================================================================
 *
 * When two circuits share a common impedance Z_common:
 *   V_noise = I_aggressor * Z_common
 *
 * The coupling transfer function: H_c = Z_common / Z_victim
 */

/**
 * @brief Common impedance coupling parameters
 */
typedef struct {
    double  z_common_real;     /* Shared impedance real part [ohm]     */
    double  z_common_imag;     /* Shared impedance reactive part [ohm] */
    double  z_victim_real;     /* Victim circuit impedance [ohm]       */
    double  z_victim_imag;     /* Victim circuit impedance [ohm]       */
    double  aggressor_current_a; /* Noise source current [A]           */
} emc_conductive_coupling_t;

/**
 * @brief Compute noise voltage from conductive coupling
 *
 * V_noise = I_aggressor * Z_common
 *
 * @param params  Coupling parameters
 * @return Noise voltage magnitude [V]
 */
double emc_conductive_coupling_noise(const emc_conductive_coupling_t *params);

/**
 * @brief Coupling transfer ratio for conductive coupling
 *
 * Ratio = |Z_common| / |Z_victim|
 *
 * @param params  Coupling parameters
 * @return Transfer ratio (unitless, <1 means attenuation)
 */
double emc_conductive_transfer_ratio(const emc_conductive_coupling_t *params);

/* ============================================================================
 * L3+L4: Capacitive (Electric-Field) Coupling
 * ============================================================================
 *
 * Model: Two parallel conductors separated by distance d.
 *
 * Mutual capacitance approximation for two parallel wires:
 *   C_m = (pi * epsilon * L) / ln(d/a)       [F]
 *   where L = length, d = separation, a = wire radius
 *
 * For a wire over ground plane:
 *   C_m ≈ (2*pi*epsilon*L) / ln(2d/a)        [F]
 *
 * Induced voltage on victim (capacitive divider):
 *   V_victim = V_source * (j*omega*C_m*R_load) / (1 + j*omega*(C_m+C_s)*R_load)
 *
 * For low frequency (C_m*R_load << 1):
 *   V_victim ≈ j*omega*C_m*R_load * V_source
 *
 * For high frequency (C_m*R_load >> 1):
 *   V_victim ≈ V_source * C_m / (C_m + C_s)
 */

/**
 * @brief Capacitive coupling geometry parameters
 */
typedef struct {
    double  conductor_length_m;   /* Parallel length [m]               */
    double  separation_m;         /* Distance between conductors [m]   */
    double  conductor_radius_m;   /* Wire radius (or trace width/2) [m]*/
    double  height_above_ground_m;/* Height above ground plane [m]     */
    double  epsilon_r;            /* Relative permittivity of medium   */
    double  source_voltage_v;     /* Aggressor voltage [V]             */
    double  victim_load_ohm;      /* Victim load impedance [ohm]       */
    double  victim_self_cap_f;    /* Victim self-capacitance [F]       */
} emc_capacitive_coupling_t;

/**
 * @brief Compute mutual capacitance between two parallel wires
 *
 * Using the simplified formula for free-space wires:
 *   C_m = (pi * epsilon0 * epsilon_r * L) / ln(d/a)
 *
 * @param params  Coupling parameters
 * @return Mutual capacitance [F]
 */
double emc_mutual_capacitance_wires(const emc_capacitive_coupling_t *params);

/**
 * @brief Compute mutual capacitance between a wire and ground plane
 *
 * C_m ≈ (2*pi*epsilon0*epsilon_r*L) / ln(2*h/a)
 *
 * @param params  Coupling parameters
 * @return Mutual capacitance to ground plane [F]
 */
double emc_mutual_capacitance_to_plane(const emc_capacitive_coupling_t *params);

/**
 * @brief Compute induced noise voltage from capacitive coupling
 *
 * @param params  Coupling parameters
 * @param freq_hz Frequency [Hz]
 * @return Induced noise voltage magnitude [V]
 */
double emc_capacitive_coupling_noise(const emc_capacitive_coupling_t *params,
                                      double freq_hz);

/**
 * @brief Capacitive coupling crosstalk ratio in dB
 *
 * XT_dB = 20*log10(V_victim / V_source)
 *
 * @param params  Coupling parameters
 * @param freq_hz Frequency [Hz]
 * @return Crosstalk in dB (negative = attenuation)
 */
double emc_capacitive_crosstalk_db(const emc_capacitive_coupling_t *params,
                                    double freq_hz);

/* ============================================================================
 * L3+L4: Inductive (Magnetic-Field) Coupling
 * ============================================================================
 *
 * Mutual inductance between two parallel wires:
 *   M = (mu0*mu_r*L)/(2*pi) * ln(1 + (2*h/d)^2)  [H]
 *
 * For two loops: M = (mu0*mu_r*A1*A2)/(4*pi*r^3)  [H] (far-field approx)
 *
 * Induced voltage: V_noise = j*omega*M*I_source
 *
 * For a shielded twisted pair, M is dramatically reduced:
 *   M_effective = M_unshielded / (1 + j*omega*tau_shield)
 */

/**
 * @brief Inductive coupling parameters
 */
typedef struct {
    double  conductor_length_m;    /* Parallel length [m]              */
    double  separation_m;          /* Distance between conductors [m]  */
    double  height_above_ground_m; /* Height above ground plane [m]    */
    double  conductor_radius_m;    /* Wire radius [m]                  */
    double  mu_r;                  /* Relative permeability            */
    double  source_current_a;      /* Aggressor current [A]            */
    double  victim_load_ohm;       /* Victim load impedance [ohm]      */
} emc_inductive_coupling_t;

/**
 * @brief Two-loop mutual inductance (simplified)
 */
typedef struct {
    double  loop1_area_m2;         /* Source loop area [m^2]           */
    double  loop2_area_m2;         /* Victim loop area [m^2]           */
    double  separation_m;          /* Center-to-center distance [m]    */
    double  mu_r;                  /* Relative permeability            */
} emc_inductive_loop_coupling_t;

/**
 * @brief Compute mutual inductance between two parallel wires
 *
 * M = (mu0*mu_r*L)/(2*pi) * ln(1 + (2*h/d)^2)
 *
 * @param params  Coupling parameters
 * @return Mutual inductance [H]
 */
double emc_mutual_inductance_wires(const emc_inductive_coupling_t *params);

/**
 * @brief Mutual inductance between two coplanar loops
 *
 * M = (mu0*mu_r*A1*A2) / (2*pi*r^3)   (far-field approximation)
 *
 * For near-field correction, the exact formula involves
 * elliptic integrals; for EMC, this approximation is adequate
 * when r > 5*sqrt(max(A1,A2)).
 *
 * @param params  Loop coupling parameters
 * @return Mutual inductance [H]
 */
double emc_mutual_inductance_loops(const emc_inductive_loop_coupling_t *params);

/**
 * @brief Induced noise voltage from inductive coupling
 *
 * V_noise = 2*pi*f * M * I_source   (open-circuit voltage)
 * V_load = V_noise * (R_load / |R_load + j*omega*L_victim|)  (loaded)
 *
 * @param wire_params  Wire coupling parameters
 * @param freq_hz      Frequency [Hz]
 * @return Induced noise voltage magnitude [V]
 */
double emc_inductive_coupling_noise(const emc_inductive_coupling_t *wire_params,
                                     double freq_hz);

/**
 * @brief Inductive crosstalk in dB
 *
 * @param params   Wire coupling parameters
 * @param freq_hz  Frequency [Hz]
 * @return Crosstalk in dB
 */
double emc_inductive_crosstalk_db(const emc_inductive_coupling_t *params,
                                   double freq_hz);

/* ============================================================================
 * L6: Canonical Problems — Near-End / Far-End Crosstalk (NEXT/FEXT)
 * ============================================================================
 *
 * For transmission-line crosstalk:
 *
 * NEXT (Near-End Crosstalk):
 *   S_NE = V_NE / V_source
 *   NEXT_dB = 20*log10(|S_NE|)
 *
 * FEXT (Far-End Crosstalk):
 *   S_FE = V_FE / V_source
 *   For homogeneous medium (TEM): capacitive and inductive coupling cancel
 *   For inhomogeneous (microstrip): FEXT is non-zero
 *
 * Coupled-transmission-line model for two symmetric lines:
 *   NEXT ≈ (1/4) * (L_m/L_0 + C_m/C_0)              (weak coupling)
 *   FEXT ≈ (1/2) * (L_m/L_0 - C_m/C_0) * (tau / tr) (weak coupling)
 */

/**
 * @brief Crosstalk parameters for a coupled line pair
 */
typedef struct {
    double  line_length_m;         /* Coupled line length [m]          */
    double  mutual_inductance_hm;  /* Per-unit-length mutual L [H/m]   */
    double  mutual_capacitance_fm; /* Per-unit-length mutual C [F/m]   */
    double  self_inductance_hm;    /* Per-unit-length self L [H/m]     */
    double  self_capacitance_fm;   /* Per-unit-length self C [F/m]     */
    double  rise_time_s;           /* Source rise time [s]             */
    double  source_voltage_v;      /* Aggressor voltage [V]            */
    double  z_source_ohm;          /* Source impedance [ohm]           */
    double  z_load_near_ohm;       /* Near-end termination [ohm]       */
    double  z_load_far_ohm;        /* Far-end termination [ohm]        */
} emc_crosstalk_params_t;

/**
 * @brief Compute NEXT coefficient for weakly-coupled lines
 *
 * NEXT = (1/4) * (L_m/L_self + C_m/C_self)  (per-unit-length)
 *
 * @param params  Crosstalk parameters
 * @return NEXT coefficient (voltage ratio, 0 to 1)
 */
double emc_next_coefficient(const emc_crosstalk_params_t *params);

/**
 * @brief Compute FEXT coefficient for weakly-coupled lines
 *
 * FEXT = (length / (2*tr*v)) * (L_m/L_self - C_m/C_self)
 * where v = 1/sqrt(L_self * C_self)
 *
 * @param params  Crosstalk parameters
 * @return FEXT coefficient (voltage ratio)
 */
double emc_fext_coefficient(const emc_crosstalk_params_t *params);

/**
 * @brief NEXT in dB
 *
 * @param params  Crosstalk parameters
 * @return NEXT [dB]
 */
double emc_next_db(const emc_crosstalk_params_t *params);

/**
 * @brief FEXT in dB
 *
 * @param params  Crosstalk parameters
 * @return FEXT [dB]
 */
double emc_fext_db(const emc_crosstalk_params_t *params);

/* ============================================================================
 * L5: Coupling Reduction Strategies
 * ============================================================================
 *
 * Separation distance effectiveness:
 *   Capacitive: C_m ∝ 1/d       → -6 dB per doubling of separation
 *   Inductive:  M ∝ 1/d^2       → -12 dB per doubling (near-field)
 *   Radiative:  E ∝ 1/d         → -6 dB per doubling (far-field)
 */

/**
 * @brief Compute noise reduction from increased separation
 *
 * @param coupling_type  Type of coupling
 * @param d_original_m   Original separation [m]
 * @param d_new_m        New separation [m]
 * @return Noise reduction [dB] (positive = improvement)
 */
double emc_separation_improvement_db(emc_coupling_type_t coupling_type,
                                      double d_original_m, double d_new_m);

/**
 * @brief Estimate optimal shield termination for inductive coupling
 *
 * For a shield around a victim conductor, the shielding effectiveness
 * against magnetic fields depends on the shield termination impedance.
 * Best suppression occurs when the shield current creates an opposing flux.
 *
 * Cutoff frequency for shield effectiveness:
 *   f_c = R_shield / (2*pi*L_shield)
 *
 * Above f_c, the shield is effective against magnetic coupling.
 *
 * @param shield_resistance_ohm  Shield DC resistance [ohm]
 * @param shield_inductance_h    Shield self-inductance [H]
 * @return Shield cutoff frequency [Hz]
 */
double emc_shield_cutoff_frequency(double shield_resistance_ohm,
                                    double shield_inductance_h);

/**
 * @brief Estimate twisted-pair magnetic coupling reduction
 *
 * For N twists per meter, magnetic coupling is reduced by approximately:
 *   Reduction_dB ≈ 20*log10(N_twists_per_m * 0.5)
 *
 * (Each half-twist reverses the induced voltage polarity.)
 *
 * @param twists_per_m  Number of twists per meter
 * @param freq_hz       Frequency of interest [Hz]
 * @return Coupling reduction [dB]
 */
double emc_twisted_pair_reduction_db(double twists_per_m, double freq_hz);

#endif /* EMC_COUPLING_H */
