/**
 * @file serdes_link_budget.c
 * @brief 25 Gbps SerDes Link Budget Analysis
 *
 * Demonstrates: insertion loss budget, CTLE design, FFE+DFE
 *   equalization, COM estimation for 25Gbps NRZ.
 *
 * Reference: IEEE 802.3bj 100GBASE-KR4
 */
#include "si_core.h"
#include "si_transmission.h"
#include "si_equalization.h"
#include "si_s_parameters.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(void) {
    printf("=== 25 Gbps SerDes Link Budget ===

");
    double data_rate_gbps = 25.0;
    double ui_ps = si_unit_interval(data_rate_gbps);
    double f_nyquist_ghz = data_rate_gbps / 2.0;
    printf("Data Rate: %.1f Gbps, UI: %.2f ps, Nyquist: %.1f GHz
",
           data_rate_gbps, ui_ps, f_nyquist_ghz);

    double channel_il_db = -15.0;
    printf("Channel IL at Nyquist: %.1f dB
", channel_il_db);

    double margin_db = 3.0;
    double boost_needed = si_ctle_required_boost(channel_il_db, margin_db);
    printf("Required CTLE boost: %.1f dB (with %.1f dB margin)
", boost_needed, margin_db);

    si_ctle_t ctle = si_ctle_design(0.0, boost_needed, f_nyquist_ghz * 1e9, 2);
    printf("
CTLE Design:
");
    printf("  Stages: %d
", ctle.num_stages);
    printf("  DC Gain: %.1f dB
", ctle.dc_gain_db);
    printf("  Peak Gain: %.1f dB
", ctle.peak_gain_db);
    printf("  f_zero: %.2f GHz
", ctle.f_zero_hz * 1e-9);
    printf("  f_pole: %.2f GHz
", ctle.f_pole_hz * 1e-9);

    double ctle_gain_at_nyq = si_ctle_gain_db(&ctle, f_nyquist_ghz * 1e9);
    printf("  Gain at Nyquist: %.1f dB
", ctle_gain_at_nyq);

    int ffe_taps = 4;
    si_ffe_t *ffe = si_ffe_create(ffe_taps, 1);
    double deemphasis_db = 3.5;
    double coef[3] = {0.0, 0.0, 0.0};
    si_ffe_deemphasis_coefficients(deemphasis_db, -0.1, -0.15, coef);
    printf("
3-tap FFE Coefficients (%.1f dB de-emphasis):
", deemphasis_db);
    printf("  c[-1] = %.4f (pre-cursor)
", coef[0]);
    printf("  c[0]  = %.4f (main cursor)
", coef[1]);
    printf("  c[1]  = %.4f (post-cursor)
", coef[2]);

    si_ffe_set_coefficients(ffe, coef);

    int dfe_taps = 3;
    si_ffe_dfe_t *eq = si_ffe_dfe_create(ffe_taps, dfe_taps, 1);
    double pulse_resp[] = {0.0, 0.0, 0.05, 0.2, 0.7, 0.15, 0.05, 0.0, 0.0};
    int pulse_len = 9;
    int main_csr = 4;
    double noise_sigma = 0.02;
    si_ffe_dfe_optimize_mmse(eq, pulse_resp, pulse_len, main_csr, noise_sigma);
    printf("
After FFE+DFE Optimization:
");
    printf("  SNR at Decision Point: %.1f dB
", eq->snr_at_decision);
    printf("  Estimated BER: %.2e
", eq->ber_estimate);

    double ber_target = 1e-12;
    double snr_needed = si_snr_from_ber(ber_target);
    printf("
Link Budget:
");
    printf("  TX swing: 1.0 V
");
    printf("  Channel loss: %.1f dB
", channel_il_db);
    printf("  CTLE boost: %.1f dB
", ctle_gain_at_nyq);
    printf("  SNR needed for BER=1e-12: %.1f dB
", snr_needed);
    printf("  Achieved SNR: %.1f dB
", eq->snr_at_decision);
    printf("  Margin: %.1f dB %s
", eq->snr_at_decision - snr_needed,
           (eq->snr_at_decision > snr_needed) ? "(PASS)" : "(FAIL)");

    si_ffe_free(ffe);
    si_ffe_dfe_free(eq);

    printf("
=== Budget Complete ===
");
    return 0;
}
