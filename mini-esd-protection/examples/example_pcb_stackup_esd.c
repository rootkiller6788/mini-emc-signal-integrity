/* =========================================================================
 * example_pcb_stackup_esd.c — PCB Stackup ESD Immunity Evaluation
 *
 * Demonstrates:
 *   1. Compare different PCB stackups for ESD immunity
 *   2. Compute via counts, trace widths, isolation distances
 *   3. Evaluate harmonic resonance risks
 *   4. Generate ESD layout design rules
 *
 * Reference: IPC-2221, Paul (2006), Ott (2009)
 * ========================================================================= */

#include "esd_protection.h"
#include "esd_models.h"
#include "esd_circuit.h"
#include "esd_layout.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    printf("=========================================================\n");
    printf("  PCB Stackup ESD Immunity Evaluation\n");
    printf("=========================================================\n\n");

    /* --- Define three candidate stackups --- */
    printf("--- Candidate PCB Stackups ---\n\n");

    esd_layout_params_t stackup_a = {0}; /* 2-layer FR4 */
    stackup_a.trace_width = 0.3e-3;
    stackup_a.trace_spacing = 0.2e-3;
    stackup_a.copper_weight = 1.0;
    stackup_a.plane_spacing = 1.6e-3;
    stackup_a.via_diameter = 0.6e-3;
    stackup_a.via_pad_diameter = 1.0e-3;
    stackup_a.guard_ring_width = 2.5e-3;
    stackup_a.spark_gap = 0.25e-3;
    stackup_a.ground_stitch_pitch = 10e-3;
    stackup_a.num_ground_vias = 4;
    stackup_a.creepage_distance = 2.0e-3;
    stackup_a.clearance_distance = 1.5e-3;
    stackup_a.dielectric_thickness = 1.6e-3;
    stackup_a.epsilon_r = 4.5;
    stackup_a.polygon_pour = 0;

    esd_layout_params_t stackup_b = {0}; /* 4-layer FR4 Hi-Tg */
    stackup_b.trace_width = 0.2e-3;
    stackup_b.trace_spacing = 0.15e-3;
    stackup_b.copper_weight = 1.0;
    stackup_b.plane_spacing = 0.2e-3;    /* Tight plane coupling! */
    stackup_b.via_diameter = 0.3e-3;
    stackup_b.via_pad_diameter = 0.6e-3;
    stackup_b.guard_ring_width = 5.0e-3;
    stackup_b.spark_gap = 0.15e-3;
    stackup_b.ground_stitch_pitch = 5e-3;
    stackup_b.num_ground_vias = 10;
    stackup_b.creepage_distance = 4.0e-3;
    stackup_b.clearance_distance = 3.0e-3;
    stackup_b.dielectric_thickness = 0.2e-3;
    stackup_b.epsilon_r = 4.3;
    stackup_b.polygon_pour = 1;

    esd_layout_params_t stackup_c = {0}; /* 6-layer Polyimide */
    stackup_c.trace_width = 0.15e-3;
    stackup_c.trace_spacing = 0.1e-3;
    stackup_c.copper_weight = 0.5;
    stackup_c.plane_spacing = 0.1e-3;
    stackup_c.via_diameter = 0.15e-3;
    stackup_c.via_pad_diameter = 0.3e-3;
    stackup_c.guard_ring_width = 8.0e-3;
    stackup_c.spark_gap = 0.1e-3;
    stackup_c.ground_stitch_pitch = 2.5e-3;
    stackup_c.num_ground_vias = 20;
    stackup_c.creepage_distance = 8.0e-3;
    stackup_c.clearance_distance = 6.0e-3;
    stackup_c.dielectric_thickness = 0.1e-3;
    stackup_c.epsilon_r = 3.5;
    stackup_c.polygon_pour = 1;

    const char *names[] = {"2-Layer FR4 (Budget)", "4-Layer FR4 Hi-Tg (Mid)", "6-Layer Polyimide (High-Rel)"};
    esd_layout_params_t *stackups[] = {&stackup_a, &stackup_b, &stackup_c};

    /* --- Evaluate each stackup --- */
    printf("%-30s | %8s | %8s | %8s | %8s | %8s | %8s\n",
           "Parameter", "Stack A", "Stack B", "Stack C", "Min OK", "Max OK", "Unit");
    printf("%s\n",
           "-------------------------------+----------+----------+----------+----------+----------+--------");

    for (int s = 0; s < 3; s++) {
        esd_layout_params_t *stk = stackups[s];

        /* Microstrip impedance */
        double z0 = esd_microstrip_impedance(stk->trace_width,
                                              stk->plane_spacing,
                                              stk->copper_weight * 35e-6,
                                              stk->epsilon_r);

        /* Via inductance */
        double l_via = esd_via_inductance(stk->dielectric_thickness,
                                           stk->via_diameter);

        /* Ground bounce for IEC 8 kV */
        double l_gnd_path = esd_current_path_inductance(stk, 0.02);
        double v_bounce = esd_ground_bounce(l_gnd_path, 0.005,
                                             30.0, 0.8e-9);

        /* Flashover distance */
        double d_flash = esd_flashover_distance(8000.0, 0, 50.0);

        /* Stackup FOM */
        double fom = esd_stackup_evaluate(stk);

        /* Capacitance budget */
        double c_trace = esd_trace_capacitance_per_meter(stk->trace_width,
                                                           stk->plane_spacing,
                                                           stk->epsilon_r);

        /* Resonance frequency */
        double c_dev = 3e-12;
        double f_res = esd_path_resonant_frequency(l_gnd_path, c_dev);

        printf("\n  %s\n", names[s]);
        printf("  Z0 = %.1f Ω | L_via = %.2f nH | V_bounce = %.1f V\n",
               z0, l_via * 1e9, v_bounce);
        printf("  FOM = %.3f | f_res = %.1f MHz | C_trace = %.1f pF/m\n",
               fom, f_res / 1e6, c_trace * 1e12);
        printf("  Flashover gap: %.2f mm needed, %.2f mm available\n",
               d_flash * 1e3, stk->clearance_distance * 1e3);
    }

    /* --- Design Rules Generation --- */
    printf("\n--- Generated ESD Layout Design Rules ---\n\n");

    /* Rule 1: Minimum trace width for ESD current */
    double i_esd_8kv = 30.0;
    double w_min = esd_min_trace_width(i_esd_8kv, 100e-9, 10.0, 1.0);
    printf("Rule 1: Minimum ESD trace width = %.2f mm (for 30 A, 100 ns)\n",
           w_min * 1e3);

    /* Rule 2: Via count for low-inductance ground */
    double l_via_typ = esd_via_inductance(1.6e-3, 0.3e-3);
    double l_target = 0.3e-9; /* Target < 0.3 nH */
    int n_vias = esd_stitching_via_count(l_via_typ, l_target);
    printf("Rule 2: Minimum ground vias at connector = %d (for L < %.1f nH)\n",
           n_vias, l_target * 1e9);

    /* Rule 3: Guard trace effectiveness */
    double se_guard = esd_guard_trace_effectiveness(0.2e-3, 0.3e-3);
    printf("Rule 3: Guard trace crosstalk reduction ≈ %.1f dB\n", se_guard);

    /* Rule 4: Spark gap for primary ESD protection */
    double v_spark = esd_spark_gap_breakdown(0.25e-3, 101325.0);
    printf("Rule 4: 0.25 mm spark gap triggers at ≈ %.0f V\n", v_spark);

    /* Rule 5: Connector shell grounding */
    double l_conn_4 = esd_connector_ground_inductance(2e-9, 4);
    double l_conn_8 = esd_connector_ground_inductance(2e-9, 8);
    printf("Rule 5: Connector ground: 4 tabs → %.2f nH, 8 tabs → %.2f nH\n",
           l_conn_4 * 1e9, l_conn_8 * 1e9);

    /* Rule 6: PI filter for I/O protection */
    double c1, l_pi, c2;
    esd_pi_filter_design(100e6, 50.0, &c1, &l_pi, &c2);
    printf("Rule 6: PI filter for 100 MHz I/O: C1=%.1f pF, L=%.1f nH, C2=%.1f pF\n",
           c1 * 1e12, l_pi * 1e9, c2 * 1e12);

    /* Rule 7: Ground ring width */
    double ring_w = esd_ground_ring_width(ESD_CLASS_3A);
    printf("Rule 7: Ground ring width ≥ %.1f mm (Class 3A)\n", ring_w * 1e3);

    /* --- Recommendation --- */
    printf("\n--- Recommendation ---\n\n");

    double fom_a = esd_stackup_evaluate(&stackup_a);
    double fom_b = esd_stackup_evaluate(&stackup_b);
    double fom_c = esd_stackup_evaluate(&stackup_c);

    printf("Stackup FOM Comparison:\n");
    printf("  A (2-layer):     %.3f\n", fom_a);
    printf("  B (4-layer):     %.3f\n", fom_b);
    printf("  C (6-layer):     %.3f\n", fom_c);

    if (fom_b > fom_a) {
        printf("\n  → 4-layer design (B) recommended for good ESD immunity\n");
        printf("    at moderate cost. The tight power-ground plane coupling\n");
        printf("    (0.2 mm spacing) provides excellent ESD return path.\n");
    }

    printf("\n=========================================================\n");
    printf("  PCB Stackup ESD Evaluation: COMPLETE\n");
    printf("=========================================================\n");

    return 0;
}
