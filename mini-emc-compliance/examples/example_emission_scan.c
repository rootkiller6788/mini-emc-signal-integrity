/**
 * @example example_emission_scan.c
 * @brief End-to-End Pre-Compliance Radiated Emission Scan
 *
 * This example demonstrates a complete pre-compliance workflow:
 *   1. Define a PCB trace geometry
 *   2. Model the clock waveform driving the trace
 *   3. Scan clock harmonics against FCC/CISPR limits
 *   4. Generate a compliance report with pass/fail/marginal flags
 *
 * Knowledge Levels: L6 (Canonical Problem)
 * Course Mapping: MIT 6.630, Stanford EE359, Berkeley EE117
 */

#include <stdio.h>
#include <math.h>
#include "../include/emc_compliance.h"
#include "../include/emc_emission.h"

int main(void)
{
    printf("========================================\n");
    printf(" Pre-Compliance Radiated Emission Scan\n");
    printf("========================================\n\n");

    /* Define a typical high-speed digital trace on FR4:
     *   50mm long, 0.5mm wide, 1.6mm above ground plane */
    emc_pcb_trace_t trace = {
        .trace_length_m = 0.050,
        .trace_width_m = 0.0005,
        .height_above_plane_m = 0.0016,
        .dielectric_constant = 4.3,
        .trace_spacing_m = 0.002   /* for diff pair spacing */
    };

    printf("Trace Geometry:\n");
    printf("  Length:              %.1f mm\n", trace.trace_length_m * 1000);
    printf("  Width:               %.2f mm\n", trace.trace_width_m * 1000);
    printf("  Height above plane:  %.2f mm\n", trace.height_above_plane_m * 1000);
    printf("  Loop area:           %.2f mm^2\n", emc_trace_loop_area(&trace) * 1e6);
    printf("\n");

    /* Define a 25 MHz clock with 1 ns rise time */
    emc_clock_params_t clock = {
        .amplitude_v = 3.3,
        .fundamental_hz = 25e6,
        .duty_cycle = 0.5,
        .rise_time_s = 1.0e-9,
        .fall_time_s = 1.0e-9
    };

    printf("Clock Parameters:\n");
    printf("  Frequency:    %.1f MHz\n", clock.fundamental_hz / 1e6);
    printf("  Amplitude:    %.1f V\n", clock.amplitude_v);
    printf("  Rise time:    %.1f ns\n", clock.rise_time_s * 1e9);
    printf("  Duty cycle:   %.0f%%\n", clock.duty_cycle * 100);
    printf("\n");

    /* Harmonic analysis */
    double f1 = emc_clock_f1_corner(&clock);
    double f2 = emc_clock_f2_corner(&clock);

    printf("Spectral Corners:\n");
    printf("  f1 (pulse width): %.1f MHz\n", f1 / 1e6);
    printf("  f2 (rise time):   %.1f MHz\n", f2 / 1e6);
    printf("  Harmonic at f1:   n = %.0f\n", f1 / clock.fundamental_hz);
    printf("  Harmonic at f2:   n = %.0f\n", f2 / clock.fundamental_hz);
    printf("  -20 dB/dec above f1, -40 dB/dec above f2\n\n");

    /* Perform pre-compliance scan for harmonics 1-30 (up to 750 MHz) */
    int max_harmonic = 30;
    emc_precomp_scan_point_t scan_points[30];
    emc_precomp_report_t report;

    emc_precomp_clock_trace_report(&report, &trace, &clock,
                                    EMC_CLASS_B, 3.0, max_harmonic, scan_points);

    printf("Scan Results (FCC Part 15B Class B, 3m):\n");
    printf("  %-8s  %-12s  %-12s  %-10s  %s\n",
           "Harmonic", "Freq [MHz]", "Emission", "Limit", "Margin");
    printf("  %-8s  %-12s  %-12s  %-10s  %s\n",
           "--------", "----------", "----------", "----------", "------");

    for (int n = 0; n < max_harmonic; n++) {
        printf("  %-8d  %10.2f  %10.1f  %10.1f  %+6.1f dB %s%s\n",
               n + 1,
               scan_points[n].freq_hz / 1e6,
               scan_points[n].measured_dbuv_per_m,
               scan_points[n].limit_dbuv_per_m,
               scan_points[n].margin_db,
               scan_points[n].is_over_limit ? " FAIL" : "",
               scan_points[n].is_marginal ? " MARG" : "");
    }

    printf("\n");
    printf("Summary:\n");
    printf("  Worst margin:  %+.1f dB at %.1f MHz\n",
           report.worst_margin_db, report.worst_freq_hz / 1e6);
    printf("  Marginal (<6dB): %d\n", report.marginal_count);
    printf("  Failing:         %d\n", report.failing_count);
    printf("  Overall:         %s\n", report.overall_pass ? "PASS" : "FAIL");

    /* Advice */
    printf("\nMitigation Suggestions:\n");
    if (report.failing_count > 0) {
        printf("  - Increase rise time (slower edges = less EMI)\n");
        printf("  - Reduce loop area (route trace closer to plane)\n");
        printf("  - Add series termination resistor\n");
        printf("  - Use spread-spectrum clocking\n");
    }
    if (report.marginal_count > 0) {
        printf("  - Consider shielding at marginal frequencies\n");
        printf("  - Add ferrite bead on trace\n");
    }
    if (report.overall_pass) {
        printf("  - Design is compliant with good margin!\n");
        printf("  - Consider reducing component cost if excessive margin\n");
    }

    printf("\nReference: FCC Part 15.109 (Class B), CISPR 22/32\n");
    printf("Tool: mini-emc-compliance v1.0.0\n");

    return 0;
}
