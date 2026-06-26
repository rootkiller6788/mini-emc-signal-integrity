/**
 * @example example_automotive_emc.c
 * @brief Automotive EMC — CISPR 25 & ISO 7637 Compliance Check
 *
 * Demonstrates:
 *   - CISPR 25 Class 5 RE limit evaluation
 *   - ISO 7637 surge/load-dump protection sizing
 *   - EV/HEV high-voltage cable magnetic field analysis
 *
 * Knowledge Levels: L7 (Application — Automotive EMC)
 * Course Mapping: Michigan EECS 411, Georgia Tech ECE 6350
 *
 * Application Context:
 *   This example models a Toyota Prius-style hybrid vehicle inverter,
 *   checking radiated emissions against CISPR 25 Class 5 and sizing
 *   TVS protection for ISO 7637 load-dump pulses.
 */

#include <stdio.h>
#include <math.h>
#include "../include/emc_compliance.h"
#include "../include/emc_immunity.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Forward declarations from emc_automotive.c */
extern double emc_cispr25_class5_re_limit(double freq_hz, emc_detector_type_t detector);

typedef enum {
    EMC_AUTO_IMMUNITY_I=0, EMC_AUTO_IMMUNITY_II=1,
    EMC_AUTO_IMMUNITY_III=2, EMC_AUTO_IMMUNITY_IV=3, EMC_AUTO_IMMUNITY_V=4
} emc_auto_immunity_class_t;

extern double emc_bci_injection_current(emc_auto_immunity_class_t severity);
extern double emc_bci_to_radiated_field(double bci_current_ma, double freq_hz);

typedef enum {
    EMC_ISO7637_PULSE_5A=6
} emc_iso7637_pulse_type_t;

extern double emc_iso7637_tvs_power(emc_iso7637_pulse_type_t pulse_type,
                                     double clamp_v);
extern double emc_inverter_noise_bandwidth(double rise_time_s);
extern double emc_hv_cable_magnetic_field(double current_a, double distance_m);

int main(void)
{
    printf("==========================================\n");
    printf(" Automotive EMC Compliance Analysis\n");
    printf("==========================================\n\n");

    /* --- Section 1: CISPR 25 Class 5 Radiated Emissions --- */
    printf("--- CISPR 25 Class 5 Radiated Emission Limits ---\n\n");
    printf("  %-15s  %8s  %8s\n", "Freq Range", "PK Limit", "AVG Limit");
    printf("  %-15s  %8s  %8s\n", "-------------", "--------", "--------");

    double test_freqs[] = {
        0.2e6, 1.0e6, 6.0e6, 40e6, 80e6, 150e6, 500e6, 1500e6
    };
    for (int i = 0; i < 8; i++) {
        double pk = emc_cispr25_class5_re_limit(test_freqs[i], EMC_DETECTOR_PEAK);
        double avg = emc_cispr25_class5_re_limit(test_freqs[i], EMC_DETECTOR_AVERAGE);
        printf("  %8.1f MHz  %7.1f  %7.1f  dBuV/m\n",
               test_freqs[i] / 1e6, pk, avg);
    }

    /* --- Section 2: BCI Immunity --- */
    printf("\n--- ISO 11452-4 BCI Test Levels ---\n\n");
    printf("  %-12s  %8s  %12s\n", "Class", "I_BCI", "E-equiv(100MHz)");
    printf("  %-12s  %8s  %12s\n", "--------", "------", "------------");

    for (emc_auto_immunity_class_t cls = EMC_AUTO_IMMUNITY_I;
         cls <= EMC_AUTO_IMMUNITY_V; cls++) {
        double bci = emc_bci_injection_current(cls);
        double e_eq = emc_bci_to_radiated_field(bci, 100e6);
        const char *names[] = {"I", "II", "III", "IV", "V (EV/HEV)"};
        printf("  Class %-7s  %6.0f mA  %10.1f V/m\n",
               names[(int)cls], bci, e_eq);
    }

    /* --- Section 3: ISO 7637 Load Dump Protection --- */
    printf("\n--- ISO 7637-2 Load Dump Protection (12V System) ---\n\n");
    printf("  Pulse 5a (unsuppressed): +87V, Ri=0.5ohm, duration=400ms\n");

    double tvs_clamp_v = 35.0;  /* Typical TVS clamping voltage */
    double tvs_power = emc_iso7637_tvs_power(EMC_ISO7637_PULSE_5A, tvs_clamp_v);
    printf("  TVS clamping voltage:     %.1f V\n", tvs_clamp_v);
    printf("  Peak TVS power:           %.0f W\n", tvs_power);
    printf("  Recommended TVS rating:   %s\n",
           tvs_power > 5000 ? "6000W (SMD DO-218 or axial)" :
           tvs_power > 1500 ? "3000W (SMC/DO-214AB)" : "1500W (SMB/DO-214AA)");

    /* --- Section 4: EV/HEV Inverter EMI --- */
    printf("\n--- EV/HEV Traction Inverter EMC ---\n\n");

    double dvdt = 10e9;  /* 10 kV/us = 10 GV/s for SiC MOSFET */
    double f_noise = emc_inverter_noise_bandwidth(1e-9);
    printf("  SiC MOSFET dv/dt:       %.0f kV/us (~%.0f GV/s)\n", dvdt/1e9, dvdt/1e9);
    printf("  SiC MOSFET rise time:   1 ns\n");
    printf("  Noise bandwidth:        %.1f MHz\n", f_noise / 1e6);
    printf("  Relevant standards:     CISPR 25 Class 5 + ECE R10.05\n");

    double hv_current = 200.0;  /* 200A traction current */
    double dist = 0.5;          /* 0.5m from cable */
    double B_field = emc_hv_cable_magnetic_field(hv_current, dist);
    printf("\n  HV Cable (200A, 0.5m away):\n");
    printf("  Magnetic field:         %.1f uT\n", B_field * 1e6);
    printf("  Earth field reference:  50 uT\n");
    printf("  Amplification:          %.0fx\n", B_field * 1e6 / 50.0);

    printf("\n--- Summary ---\n");
    printf("  Toyota/Ford/GM Level:   CISPR 25 Class 5 + ISO 11452 Class III\n");
    printf("  Key challenges:         HV inverter dv/dt, motor phase currents\n");
    printf("  Mitigation:             Shielded 3-phase cables, CM ferrites,\n");
    printf("                          in-house pre-compliance testing\n");

    printf("\nReference: CISPR 25 (2016), ISO 11452-4, ISO 7637-2, ECE R10.05\n");
    return 0;
}
