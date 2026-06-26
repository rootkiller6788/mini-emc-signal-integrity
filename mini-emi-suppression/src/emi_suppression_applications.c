/*
 * emi_suppression_applications.c - Application Scenarios (L6-L8)
 *
 * USB 3.0 CM choke, automotive CISPR 25 filter, medical IEC 60601 filter,
 * motor drive dv/dt filter, spread-spectrum clocking, active EMI filtering.
 * Reference: Ott (2009) Ch.19, Williams (2017) Ch.12-15
 */
#include "emi_suppression_applications.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

emi_cm_choke_t emi_design_usb3_cm_choke(double target_cm_attenuation_dB)
{
    emi_cm_choke_t choke;
    memset(&choke, 0, sizeof(choke));
    double f_usb3 = 2500000000.0;
    double Z_cm_needed = 100.0 * (pow(10.0, target_cm_attenuation_dB / 20.0) - 1.0);
    choke.L_cm_H = Z_cm_needed / (2.0 * M_PI * f_usb3);
    choke.L_leakage_H = choke.L_cm_H * 0.01;
    choke.R_winding_ohm = 0.15;
    choke.C_interwinding_F = 0.5e-12;
    choke.I_rated_A = 1.0;
    choke.SRF_hz = 1.0 / (2.0 * M_PI * sqrt(choke.L_cm_H * choke.C_interwinding_F));
    return choke;
}

int emi_verify_usb3_choke_si(const emi_cm_choke_t *choke)
{
    if (!choke) return 0;
    double f_nyquist = 3750000000.0;
    double bw_dm = 100.0 / (2.0 * M_PI * choke->L_leakage_H);
    if (bw_dm < f_nyquist) return 0;
    double IL_dm = emi_cm_choke_IL_dm(choke, 2500000000.0, 50.0, 50.0);
    if (IL_dm > 1.0) return 0;
    return 1;
}

int emi_design_automotive_emi_filter(double Vin, double Pout, double fsw,
    double tr_s, emi_suppression_system_t *sys)
{
    if (!sys || Vin <= 0.0 || Pout <= 0.0) return -1;
    memset(sys, 0, sizeof(emi_suppression_system_t));
    sys->target_standard = EMI_STANDARD_CISPR25;
    sys->target_class = EMI_CLASS_B;
    double I_in = Pout / Vin;
    double Z_in = Vin / I_in;
    sys->filter_params.topology = EMI_TOPOLOGY_LC;
    sys->filter_params.insertion_loss_db = 40.0;
    sys->filter_params.target_freq_hz = fsw;
    sys->filter_params.source_z_ohm = 0.1;
    sys->filter_params.load_z_ohm = Z_in;
    sys->filter_params.order = 2;
    sys->filter_params.ripple_db = 0.0;
    emi_synthesize_LC_filter(&sys->filter_params, &sys->filter_values);
    sys->cm_choke.L_cm_H = 1.0e-3;
    sys->cm_choke.L_leakage_H = 10e-6;
    sys->cm_choke.R_winding_ohm = 0.05;
    sys->cm_choke.C_interwinding_F = 5e-12;
    sys->cm_choke.I_rated_A = I_in * 1.5;
    sys->cm_choke.SRF_hz = 1.0/(2.0*M_PI*sqrt(sys->cm_choke.L_cm_H*sys->cm_choke.C_interwinding_F));
    sys->ferrite.Z_at_100MHz_ohm = 120.0;
    sys->ferrite.R_dc_ohm = 0.02;
    sys->ferrite.I_rated_A = I_in * 1.5;
    sys->ferrite.Z_cross_freq_hz = 30000000.0;
    sys->ferrite.L_parasitic_H = 0.3e-6;
    sys->ferrite.C_parasitic_F = 0.3e-12;
    sys->ferrite.material = EMI_FERRITE_NI_ZN;
    sys->total_insertion_loss_db = emi_system_total_IL(sys, fsw, 0.1, Z_in);
    (void)tr_s;
    return 0;
}

int emi_assess_automotive_compliance(const emi_emission_spectrum_t *spec,
    double *worst_margin, int *worst_band)
{
    if (!spec) return -1;
    double wm = 999.0; int wb = 0;
    for (int i = 0; i < spec->num_points; i++) {
        double f = spec->points[i].freq_hz, limit;
        if (f < 300000.0) limit = 50.0;
        else if (f < 2000000.0) limit = 45.0;
        else if (f < 30000000.0) limit = 40.0;
        else if (f < 108000000.0) limit = 20.0;
        else if (f < 300000000.0) limit = 30.0;
        else if (f < 1000000000.0) limit = 35.0;
        else limit = 40.0;
        double margin = limit - spec->points[i].amplitude;
        if (margin < wm) { wm = margin;
            if (f < 300000.0) wb=1; else if (f < 2000000.0) wb=2;
            else if (f < 30000000.0) wb=3; else if (f < 108000000.0) wb=4;
            else if (f < 300000000.0) wb=5; else if (f < 1000000000.0) wb=6;
            else wb=7; }
    }
    if (worst_margin) *worst_margin = wm;
    if (worst_band) *worst_band = wb;
    return (wm < 0.0) ? 1 : 0;
}

int emi_design_medical_emi_filter(double Vin, double Pout,
    double max_leak_uA, emi_suppression_system_t *sys)
{
    if (!sys || Vin <= 0.0 || Pout <= 0.0) return -1;
    memset(sys, 0, sizeof(emi_suppression_system_t));
    sys->filter_params.topology = EMI_TOPOLOGY_LC;
    sys->filter_params.insertion_loss_db = 30.0;
    sys->filter_params.target_freq_hz = 150000.0;
    sys->filter_params.source_z_ohm = 50.0;
    sys->filter_params.load_z_ohm = Vin * Vin / Pout;
    sys->filter_params.order = 2;
    emi_synthesize_LC_filter(&sys->filter_params, &sys->filter_values);
    sys->cm_choke.L_cm_H = 47e-3;
    sys->cm_choke.L_leakage_H = 0.5e-3;
    sys->cm_choke.R_winding_ohm = 2.0;
    sys->cm_choke.C_interwinding_F = 20e-12;
    sys->cm_choke.I_rated_A = Pout / Vin * 1.5;
    sys->cm_choke.SRF_hz = 1.0/(2.0*M_PI*sqrt(sys->cm_choke.L_cm_H*sys->cm_choke.C_interwinding_F));
    sys->total_insertion_loss_db = sys->filter_params.insertion_loss_db;
    (void)max_leak_uA;
    return 0;
}

int emi_design_motor_dvdt_filter(double Vdc, double Im, double Lcable,
    double target_dvdt, emi_filter_values_t *fout)
{
    if (!fout || Vdc <= 0.0 || Im <= 0.0) return -1;
    double td = target_dvdt * 1e6;
    memset(fout, 0, sizeof(emi_filter_values_t));
    fout->L_series_1_H = Vdc / td;
    double Ccable = Lcable * 100e-12;
    fout->C_shunt_1_F = Ccable * 0.5;
    double Zc = sqrt(fout->L_series_1_H / (fout->C_shunt_1_F + 1e-12));
    fout->R_damping_ohm = 2.0 * 0.7 * Zc;
    (void)Im;
    return 0;
}

void emi_estimate_motor_drive_emi(double Vdc, double Irms, double fc, double ff,
    double dvdt, double Lcable, emi_emission_spectrum_t *spec)
{
    if (!spec) return;
    int n = 100;
    spec->f_start_hz = fc / 2.0;
    double t_prop = Lcable / (0.66 * 299792458.0);
    double f_ring = 1.0 / (4.0 * t_prop);
    spec->f_stop_hz = f_ring * 2.0;
    spec->f_step_hz = (spec->f_stop_hz - spec->f_start_hz) / (double)(n - 1);
    spec->emission_type = EMI_EMISSION_CONDUCTED;
    spec->num_points = n;
    spec->points = (emi_measurement_point_t *)malloc((size_t)n * sizeof(emi_measurement_point_t));
    if (!spec->points) { spec->num_points = 0; return; }
    for (int i = 0; i < n; i++) {
        double f = spec->f_start_hz + spec->f_step_hz * (double)i;
        spec->points[i].freq_hz = f;
        double env = emi_trapezoid_harmonic_amplitude((int)(f/fc+0.5),Vdc,fc,0.5,1.0/(dvdt*1e6));
        spec->points[i].amplitude = emi_volts_to_dBuV(env * 0.1);
        spec->points[i].mode = EMI_MODE_MIXED;
        spec->points[i].phase_deg = 0.0;
    }
    (void)Irms; (void)ff;
}

double emi_ssc_reduction_dB(double fc, double spread_pct, double RBW)
{
    if (RBW <= 0.0) return 0.0;
    double df = fc * spread_pct / 100.0;
    if (df < RBW) return 0.0;
    return 10.0 * log10(df / RBW);
}

void emi_ssc_hershey_kiss_profile(int n, double spread_pct, double *out)
{
    if (!out || n <= 0) return;
    for (int i = 0; i < n; i++) {
        double t = (double)i / (double)(n - 1);
        double phase = 2.0 * M_PI * t;
        double hk = sin(phase);
        hk = copysign(pow(fabs(hk), 0.3), hk);
        out[i] = 1.0 + (spread_pct / 100.0) * hk;
    }
}

double emi_active_filter_effective_L(double L_phys, double G)
{
    return L_phys * (1.0 + G);
}

double emi_active_filter_bandwidth(double GBWP, double G)
{
    if (G <= 0.0) return GBWP;
    return GBWP / G;
}
