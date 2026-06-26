/**
 * @file emc_automotive.c
 * @brief Automotive EMC — CISPR 25, ISO 11452, ISO 7637
 *
 * Implements:
 *   - L7: Automotive EMC standards (CISPR 25, ISO 11452, ISO 7637)
 *   - L7: EV/HEV high-voltage EMC
 *
 * References:
 *   - CISPR 25 (2016): Vehicles — Radio disturbance characteristics
 *   - ISO 11452-x: Component test methods for narrowband EM energy
 *   - ISO 7637-x: Electrical disturbances from conduction and coupling
 *   - ISO 10605: ESD for road vehicles
 */

#include "emc_compliance.h"
#include "emc_immunity.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/**
 * @brief Evaluate CISPR 25 Class 5 RE limit at 1m
 */
double emc_cispr25_class5_re_limit(double freq_hz, emc_detector_type_t detector)
{
    double fmhz = freq_hz / 1e6;
    int is_pk = (detector == EMC_DETECTOR_PEAK || detector == EMC_DETECTOR_QUASI_PEAK);

    if (fmhz < 0.15 || fmhz > 2500.0) return -DBL_MAX;

    if (fmhz <= 0.30) return is_pk ? 86.0 : 66.0;
    if (fmhz <= 2.0) { double s=(62.0-70.0)/log10(2.0/0.53); return (is_pk?70.0:50.0)+s*log10(fmhz/0.53); }
    if (fmhz >= 5.9 && fmhz <= 6.2) return is_pk ? 57.0 : 37.0;
    if (fmhz <= 54.0) { double s=(52.0-57.0)/log10(54.0/30.0); return (is_pk?57.0:37.0)+s*log10(fmhz/30.0); }
    if (fmhz <= 108.0) { double s=(42.0-47.0)/log10(108.0/68.0); return (is_pk?47.0:27.0)+s*log10(fmhz/68.0); }
    if (fmhz <= 220.0) return is_pk ? 37.0 : 17.0;
    if (fmhz <= 1000.0) return is_pk ? 42.0 : 22.0;
    if (fmhz <= 2500.0) return is_pk ? 52.0 : 32.0;
    return -DBL_MAX;
}

typedef enum {
    EMC_AUTO_IMMUNITY_I=0, EMC_AUTO_IMMUNITY_II=1,
    EMC_AUTO_IMMUNITY_III=2, EMC_AUTO_IMMUNITY_IV=3, EMC_AUTO_IMMUNITY_V=4
} emc_auto_immunity_class_t;

double emc_bci_injection_current(emc_auto_immunity_class_t severity)
{
    switch (severity) {
        case EMC_AUTO_IMMUNITY_I: return 25.0;
        case EMC_AUTO_IMMUNITY_II: return 50.0;
        case EMC_AUTO_IMMUNITY_III: return 100.0;
        case EMC_AUTO_IMMUNITY_IV: return 150.0;
        case EMC_AUTO_IMMUNITY_V: return 300.0;
        default: return 0.0;
    }
}

double emc_bci_to_radiated_field(double bci_current_ma, double freq_hz)
{
    if (freq_hz <= 0.0) return 0.0;
    double I_A = bci_current_ma * 1e-3;
    double lambda = EMC_C0_MPS / freq_hz;
    double L_eff = 1.5;
    if (L_eff > lambda / 4.0) L_eff = lambda / 4.0;
    return 60.0 * I_A * L_eff * 2.0 * M_PI / lambda;
}

typedef enum {
    EMC_ISO7637_PULSE_1=0, EMC_ISO7637_PULSE_2A=1, EMC_ISO7637_PULSE_2B=2,
    EMC_ISO7637_PULSE_3A=3, EMC_ISO7637_PULSE_3B=4, EMC_ISO7637_PULSE_4=5,
    EMC_ISO7637_PULSE_5A=6, EMC_ISO7637_PULSE_5B=7
} emc_iso7637_pulse_type_t;

typedef struct {
    double peak_voltage_v, internal_resistance_ohm, rise_time_us;
    double pulse_duration_us, energy_j;
    char description[128];
} emc_iso7637_pulse_t;

void emc_iso7637_12v_pulse(emc_iso7637_pulse_type_t pulse_type,
                            emc_iso7637_pulse_t *pulse_out)
{
    if (!pulse_out) return;
    memset(pulse_out, 0, sizeof(*pulse_out));
    switch (pulse_type) {
        case EMC_ISO7637_PULSE_1:
            pulse_out->peak_voltage_v = -100.0;
            pulse_out->internal_resistance_ohm = 10.0;
            pulse_out->rise_time_us = 1.0;
            pulse_out->pulse_duration_us = 2000.0;
            pulse_out->energy_j = 0.5*(100.0*100.0/10.0)*0.002;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 1: Inductive load disconnect (-100V, 10ohm)");
            break;
        case EMC_ISO7637_PULSE_2A:
            pulse_out->peak_voltage_v = 50.0;
            pulse_out->internal_resistance_ohm = 2.0;
            pulse_out->rise_time_us = 1.0;
            pulse_out->pulse_duration_us = 50.0;
            pulse_out->energy_j = 0.5*(50.0*50.0/2.0)*50e-6;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 2a: Parallel device transient (+50V, 2ohm)");
            break;
        case EMC_ISO7637_PULSE_2B:
            pulse_out->peak_voltage_v = 10.0;
            pulse_out->internal_resistance_ohm = 0.05;
            pulse_out->rise_time_us = 1000.0;
            pulse_out->pulse_duration_us = 2000.0;
            pulse_out->energy_j = 0.5*(10.0*10.0/0.05)*0.002;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 2b: DC motor generator (+10V, 0.05ohm)");
            break;
        case EMC_ISO7637_PULSE_3A:
            pulse_out->peak_voltage_v = -150.0;
            pulse_out->internal_resistance_ohm = 50.0;
            pulse_out->rise_time_us = 0.005;
            pulse_out->pulse_duration_us = 0.150;
            pulse_out->energy_j = 0.0;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 3a: Switching spike negative (-150V, 50ohm)");
            break;
        case EMC_ISO7637_PULSE_3B:
            pulse_out->peak_voltage_v = 100.0;
            pulse_out->internal_resistance_ohm = 50.0;
            pulse_out->rise_time_us = 0.005;
            pulse_out->pulse_duration_us = 0.150;
            pulse_out->energy_j = 0.0;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 3b: Switching spike positive (+100V, 50ohm)");
            break;
        case EMC_ISO7637_PULSE_4:
            pulse_out->peak_voltage_v = -6.0;
            pulse_out->internal_resistance_ohm = 0.01;
            pulse_out->rise_time_us = 5000.0;
            pulse_out->pulse_duration_us = 15000.0;
            pulse_out->energy_j = 0.0;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 4: Cranking voltage dip (-6V)");
            break;
        case EMC_ISO7637_PULSE_5A:
            pulse_out->peak_voltage_v = 87.0;
            pulse_out->internal_resistance_ohm = 0.5;
            pulse_out->rise_time_us = 10000.0;
            pulse_out->pulse_duration_us = 400000.0;
            pulse_out->energy_j = 0.5*(87.0*87.0/0.5)*0.4;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 5a: Load dump unsuppressed (+87V, 0.5ohm)");
            break;
        case EMC_ISO7637_PULSE_5B:
            pulse_out->peak_voltage_v = 35.0;
            pulse_out->internal_resistance_ohm = 0.5;
            pulse_out->rise_time_us = 10000.0;
            pulse_out->pulse_duration_us = 400000.0;
            pulse_out->energy_j = 0.5*(35.0*35.0/0.5)*0.4;
            snprintf(pulse_out->description, sizeof(pulse_out->description),
                     "Pulse 5b: Load dump suppressed (+35V, 0.5ohm)");
            break;
        default: break;
    }
}

double emc_iso7637_tvs_power(emc_iso7637_pulse_type_t pulse_type,
                              double clamp_v)
{
    emc_iso7637_pulse_t pulse;
    emc_iso7637_12v_pulse(pulse_type, &pulse);
    if (pulse.internal_resistance_ohm <= 0.0 || pulse.peak_voltage_v <= 0.0)
        return INFINITY;
    double I_peak = pulse.peak_voltage_v / pulse.internal_resistance_ohm;
    return clamp_v * I_peak;
}

double emc_inverter_noise_bandwidth(double rise_time_s)
{
    if (rise_time_s <= 0.0) return INFINITY;
    return 1.0 / (M_PI * rise_time_s);
}

double emc_hv_cable_magnetic_field(double current_a, double distance_m)
{
    if (distance_m <= 0.0) return INFINITY;
    return EMC_MU0_HPM * current_a / (2.0 * M_PI * distance_m);
}

double emc_hv_shielding_required(double field_unshielded_t,
                                  double field_allowed_t)
{
    if (field_allowed_t <= 0.0 || field_unshielded_t <= 0.0) return 0.0;
    return 20.0 * log10(field_unshielded_t / field_allowed_t);
}
