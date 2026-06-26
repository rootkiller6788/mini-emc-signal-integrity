#ifndef ESD_MODELS_H
#define ESD_MODELS_H
#include "esd_protection.h"
#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * ESD Physical Models
 * Reference: IEC 61000-4-2, ANSI/ESDA/JEDEC JS-001, Duvvury & Amerasekera (2002)
 * ========================================================================= */

/* L1: Human Body Model (HBM) parameters per JS-001-2017 */
#define ESD_HBM_R_BODY       1500.0    /* Body resistance (ohm) */
#define ESD_HBM_C_BODY       100e-12   /* Body capacitance (F) */
#define ESD_HBM_L_PARASITIC  7.5e-6    /* Parasitic inductance (H) */
#define ESD_HBM_TAU_RC       150e-9    /* RC time constant (s) */
#define ESD_HBM_RISE_TIME    2.0e-9    /* Rise time (s) */
#define ESD_HBM_CLASS_2_MAX  4000.0    /* Class 2 max voltage (V) */

/* L1: Charged Device Model (CDM) parameters per JESD22-C101 */
#define ESD_CDM_R_DISCHARGE  1.0       /* Discharge resistance (ohm) */
#define ESD_CDM_C_DEVICE_MIN 4e-12     /* Min device capacitance (F) */
#define ESD_CDM_C_DEVICE_MAX 30e-12    /* Max device capacitance (F) */
#define ESD_CDM_RISE_TIME    200e-12   /* Rise time (s) */
#define ESD_CDM_PULSE_WIDTH  1e-9      /* Pulse width (s) */

/* L1: Machine Model (MM) parameters */
#define ESD_MM_R_DISCHARGE   0.0       /* Essentially zero ohm */
#define ESD_MM_C_STORAGE     200e-12   /* Storage capacitance (F) */
#define ESD_MM_L_LOOP        0.5e-6    /* Loop inductance (H) */
#define ESD_MM_RISE_TIME     5e-9      /* Faster than HBM */

/* L1: IEC 61000-4-2 ESD gun parameters */
#define ESD_IEC_R_CHARGE     100e6     /* Charging resistor (ohm) */
#define ESD_IEC_R_DISCHARGE  330.0     /* Discharge resistor (ohm) */
#define ESD_IEC_C_STORAGE    150e-12   /* Storage capacitor (F) */
#define ESD_IEC_L_LOOP       2.0e-6    /* Loop inductance (H) */

/* IEC 61000-4-2 test levels */
#define ESD_IEC_LEVEL_1      2000.0    /* ±2 kV */
#define ESD_IEC_LEVEL_2      4000.0    /* ±4 kV */
#define ESD_IEC_LEVEL_3      6000.0    /* ±6 kV */
#define ESD_IEC_LEVEL_4      8000.0    /* ±8 kV */
#define ESD_IEC_SPECIAL      15000.0   /* Special: ±15 kV */

/* =========================================================================
 * L2: Discharge Current Models
 * ========================================================================= */

/**
 * @brief Compute HBM peak current
 *
 * Derived from lumped RLC circuit:
 *   I_peak = V_precharge / R_body
 *
 * With parasitic L, waveform is slightly underdamped:
 *   ω0 = 1/√(L*C), Q = (1/R)*√(L/C)
 *   For HBM: Q < 0.5 (overdamped) → waveform given by sum of exponentials
 *
 * @param v_precharge  Precharge voltage (V)
 * @return             Peak discharge current (A)
 */
double esd_hbm_peak_current(double v_precharge);

/**
 * @brief Compute HBM stored energy
 *
 * E = ½ * C * V²
 * For HBM at 2 kV: E = 0.5 * 100e-12 * (2000)² = 200 μJ
 */
double esd_hbm_stored_energy(double v_precharge);

/**
 * @brief Compute HBM time constant
 *
 * τ = R_body * C_body ≈ 1500 * 100e-12 = 150 ns
 */
double esd_hbm_time_constant(void);

/* =========================================================================
 * L2: CDM Model Functions
 * ========================================================================= */

/**
 * @brief Compute CDM peak current
 *
 * I_peak = V_precharge / R_discharge
 * With R_discharge ≈ 1 Ω (very low, hence high peak current)
 *
 * But bandwidth-limited by intrinsic device RLC network.
 * More accurate: I_peak ≈ C_device * V * dV/dt for t < 400 ps
 *
 * @param v_precharge   Precharge voltage (V)
 * @param c_device      Device capacitance to ground plane (F)
 * @return              Peak discharge current (A)
 */
double esd_cdm_peak_current(double v_precharge, double c_device);

/**
 * @brief Compute CDM stored energy
 *
 * E = ½ * C_device * V²
 * For CDM at 500 V, C_device = 10 pF: E = 1.25 μJ (much less than HBM)
 *
 * Despite lower energy, CDM is more dangerous due to extremely fast
 * rise time (< 400 ps) causing gate oxide breakdown before protection
 * can turn on.
 *
 * @param v_precharge  Precharge voltage (V)
 * @param c_device     Device capacitance (F)
 * @return             Stored energy (J)
 */
double esd_cdm_stored_energy(double v_precharge, double c_device);

/* =========================================================================
 * L2: MM Model Functions
 * ========================================================================= */

/**
 * @brief Compute MM peak current
 *
 * MM has essentially zero resistance (shorting bar) → extremely high peak.
 * I_peak = V / √(L_loop / C_storage)  [underdamped LC]
 *
 * For 200 V MM: I_peak can reach 3-5 A (oscillatory)
 *
 * @param v_precharge  Precharge voltage (V)
 * @return             Peak discharge current (A)
 */
double esd_mm_peak_current(double v_precharge);

/**
 * @brief Compute MM oscillation frequency
 *
 * f_osc = 1 / (2π √(L_loop * C_storage))
 * For typical MM: f_osc ≈ 10-20 MHz
 *
 * The ringing waveform causes multiple stress cycles per discharge.
 */
double esd_mm_oscillation_frequency(void);

/* =========================================================================
 * L2: IEC 61000-4-2 Model Functions
 * ========================================================================= */

/**
 * @brief Compute IEC 61000-4-2 peak current for contact discharge
 *
 * Per IEC 61000-4-2 Table 1:
 *   Level 2 (4 kV):  I_peak = 15 A
 *   Level 3 (6 kV):  I_peak = 22.5 A
 *   Level 4 (8 kV):  I_peak = 30 A
 *
 * Linear interpolation: I_peak = 3.75 * V_test(kV)
 *
 * @param v_test  Test voltage (V)
 * @return        Peak current (A)
 */
double esd_iec_peak_current(double v_test);

/**
 * @brief Compute IEC 61000-4-2 rise time
 *
 * tr (10%-90%) = 0.8 ± 0.2 ns for contact discharge
 *
 * @return  Rise time (s)
 */
double esd_iec_rise_time(void);

/**
 * @brief Compute IEC 61000-4-2 current at 30 ns
 *
 * Secondary peak parameter: I_30ns ≈ 0.4 * I_peak
 *
 * @param v_test  Test voltage (V)
 * @return        Current at 30 ns (A)
 */
double esd_iec_current_at_30ns(double v_test);

/**
 * @brief Compute IEC 61000-4-2 current at 60 ns
 *
 * I_60ns ≈ 0.2 * I_peak
 *
 * @param v_test  Test voltage (V)
 * @return        Current at 60 ns (A)
 */
double esd_iec_current_at_60ns(double v_test);

/**
 * @brief Compute IEC stored energy
 *
 * E = ½ * 150e-12 * V²
 * At 8 kV: E = 4.8 mJ (significant)
 */
double esd_iec_stored_energy(double v_test);

/* =========================================================================
 * L2: TLP Model Functions
 * ========================================================================= */

/**
 * @brief Compute TLP pulse characteristics
 *
 * TLP injects a rectangular current pulse:
 *   I = V_charge / (Z0 + R_DUT)
 *   Pulse width: 100 ns standard
 *
 * Used to characterize protection device I-V curve by stepping
 * voltage and measuring quasi-static response.
 *
 * @param v_charge    Charge line voltage (V)
 * @param z0_tlp      TLP system impedance (ohm, typically 50)
 * @param r_dut       DUT resistance (ohm)
 * @return            Pulse current (A)
 */
double esd_tlp_pulse_current(double v_charge, double z0_tlp, double r_dut);

/**
 * @brief Compute TLP pulse energy
 *
 * E = I_pulse * V_dut * t_pulse
 *
 * @param i_pulse     Pulse current (A)
 * @param v_dut       Voltage across DUT (V)
 * @param t_pulse     Pulse width (s, typically 100e-9)
 * @return            Pulse energy (J)
 */
double esd_tlp_pulse_energy(double i_pulse, double v_dut, double t_pulse);

/* =========================================================================
 * L3: Mathematical Models — Field Coupling
 * ========================================================================= */

/**
 * @brief ESD electric field at distance d from discharge point
 *
 * E-field from a point charge source (quasi-static approximation):
 *   E(d) ≈ (1 / (4π ε0)) * (Q / d²)
 *   where Q = C * V is the charge transferred
 *
 * For IEC 4 kV: Q = 150e-12 * 4000 = 0.6 μC
 * At d = 0.1 m: E ≈ (9e9) * (0.6e-6) / 0.01 ≈ 540 kV/m
 *
 * @param charge      Transferred charge (C)
 * @param distance    Distance from discharge point (m)
 * @return            Electric field magnitude (V/m)
 */
double esd_e_field_point_charge(double charge, double distance);

/**
 * @brief ESD magnetic field from discharge current loop
 *
 * B = μ0 * I / (2π * r) for a long straight conductor
 *
 * At I_peak = 30 A, r = 0.01 m: B ≈ (4π×10⁻⁷ * 30) / (2π * 0.01) = 0.6 μT
 *
 * @param current     Discharge current (A)
 * @param distance    Distance from conductor (m)
 * @return            Magnetic flux density (T)
 */
double esd_b_field_current(double current, double distance);

/**
 * @brief Mutual inductance between two parallel traces
 *
 * M ≈ (μ0 * l / 2π) * [ln(2l / s) - 1 + s/l]
 * for l >> s (length >> separation)
 *
 * Reference: Grover (1946), Rosa (1908)
 *
 * @param length        Trace length (m)
 * @param separation    Trace separation (m)
 * @return              Mutual inductance (H)
 */
double esd_mutual_inductance_parallel(double length, double separation);

/**
 * @brief Characteristic impedance of a wire above ground plane
 *
 * Z0 ≈ (60 / √ε_r) * ln(4h / d)  for h >> d
 * where h = height above plane, d = wire diameter
 *
 * @param height       Height above plane (m)
 * @param diameter     Wire diameter (m)
 * @param epsilon_r    Relative permittivity
 * @return             Characteristic impedance (ohm)
 */
double esd_wire_impedance_above_plane(double height, double diameter,
                                       double epsilon_r);

#ifdef __cplusplus
}
#endif
#endif /* ESD_MODELS_H */
