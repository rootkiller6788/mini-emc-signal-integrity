#ifndef ESD_DEVICES_H
#define ESD_DEVICES_H
#include "esd_protection.h"
#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * ESD Protection Device Models
 * Reference: Duvvury & Amerasekera (2002), Voldman (2009),
 *            IEC 61643-321, Semtech/Nexperia/ST app notes
 * ========================================================================= */

/* =========================================================================
 * L2: TVS Diode Model — Semiconductor Physics
 * ========================================================================= */

/**
 * @brief TVS diode reverse leakage current (Shockley)
 *
 * I_leakage = I_s * [exp(V / (n * V_T)) - 1]
 * V_T = k_B * T / q ≈ 25.85 mV at 300 K
 *
 * @param v_applied     Applied voltage (V, positive = reverse bias)
 * @param i_saturation  Saturation current (A)
 * @param n_ideality    Ideality factor (typically 1.0-2.0)
 * @param temperature   Junction temperature (K)
 * @return              Leakage current (A)
 */
double esd_tvs_leakage_current(double v_applied, double i_saturation,
                                double n_ideality, double temperature);

/**
 * @brief TVS diode breakdown I-V (avalanche multiplication)
 *
 * For V > V_BR:
 *   I = I_s * M(V)  where M(V) = 1 / (1 - (V/V_BR)^m)
 * The Miller exponent m ≈ 3-6 for Si junctions.
 *
 * Above snap-back for some technologies (bipolar):
 *   V drops to holding voltage V_h, then follows ohmic region.
 *
 * @param v_applied     Applied voltage (V)
 * @param v_breakdown   Breakdown voltage (V)
 * @param miller_exp    Miller exponent (m)
 * @param r_dynamic     Dynamic resistance in breakdown (ohm)
 * @param i_saturation  Saturation current (A)
 * @return              Current (A)
 */
double esd_tvs_breakdown_current(double v_applied, double v_breakdown,
                                  double miller_exp, double r_dynamic,
                                  double i_saturation);

/**
 * @brief TVS clamping voltage as function of current
 *
 * V_clamp(I) = V_BR + I * R_dynamic
 * Above the snap-back holding voltage for thyristor-type devices.
 *
 * @param current       Current through device (A)
 * @param v_breakdown   Breakdown voltage (V)
 * @param r_dynamic     Dynamic resistance (ohm)
 * @return              Clamping voltage (V)
 */
double esd_tvs_clamping_voltage(double current, double v_breakdown,
                                 double r_dynamic);

/**
 * @brief TVS maximum power dissipation (derating with temperature)
 *
 * P_max(T) = P_max_25C * (1 - D * (T - 25))
 * where D = derating factor (typically 0.5-1% per °C)
 *
 * Reference: JEDEC JESD51 thermal standards
 *
 * @param p_max_25c     Max power at 25°C (W)
 * @param temperature   Ambient temperature (°C)
 * @param derating_pct  Derating factor (%/°C as fraction, e.g., 0.008)
 * @return              Derated max power (W)
 */
double esd_tvs_power_derating(double p_max_25c, double temperature,
                               double derating_pct);

/**
 * @brief TVS junction temperature during ESD pulse
 *
 * Adiabatic heating:
 *   ΔT(t) = (1 / (ρ * c_p)) * ∫_0^t P(τ) dτ
 *
 * For rectangular TLP pulse:
 *   ΔT = P * t_pulse / (ρ * c_p * Vol)
 *
 * @param power         Instantaneous power (W)
 * @param t_pulse       Pulse duration (s)
 * @param junction_area Junction cross-section area (m²)
 * @param junction_depth Junction depth (m)
 * @return              Temperature rise (K)
 */
double esd_tvs_junction_temp_rise(double power, double t_pulse,
                                   double junction_area, double junction_depth);

/* =========================================================================
 * L2: Varistor (MOV/MLV) Model
 * ========================================================================= */

/**
 * @brief Varistor I-V characteristic
 *
 * V = C * I^β  where β ≈ 0.03-0.05 (highly nonlinear)
 * Equivalently: I = k * V^α  where α ≈ 20-33
 *
 * The exponent α (nonlinearity coefficient) defines clamping performance.
 *
 * @param voltage       Applied voltage (V)
 * @param coefficient_k Geometry/material constant (A/V^α)
 * @param alpha         Nonlinearity exponent (typical 20-50)
 * @return              Current (A)
 */
double esd_varistor_current(double voltage, double coefficient_k, double alpha);

/**
 * @brief Varistor clamping ratio
 *
 * Clamping ratio = V_clamp / V_rated
 * Typical MOV: 1.8-2.5, good ZnO: < 1.6
 *
 * @param v_clamp       Clamping voltage at specified current (V)
 * @param v_rated       Rated (max continuous operating) voltage (V)
 * @return              Clamping ratio (dimensionless)
 */
double esd_varistor_clamping_ratio(double v_clamp, double v_rated);

/**
 * @brief Varistor energy absorption capability
 *
 * E_max = k_energy * Volume^(1/β)  (empirical)
 * Typical ZnO: 200-500 J/cm³ per 8/20 μs pulse
 *
 * @param volume        Varistor volume (m³)
 * @param energy_density Energy density capability (J/m³)
 * @return              Maximum single-pulse energy (J)
 */
double esd_varistor_energy_capability(double volume, double energy_density);

/**
 * @brief Varistor aging model (degradation with number of pulses)
 *
 * V_1mA(N) = V_1mA(0) * (1 - k_aging * log10(N + 1))
 * where k_aging ≈ 0.02-0.05 for ZnO
 *
 * @param v_initial     Initial V_1mA (V)
 * @param num_pulses    Number of pulses experienced
 * @param aging_rate    Aging rate per decade of pulses
 * @return              Degraded V_1mA (V)
 */
double esd_varistor_aging(double v_initial, int num_pulses, double aging_rate);

/* =========================================================================
 * L2: Gas Discharge Tube (GDT) Model
 * ========================================================================= */

/**
 * @brief GDT spark-over voltage (DC breakdown)
 *
 * V_sparkover = f(gap, pressure, gas type)
 * Typical GDT: 90 V, 230 V, 350 V, 600 V DC spark-over
 *
 * @param gap_length      Electrode gap (m)
 * @param pressure_pa     Gas pressure (Pa)
 * @param gas_type        Gas type index: 0=Ar, 1=Ne, 2=Ar+Ne mix
 * @return                DC spark-over voltage (V)
 */
double esd_gdt_sparkover_voltage(double gap_length, double pressure_pa,
                                  int gas_type);

/**
 * @brief GDT arc voltage (glow-to-arc transition)
 *
 * Once sparked, GDT maintains ~10-30 V arc voltage regardless of current.
 * This is the key advantage: very low clamping voltage after triggering.
 *
 * @param current        Current through GDT (A)
 * @param gas_type       Gas type index
 * @return               Arc voltage (V)
 */
double esd_gdt_arc_voltage(double current, int gas_type);

/**
 * @brief GDT response time
 *
 * τ = f(gap, overvoltage ratio, gas pressure)
 * For fast-rising ESD: τ can be 50-500 ns (too slow for CDM)
 *
 * Higher overvoltage ratio (V_applied / V_dc_sparkover) reduces response time.
 *
 * @param v_applied          Applied transient voltage (V)
 * @param v_dc_sparkover     DC spark-over voltage (V)
 * @param gap_length         Electrode gap (m)
 * @return                   Response time (s)
 */
double esd_gdt_response_time(double v_applied, double v_dc_sparkover,
                              double gap_length);

/**
 * @brief GDT follow-on current extinction
 *
 * GDT maintains conduction only if I > I_hold-off.
 * For AC power: GDT may not self-extinguish (remains ON after surge passes).
 * This is the "follow-on current" problem. Must add series impedance or
 * use GDT in series with MOV.
 *
 * @param supply_voltage  DC/AC supply voltage (V)
 * @param arc_voltage     GDT arc voltage (V)
 * @param series_r        Series resistance (ohm)
 * @return                1 if self-extinction occurs, 0 if follow-on current persists
 */
int esd_gdt_extinction_possible(double supply_voltage, double arc_voltage,
                                 double series_r);

/* =========================================================================
 * L2: Polymer ESD Suppressor (PESD) Model
 * ========================================================================= */

/**
 * @brief Polymer ESD suppressor trigger voltage
 *
 * PESD devices use conductive polymer composites.
 * Below trigger: very high resistance (> 10 MΩ)
 * Above trigger: resistance collapses to < 1 Ω within < 1 ns
 *
 * Key advantage: sub-pF capacitance (no signal integrity impact).
 *
 * @param v_applied     Applied voltage (V)
 * @param v_trigger     Trigger voltage (V)
 * @param r_off         Off-state resistance (ohm)
 * @param r_on          On-state resistance (ohm)
 * @return              Current through device (A)
 */
double esd_polymer_current(double v_applied, double v_trigger,
                            double r_off, double r_on);

/* =========================================================================
 * L3: Protection Device Comparison Matrix
 * ========================================================================= */

/**
 * @brief Figure of Merit (FOM) for ESD protection device
 *
 * FOM = C_j * V_clamp  (lower is better)
 * Units: F·V / Ω (includes R_dynamic)
 * Typical FOM: 200-500 for good TVS, 2000+ for MOV
 *
 * @param capacitance   Junction capacitance (F)
 * @param v_clamp       Clamping voltage (V)
 * @param r_dynamic     Dynamic resistance (ohm)
 * @return              Figure of merit (lower is better)
 */
double esd_device_figure_of_merit(double capacitance, double v_clamp,
                                   double r_dynamic);

/**
 * @brief Compare two protection devices and return recommended
 *
 * Evaluates: clamping voltage, capacitance, response time, power rating
 * Weighted scoring: 0.35*V_clamp + 0.25*C_j + 0.20*t_response + 0.20*power
 *
 * @param dev_a         First device parameters
 * @param dev_b         Second device parameters
 * @return              1 if dev_a is better, 2 if dev_b is better, 0 if tie
 */
int esd_compare_devices(const esd_device_params_t *dev_a,
                        const esd_device_params_t *dev_b);

#ifdef __cplusplus
}
#endif
#endif /* ESD_DEVICES_H */
