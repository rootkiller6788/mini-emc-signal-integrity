/**
 * @file example_pcb_grounding.c
 * @brief PCB grounding design — ground plane analysis, mixed-signal
 *        split plane, ground bounce, return current paths.
 *
 * This example demonstrates:
 *   1. Ground plane DC/AC impedance
 *   2. Return current path analysis
 *   3. Ground bounce (SSN) estimation
 *   4. Mixed-signal split plane design
 *   5. PCB stackup impedance
 *   6. Bonding strap sizing
 *
 * Reference: Johnson & Graham (1993), Bogatin (2010), Ott (2009).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "grounding_core.h"
#include "grounding_methods.h"
#include "emc_ground_shield.h"

int main(void) {
    printf("\n============================================\n");
    printf("  PCB Grounding Design\n");
    printf("============================================\n\n");

    /* ── Ground Plane Analysis ── */
    printf("--- 1. Ground Plane DC Analysis ---\n");
    ground_plane_t plane;
    ground_plane_init(&plane, 0.1, 0.1, 35e-6, 0.2e-3, 4.5, 1.68e-8);
    ground_plane_dc_resistance(&plane);

    printf("  Plane: %.0f x %.0f mm, 1 oz Cu, FR-4 (er=%.1f)\n",
           plane.width_m * 1000.0, plane.length_m * 1000.0, plane.epsilon_r);
    printf("  DC resistance: %.3f mohm\n", plane.dc_resistance_ohm * 1000.0);
    printf("  Sheet resistance: %.3f mohm/sq\n",
           plane.ac_resistance_ohm_per_sq * 1000.0);
    printf("  Characteristic impedance: %.1f ohm\n",
           plane.characteristic_impedance_ohm);

    ground_plane_resonance(&plane);
    printf("  First resonance: %.1f MHz\n\n", plane.resonance_freq_hz / 1e6);

    /* ── Return Current Path ── */
    printf("--- 2. Return Current Path ---\n");
    return_current_path_t rcp;
    return_current_path_calculate(0.05, 0.2e-3, 100e6, &rcp);

    printf("  Trace length: %.0f mm, height: %.2f mm\n",
           rcp.signal_trace_length_m * 1000.0,
           rcp.height_above_plane_m * 1000.0);
    printf("  Return path length: %.0f mm\n",
           rcp.return_path_length_m * 1000.0);
    printf("  95%% current spread: %.1f mm\n",
           rcp.current_spread_95pct_m * 1000.0);
    printf("  Loop inductance: %.1f nH\n", rcp.loop_inductance_nh);
    printf("  Crosstalk coefficient: %.3f\n\n", rcp.crosstalk_coefficient);

    /* ── Ground Bounce ── */
    printf("--- 3. Ground Bounce (SSN) ---\n");
    ground_bounce_t gb;

    printf("  Scenario: 32-bit bus, 50 mA/bit, 1 ns rise time\n");
    ground_bounce_calculate(32, 3.0, 0.05, 1.0, 10.0, &gb);
    printf("  Slew rate: %.2f A/ns\n", gb.slew_rate_a_per_ns);
    printf("  Ground bounce: %.2f V (!) \n", gb.ground_bounce_v);
    printf("  Ringing: %.1f MHz, damping: %.3f\n",
           gb.ringing_freq_hz / 1e6, gb.damping_factor);

    printf("\n  Mitigated (slew-rate control, 2 ns, 16 outputs):\n");
    ground_bounce_calculate(16, 3.0, 0.05, 2.0, 10.0, &gb);
    printf("  Ground bounce: %.2f V\n", gb.ground_bounce_v);

    printf("\n  Further mitigated (8 ground vias, 1 nH):\n");
    ground_bounce_calculate(16, 1.0, 0.05, 2.0, 10.0, &gb);
    printf("  Ground bounce: %.2f V\n\n", gb.ground_bounce_v);

    /* ── Mixed-Signal Split Plane ── */
    printf("--- 4. Mixed-Signal Split Plane ---\n");
    split_plane_design_t sp;
    split_plane_design_init(&sp, 0.03, 0.05, 0.05, 0.05, 0.001);
    split_plane_analyze(&sp, 100e6);

    printf("  Analog side: %.0f x %.0f mm\n",
           sp.agnd_width_m * 1000.0, sp.agnd_length_m * 1000.0);
    printf("  Digital side: %.0f x %.0f mm\n",
           sp.dgnd_width_m * 1000.0, sp.dgnd_length_m * 1000.0);
    printf("  Gap: %.1f mm\n", sp.gap_width_m * 1000.0);
    printf("  Isolation @ 100 MHz: %.1f dB\n", sp.isolation_at_100MHz_db);
    printf("  Bridge inductance: %.2f nH\n", sp.bridge_inductance_nh);
    printf("  Slot antenna resonance: %.1f GHz\n",
           sp.slot_antenna_freq_hz / 1e9);
    printf("  EMC check (gap < lambda/20): %s\n\n",
           sp.passes_emc ? "PASS" : "FAIL");

    /* ── PCB Stackup ── */
    printf("--- 5. PCB Stackup Impedance ---\n");
    pcb_stackup_t pcb;
    pcb_stackup_init(&pcb, 4, 1, 1, 4.5);
    pcb_ground_performance_t perf;
    pcb_ground_analyze(&pcb, 100e6, &perf);

    printf("  Layers: %d, GND plane: yes, PWR plane: yes\n", pcb.num_layers);
    printf("  Trace impedance: %.1f ohm\n", perf.trace_impedance_ohm);
    printf("  Return loss: %.1f dB, VSWR: %.2f:1\n",
           perf.return_loss_db, perf.voltage_standing_wave_ratio);
    printf("  Propagation delay: %.1f ps/m\n", perf.propagation_delay_ps);
    printf("  NEXT: %.1f dB, FEXT: %.1f dB\n",
           perf.crosstalk_near_end_db, perf.crosstalk_far_end_db);

    printf("\n  Ground plane sheet Z: %.3f mohm/sq @ 100 MHz\n\n",
           perf.ground_plane_impedance_per_sq_ohm * 1000.0);

    /* ── Bonding Strap Sizing ── */
    printf("--- 6. Bonding Strap Sizing ---\n");
    bonding_config_t bond;
    bonding_init(&bond, 0.1, 0.025, 0.001, 0);
    double Z_bond_60Hz = bonding_impedance(&bond, 60.0);
    double Z_bond_100MHz = bonding_impedance(&bond, 100e6);

    printf("  10cm Cu strap, 25mm x 1mm:\n");
    printf("  R_DC: %.3f mohm\n", bond.bond_resistance_mohm);
    printf("  L: %.1f nH\n", bond.bond_inductance_nh);
    printf("  |Z| @ 60 Hz: %.3f mohm\n", Z_bond_60Hz * 1000.0);
    printf("  |Z| @ 100 MHz: %.1f ohm (!)\n", Z_bond_100MHz);
    printf("  => Bond straps must be <5cm for RF grounding\n");

    printf("\n============================================\n");
    printf("  PCB Grounding Design Summary:\n");
    printf("  1. Use solid ground plane whenever possible\n");
    printf("  2. Return currents follow least inductance path\n");
    printf("  3. Multiple ground vias reduce SSN\n");
    printf("  4. Split-plane gap < lambda/20 at max frequency\n");
    printf("  5. Short, wide bonding straps for RF grounding\n");
    printf("============================================\n\n");

    return 0;
}
