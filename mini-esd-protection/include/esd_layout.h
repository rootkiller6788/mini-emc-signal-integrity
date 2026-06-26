#ifndef ESD_LAYOUT_H
#define ESD_LAYOUT_H
#include "esd_protection.h"
#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * ESD-Optimized PCB Layout Design Rules
 * Reference: Paul (2006), Ott (2009), IPC-2221, IEC 61340-5-1
 * ========================================================================= */

/* =========================================================================
 * L2: Physical Layout Parameters
 * ========================================================================= */

/**
 * @brief Compute microstrip trace capacitance per unit length
 *
 * C_per_m = (ε0 * ε_eff * w) / h  for w/h > 1
 * ε_eff = (ε_r + 1)/2 + (ε_r - 1)/2 * 1/√(1 + 12h/w)
 *
 * @param w              Trace width (m)
 * @param h              Substrate height (m)
 * @param epsilon_r      Relative permittivity
 * @return               Capacitance per meter (F/m)
 */
double esd_trace_capacitance_per_meter(double w, double h, double epsilon_r);

/**
 * @brief Compute microstrip trace inductance per unit length
 *
 * L_per_m = Z0² * C_per_m  (from LC = ε_eff / c0²)
 * or L_per_m = Z0 * √(ε_eff) / c0
 *
 * @param z0             Characteristic impedance (ohm)
 * @param epsilon_eff    Effective relative permittivity
 * @return               Inductance per meter (H/m)
 */
double esd_trace_inductance_per_meter(double z0, double epsilon_eff);

/**
 * @brief Compute effective dielectric constant for microstrip
 *
 * ε_eff = (ε_r + 1)/2 + (ε_r - 1)/2 * 1/√(1 + 12h/w)
 *
 * @param epsilon_r      Relative permittivity of substrate
 * @param w              Trace width (m)
 * @param h              Substrate height (m)
 * @return               Effective relative permittivity
 */
double esd_effective_epsilon(double epsilon_r, double w, double h);

/* =========================================================================
 * L3: Spark Gap Design
 * ========================================================================= */

/**
 * @brief Compute spark gap breakdown voltage on PCB
 *
 * For PCB spark gaps (air at 1 atm):
 *   V_bd ≈ 3000 * d_gap  (V for d in mm, for d > 0.01 mm)
 *
 * Spark gaps are a zero-cost primary ESD protection on PCBs.
 * Limits: inconsistent triggering, degradation with use, no clamping after arc.
 *
 * @param gap_distance   Gap between electrodes (m)
 * @param pressure_pa    Air pressure (Pa, standard = 101325)
 * @return               Breakdown voltage (V)
 */
double esd_spark_gap_breakdown(double gap_distance, double pressure_pa);

/**
 * @brief Compute spark gap energy dissipation per discharge
 *
 * E = V_arc * I_peak * t_duration
 * Arc voltage ≈ 20-50 V for air
 *
 * @param v_arc          Arc voltage (V)
 * @param i_peak         Peak current (A)
 * @param t_duration     Arc duration (s)
 * @return               Energy dissipated (J)
 */
double esd_spark_gap_energy(double v_arc, double i_peak, double t_duration);

/* =========================================================================
 * L3: Via Design for ESD Path
 * ========================================================================= */

/**
 * @brief Compute via inductance
 *
 * L_via ≈ (h / 5) * [1 + ln(4h / d)]  (nH for h, d in mm)
 * where h = via height (board thickness), d = via diameter
 *
 * Reference: Goldfarb & Pucel (1989), Johnson & Graham (1993)
 *
 * @param height         Via height / board thickness (m)
 * @param diameter       Via diameter (m)
 * @return               Via inductance (H)
 */
double esd_via_inductance(double height, double diameter);

/**
 * @brief Compute via-to-via coupling capacitance
 *
 * C_coupling ≈ (πε0 ε_r * h) / cosh⁻¹(s / d)
 * where s = center-to-center spacing, d = via diameter
 *
 * @param spacing        Center-to-center spacing (m)
 * @param diameter       Via diameter (m)
 * @param height         Via height (m)
 * @param epsilon_r      Relative permittivity
 * @return               Coupling capacitance (F)
 */
double esd_via_coupling_capacitance(double spacing, double diameter,
                                     double height, double epsilon_r);

/**
 * @brief Compute number of stitching vias needed
 *
 * To achieve target inductance L_target with L_per_via:
 *   N = ceil(L_per_via / L_target)
 *
 * For ESD return path, total L should be < 0.5 nH for GHz-range
 * ESD components.
 *
 * @param l_per_via      Inductance per via (H)
 * @param l_target       Target total inductance (H)
 * @return               Number of vias needed
 */
int esd_stitching_via_count(double l_per_via, double l_target);

/* =========================================================================
 * L4: Ground Plane Design
 * ========================================================================= */

/**
 * @brief Compute ground plane impedance at frequency f
 *
 * For solid plane: Z_gnd ≈ R_dc + jωL_plane
 * R_dc = ρ / (w * t) where w = effective width
 *
 * For slotted/meshed plane: Z significantly higher.
 * Slots in ground plane are ESD hazard — they force return current
 * to detour, increasing loop area and inductance.
 *
 * @param frequency      Frequency (Hz)
 * @param width          Effective conductor width (m)
 * @param thickness      Copper thickness (m)
 * @param length         Plane length (m)
 * @param resistivity    Resistivity of copper (ohm·m, 1.68e-8)
 * @return               Impedance magnitude (ohm)
 */
double esd_ground_plane_impedance(double frequency, double width,
                                   double thickness, double length,
                                   double resistivity);

/**
 * @brief Compute ground bounce voltage from ESD
 *
 * V_bounce = L_gnd * dI/dt + R_gnd * I
 * For ESD: dI/dt ≈ 15 A / 1 ns = 15 GA/s → V_bounce significant
 *
 * This is why low-inductance grounding is critical.
 *
 * @param l_ground       Ground path inductance (H)
 * @param r_ground       Ground path resistance (ohm)
 * @param i_peak         Peak ESD current (A)
 * @param t_rise         Rise time (s)
 * @return               Ground bounce voltage (V)
 */
double esd_ground_bounce(double l_ground, double r_ground,
                          double i_peak, double t_rise);

/**
 * @brief Design ground ring around PCB perimeter
 *
 * Width recommendation:
 *   w_ring ≥ 2.5 mm for ESD Class 2
 *   w_ring ≥ 5.0 mm for ESD Class 3
 *
 * Ground ring must be connected to chassis at multiple points.
 *
 * @param esd_class      ESD sensitivity class
 * @return               Recommended ring width (m)
 */
double esd_ground_ring_width(esd_sensitivity_class_t esd_class);

/* =========================================================================
 * L5: Guard Trace & Isolation
 * ========================================================================= */

/**
 * @brief Compute isolation distance for ESD flashover prevention
 *
 * Flashover voltage across PCB surface:
 *   V_flashover ≈ 20 kV/cm for clean, dry FR4
 *   V_flashover ≈ 5 kV/cm for contaminated, humid FR4
 *
 * d_min = V_esd / E_flashover
 *
 * @param v_esd          ESD voltage (V)
 * @param contamination  0=clean, 1=contaminated
 * @param humidity_pct    Relative humidity (%)
 * @return               Minimum isolation distance (m)
 */
double esd_flashover_distance(double v_esd, int contamination,
                               double humidity_pct);

/**
 * @brief Compute guard ring impedance
 *
 * Z_guard = R_ring + jωL_ring
 * Must be << Z_signal at ESD frequencies for effective shunting.
 *
 * @param width          Guard trace width (m)
 * @param thickness      Copper thickness (m)
 * @param length         Guard trace length (m)
 * @param frequency      Frequency (Hz)
 * @return               Guard trace impedance magnitude (ohm)
 */
double esd_guard_ring_impedance(double width, double thickness,
                                 double length, double frequency);

/* =========================================================================
 * L5: Connector ESD Layout
 * ========================================================================= */

/**
 * @brief Compute optimal ESD protection placement distance from connector
 *
 * Rule: Place protection < 10 mm from connector (or point of ESD entry).
 *
 * Inductance from trace: L ≈ 0.8 nH/mm for typical 0.2 mm wide trace
 * Voltage developed: V = L * dI/dt
 * For 10 mm: L = 8 nH, dI/dt = 15 GA/s → V = 120 V extra overshoot
 *
 * @param distance       Distance from connector (m)
 * @param trace_width    Trace width (m)
 * @param i_peak         Peak current (A)
 * @param t_rise         Rise time (s)
 * @return               Additional overshoot voltage (V)
 */
double esd_placement_overshoot(double distance, double trace_width,
                                double i_peak, double t_rise);

/**
 * @brief Compute connector shell grounding impedance
 *
 * Connector shell must have very low impedance to chassis.
 * Typically: R_shell < 2.5 mΩ, L_shell < 2.5 nH.
 *
 * Multiple ground tabs/springs reduce inductance:
 * L_effective = L_single / √N
 *
 * @param l_single       Single contact inductance (H)
 * @param n_contacts     Number of ground contacts
 * @return               Effective inductance (H)
 */
double esd_connector_ground_inductance(double l_single, int n_contacts);

/**
 * @brief Compute ESD current redistribution in connector pins
 *
 * ESD current splits among N ground pins based on their impedance.
 * I_pin_k = I_total * (Y_k / sum(Y_i))
 *
 * @param i_total        Total ESD current (A)
 * @param pin_impedance  Impedance per pin (ohm), length n_pins
 * @param n_pins         Number of ground pins
 * @param pin_currents   Output: current per pin (A), length n_pins
 */
void esd_connector_current_split(double i_total,
                                  const double *pin_impedance, int n_pins,
                                  double *pin_currents);

/* =========================================================================
 * L6: Complete PCB Stackup ESD Evaluation
 * ========================================================================= */

/**
 * @brief Evaluate PCB stackup for ESD immunity
 *
 * Computes overall Figure of Merit for a given stackup:
 *   FOM = w1 * (1/Z_gnd) + w2 * (1/L_via) + w3 * (ε_r_eff)
 *
 * Higher FOM = better ESD immunity
 *
 * @param layout        Layout parameters
 * @return              ESD immunity figure of merit (higher = better)
 */
double esd_stackup_evaluate(const esd_layout_params_t *layout);

/**
 * @brief Compute ESD current path total inductance
 *
 * L_total = L_connector + L_trace + L_via + L_plane
 *
 * Critical parameter for ground bounce estimation.
 *
 * @param layout        Layout parameters
 * @param trace_length  ESD current path trace length (m)
 * @return              Total inductance (H)
 */
double esd_current_path_inductance(const esd_layout_params_t *layout,
                                    double trace_length);

/**
 * @brief Compute the resonant frequency of the ESD discharge path
 *
 * f_res = 1 / (2π * √(L_path * C_protection))
 *
 * Ringing at f_res can cause additional voltage stress.
 *
 * @param l_path         Total path inductance (H)
 * @param c_protection   Protection device capacitance (F)
 * @return               Resonant frequency (Hz)
 */
double esd_path_resonant_frequency(double l_path, double c_protection);

#ifdef __cplusplus
}
#endif
#endif /* ESD_LAYOUT_H */
