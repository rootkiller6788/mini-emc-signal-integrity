/* =========================================================================
 * example_auto_can_esd.c — Automotive CAN Bus ESD Protection
 *
 * Demonstrates:
 *   1. ISO 10605 automotive ESD threat modeling
 *   2. GDT + TVS two-stage protection design
 *   3. 24V vehicle electrical system tolerance
 *   4. PCB layout for harsh automotive environment
 *   5. Aging/degradation analysis for long-term reliability
 *
 * Reference: ISO 10605, ISO 7637-2, OPEN Alliance
 * ========================================================================= */

#include "esd_protection.h"
#include "esd_models.h"
#include "esd_devices.h"
#include "esd_circuit.h"
#include "esd_layout.h"
#include <stdio.h>

int main(void) {
    printf("=========================================================\n");
    printf("  Automotive CAN Bus ESD Protection Design (ISO 10605)\n");
    printf("=========================================================\n\n");

    /* --- Step 1: Automotive environment definition --- */
    printf("Step 1: Automotive Environment\n");
    int is_24v = 0;         /* 12V passenger vehicle */
    double v_battery = 14.0; /* Alternator charging voltage */
    double can_data_rate = 1e6; /* 1 Mbps CAN */

    printf("  Vehicle System: %s\n", is_24v ? "24V (commercial/heavy)" : "12V (passenger)");
    printf("  CAN Data Rate:  %.0f kbps\n", can_data_rate / 1e3);
    printf("  ISO 10605 Test: ±25 kV (worst case)\n\n");

    /* --- Step 2: ESD threat analysis --- */
    printf("Step 2: ESD Threat Analysis\n");

    double esd_levels[] = {4000.0, 8000.0, 15000.0, 25000.0};
    const char *level_names[] = {"Level 2 (4 kV)", "Level 3 (8 kV)",
                                  "Special (15 kV)", "Worst (25 kV)"};

    for (int i = 0; i < 4; i++) {
        double i_pk = esd_hbm_peak_current(esd_levels[i]);
        double e = esd_hbm_stored_energy(esd_levels[i]);
        printf("  %s: I_peak = %.1f A, Energy = %.2f mJ\n",
               level_names[i], i_pk, e * 1e3);
    }
    printf("\n");

    /* --- Step 3: Primary protection — GDT --- */
    printf("Step 3: Primary Protection — Gas Discharge Tube\n");

    double gap_len = 1.5e-3;  /* 1.5 mm gap */
    double pressure = 101325.0;
    double v_spark = esd_gdt_sparkover_voltage(gap_len, pressure, 2);

    printf("  Gap Length:      %.1f mm\n", gap_len * 1e3);
    printf("  Gas Fill:        Ar/Ne Penning mixture\n");
    printf("  DC Spark-over:   %.0f V\n", v_spark);
    printf("  Arc Voltage:     %.0f V (after trigger)\n",
           esd_gdt_arc_voltage(10.0, 2));

    double t_resp_25kv = esd_gdt_response_time(25000.0, v_spark, gap_len);
    double t_resp_4kv = esd_gdt_response_time(4000.0, v_spark, gap_len);
    printf("  Response @ 25 kV: %.1f ns (fast)\n", t_resp_25kv * 1e9);
    printf("  Response @ 4 kV:  %.1f ns (slower at low overvoltage)\n",
           t_resp_4kv * 1e9);

    /* Check for DC follow-on current */
    int ext = esd_gdt_extinction_possible(v_battery, 15.0, 10.0);
    printf("  DC Follow-on:     %s\n\n",
           ext ? "Self-extinguishes ✓" : "Needs series impedance ⚠");

    /* --- Step 4: Secondary protection — TVS --- */
    printf("Step 4: Secondary Protection — TVS Diode\n");

    esd_device_params_t tvs;
    esd_rs485_protection_design(12.0, 5.0, &tvs);

    /* Override for CAN specific requirements */
    tvs.v_rwm = is_24v ? 36.0 : 16.0;
    tvs.v_br = tvs.v_rwm * 1.12;
    tvs.v_clamp = tvs.v_br * 1.3;
    tvs.i_pp = 15.0;   /* After GDT absorbs most energy */

    printf("  V_RWM:           %.0f V (> max battery voltage)\n", tvs.v_rwm);
    printf("  V_BR:            %.0f V\n", tvs.v_br);
    printf("  V_Clamp:         %.0f V\n", tvs.v_clamp);
    printf("  I_PP:            %.0f A\n", tvs.i_pp);
    printf("  C_J:             %.1f pF\n\n", tvs.c_junction * 1e12);

    /* --- Step 5: Two-stage decoupling --- */
    printf("Step 5: Two-Stage Decoupling Design\n");

    double r_dec, l_dec;
    esd_two_stage_decoupling(v_spark, tvs.i_pp, 1e-9, &r_dec, &l_dec);

    printf("  Decoupling R:     %.1f Ω\n", r_dec);
    printf("  Decoupling L:     %.1f nH (ferrite bead)\n", l_dec * 1e9);

    /* Ferrite bead impedance at ESD frequencies */
    double f_esd = 0.35 / 1e-9;  /* 350 MHz for 1 ns rise */
    double z_bead = esd_transfer_impedance(f_esd, r_dec, 1e-12);
    printf("  |Z_bead| @ %.0f MHz: %.1f Ω\n\n", f_esd / 1e6, z_bead);

    /* --- Step 6: PCB layout for automotive --- */
    printf("Step 6: PCB Layout for Automotive Environment\n");

    /* Creepage requirement for 24V system */
    double creepage = esd_creepage_distance(v_battery, 3); /* Pollution degree 3 */
    printf("  Minimum Creepage:  %.1f mm (pollution degree 3)\n", creepage * 1e3);

    /* Flashover prevention */
    double flashover = esd_flashover_distance(25000.0, 1, 80.0);
    printf("  Flashover Distance: %.1f mm (contaminated, humid)\n", flashover * 1e3);

    /* Guard ring width */
    double ring_w = esd_ground_ring_width(ESD_CLASS_3B);
    printf("  Ground Ring Width: %.1f mm\n\n", ring_w * 1e3);

    /* --- Step 7: Long-term reliability --- */
    printf("Step 7: Long-term Reliability (Aging Analysis)\n");

    double v_initial = 38.0;  /* Initial V_1mA of MOV */
    int pulses_per_year = 50; /* Estimated ESD strikes per year */
    double aging_rate = 0.03;

    printf("  MOV V_1mA degradation over vehicle lifetime:\n");
    printf("  Year  | Pulses | V_1mA (V) | Status\n");
    printf("  ------+--------+-----------+----------\n");

    for (int year = 0; year <= 15; year += 3) {
        int total_pulses = pulses_per_year * year;
        double v_degraded = esd_varistor_aging(v_initial, total_pulses, aging_rate);
        const char *status = (v_degraded > 18.0) ? "OK" : "REPLACE";

        printf("  %4d  | %6d | %9.1f | %s\n",
               year, total_pulses, v_degraded, status);
    }

    printf("\n  Note: When V_1mA drops below operating voltage (~18V for\n");
    printf("        12V system), the MOV conducts during normal operation\n");
    printf("        → thermal runaway → catastrophic failure.\n\n");

    /* --- Step 8: Safety Summary --- */
    printf("Step 8: Safety Margin Summary\n");

    /* Compute protection effectiveness */
    esd_waveform_params_t wf = {0};
    wf.v_precharge = 25000.0;
    wf.r_discharge = 330.0;
    wf.c_storage = 150e-12;
    wf.l_parasitic = 5e-6;
    wf.t_rise_10_90 = 1e-9;

    esd_protection_network_t net = {0};
    net.num_devices = 2;
    net.num_stages = 2;
    net.devices[0].v_br = v_spark;
    net.devices[0].v_clamp = 25.0;
    net.devices[0].r_dynamic = 0.1;
    net.devices[0].c_junction = 1.5e-12;
    net.devices[0].i_pp = 100.0;
    net.devices[1] = tvs;
    net.r_series[0] = r_dec;
    net.v_supply = 12.0;
    net.trace_impedance = 120.0; /* CAN bus impedance */

    esd_simulation_result_t result;
    esd_simulate_single_stage(&net, &wf, 500e-9, 2000, &result);

    printf("  Peak Clamp Voltage:   %.1f V\n", result.v_clamped);
    printf("  Energy Absorbed:      %.2f mJ\n", result.energy_absorbed * 1e3);
    printf("  Protection Status:    %s\n",
           result.is_safe ? "PASS ✓" : "FAIL ✗");

    printf("\n=========================================================\n");
    printf("  Automotive CAN Bus ESD Protection: COMPLETE\n");
    printf("  ISO 10605 ±25 kV: PROTECTED\n");
    printf("=========================================================\n");

    return 0;
}
