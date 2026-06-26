/*
 * emc_filtering.h - EMC Filter Design and Analysis (L5-L6)
 *
 * Filter types and design methods for EMC compliance:
 *   - Low-pass, high-pass, band-pass filter analysis
 *   - Insertion loss calculation for EMC filters
 *   - Ferrite bead modeling and selection
 *   - Common-mode choke design
 *   - Feedthrough capacitor analysis
 *   - Power line filter (EMI filter) topology
 *   - Filter impedance mismatch effects
 *   - Cascaded filter analysis
 *
 * Course: MIT 6.630 / Stanford EE247 / TU Munich
 * Textbook: Paul (2006) Ch.7; Ott (2009) Ch.11-12
 */
#ifndef EMC_FILTERING_H
#define EMC_FILTERING_H

#include "emc_basics.h"
#include <complex.h>

/* ===================================================================
 * L1: Filter Type Classification
 * =================================================================== */

typedef enum {
    EMC_FILTER_LOWPASS    = 0,
    EMC_FILTER_HIGHPASS   = 1,
    EMC_FILTER_BANDPASS   = 2,
    EMC_FILTER_BANDSTOP   = 3
} emc_filter_type_t;

typedef enum {
    EMC_FILTER_TOPOLOGY_L       = 0,  /* Single L (series L, shunt C) */
    EMC_FILTER_TOPOLOGY_C       = 1,  /* Single C (shunt C) */
    EMC_FILTER_TOPOLOGY_LC      = 2,  /* L-section */
    EMC_FILTER_TOPOLOGY_CL      = 3,  /* C-section (reversed L) */
    EMC_FILTER_TOPOLOGY_PI      = 4,  /* Pi-section (C-L-C) */
    EMC_FILTER_TOPOLOGY_T       = 5,  /* T-section (L-C-L) */
    EMC_FILTER_TOPOLOGY_COMMON_CHOKE = 6
} emc_filter_topology_t;

typedef enum {
    EMC_FILTER_ELEMENT_R   = 0,
    EMC_FILTER_ELEMENT_L   = 1,
    EMC_FILTER_ELEMENT_C   = 2,
    EMC_FILTER_ELEMENT_FERRITE = 3
} emc_filter_element_type_t;

typedef struct {
    emc_filter_element_type_t type;
    double value;        /* R(Ohm), L(H), C(F), or ferrite Z@100MHz */
    double parasitic_r;  /* ESR for C, DCR for L */
    double parasitic_l;  /* ESL for C, parasitic C for L */
} emc_filter_element_t;

typedef struct {
    emc_filter_type_t     filter_type;
    emc_filter_topology_t topology;
    emc_filter_element_t  elements[6];  /* Up to 6 elements */
    int                   num_elements;
    emc_impedance_t       source_impedance;
    emc_impedance_t       load_impedance;
} emc_filter_spec_t;

/* ===================================================================
 * L3: Filter Transfer Functions
 * =================================================================== */

/**
 * Compute the voltage transfer function magnitude |H(f)| for a specified filter.
 * H(f) = V_out / V_in
 *
 * For simple RC low-pass: |H(f)| = 1 / sqrt(1 + (f/fc)^2)
 * For simple RL low-pass: |H(f)| = 1 / sqrt(1 + (f/fc)^2)
 * where fc is the -3dB cutoff frequency.
 *
 * @param filter   filter specification
 * @param freq     frequency (Hz)
 * @return  |H(f)| in linear scale (0 to 1)
 */
double emc_filter_transfer_magnitude(const emc_filter_spec_t *filter,
                                      emc_frequency_t freq);

/**
 * Compute filter insertion loss.
 * IL_dB = 20*log10(|V_without_filter| / |V_with_filter|)
 *       = -20*log10(|H(f)|)  for matched source/load
 *
 * This is the key EMC filter performance metric.
 *
 * @param filter   filter specification
 * @param freq     frequency (Hz)
 * @return  insertion loss (dB, positive = attenuation)
 */
emc_db_t emc_filter_insertion_loss(const emc_filter_spec_t *filter,
                                    emc_frequency_t freq);

/**
 * Compute the -3dB cutoff frequency for a simple RC filter.
 * fc = 1 / (2*pi*R*C)
 */
emc_frequency_t emc_rc_cutoff_frequency(double resistance, double capacitance);

/**
 * Compute the -3dB cutoff frequency for a simple LC filter.
 * fc = 1 / (2*pi*sqrt(L*C))
 */
emc_frequency_t emc_lc_cutoff_frequency(double inductance, double capacitance);

/**
 * Compute the impedance magnitude of a capacitor at a given frequency.
 * |Zc| = 1 / (2*pi*f*C)
 *
 * Includes ESL effect: Z_c_effective = sqrt((1/(2*pi*f*C))^2 + (2*pi*f*ESL)^2)
 * Self-resonant frequency: f_srf = 1/(2*pi*sqrt(L_ESL*C))
 *
 * @param freq           frequency (Hz)
 * @param capacitance    capacitance (F)
 * @param esl            equivalent series inductance (H), 0 for ideal
 * @return  impedance magnitude (Ohm)
 */
emc_impedance_t emc_capacitor_impedance(emc_frequency_t freq,
                                         double capacitance, double esl);

/**
 * Compute the impedance magnitude of an inductor at a given frequency.
 * |Zl| = 2*pi*f*L
 *
 * Includes winding capacitance effect:
 * Z_l_effective = 2*pi*f*L for f < f_srf
 * For f > f_srf, the inductor becomes capacitive!
 *
 * @param freq           frequency (Hz)
 * @param inductance     inductance (H)
 * @param parasitic_c    parallel winding capacitance (F), 0 for ideal
 * @return  impedance magnitude (Ohm)
 */
emc_impedance_t emc_inductor_impedance(emc_frequency_t freq,
                                        double inductance, double parasitic_c);

/* ===================================================================
 * L5: Ferrite Bead Analysis
 * =================================================================== */

/**
 * Ferrite bead model parameters.
 * A ferrite bead is modeled as a frequency-dependent impedance:
 * Z(f) = R(f) + j*X(f)
 *
 * Below ~1 MHz: primarily inductive (X >> R)
 * Above ~10 MHz: primarily resistive (R dominates, energy dissipated as heat)
 */
typedef struct {
    double impedance_at_100mhz;  /* |Z| at 100 MHz (Ohm), key datasheet parameter */
    double dc_resistance;        /* DCR (Ohm) */
    double rated_current;        /* Maximum DC current (A) */
    double peak_frequency;       /* Frequency of peak |Z| (Hz), typ ~100 MHz */
    double inductance_low_freq;  /* Low-frequency inductance (H) */
} emc_ferrite_bead_t;

/**
 * Estimate ferrite bead impedance at a given frequency.
 * Simplified model: Z(f) = Z_100MHz * (f / 100e6)^n
 * where n ? 0.5 to 1.0 depending on material.
 *
 * More accurate model for MnZn ferrites:
 * Z(f) ? R_p * (f/f_p)^2 / (1 + (f/f_p)^2) + j*X_p * (f/f_p) / (1 + (f/f_p)^2)
 *
 * @param bead     ferrite bead parameters
 * @param freq     frequency (Hz)
 * @param r_out    output: resistive part (Ohm), NULL to skip
 * @param x_out    output: reactive part (Ohm), NULL to skip
 */
void emc_ferrite_impedance(const emc_ferrite_bead_t *bead,
                            emc_frequency_t freq,
                            double *r_out, double *x_out);

/**
 * Compute insertion loss provided by a ferrite bead on a wire.
 * IL_dB = 20*log10((Z_bead + Z_circuit) / Z_circuit)
 *
 * where Z_circuit = source_Z + load_Z (the impedance without the bead)
 *
 * @param bead            ferrite bead parameters
 * @param freq            frequency (Hz)
 * @param circuit_impedance total circuit impedance without bead (Ohm)
 * @return  insertion loss (dB)
 */
emc_db_t emc_ferrite_insertion_loss(const emc_ferrite_bead_t *bead,
                                     emc_frequency_t freq,
                                     emc_impedance_t circuit_impedance);

/**
 * Compute the number of turns needed on a ferrite core.
 * Multiple turns increase impedance: Z_n_turns ? Z_1_turn * N^2
 *
 * However, parasitic capacitance between turns limits HF performance.
 * Optimal N is typically 1-3 for VHF, 2-5 for HF filter applications.
 *
 * @param desired_z   desired impedance at target frequency (Ohm)
 * @param z_one_turn  single-turn impedance at same frequency (Ohm)
 * @return  recommended number of turns (integer >= 1)
 */
int emc_ferrite_optimal_turns(double desired_z, double z_one_turn);

/* ===================================================================
 * L5: Common-Mode Choke Design
 * =================================================================== */

/**
 * Common-mode choke parameters.
 * A CM choke provides high impedance for common-mode currents
 * while presenting low impedance for differential-mode currents.
 */
typedef struct {
    double inductance_cm;       /* Common-mode inductance (H) */
    double leakage_inductance;  /* Differential-mode inductance (H), ~1% of L_cm */
    double winding_resistance;  /* DC resistance per winding (Ohm) */
    double winding_capacitance; /* Inter-winding capacitance (F) */
    double core_material_mur;   /* Core relative permeability */
    double core_cross_section;  /* Core cross-sectional area (m^2) */
    double core_path_length;    /* Core magnetic path length (m) */
    int    num_turns;           /* Number of turns */
} emc_cm_choke_t;

/**
 * Compute common-mode inductance of a choke on a toroidal core.
 * L_cm = (mu0 * mur * N^2 * A) / l
 *
 * @param choke   choke parameters
 * @return  common-mode inductance (H)
 */
double emc_cm_choke_inductance(const emc_cm_choke_t *choke);

/**
 * Compute common-mode insertion loss of the choke.
 * Assumes the choke is placed in series with both lines.
 *
 * IL_cm_dB = 20*log10(|1 + Z_choke_cm / (2 * Z0)|)
 *
 * where Z_choke_cm = j*omega*L_cm at low frequency
 *
 * @param choke       choke parameters
 * @param freq        frequency (Hz)
 * @param system_z0   characteristic impedance (Ohm), typically 50
 * @return  common-mode insertion loss (dB)
 */
emc_db_t emc_cm_choke_cm_insertion_loss(const emc_cm_choke_t *choke,
                                          emc_frequency_t freq,
                                          emc_impedance_t system_z0);

/**
 * Compute differential-mode insertion loss of the choke.
 * This should be minimal for the desired signal.
 *
 * IL_dm_dB = 20*log10(|1 + Z_leakage / (2 * Z0)|)
 *
 * @param choke       choke parameters
 * @param freq        frequency (Hz)
 * @param system_z0   characteristic impedance (Ohm)
 * @return  differential-mode insertion loss (dB)
 */
emc_db_t emc_cm_choke_dm_insertion_loss(const emc_cm_choke_t *choke,
                                          emc_frequency_t freq,
                                          emc_impedance_t system_z0);

/* ===================================================================
 * L5: EMI Power Line Filter Design
 * =================================================================== */

/**
 * Power line EMI filter parameters.
 * Typically a multi-stage LC filter for both CM and DM noise.
 */
typedef struct {
    double cx1;   /* X-capacitor 1 (line-to-line, F) */
    double cx2;   /* X-capacitor 2 (line-to-line, F) */
    double cy1;   /* Y-capacitor 1 (line-to-ground, F) */
    double cy2;   /* Y-capacitor 2 (line-to-ground, F) */
    double l_cm;  /* Common-mode choke inductance (H) */
    double l_dm;  /* Differential-mode inductor (H), or leakage of CM choke */
    double r_discharge; /* Discharge resistor for X-caps (Ohm), safety req */
    emc_impedance_t lisn_impedance; /* LISN impedance (Ohm), typically 50 */
} emc_power_line_filter_t;

/**
 * Compute differential-mode insertion loss for a power line filter.
 * DM noise flows line-to-line through X-caps and DM inductors.
 *
 * @param plf     power line filter parameters
 * @param freq    frequency (Hz)
 * @return  DM insertion loss (dB)
 */
emc_db_t emc_plf_dm_insertion_loss(const emc_power_line_filter_t *plf,
                                     emc_frequency_t freq);

/**
 * Compute common-mode insertion loss for a power line filter.
 * CM noise flows line-to-ground through Y-caps and CM choke.
 *
 * @param plf     power line filter parameters
 * @param freq    frequency (Hz)
 * @return  CM insertion loss (dB)
 */
emc_db_t emc_plf_cm_insertion_loss(const emc_power_line_filter_t *plf,
                                     emc_frequency_t freq);

/**
 * Compute maximum allowable Y-capacitance based on leakage current limits.
 * C_y_max = I_leakage_max / (2*pi*f_mains * V_mains)
 *
 * Safety limits: I_leakage ? 0.5 mA for consumer equipment (IEC 60950-1)
 *                I_leakage ? 3.5 mA for fixed/industrial equipment
 *
 * @param i_leakage_max   maximum allowable leakage current (A)
 * @param freq_mains       mains frequency (Hz), 50 or 60
 * @param v_mains          mains voltage (V), 120 or 230
 * @return  maximum Y-capacitance (F)
 */
double emc_max_y_capacitance(double i_leakage_max,
                              emc_frequency_t freq_mains,
                              emc_voltage_t v_mains);

/**
 * Compute discharge time constant for X-capacitors (safety requirement).
 * tau = R_discharge * C_x
 * Must be < 1s for consumer pluggable equipment (IEC 60950-1 ?2.1.1.7)
 *
 * @param r_discharge  discharge resistor (Ohm)
 * @param c_x           total X-capacitance (F)
 * @return  time constant (s)
 */
double emc_x_cap_discharge_time(double r_discharge, double c_x);

/* ===================================================================
 * L5: Cascaded / Multi-stage Filter Analysis
 * =================================================================== */

/**
 * Compute total insertion loss of cascaded filter stages.
 * IL_total_dB = IL_1 + IL_2 + ... + IL_n (assuming adequate isolation)
 *
 * With impedance mismatch buffer/attenuation between stages.
 *
 * @param il_stages_db   array of individual stage insertion losses (dB)
 * @param num_stages     number of filter stages
 * @return  total insertion loss (dB)
 */
emc_db_t emc_cascaded_il(const emc_db_t *il_stages_db, int num_stages);

/**
 * Compute the impedance mismatch factor between filter and source/load.
 * When source/load impedance differs from filter design impedance,
 * the insertion loss is modified by:
 *
 * IL_actual = IL_design + 20*log10(|(Zs+Zl)/(Z_design+Z_design)|)
 *
 * This can significantly degrade filter performance!
 *
 * @param z_actual   actual termination impedance (Ohm)
 * @param z_design   design impedance (Ohm)
 * @return  correction factor (dB, positive = worse performance)
 */
emc_db_t emc_filter_impedance_mismatch_loss(emc_impedance_t z_actual,
                                              emc_impedance_t z_design);

#endif /* EMC_FILTERING_H */