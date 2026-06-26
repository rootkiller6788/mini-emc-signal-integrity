/**
 * @file emc_immunity.h
 * @brief EMC Immunity / Susceptibility — ESD, EFT, Surge, RF Immunity
 *
 * References:
 *   - IEC 61000-4-2: Electrostatic Discharge Immunity
 *   - IEC 61000-4-4: Electrical Fast Transient / Burst Immunity
 *   - IEC 61000-4-5: Surge Immunity
 *   - IEC 61000-4-6: Conducted RF Immunity
 *   - IEC 61000-4-3: Radiated RF Immunity
 *   - Paul, C.R. "Introduction to EMC" Ch.7 (2006)
 *
 * Knowledge Levels:
 *   L1: ESD voltage levels, EFT parameters, surge waveforms
 *   L2: Coupling paths for immunity threats
 *   L3: Double-exponential waveform modeling
 *   L4: Energy/power calculations for protection design
 *   L5: Protection device selection algorithms
 *   L7: IEC 61000-4-x application levels per environment
 */

#ifndef EMC_IMMUNITY_H
#define EMC_IMMUNITY_H

#include "emc_compliance.h"

/* ============================================================================
 * L1: Definitions — IEC 61000-4-2 ESD Test Levels
 * ============================================================================
 *
 * ESD Test Levels (IEC 61000-4-2):
 *   Level 1: ±2 kV contact, ±2 kV air
 *   Level 2: ±4 kV contact, ±4 kV air
 *   Level 3: ±6 kV contact, ±8 kV air
 *   Level 4: ±8 kV contact, ±15 kV air
 *
 * Special (automotive ISO 10605): ±15 kV contact, ±25 kV air
 */

typedef enum {
    EMC_ESD_LEVEL_1 = 0,
    EMC_ESD_LEVEL_2 = 1,
    EMC_ESD_LEVEL_3 = 2,
    EMC_ESD_LEVEL_4 = 3,
    EMC_ESD_LEVEL_AUTO = 4
} emc_esd_level_t;

/**
 * @brief ESD waveform parameters (IEC 61000-4-2)
 *
 * The standard ESD current waveform is modeled as a
 * double-exponential:
 *
 *   I_ESD(t) = I_peak * k * (exp(-t/tau1) - exp(-t/tau2))
 *
 * Contact discharge (4kV):
 *   I_peak = 15 A, tr = 0.7-1.0 ns (10%-90%)
 *   I30ns = 8 A, I60ns = 4 A
 *
 * Air discharge is similar but with faster rise time.
 *
 * The Human Body Model (HBM) has:
 *   C = 150 pF, R = 330 ohms (for contact)
 *   C = 330 pF, R = 330 ohms (for air, rough equivalent)
 */
typedef struct {
    double  voltage_kv;         /* Charging voltage [kV]            */
    double  capacitance_pf;     /* Source capacitance [pF]          */
    double  resistance_ohm;     /* Source resistance [ohm]          */
    double  peak_current_a;     /* Peak discharge current [A]       */
    double  rise_time_ns;       /* 10%-90% rise time [ns]           */
    double  tau1_ns;            /* Fast decay constant [ns]         */
    double  tau2_ns;            /* Slow decay constant [ns]         */
} emc_esd_params_t;

/**
 * @brief Get ESD parameters for a given test level and model
 *
 * @param level     ESD test level
 * @param is_contact 1 = contact, 0 = air discharge
 * @param params_out [out] Filled ESD parameters
 */
void emc_esd_get_params(emc_esd_level_t level, int is_contact,
                         emc_esd_params_t *params_out);

/**
 * @brief ESD double-exponential current waveform value at time t
 *
 * I(t) = I_peak * k_norm * (exp(-t/tau1) - exp(-t/tau2))
 *
 * k_norm is computed so that the peak of the expression equals I_peak.
 *
 * @param params   ESD parameters
 * @param t_ns     Time from discharge start [ns]
 * @return Current at time t [A]
 */
double emc_esd_current_waveform(const emc_esd_params_t *params, double t_ns);

/**
 * @brief Peak ESD current for given voltage (HBM model)
 *
 * I_peak ≈ V / R  (simplified)
 * More accurately from the two-pole double-exponential.
 *
 * @param params  ESD parameters
 * @return Peak current [A]
 */
double emc_esd_peak_current(const emc_esd_params_t *params);

/**
 * @brief Total ESD discharge energy
 *
 * E = 0.5 * C * V^2
 *
 * @param params  ESD parameters
 * @return Energy [J]
 */
double emc_esd_discharge_energy(const emc_esd_params_t *params);

/* ============================================================================
 * L1: Definitions — IEC 61000-4-4 EFT/Burst
 * ============================================================================
 *
 * EFT Test Levels:
 *   Level 1: ±0.5 kV (5 kHz repetition)
 *   Level 2: ±1.0 kV (5 kHz)
 *   Level 3: ±2.0 kV (5 kHz)
 *   Level 4: ±4.0 kV (2.5 kHz)
 *
 * Burst timing: 15 ms burst, 300 ms pause
 * Individual pulse: 5 ns rise, 50 ns width (50 ohm load)
 */

typedef enum {
    EMC_EFT_LEVEL_1 = 0,
    EMC_EFT_LEVEL_2 = 1,
    EMC_EFT_LEVEL_3 = 2,
    EMC_EFT_LEVEL_4 = 3
} emc_eft_level_t;

typedef struct {
    double  voltage_kv;
    double  rise_time_ns;
    double  pulse_width_ns;
    double  repetition_khz;
    double  burst_duration_ms;
    double  burst_period_ms;
} emc_eft_params_t;

void emc_eft_get_params(emc_eft_level_t level, emc_eft_params_t *params_out);

/* ============================================================================
 * L1: Definitions — IEC 61000-4-5 Surge
 * ============================================================================
 *
 * Surge waveform: 1.2/50 μs open-circuit voltage, 8/20 μs short-circuit current
 *
 * Combination Wave Generator (CWG):
 *   - Open circuit: 1.2 μs rise / 50 μs duration voltage
 *   - Short circuit: 8 μs rise / 20 μs duration current
 */

typedef enum {
    EMC_SURGE_LEVEL_1 = 0,   /* ±0.5 kV line-line, ±0.5 kV line-ground */
    EMC_SURGE_LEVEL_2 = 1,   /* ±1.0 kV line-line, ±2.0 kV line-ground */
    EMC_SURGE_LEVEL_3 = 2,   /* ±2.0 kV line-line, ±4.0 kV line-ground */
    EMC_SURGE_LEVEL_4 = 3    /* ±4.0 kV line-line, ±4.0 kV line-ground */
} emc_surge_level_t;

typedef struct {
    double  voltage_kv;
    double  source_impedance_ohm;
    double  open_circuit_rise_us;
    double  open_circuit_duration_us;
    double  short_circuit_rise_us;
    double  short_circuit_duration_us;
    double  peak_current_ka;
} emc_surge_params_t;

void emc_surge_get_params(emc_surge_level_t level, int line_to_ground,
                           emc_surge_params_t *params_out);

/* ============================================================================
 * L4: Fundamental Laws — Protection Device Energy Handing
 * ============================================================================
 *
 * TVS diode clamping: P_peak = V_clamp * I_peak
 * MOV energy rating:  E = integral(V(t) * I(t) dt)
 *
 * For surge: E ≈ V_clamp * I_peak * pulse_width  (triangular approx.)
 */

/**
 * @brief Estimate energy dissipated by a protection device
 *
 * For a surge pulse, triangular approximation:
 *   E ≈ 0.5 * V_clamp * I_peak * T_duration
 *
 * @param clamp_voltage_v   Clamping voltage [V]
 * @param peak_current_a    Peak current through device [A]
 * @param duration_s        Pulse duration [s]
 * @return Energy [J]
 */
double emc_protection_energy_surge(double clamp_voltage_v,
                                    double peak_current_a, double duration_s);

/**
 * @brief TVS diode peak power for ESD pulse
 *
 * P_peak = V_clamp * I_peak
 *
 * @param clamp_voltage_v  Clamping voltage [V]
 * @param esd_params       ESD waveform parameters
 * @return Peak power [W]
 */
double emc_tvs_peak_power_esd(double clamp_voltage_v,
                               const emc_esd_params_t *esd_params);

/* ============================================================================
 * L2: Core Concepts — RF Immunity (IEC 61000-4-3 / 4-6)
 * ============================================================================
 *
 * IEC 61000-4-3 Radiated Immunity:
 *   80-1000 MHz (and up to 6 GHz for wireless devices)
 *   Test level: 1 V/m, 3 V/m, 10 V/m, 30 V/m
 *   Modulation: 1 kHz 80% AM
 *
 * IEC 61000-4-6 Conducted Immunity:
 *   150 kHz - 80 MHz (and up to 230 MHz)
 *   Test level: 1 V, 3 V, 10 V emf
 */

typedef enum {
    EMC_RF_IMMUNITY_LEVEL_1 = 0,  /* 1 V/m or 1 V emf                    */
    EMC_RF_IMMUNITY_LEVEL_2 = 1,  /* 3 V/m or 3 V emf                    */
    EMC_RF_IMMUNITY_LEVEL_3 = 2,  /* 10 V/m or 10 V emf                  */
    EMC_RF_IMMUNITY_LEVEL_X = 3   /* Special (user-defined)               */
} emc_rf_immunity_level_t;

/**
 * @brief Convert radiated immunity field strength to induced voltage
 *
 * For a receiving structure with effective aperture A_eff:
 *   P_rx = (E^2 * A_eff) / Z0
 *   V_ind = sqrt(P_rx * R_load * 2)   (matched, open circuit ≈ 2x loaded)
 *
 * Simplified for a dipole: V_ind ≈ E * lambda / pi
 *
 * @param e_field_vpm   Electric field strength [V/m]
 * @param freq_hz       Frequency [Hz]
 * @param antenna_gain_dbi  Receiving antenna gain [dBi]
 * @return Induced open-circuit voltage [V]
 */
double emc_rf_immunity_induced_voltage(double e_field_vpm, double freq_hz,
                                        double antenna_gain_dbi);

/* ============================================================================
 * L7: Applications — Immunity Margin Analysis
 * ===========================================================================*/

/**
 * @brief Immunity test result record
 */
typedef struct {
    double  test_level;
    char    test_type[32];
    int     performance_criterion_a;  /* Pass criterion A (normal perf)  */
    int     performance_criterion_b;  /* Pass B (temp degradation)       */
    int     performance_criterion_c;  /* Pass C (loss, needs reset)      */
    char    notes[256];
} emc_immunity_result_t;

/**
 * @brief Full immunity compliance profile
 */
typedef struct {
    emc_immunity_result_t esd_contact;
    emc_immunity_result_t esd_air;
    emc_immunity_result_t eft;
    emc_immunity_result_t surge;
    emc_immunity_result_t conducted_rf;
    emc_immunity_result_t radiated_rf;
    int overall_pass;
} emc_immunity_profile_t;

#endif /* EMC_IMMUNITY_H */
