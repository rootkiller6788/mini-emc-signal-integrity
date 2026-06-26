/**
 * @file eye_diagram_demo.c
 * @brief End-to-End Eye Diagram Simulation Demo
 *
 * Demonstrates: PRBS generation, eye diagram accumulation from a
 * waveform with finite rise time, and extraction of eye metrics.
 * Represents a 10 Gbps NRZ link through a first-order channel.
 */
#include "si_core.h"
#include "si_eye.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

int main(void) {
    printf("=== Eye Diagram Simulation for 10 Gbps NRZ Link ===

");

    /* Link parameters */
    double data_rate_gbps = 10.0;
    double ui_ps = si_unit_interval(data_rate_gbps);
    double tr_ps = 30.0;           /* Rise time = 30ps */
    double voltage_swing = 1.0;    /* 1V swing */

    printf("Data Rate: %.1f Gbps, UI: %.1f ps
", data_rate_gbps, ui_ps);
    printf("Rise Time: %.1f ps, Voltage Swing: %.2f V
", tr_ps, voltage_swing);

    /* Bandwidth analysis */
    double bw = si_bandwidth_from_rise_time(tr_ps);
    double f_knee = si_knee_frequency(tr_ps);
    printf("Bandwidth: %.2f GHz, Knee Freq: %.2f GHz
", bw, f_knee);

    /* Generate PRBS pattern */
    int num_bits = 1024;
    int *bits = (int *)malloc(num_bits * sizeof(int));
    int gen = si_prbs_generate(SI_PRBS7, bits, num_bits);
    printf("Generated %d bits of PRBS7 pattern
", gen);

    /* Generate waveform */
    int samples_per_bit = 16;
    int max_samples = gen * samples_per_bit;
    double *time_ps = (double *)malloc(max_samples * sizeof(double));
    double *voltage = (double *)malloc(max_samples * sizeof(double));

    /* Create eye diagram accumulator */
    si_eye_diagram_t *eye = si_eye_create(64, 64, -0.2, 1.2);
    if (!eye) { printf("Failed to create eye diagram
"); return 1; }
    eye->time_range_min_ps = 0.0;
    eye->time_range_max_ps = ui_ps;

    int ns = si_eye_from_prbs(bits, gen, samples_per_bit,
                               tr_ps, tr_ps, voltage_swing, ui_ps,
                               eye, time_ps, voltage, max_samples);
    printf("Generated %d waveform samples
", ns);

    /* Extract eye metrics */
    si_eye_normalize(eye);
    si_eye_metrics_t metrics;
    int ret = si_eye_extract_metrics(eye, &metrics);
    if (ret == 0) {
        printf("
Eye Metrics:
");
        printf("  Eye Height: %.3f V
", metrics.eye_height_v);
        printf("  Eye Width: %.1f ps
", metrics.eye_width_ps);
        printf("  Eye Amplitude: %.3f V
", metrics.eye_amplitude_v);
        printf("  Q-Factor: %.2f
", metrics.q_factor);
        printf("  SNR: %.2f dB
", metrics.snr_db);
        printf("  One Level: %.3f +/- %.3f V
",
               metrics.one_level_mean_v, metrics.one_level_sigma_v);
    } else {
        printf("Eye is closed or too noisy to extract metrics
");
    }

    /* Predict BER for this signal */
    double ber = si_ber_from_snr(metrics.snr_db);
    printf("
Predicted BER: %.2e
", ber);

    /* Compute required jitter budget for BER=1e-12 */
    double rj_est = metrics.one_level_sigma_v * 10.0;  /* rough RJ estimate */
    double dj_est = ui_ps * 0.1;  /* 10% DJ */
    double tj_1e12 = si_tj_at_ber(rj_est, dj_est, 1e-12);
    double eye_w = si_eye_width(ui_ps, tj_1e12);
    printf("
Jitter Budget at BER=1e-12:
");
    printf("  RJ RMS: %.2f ps, DJ PP: %.2f ps
", rj_est, dj_est);
    printf("  TJ: %.2f ps, Eye Width: %.2f ps
", tj_1e12, eye_w);

    /* Cleanup */
    si_eye_free(eye);
    free(bits);
    free(time_ps);
    free(voltage);

    printf("
=== Demo Complete ===
");
    return 0;
}
