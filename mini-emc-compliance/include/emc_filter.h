/**
 * @file emc_filter.h
 * @brief EMI Filter Design for EMC Compliance
 *
 * References:
 *   - Paul, C.R. "Introduction to EMC" Ch.8 (2006)
 *   - Ott, H.W. "EMC Engineering" Ch.16 (2009)
 *   - Ozenbaugh, R.L. "EMI Filter Design" (3rd Ed, 2012)
 *   - CISPR 17 (EMI filter measurement methods)
 *
 * Knowledge Levels:
 *   L1: CM/DM filter definitions; insertion loss
 *   L2: Filter topologies (L, Pi, T, multi-stage)
 *   L3: Transfer functions and s-domain analysis
 *   L4: Insertion loss theory (CISPR 17 method)
 *   L5: Filter component selection algorithms
 *   L6: Mains EMI filter design for SMPS
 */

#ifndef EMC_FILTER_H
#define EMC_FILTER_H

#include "emc_compliance.h"

/* ============================================================================
 * L1: Definitions — EMI Filter Fundamentals
 * ============================================================================
 *
 * Insertion Loss (IL):
 *   IL = 20*log10(|V_without_filter| / |V_with_filter|)  [dB]
 *
 * A filter with 40 dB insertion loss at a given frequency reduces
 * the conducted emission at that frequency by a factor of 100.
 *
 * Differential-Mode (DM) Filter: Filters noise between Line and Neutral.
 * Common-Mode (CM) Filter: Filters noise between Line+Neutral and Ground.
 *
 * Key parameters:
 *   - Corner frequency f_c = 1/(2*pi*sqrt(L*C))
 *   - For a single LC stage: -40 dB/decade above f_c
 *   - CM choke saturation current
 *   - Safety capacitor ratings (X1/X2/Y1/Y2)
 */

/**
 * @brief Filter topology
 */
typedef enum {
    EMC_FILTER_L_SERIES    = 0,   /* Series L, shunt C (LC low-pass)     */
    EMC_FILTER_PI          = 1,   /* C-L-C (Pi configuration)            */
    EMC_FILTER_T           = 2,   /* L-C-L (T configuration)             */
    EMC_FILTER_SINGLE_C    = 3,   /* Single shunt capacitor              */
    EMC_FILTER_SINGLE_L    = 4,   /* Single series inductor              */
    EMC_FILTER_LC_CL       = 5,   /* C-L (capacitor-input)               */
    EMC_FILTER_TWO_STAGE   = 6    /* Two cascaded LC stages              */
} emc_filter_topology_t;

/**
 * @brief EMI filter design parameters
 */
typedef struct {
    double  source_impedance_ohm;
    double  load_impedance_ohm;
    double  cutoff_freq_hz;
    double  required_attenuation_db;
    double  at_attenuation_freq_hz;
    emc_filter_topology_t topology;
    int     is_common_mode;       /* 1=CM filter, 0=DM filter           */
} emc_filter_design_params_t;

/**
 * @brief EMI filter component values
 */
typedef struct {
    double  l1_h;                 /* Series inductor 1 [H]              */
    double  l2_h;                 /* Series inductor 2 (T or 2nd stage) */
    double  c1_f;                 /* Shunt capacitor 1 [F]              */
    double  c2_f;                 /* Shunt capacitor 2 (Pi or stage 2)  */
    double  cm_choke_h;           /* Common-mode choke inductance [H]   */
    double  leakage_inductance_h; /* CM choke leakage (acts as DM L)    */
} emc_filter_values_t;

/**
 * @brief Calculate LC filter component values for a given cutoff
 *
 * For a single LC section:
 *   f_c = 1 / (2*pi*sqrt(L*C))
 *
 * The characteristic impedance (for L-match):
 *   Z0 = sqrt(L/C)
 *
 * Optimal match: Z0 = sqrt(Z_source * Z_load)
 *
 * @param params      Filter design parameters
 * @param values_out  [out] Computed component values
 */
void emc_filter_calculate_lc(const emc_filter_design_params_t *params,
                              emc_filter_values_t *values_out);

/**
 * @brief Calculate insertion loss for an EMI filter
 *
 * IL(f) = 20*log10(|V_no_filter| / |V_with_filter|)
 *
 * For a single LC low-pass, the transfer function is:
 *   H(s) = 1 / (1 + s*L/R + s^2*L*C)
 *
 * @param values     Filter component values
 * @param topology   Filter topology
 * @param freq_hz    Frequency of interest [Hz]
 * @param z_source   Source impedance [ohm]
 * @param z_load     Load impedance [ohm]
 * @return Insertion loss [dB]
 */
double emc_filter_insertion_loss(const emc_filter_values_t *values,
                                  emc_filter_topology_t topology,
                                  double freq_hz,
                                  double z_source, double z_load);

/**
 * @brief Find frequency where filter achieves required attenuation
 *
 * @param values           Filter component values
 * @param topology         Filter topology
 * @param z_source         Source impedance [ohm]
 * @param z_load           Load impedance [ohm]
 * @param required_attn_db Required attenuation in dB
 * @return Frequency where attenuation is achieved [Hz], or INFINITY
 */
double emc_filter_attenuation_frequency(const emc_filter_values_t *values,
                                         emc_filter_topology_t topology,
                                         double z_source, double z_load,
                                         double required_attn_db);

/* ============================================================================
 * L5: Algorithms — CM Choke Design
 * ============================================================================
 *
 * Common-mode choke:
 *   - Two windings on a single magnetic core
 *   - For CM current: windings are in phase → high inductance
 *   - For DM current: windings are opposite → inductance cancels
 *
 * CM inductance: L_cm = N^2 * A_L
 *   where A_L = core inductance factor [H/turn^2]
 *   N = number of turns
 *
 * DM leakage inductance: L_leak ≈ L_cm * (1 - k)
 *   where k = coupling coefficient (typically 0.98-0.995)
 *
 * Saturation constraint:
 *   I_cm_max < B_sat * l_e / (mu*N)   (not to exceed core B_sat)
 */

/**
 * @brief CM choke design parameters
 */
typedef struct {
    double  al_nh_per_turn2;      /* Core A_L factor [nH/turn^2]       */
    double  required_cm_inductance_h;  /* Required CM inductance [H]   */
    double  max_cm_current_a;     /* Maximum CM current [A]            */
    double  coupling_coefficient; /* Typical: 0.98 to 0.995            */
    double  core_bsat_t;          /* Core saturation flux density [T]  */
    double  core_ae_mm2;          /* Core effective area [mm^2]        */
    double  core_le_mm;           /* Core effective path length [mm]   */
    double  initial_permeability; /* Core initial permeability         */
} emc_cm_choke_params_t;

/**
 * @brief CM choke design result
 */
typedef struct {
    int     turns;                /* Required number of turns           */
    double  achieved_cm_h;        /* Actual CM inductance [H]           */
    double  leakage_inductance_h; /* DM leakage inductance [H]         */
    double  saturation_current_a; /* Current at which core saturates [A]*/
    int     is_safe;              /* 1 if max current < sat current     */
} emc_cm_choke_result_t;

/**
 * @brief Design a common-mode choke
 *
 * @param params      Choke design parameters
 * @param result_out  [out] Design result
 */
void emc_cm_choke_design(const emc_cm_choke_params_t *params,
                          emc_cm_choke_result_t *result_out);

/**
 * @brief Compute CM choke impedance vs frequency
 *
 * |Z_cm| = |j*w*L_cm| = 2*pi*f*L_cm
 *
 * Includes the effect of core losses at high frequency:
 *   Z_cm = j*w*L_cm + R_core
 *   R_core increases with frequency due to eddy currents.
 *
 * @param choke      Choke design result
 * @param freq_hz    Frequency [Hz]
 * @param core_loss_factor  Loss resistance scaling factor (0 to 1)
 * @return CM impedance magnitude [ohm]
 */
double emc_cm_choke_impedance(const emc_cm_choke_result_t *choke,
                               double freq_hz, double core_loss_factor);

/* ============================================================================
 * L6: Canonical Problems — Mains EMI Filter for SMPS
 * ============================================================================
 *
 * A typical SMPS mains EMI filter contains:
 *   - X-capacitors (across Line-Neutral) for DM filtering
 *   - Y-capacitors (Line-Ground, Neutral-Ground) for CM filtering
 *   - CM choke
 *   - Optional DM choke (or use CM choke leakage)
 *
 * Safety capacitor types:
 *   X1: impulse-tested > 2.5 kV (industrial)
 *   X2: impulse-tested > 2.5 kV (residential)
 *   Y1: impulse-tested > 8 kV (bridged insulation)
 *   Y2: impulse-tested > 5 kV (basic insulation)
 *
 * Maximum Y-cap values limited by leakage current:
 *   I_leak = 2*pi*f_line * C_y * V_line  (must be < 3.5 mA for most devices)
 */

/**
 * @brief SMPS mains EMI filter parameters
 */
typedef struct {
    double  line_voltage_vrms;    /* AC mains voltage [Vrms]            */
    double  line_freq_hz;         /* Line frequency (50 or 60) [Hz]    */
    double  switching_freq_hz;    /* SMPS switching frequency [Hz]     */
    double  max_load_power_w;     /* Maximum load power [W]            */
    double  target_ce_margin_db;  /* Desired conducted emission margin */
    double  max_leakage_current_ma; /* Max earth leakage current [mA]  */
    double  source_impedance_ohm; /* LISN impedance (typ. 50 ohm)      */
} emc_mains_filter_params_t;

/**
 * @brief SMPS mains filter component values
 */
typedef struct {
    double  cx1_f;                /* First X-capacitor [F]             */
    double  cx2_f;                /* Second X-capacitor [F] (Pi config) */
    double  cy1_f;                /* Line-to-ground Y-cap [F]          */
    double  cy2_f;                /* Neutral-to-ground Y-cap [F]       */
    double  cm_choke_h;           /* CM choke inductance [H]           */
    double  dm_choke_h;           /* Optional DM choke [H]             */
    double  leakage_current_ma;   /* Computed earth leakage [mA]       */
    int     leakage_ok;           /* 1 if leakage within limit         */
} emc_mains_filter_values_t;

/**
 * @brief Design a mains EMI filter for an SMPS
 *
 * @param params       Mains filter design parameters
 * @param values_out   [out] Computed component values
 */
void emc_mains_filter_design(const emc_mains_filter_params_t *params,
                              emc_mains_filter_values_t *values_out);

/**
 * @brief Compute mains filter insertion loss at a given frequency
 *
 * Evaluates the full DM+CM filter response.
 *
 * @param values      Filter component values
 * @param freq_hz     Frequency [Hz]
 * @param source_z    Source (LISN) impedance [ohm]
 * @param load_z      Load impedance [ohm]
 * @return Total insertion loss [dB]
 */
double emc_mains_filter_loss(const emc_mains_filter_values_t *values,
                              double freq_hz, double source_z, double load_z);

/**
 * @brief Estimate minimum required filter attenuation
 *
 * Compares worst-case SMPS harmonic emission to the CISPR limit
 * and computes the required filter attenuation.
 *
 * @param worst_emission_dbuv  Worst-case SMPS emission without filter [dBuV]
 * @param limit_dbuv           CISPR limit [dBuV]
 * @param target_margin_db     Desired margin below limit [dB]
 * @return Required filter insertion loss [dB]
 */
double emc_filter_required_attenuation(double worst_emission_dbuv,
                                        double limit_dbuv,
                                        double target_margin_db);

/* ============================================================================
 * L5: Filter Component Parasitic Effects
 * ============================================================================
 *
 * Real capacitors have equivalent series inductance (ESL) and resistance (ESR).
 * Real inductors have inter-winding capacitance (IWC) and DC resistance (DCR).
 *
 * Capacitor self-resonant frequency: f_srf = 1 / (2*pi*sqrt(ESL*C))
 * Above f_srf, the capacitor behaves as an inductor → filter performance degrades.
 *
 * Inductor self-resonant frequency: f_srf = 1 / (2*pi*sqrt(IWC*L))
 * Above f_srf, the inductor behaves as a capacitor.
 */

/**
 * @brief Parasitic-aware capacitor impedance
 *
 * Z_cap = ESR + j*(w*ESL - 1/(w*C))
 *
 * @param capacitance_f  Nominal capacitance [F]
 * @param esl_h          Equivalent series inductance [H]
 * @param esr_ohm        Equivalent series resistance [ohm]
 * @param freq_hz        Frequency [Hz]
 * @param z_real         [out] Real part of impedance [ohm]
 * @param z_imag         [out] Imaginary part of impedance [ohm]
 */
void emc_capacitor_impedance_parasitic(double capacitance_f,
                                        double esl_h, double esr_ohm,
                                        double freq_hz,
                                        double *z_real, double *z_imag);

/**
 * @brief Parasitic-aware inductor impedance
 *
 * Z_ind = DCR + j*w*L / (1 - w^2*L*IWC)
 *
 * @param inductance_h   Nominal inductance [H]
 * @param iwc_f          Inter-winding capacitance [F]
 * @param dcr_ohm        DC resistance [ohm]
 * @param freq_hz        Frequency [Hz]
 * @param z_real         [out] Real part [ohm]
 * @param z_imag         [out] Imaginary part [ohm]
 */
void emc_inductor_impedance_parasitic(double inductance_h,
                                       double iwc_f, double dcr_ohm,
                                       double freq_hz,
                                       double *z_real, double *z_imag);

/**
 * @brief Find self-resonant frequency of a capacitor
 *
 * f_srf = 1 / (2*pi*sqrt(ESL*C))
 *
 * @param c_f    Capacitance [F]
 * @param esl_h  Equivalent series inductance [H]
 * @return Self-resonant frequency [Hz]
 */
double emc_cap_self_resonant_freq(double c_f, double esl_h);

/**
 * @brief Find self-resonant frequency of an inductor
 *
 * f_srf = 1 / (2*pi*sqrt(IWC*L))
 *
 * @param l_h    Inductance [H]
 * @param iwc_f  Inter-winding capacitance [F]
 * @return Self-resonant frequency [Hz]
 */
double emc_ind_self_resonant_freq(double l_h, double iwc_f);

#endif /* EMC_FILTER_H */
