#ifndef PI_PDN_H
#define PI_PDN_H

#include <stddef.h>
#include <complex.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double R_flat, L_out, f_3dB, V_nominal, I_max, V_ripple, efficiency;
} PiVRMModel;

typedef struct {
    double area, thickness, epsilon_r, C_plane, L_plane, R_plane, tan_delta;
} PiPlaneModel;

typedef struct {
    double R_series, L_series, C_shunt, f_low, f_high;
    const char *label;
} PiPDNStage;

typedef struct {
    PiPDNStage stages[10];
    int num_stages;
    double V_supply, V_tolerance, Z_target, I_transient, f_max, tr_rise;
} PiPDNModel;

typedef struct {
    double frequency, Z_magnitude, Z_phase_rad;
    double complex Z_complex;
    int is_resonant, is_above_target;
} PiPDNProfilePoint;

double pi_pdn_target_impedance(double V_supply, double tolerance,
                                double I_transient, double safety_factor);
double pi_pdn_target_impedance_vs_freq(double Z_target_dc, double f, double f_break);
double pi_pdn_ir_drop(const PiPlaneModel *plane, double I_load, double temperature);
double pi_pdn_plane_dc_resistance(const PiPlaneModel *plane, double temperature);
void pi_pdn_plane_capacitance_compute(PiPlaneModel *plane);
double pi_pdn_spreading_inductance(const PiPlaneModel *plane, double via_radius, double via_spacing);
double pi_pdn_loop_inductance(double L_interconnect, double L_via, double L_spread, double L_esl);
double complex pi_pdn_rlc_series_impedance(double R, double L, double C, double frequency);
double complex pi_pdn_rlc_parallel_impedance(double R, double L, double C, double frequency);
double complex pi_pdn_impedance_at_freq(const PiPDNModel *pdn, double frequency);
void pi_pdn_impedance_profile(const PiPDNModel *pdn, double f_start, double f_stop, int num_points, PiPDNProfilePoint *profile);
double pi_pdn_series_resonance(double L, double C);
double pi_pdn_q_factor_series(double R, double L, double C);
double pi_pdn_q_factor_parallel(double R, double L, double C);
double pi_pdn_damping_factor(double R, double L, double C);
void pi_pdn_anti_resonance(double R1, double L1, double C1, double R2, double L2, double C2, double *f_anti, double *Z_peak);
double pi_pdn_voltage_ripple(const PiPDNModel *pdn, double I_pulse, double f_clk, double duty);
double pi_pdn_transient_droop(const PiPDNModel *pdn, double I_step, double tr_rise);
double pi_pdn_plane_charge_support(const PiPlaneModel *plane, double V_nominal, double I_step);
double pi_pdn_overshoot_percent(double R, double L, double C);
double pi_pdn_settling_time(double R, double L, double C);

#ifdef __cplusplus
}
#endif

#endif /* PI_PDN_H */
