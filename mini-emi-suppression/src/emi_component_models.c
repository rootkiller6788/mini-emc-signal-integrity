/*
 * emi_component_models.c — EMI Suppression Component Models (L2-L5)
 *
 * Physics-based models for ferrite beads, CM chokes,
 * capacitors, and component selection algorithms.
 *
 * Reference: Ott (2009) Ch.11, Ch.13
 *            Paul (2006) Ch.5.6, Ch.8.5
 *            TDK/Murata/Wurth application notes
 */
#include "emi_component_models.h"
#include "emi_filter_core.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ===================================================================
 * L2-L3: Ferrite Bead Impedance Model (Ott Ch.11)
 * =================================================================== */

double emi_ferrite_impedance_at_freq(const emi_ferrite_bead_t *bead,
    emi_freq_t f_hz)
{
    if (!bead || f_hz <= 0.0) return 0.0;

    double w = 2.0 * M_PI * f_hz;
    double R_dc = bead->R_dc_ohm;

    /*
     * Simplified ferrite bead model:
     * Z(f) = R_dc + jwL_par  (below SRF, inductive)
     * Above the crossover frequency, the ferrite material becomes lossy
     * and the resistive component increases with frequency.
     *
     * Full model including parasitics:
     * Z = (R_dc + jwL_par) || (1/(jwC_par))
     *
     * Parallel combination gives:
     * Z = (R_dc + jwL) / (1 + jwC*(R_dc + jwL))
     *   = (R_dc + jwL) / (1 - w^2*L*C + jw*R_dc*C)
     */

    /* Compute SRF where |Z| peaks */
    double SRF = emi_ferrite_SRF(bead);

    /* Simplified piecewise model for computational efficiency */
    if (f_hz < bead->Z_cross_freq_hz && bead->Z_cross_freq_hz > 0.0) {
        /* Inductive region: |Z| ∝ f */
        return bead->Z_at_100MHz_ohm * (f_hz / 100000000.0);
    } else if (SRF > 0.0 && f_hz < SRF) {
        /* Resistive region: |Z| approximately flat */
        return bead->Z_at_100MHz_ohm;
    } else if (SRF > 0.0) {
        /* Capacitive region above SRF: |Z| ∝ 1/f */
        return bead->Z_at_100MHz_ohm * (SRF / f_hz) * (SRF / f_hz);
    }

    /* Fallback: use series R-L model */
    double XL = w * bead->L_parasitic_H;
    return sqrt(R_dc * R_dc + XL * XL);
}

int emi_ferrite_impedance_sweep(const emi_ferrite_bead_t *bead,
    emi_freq_t f_start_hz, emi_freq_t f_stop_hz, int n_points,
    emi_impedance_curve_t *curve_out)
{
    if (!bead || !curve_out || n_points <= 0) return -1;
    if (f_stop_hz <= f_start_hz) return -1;

    /* Allocate arrays */
    curve_out->freqs_hz = (emi_freq_t *)malloc((size_t)n_points * sizeof(emi_freq_t));
    curve_out->Z_mag_ohm = (emi_impedance_t *)malloc((size_t)n_points * sizeof(emi_impedance_t));
    curve_out->Z_phase_deg = (double *)malloc((size_t)n_points * sizeof(double));

    if (!curve_out->freqs_hz || !curve_out->Z_mag_ohm || !curve_out->Z_phase_deg) {
        free(curve_out->freqs_hz);
        free(curve_out->Z_mag_ohm);
        free(curve_out->Z_phase_deg);
        return -1;
    }

    curve_out->num_points = n_points;
    curve_out->SRF_hz = emi_ferrite_SRF(bead);
    curve_out->Z_min_ohm = bead->R_dc_ohm;

    double log_f_start = log10(f_start_hz);
    double log_f_stop  = log10(f_stop_hz);
    double step = (log_f_stop - log_f_start) / (double)(n_points - 1);

    for (int i = 0; i < n_points; i++) {
        curve_out->freqs_hz[i] = pow(10.0, log_f_start + step * (double)i);
        curve_out->Z_mag_ohm[i] = emi_ferrite_impedance_at_freq(bead,
            curve_out->freqs_hz[i]);

        /* Phase approximation: inductive below SRF, resistive near crossover,
         * capacitive above SRF */
        if (curve_out->freqs_hz[i] < bead->Z_cross_freq_hz)
            curve_out->Z_phase_deg[i] = 80.0;  /* Mostly inductive */
        else if (curve_out->freqs_hz[i] < curve_out->SRF_hz)
            curve_out->Z_phase_deg[i] = 0.0;    /* Mostly resistive */
        else
            curve_out->Z_phase_deg[i] = -80.0;  /* Capacitive */
    }

    return 0;
}

double emi_ferrite_insertion_loss(const emi_ferrite_bead_t *bead,
    emi_freq_t f_hz, emi_impedance_t Z_source_ohm,
    emi_impedance_t Z_load_ohm)
{
    if (!bead) return 0.0;
    double Z_bead = emi_ferrite_impedance_at_freq(bead, f_hz);
    double Z_total = Z_source_ohm + Z_load_ohm;
    if (Z_total < 1e-15) return 0.0;
    /*
     * IL = 20 * log10(1 + Z_bead / (Z_source + Z_load))
     * The ferrite bead is a series impedance element.
     */
    double ratio = 1.0 + Z_bead / Z_total;
    return 20.0 * log10(ratio);
}

emi_ferrite_material_t emi_ferrite_select_material(emi_freq_t f_noise_hz)
{
    /* Mn-Zn ferrites: high permeability (500-10000), best below 10 MHz
     * Ni-Zn ferrites: lower permeability (50-1500), best above 10 MHz
     *
     * Crossover around 10 MHz:
     *   < 10 MHz: Mn-Zn provides higher impedance
     *   > 10 MHz: Ni-Zn provides higher impedance at high frequencies
     */
    return (f_noise_hz < 10000000.0) ? EMI_FERRITE_MN_ZN : EMI_FERRITE_NI_ZN;
}

double emi_ferrite_required_Z(emi_loss_db_t IL_target_dB,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm)
{
    if (IL_target_dB <= 0.0) return 0.0;
    double ratio = pow(10.0, IL_target_dB / 20.0);
    return (ratio - 1.0) * (Z_source_ohm + Z_load_ohm);
}

/* ===================================================================
 * L2-L3: Common-Mode Choke Model (Ott Ch.11.5)
 * =================================================================== */

double emi_cm_choke_Z_cm(const emi_cm_choke_t *choke, emi_freq_t f_hz)
{
    if (!choke || f_hz <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;
    double XL_cm = w * choke->L_cm_H;

    /* Below SRF: Z_cm ≈ sqrt(R_winding^2 + (w*L_cm)^2) */
    if (choke->SRF_hz <= 0.0 || f_hz < choke->SRF_hz) {
        return sqrt(choke->R_winding_ohm * choke->R_winding_ohm + XL_cm * XL_cm);
    }

    /* Above SRF: inter-winding capacitance dominates
     * Z_cm ≈ 1/(w*C_interwinding) — the choke becomes ineffective! */
    double XC = 1.0 / (w * choke->C_interwinding_F);
    return XC;
}

double emi_cm_choke_Z_dm(const emi_cm_choke_t *choke, emi_freq_t f_hz)
{
    if (!choke || f_hz <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;

    /* DM impedance comes from leakage inductance L_leakage
     * which is typically 0.5-2% of L_cm.
     * For the desired differential signal, the choke should be
     * essentially transparent. */
    double XL_dm = w * choke->L_leakage_H;
    return sqrt(choke->R_winding_ohm * choke->R_winding_ohm + XL_dm * XL_dm);
}

double emi_cm_choke_IL_cm(const emi_cm_choke_t *choke, emi_freq_t f_hz,
    emi_impedance_t Z_source_cm_ohm, emi_impedance_t Z_load_cm_ohm)
{
    double Z_cm = emi_cm_choke_Z_cm(choke, f_hz);
    double Z_total = Z_source_cm_ohm + Z_load_cm_ohm;
    if (Z_total < 1e-15) return 0.0;
    double ratio = 1.0 + Z_cm / Z_total;
    return 20.0 * log10(ratio);
}

double emi_cm_choke_IL_dm(const emi_cm_choke_t *choke, emi_freq_t f_hz,
    emi_impedance_t Z_source_dm_ohm, emi_impedance_t Z_load_dm_ohm)
{
    double Z_dm = emi_cm_choke_Z_dm(choke, f_hz);
    double Z_total = Z_source_dm_ohm + Z_load_dm_ohm;
    if (Z_total < 1e-15) return 0.0;
    double ratio = 1.0 + Z_dm / Z_total;
    return 20.0 * log10(ratio);
}

double emi_cm_choke_required_L(emi_loss_db_t IL_target_dB,
    emi_freq_t f_target_hz, emi_impedance_t Z_source_cm_ohm,
    emi_impedance_t Z_load_cm_ohm)
{
    if (IL_target_dB <= 0.0 || f_target_hz <= 0.0) return 0.0;
    double ratio = pow(10.0, IL_target_dB / 20.0);
    double Z_target = (ratio - 1.0) * (Z_source_cm_ohm + Z_load_cm_ohm);
    return Z_target / (2.0 * M_PI * f_target_hz);
}

/* ===================================================================
 * L2-L3: Capacitor Models for EMI Filtering (Ott Ch.13)
 * =================================================================== */

double emi_capacitor_impedance(emi_freq_t f_hz, emi_capacitance_t C_F,
    double ESR_ohm, double ESL_H)
{
    if (f_hz <= 0.0 || C_F <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz;
    double XC = 1.0 / (w * C_F);   /* Capacitive reactance magnitude */
    double XL = w * ESL_H;          /* Inductive reactance */
    double X_net = XL - XC;         /* Net reactance (positive = inductive) */
    return sqrt(ESR_ohm * ESR_ohm + X_net * X_net);
}

double emi_capacitor_SRF(emi_capacitance_t C_F, double ESL_H)
{
    return emi_self_resonant_freq(ESL_H, C_F);
}

double emi_capacitor_max_effective_freq(emi_capacitance_t C_F, double ESL_H)
{
    double srf = emi_capacitor_SRF(C_F, ESL_H);
    /* Rule of thumb: use capacitor at f < SRF/3 for reliable bypass */
    return (srf > 0.0) ? srf / 3.0 : 0.0;
}

double emi_capacitor_ESL_estimate(int package_code)
{
    /* Typical ESL values for MLCC packages */
    switch (package_code) {
    case 402:  return 0.4e-9;   /* 0402 */
    case 603:  return 0.6e-9;   /* 0603 */
    case 805:  return 0.8e-9;   /* 0805 */
    case 1206: return 1.0e-9;   /* 1206 */
    case 1210: return 1.2e-9;   /* 1210 */
    case 1812: return 1.8e-9;   /* 1812 */
    default:   return 3.0e-9;   /* Through-hole electrolytic */
    }
}

double emi_capacitor_ESR_estimate(emi_capacitance_t C_F,
    emi_dielectric_type_t dielectric)
{
    if (C_F <= 0.0) return 0.0;
    /*
     * Approximate ESR at 100 kHz for different dielectric types.
     *    NP0/C0G: very low loss, ESR ~ 0.001 / (w*C)
     *    X7R: moderate loss, ESR ~ 0.02 / (w*C)
     *    Y5V: high loss, ESR ~ 0.05 / (w*C)
     *    Film: low loss, ESR ~ 0.005 / (w*C)
     */
    double w_ref = 2.0 * M_PI * 100000.0;
    double XC_ref = 1.0 / (w_ref * C_F);

    switch (dielectric) {
    case EMI_DIELECTRIC_NP0: return 0.001 * XC_ref;
    case EMI_DIELECTRIC_X7R: return 0.020 * XC_ref;
    case EMI_DIELECTRIC_Y5V: return 0.050 * XC_ref;
    case EMI_DIELECTRIC_FILM: return 0.005 * XC_ref;
    default: return 0.020 * XC_ref;
    }
}

/*
 * X-capacitor validation: across line, must fail open.
 * Typical values: 0.1-2.2 uF.
 * Safety standards: IEC 60384-14, UL 1414, EN 132400.
 */
int emi_x_capacitor_validate(emi_capacitance_t C_F, emi_voltage_t V_line_VAC)
{
    if (C_F <= 0.0 || C_F > 10e-6) return 0;   /* Out of typical X-cap range */
    if (V_line_VAC > 275.0) return 0;            /* Exceeds typical X2 rating */
    (void)V_line_VAC;
    return 1;
}

/*
 * Y-capacitor validation: line to ground, leakage current limited.
 * I_leak = 2 * pi * f_line * C * V_line
 *
 * For 230 VAC / 50 Hz:
 *   C = 2.2 nF => I_leak = 2*pi*50*2.2e-9*230 = 159 uA (Class I OK)
 *   C = 4.7 nF => I_leak = 2*pi*50*4.7e-9*230 = 340 uA (Class I borderline)
 *   C = 10 nF  => I_leak = 2*pi*50*10e-9*230 = 723 uA (exceeds Class I!)
 *
 * Safety limits:
 *   Class I (earthed): < 500 uA (typically 3.5 mA for fixed equipment)
 *   Class II (double insulated): < 250 uA
 *   Medical BF: < 100 uA
 *   Medical CF: < 10 uA
 */
int emi_y_capacitor_validate(emi_capacitance_t C_F, emi_voltage_t V_line_VAC,
    double *leakage_current_mA_out)
{
    if (C_F <= 0.0) {
        if (leakage_current_mA_out) *leakage_current_mA_out = 0.0;
        return 1;
    }
    double f_line = 50.0; /* Standard mains frequency */
    double I_leak = 2.0 * M_PI * f_line * C_F * V_line_VAC;
    double I_leak_mA = I_leak * 1000.0;

    if (leakage_current_mA_out) *leakage_current_mA_out = I_leak_mA;

    /* Typical Y2 capacitor limit: leakage < 0.5 mA */
    return (I_leak_mA <= 0.5) ? 1 : 0;
}

/* ===================================================================
 * L5: Component Selection Algorithms
 * =================================================================== */

emi_filter_topology_t emi_select_topology(emi_noise_mode_t dominant_mode,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm,
    emi_freq_t f_noise_hz)
{
    /* CM-dominated: primary solution is CM choke, not filter topology */
    if (dominant_mode == EMI_MODE_COMMON) {
        (void)Z_source_ohm; (void)Z_load_ohm; (void)f_noise_hz;
        return EMI_TOPOLOGY_SINGLE_C; /* Placeholder — actual CM suppression
                                         uses choke + Y-caps */
    }

    /* DM noise: select filter topology based on impedance */
    if (Z_source_ohm > 100.0 && Z_load_ohm > 100.0) {
        /* High Z source and load: PI filter works best */
        return EMI_TOPOLOGY_PI;
    } else if (Z_source_ohm < 10.0 && Z_load_ohm < 10.0) {
        /* Low Z source and load: T filter works best */
        return EMI_TOPOLOGY_T;
    } else {
        /* Mixed/medium impedance: LC filter is most robust */
        return EMI_TOPOLOGY_LC;
    }
}

int emi_design_suppression_system(const emi_emission_spectrum_t *noise,
    emi_loss_db_t target_attenuation_dB,
    emi_impedance_t Z_source_ohm, emi_impedance_t Z_load_ohm,
    emi_suppression_system_t *system_out)
{
    if (!noise || !system_out) return -1;

    /* Initialize system */
    memset(system_out, 0, sizeof(emi_suppression_system_t));

    /* Step 1: Analyze dominant noise mode from spectrum */
    int dm_count = 0, cm_count = 0;
    for (int i = 0; i < noise->num_points && i < 100; i++) {
        if (noise->points[i].mode == EMI_MODE_DIFFERENTIAL) dm_count++;
        else if (noise->points[i].mode == EMI_MODE_COMMON) cm_count++;
    }
    emi_noise_mode_t dominant = (cm_count > dm_count) ?
        EMI_MODE_COMMON : EMI_MODE_DIFFERENTIAL;

    /* Step 2: Select ferrite bead for high-frequency noise */
    system_out->ferrite.Z_at_100MHz_ohm = 100.0;
    system_out->ferrite.R_dc_ohm = 0.05;
    system_out->ferrite.I_rated_A = 3.0;
    system_out->ferrite.Z_cross_freq_hz = 5000000.0;
    system_out->ferrite.L_parasitic_H = 0.5e-6;
    system_out->ferrite.C_parasitic_F = 0.5e-12;
    system_out->ferrite.material = emi_ferrite_select_material(
        noise->f_stop_hz);

    /* Step 3: Configure CM choke if CM noise is significant */
    if (dominant == EMI_MODE_COMMON) {
        system_out->cm_choke.L_cm_H = 10e-3;       /* 10 mH */
        system_out->cm_choke.L_leakage_H = 0.1e-3; /* 100 uH (1%) */
        system_out->cm_choke.R_winding_ohm = 0.2;
        system_out->cm_choke.C_interwinding_F = 10e-12;
        system_out->cm_choke.I_rated_A = 1.0;
        system_out->cm_choke.SRF_hz = emi_self_resonant_freq(
            system_out->cm_choke.L_cm_H,
            system_out->cm_choke.C_interwinding_F);
    }

    /* Step 4: Design EMI filter */
    system_out->filter_params.topology = emi_select_topology(
        dominant, Z_source_ohm, Z_load_ohm, noise->f_stop_hz / 2.0);
    system_out->filter_params.insertion_loss_db = target_attenuation_dB;
    system_out->filter_params.target_freq_hz = noise->f_start_hz;
    system_out->filter_params.source_z_ohm = Z_source_ohm;
    system_out->filter_params.load_z_ohm = Z_load_ohm;
    system_out->filter_params.order = 2;
    system_out->filter_params.ripple_db = 0.0;

    emi_synthesize_filter(&system_out->filter_params,
        &system_out->filter_values);

    /* Step 5: Estimate total insertion loss */
    system_out->total_insertion_loss_db = emi_system_total_IL(
        system_out, noise->f_start_hz, Z_source_ohm, Z_load_ohm);

    return 0;
}

double emi_system_total_IL(const emi_suppression_system_t *system,
    emi_freq_t f_hz, emi_impedance_t Z_source_ohm,
    emi_impedance_t Z_load_ohm)
{
    if (!system) return 0.0;

    /* Cascaded insertion loss (dB) is approximately additive */
    double IL_total = 0.0;

    /* Ferrite bead contribution */
    IL_total += emi_ferrite_insertion_loss(&system->ferrite, f_hz,
        Z_source_ohm, Z_load_ohm);

    /* CM choke contribution */
    if (system->cm_choke.L_cm_H > 0.0) {
        IL_total += emi_cm_choke_IL_cm(&system->cm_choke, f_hz,
            Z_source_ohm, Z_load_ohm);
    }

    /* EMI filter contribution */
    IL_total += emi_insertion_loss(f_hz, system->filter_params.topology,
        &system->filter_values, Z_source_ohm, Z_load_ohm);

    return IL_total;
}
