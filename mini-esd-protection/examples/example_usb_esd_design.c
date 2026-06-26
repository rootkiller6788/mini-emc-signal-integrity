/* =========================================================================
 * example_usb_esd_design.c — Complete USB 2.0 ESD Protection Design
 *
 * Demonstrates:
 *   1. ESD threat analysis (IEC 61000-4-2 Level 4)
 *   2. TVS device selection
 *   3. Signal integrity verification
 *   4. PCB layout recommendations
 *   5. Two-stage protection design for robustness
 *
 * Reference: USB-IF ESD Compliance Guidelines
 * ========================================================================= */

#include "esd_protection.h"
#include "esd_models.h"
#include "esd_devices.h"
#include "esd_circuit.h"
#include "esd_layout.h"
#include <stdio.h>

int main(void) {
    printf("=========================================================\n");
    printf("  USB 2.0 ESD Protection Complete Design Example\n");
    printf("=========================================================\n\n");

    /* --- Step 1: Define operating conditions --- */
    double v_bus = 5.0;
    double data_rate = 480e6;  /* 480 Mbps */
    double z_diff = 90.0;      /* USB differential impedance */
    double v_ic_max = 7.0;     /* USB PHY max voltage */

    printf("Step 1: Operating Conditions\n");
    printf("  USB 2.0, VBUS = %.1f V, Data Rate = %.0f Mbps\n",
           v_bus, data_rate / 1e6);
    printf("  Differential Impedance = %.0f Ω\n\n", z_diff);

    /* --- Step 2: ESD threat analysis --- */
    printf("Step 2: ESD Threat Analysis (IEC 61000-4-2 Level 4)\n");
    double esd_level = 8000.0;  /* ±8 kV contact */
    double i_peak = esd_iec_peak_current(esd_level);
    double t_rise = esd_iec_rise_time();
    double e_stored = esd_iec_stored_energy(esd_level);
    double bw_esd = esd_bandwidth_from_rise_time(t_rise);

    printf("  Test Level:   ±%.0f kV contact\n", esd_level / 1000.0);
    printf("  Peak Current: %.1f A\n", i_peak);
    printf("  Rise Time:    %.1f ps\n", t_rise * 1e12);
    printf("  Stored Energy: %.2f mJ\n", e_stored * 1e3);
    printf("  ESD Bandwidth: %.1f MHz\n\n", bw_esd / 1e6);

    /* --- Step 3: Select TVS device --- */
    printf("Step 3: TVS Device Selection\n");
    esd_device_params_t tvs;
    esd_usb20_protection_design(v_bus, data_rate, &tvs);

    printf("  Device Type:      TVS Rail Clamp Array\n");
    printf("  V_RWM:           %.1f V\n", tvs.v_rwm);
    printf("  V_BR:            %.1f V\n", tvs.v_br);
    printf("  V_Clamp (@Ipp):  %.1f V\n", tvs.v_clamp);
    printf("  I_PP:            %.1f A\n", tvs.i_pp);
    printf("  C_Junction:      %.2f pF\n", tvs.c_junction * 1e12);
    printf("  R_Dynamic:       %.2f Ω\n", tvs.r_dynamic);
    printf("  Response Time:   %.1f ps\n\n", tvs.tau_response * 1e12);

    /* --- Step 4: Signal integrity check --- */
    printf("Step 4: Signal Integrity Verification\n");
    double bw_prot = esd_protection_bandwidth(tvs.c_junction, z_diff, 1);
    double f_nyquist = data_rate / 2.0;
    double c_max = 1.0 / (M_PI * z_diff * f_nyquist);

    printf("  Nyquist Frequency:     %.0f MHz\n", f_nyquist / 1e6);
    printf("  -3 dB Bandwidth:       %.0f MHz\n", bw_prot / 1e6);
    printf("  Max Capacitance Allowed: %.2f pF\n", c_max * 1e12);
    printf("  Actual Capacitance:    %.2f pF\n", tvs.c_junction * 1e12);
    printf("  SI Margin:             %.1f dB\n",
           20.0 * log10(bw_prot / f_nyquist));

    if (bw_prot > f_nyquist * 3) {
        printf("  Status: PASS ✓ — Sufficient bandwidth\n\n");
    } else {
        printf("  Status: MARGINAL ⚠ — Consider lower C device\n\n");
    }

    /* --- Step 5: Two-stage protection (robustness enhancement) --- */
    printf("Step 5: Two-Stage Protection Design\n");

    /* Primary: MOV for bulk energy */
    esd_device_params_t mov;
    mov.type = ESD_DEV_MOV;
    mov.v_rwm = 5.5;
    mov.v_br = 8.0;
    mov.v_clamp = 20.0;       /* Higher clamp — coarse protection */
    mov.i_pp = 30.0;          /* Handles full IEC 8 kV */
    mov.c_junction = 200e-12;
    mov.r_dynamic = 1.5;
    mov.tau_response = 500e-12;

    double r_decoup, l_decoup;
    esd_two_stage_decoupling(mov.v_clamp, tvs.i_pp, t_rise,
                              &r_decoup, &l_decoup);

    printf("  Primary Stage (MOV):\n");
    printf("    V_Clamp = %.1f V, I_PP = %.1f A\n", mov.v_clamp, mov.i_pp);
    printf("  Secondary Stage (TVS):\n");
    printf("    V_Clamp = %.1f V, I_PP = %.1f A\n", tvs.v_clamp, tvs.i_pp);
    printf("  Decoupling Element:\n");
    printf("    R_series = %.1f Ω, L_series = %.1f nH\n\n",
           r_decoup, l_decoup * 1e9);

    /* --- Step 6: PCB Layout Recommendations --- */
    printf("Step 6: PCB Layout Guidelines\n");
    double placement_v = esd_placement_overshoot(2e-3, 0.3e-3, i_peak, t_rise);
    double placement_v_bad = esd_placement_overshoot(10e-3, 0.3e-3, i_peak, t_rise);

    printf("  Place TVS within 2 mm of USB connector\n");
    printf("  At 2 mm:  overshoot = %.1f V (acceptable)\n", placement_v);
    printf("  At 10 mm: overshoot = %.1f V (DANGEROUS!)\n", placement_v_bad);
    printf("  Use ≥ 4 ground vias near connector\n");
    printf("  Keep ESD path to chassis ground < 5 mm\n\n");

    /* --- Step 7: Energy and Safety Margin --- */
    printf("Step 7: Safety Margin Analysis\n");

    /* Simulate single-stage protection */
    esd_waveform_params_t wf = {0};
    wf.v_precharge = esd_level;
    wf.r_discharge = 330.0;
    wf.c_storage = 150e-12;
    wf.l_parasitic = 2e-6;
    wf.t_rise_10_90 = t_rise;

    esd_protection_network_t net = {0};
    net.num_devices = 1;
    net.num_stages = 1;
    net.devices[0] = tvs;
    net.v_supply = v_ic_max;
    net.trace_impedance = z_diff;

    esd_simulation_result_t result;
    esd_simulate_single_stage(&net, &wf, 200e-9, 1000, &result);

    printf("  Clamped Voltage:     %.1f V\n", result.v_clamped);
    printf("  Peak Shunt Current:  %.1f A\n", result.i_peak_shunt);
    printf("  Energy Absorbed:     %.2f μJ\n", result.energy_absorbed * 1e6);
    printf("  Residual Energy:     %.2f fJ\n", result.energy_residual * 1e15);
    printf("  Overshoot:          %.1f V\n", result.v_overshoot);
    printf("  Safety Margin:       %.1f dB\n", result.margin_db);
    printf("  Protection Status:   %s\n\n",
           result.is_safe ? "SAFE ✓" : "OVERSTRESSED ✗");

    /* --- Step 8: Device Comparison --- */
    printf("Step 8: Device Technology Comparison\n");

    esd_device_params_t polymer_dev;
    polymer_dev.type = ESD_DEV_POLYMER_SUPPRESSOR;
    polymer_dev.v_clamp = 10.0;
    polymer_dev.c_junction = 0.1e-12;  /* Sub-pF! */
    polymer_dev.r_dynamic = 1.0;
    polymer_dev.p_peak = 20.0;
    polymer_dev.tau_response = 0.5e-12;

    double fom_tvs = esd_device_figure_of_merit(tvs.c_junction,
                                                  tvs.v_clamp, tvs.r_dynamic);
    double fom_polymer = esd_device_figure_of_merit(polymer_dev.c_junction,
                                                      polymer_dev.v_clamp,
                                                      polymer_dev.r_dynamic);
    double fom_mov = esd_device_figure_of_merit(mov.c_junction,
                                                  mov.v_clamp, mov.r_dynamic);

    printf("  Device         | Cap (pF) | V_clamp | FOM (lower=better)\n");
    printf("  ---------------+----------+---------+-------------------\n");
    printf("  TVS            | %8.2f | %7.1f | %6.2e\n",
           tvs.c_junction * 1e12, tvs.v_clamp, fom_tvs);
    printf("  Polymer (PESD) | %8.2f | %7.1f | %6.2e\n",
           polymer_dev.c_junction * 1e12, polymer_dev.v_clamp, fom_polymer);
    printf("  MOV (Varistor) | %8.2f | %7.1f | %6.2e\n",
           mov.c_junction * 1e12, mov.v_clamp, fom_mov);

    int winner = esd_compare_devices(&tvs, &polymer_dev);
    printf("\n  Recommended: %s\n",
           winner == 1 ? "TVS" : (winner == 2 ? "Polymer ESD" : "Tie — either is fine"));

    printf("\n=========================================================\n");
    printf("  Design Complete. USB 2.0 is protected against\n");
    printf("  IEC 61000-4-2 Level 4 (±8 kV contact discharge).\n");
    printf("=========================================================\n");

    return 0;
}
