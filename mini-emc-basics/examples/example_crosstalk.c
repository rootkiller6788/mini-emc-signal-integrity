/*
 * example_crosstalk.c - L6: Crosstalk Analysis on PCB
 *
 * Canonical signal integrity problem: crosstalk between parallel PCB traces.
 * Evaluates NEXT/FEXT for different trace geometries and frequencies.
 * Demonstrates the weak-coupling crosstalk model.
 */
#include "emc_coupling.h"
#include "emc_transmission_line.h"
#include "emc_basics.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    printf("=== PCB Crosstalk Analysis ===\n\n");

    /* PCB parameters (FR4) */
    double er = 4.5;
    double h = 0.0016;      /* 1.6 mm substrate */
    double w = 0.0003;      /* 0.3 mm trace width */
    double t = 0.000035;    /* 35 um copper */
    double s = 0.0003;      /* 0.3 mm spacing (edge-to-edge) */
    double length = 0.1;    /* 10 cm coupled length */
    double v_source = 3.3;  /* 3.3V CMOS */
    double tr = 1e-9;       /* 1 ns rise time */

    /* Compute characteristic impedance */
    double z0 = emc_microstrip_z0(er, h, w, t);
    printf("PCB Trace Parameters:\n");
    printf("  Substrate: FR4 (er=%.1f, h=%.1f mm)\n", er, h*1000);
    printf("  Trace: w=%.1f mm, t=%.0f um, s=%.1f mm\n", w*1000, t*1e6, s*1000);
    printf("  Z0 = %.1f Ohm\n", z0);
    printf("  Coupled length = %.1f cm\n\n", length*100);

    /* Setup crosstalk parameters */
    emc_crosstalk_params_t p;
    p.z0 = z0;
    /* FR4 microstrip: vp ? 0.15 m/ns */
    p.velocity = EMC_SPEED_OF_LIGHT / sqrt((er + 1.0)/2.0 + (er - 1.0)/2.0 * 1.0/sqrt(1.0 + 12.0*h/w));
    p.length = length;

    /* Typical per-unit-length parameters for this geometry */
    /* Self-inductance of microstrip: ~300 nH/m */
    p.l_self = 300e-9;
    /* Mutual inductance depends on s/h ratio */
    p.l_mutual = p.l_self * exp(-1.5 * s / h);  /* Exponential decay with spacing */
    /* Self-capacitance: ~100 pF/m for microstrip */
    p.c_self = 100e-12;
    /* Mutual capacitance: similar exponential decay */
    p.c_mutual = p.c_self * exp(-1.5 * s / h);

    printf("Per-Unit-Length Parameters:\n");
    printf("  L_self = %.0f nH/m, L_mutual = %.0f nH/m\n", p.l_self*1e9, p.l_mutual*1e9);
    printf("  C_self = %.0f pF/m, C_mutual = %.0f pF/m\n\n", p.c_self*1e12, p.c_mutual*1e12);

    /* Compute coupling coefficients */
    double k_c = emc_xtalk_capacitive_coefficient(&p);
    double k_l = emc_xtalk_inductive_coefficient(&p);
    printf("Coupling Coefficients:\n");
    printf("  K_C = %.4f (capacitive)\n", k_c);
    printf("  K_L = %.4f (inductive)\n", k_l);
    printf("  Note: K_C ~= K_L for homogeneous dielectric (stripline)\n");
    printf("        K_C != K_L for inhomogeneous dielectric (microstrip)\n\n");

    /* Frequency sweep */
    printf("Crosstalk vs Frequency:\n");
    printf("  Freq (MHz) | NEXT (mV) | FEXT (mV) | NEXT (dB) | FEXT (dB)\n");
    printf("  -----------|-----------|-----------|-----------|----------\n");

    double freqs[] = {1.0, 10.0, 50.0, 100.0, 200.0, 500.0};
    for (int i = 0; i < 6; i++) {
        double freq = freqs[i] * 1e6;
        double vnext = emc_next_voltage_freq(&p, v_source, freq);
        double vfext = emc_fext_voltage_freq(&p, v_source, freq);
        double next_db = emc_next_db(&p, v_source, freq);
        double fext_db = emc_fext_db(&p, v_source, freq);
        printf("  %10.0f | %9.2f | %9.2f | %9.1f | %9.1f\n",
               freqs[i], vnext*1000, vfext*1000, next_db, fext_db);
    }

    /* Signal Integrity Impact */
    printf("\nSignal Integrity Impact:\n");
    double vnext_100mhz = emc_next_voltage_freq(&p, v_source, 100e6);
    double noise_margin = 0.1 * v_source;  /* 10% noise margin */
    printf("  NEXT at 100 MHz: %.1f mV\n", vnext_100mhz*1000);
    printf("  Noise margin: %.1f mV (10%% of %.1f V)\n", noise_margin*1000, v_source);
    printf("  NEXT / Noise Margin: %.1f%%\n", vnext_100mhz / noise_margin * 100);

    if (vnext_100mhz > noise_margin) {
        printf("  WARNING: Crosstalk exceeds noise margin!\n");
    } else {
        printf("  OK: Crosstalk within noise margin.\n");
    }

    /* Design improvements */
    printf("\nCrosstalk Reduction Strategies:\n");
    /* Test with increased spacing */
    emc_crosstalk_params_t p2 = p;
    p2.l_mutual = p.l_self * exp(-1.5 * (s*3.0) / h);
    p2.c_mutual = p.c_self * exp(-1.5 * (s*3.0) / h);
    double vnext_3x = emc_next_voltage_freq(&p2, v_source, 100e6);
    printf("  1. Triple spacing (%.1f mm): NEXT reduces to %.1f mV (%.1fx)\n",
           s*3000, vnext_3x*1000, vnext_100mhz / (vnext_3x + 1e-12));

    /* Test with ground guard trace */
    printf("  2. Ground guard trace between signals: reduces coupling ~10-20 dB\n");
    printf("  3. Use stripline routing for zero-FEXT (homogeneous dielectric)\n");
    printf("  4. Reduce coupled length (currently %.0f cm)\n", length*100);
    printf("  5. Use differential signaling for common-mode rejection\n");

    /* Timing impact */
    double td = emc_tl_propagation_delay(
        &(emc_transmission_line_t){ .length = length,
             .propagation_velocity = p.velocity,
             .characteristic_impedance = z0 });
    printf("\nTiming:\n");
    printf("  Propagation delay: %.1f ps\n", td*1e12);
    printf("  This is < rise time (%.0f ps) ? electrically short\n", tr*1e12);

    return 0;
}