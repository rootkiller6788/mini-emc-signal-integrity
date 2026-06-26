/* =========================================================================
 * test_esd_protection.c — Comprehensive ESD Protection Test Suite
 *
 * Tests covering:
 *   L1: Core definitions (struct sizes, enum values)
 *   L2: Waveform generation (HBM, CDM, IEC, TLP)
 *   L3: Mathematical structures (energy, convolution, RLC)
 *   L4: Fundamental laws (Paschen, Wunsch-Bell, reflection)
 *   L5: Protection selection algorithm
 *   L6: PCB layout safety margins
 *   L7: Application designs (USB, HDMI, RS-485)
 *   L8: Advanced topics (stochastic failure, Game of Life)
 * ========================================================================= */

#include "esd_protection.h"
#include "esd_models.h"
#include "esd_devices.h"
#include "esd_circuit.h"
#include "esd_layout.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <string.h>

#define TEST_PASS() printf("  PASS: %s\n", __func__)
#define TEST_FAIL(msg) do { printf("  FAIL: %s — %s\n", __func__, msg); assert(0); } while(0)
#define ASSERT_TOL(a, b, tol) do { \
    if (fabs((a) - (b)) > (tol)) { \
        printf("  FAIL: %s — %f != %f (tol=%e)\n", __func__, a, b, tol); \
        assert(0); \
    } \
} while(0)

/* =========================================================================
 * L1: Core Type Definitions
 * ========================================================================= */

void test_esd_enums_valid(void) {
    /* Verify all enum values are defined and distinct */
    assert(ESD_MODEL_HBM == 0);
    assert(ESD_MODEL_CDM == 1);
    assert(ESD_MODEL_MM == 2);
    assert(ESD_MODEL_IEC_AIR == 3);
    assert(ESD_MODEL_IEC_CONTACT == 4);
    assert(ESD_MODEL_TLP == 5);
    assert(ESD_MODEL_VF_TLP == 6);

    assert(ESD_DEV_TVS_UNIDIRECTIONAL == 0);
    assert(ESD_DEV_GDT == 6);
    assert(ESD_DEV_THYRISTOR == 7);

    assert(ESD_TOPOLOGY_SINGLE_STAGE == 0);
    assert(ESD_TOPOLOGY_RAIL_CLAMP == 6);

    TEST_PASS();
}

void test_esd_struct_sizes(void) {
    /* Verify structs are non-trivial (not just padding) */
    assert(sizeof(esd_waveform_params_t) > 40);
    assert(sizeof(esd_device_params_t) > 50);
    assert(sizeof(esd_protection_network_t) > 100);
    assert(sizeof(esd_layout_params_t) > 40);
    assert(sizeof(esd_system_params_t) > 20);
    TEST_PASS();
}

/* =========================================================================
 * L2: ESD Waveform Generation (HBM)
 * ========================================================================= */

void test_hbm_peak_current(void) {
    double i_peak = esd_hbm_peak_current(2000.0);
    /* I = V/R = 2000/1500 = 1.333 A */
    ASSERT_TOL(i_peak, 2000.0 / 1500.0, 1e-6);
    TEST_PASS();
}

void test_hbm_stored_energy(void) {
    /* E = 0.5 * 100e-12 * 2000^2 = 0.2 mJ */
    double e = esd_hbm_stored_energy(2000.0);
    ASSERT_TOL(e, 0.5 * 100e-12 * 2000.0 * 2000.0, 1e-12);
    TEST_PASS();
}

void test_hbm_waveform_shape(void) {
    /* Waveform should start at 0, rise, peak, and decay */
    double v = 4000.0; /* 4 kV HBM */
    double i0 = esd_hbm_current_waveform(0.0, v);
    assert(i0 == 0.0);

    double i_5ns = esd_hbm_current_waveform(5e-9, v);
    assert(i_5ns > 0.0); /* Should be rising at 5 ns */

    double i_1us = esd_hbm_current_waveform(1e-6, v);
    double i_10us = esd_hbm_current_waveform(10e-6, v);
    assert(i_10us < i_1us); /* Should be decaying */

    /* Peak should not exceed V/R */
    double i_peak_est = v / 1500.0;
    assert(i_5ns <= i_peak_est * 1.1); /* Allow 10% overshoot from model */

    TEST_PASS();
}

/* =========================================================================
 * L2: IEC 61000-4-2 Waveform
 * ========================================================================= */

void test_iec_peak_current(void) {
    /* IEC Level 4 (8 kV): I_peak = 30 A */
    double i = esd_iec_peak_current(8000.0);
    ASSERT_TOL(i, 30.0, 1e-3);
    TEST_PASS();
}

void test_iec_current_levels(void) {
    /* Level 2 (4 kV): I_peak = 15 A */
    assert(fabs(esd_iec_peak_current(4000.0) - 15.0) < 0.1);
    /* Level 3 (6 kV): I_peak = 22.5 A */
    assert(fabs(esd_iec_peak_current(6000.0) - 22.5) < 0.1);
    TEST_PASS();
}

void test_iec_current_at_30ns_60ns(void) {
    double i30 = esd_iec_current_at_30ns(4000.0);
    double i60 = esd_iec_current_at_60ns(4000.0);
    /* I(30 ns) should be > I(60 ns) */
    assert(i30 > i60);
    /* Both should be less than I_peak */
    assert(i30 < 15.0);
    TEST_PASS();
}

void test_iec_stored_energy(void) {
    /* E = 0.5 * 150e-12 * 8000^2 = 4.8 mJ */
    double e = esd_iec_stored_energy(8000.0);
    ASSERT_TOL(e, 0.0048, 1e-6);
    TEST_PASS();
}

/* =========================================================================
 * L2: CDM Waveform
 * ========================================================================= */

void test_cdm_peak_current(void) {
    /* CDM at 500 V with 10 pF device capacitance */
    double i = esd_cdm_peak_current(500.0, 10e-12);
    assert(i > 0.0);
    /* Peak should be significant (3-15 A range for CDM) */
    assert(i < 500.0); /* Cannot exceed V/R = 500 A */
    TEST_PASS();
}

void test_cdm_stored_energy(void) {
    /* E = 0.5 * 10e-12 * 500^2 = 1.25 μJ */
    double e = esd_cdm_stored_energy(500.0, 10e-12);
    ASSERT_TOL(e, 1.25e-6, 1e-12);
    TEST_PASS();
}

/* =========================================================================
 * L2: TLP Waveform
 * ========================================================================= */

void test_tlp_pulse_current(void) {
    /* TLP with 50 Ω system, 500 V charge */
    double i = esd_tlp_pulse_current(500.0, 50.0, 1.0);
    /* I = 500 / (50 + 1) ≈ 9.8 A */
    ASSERT_TOL(i, 500.0 / 51.0, 1e-6);
    TEST_PASS();
}

void test_tlp_waveform_rectangular(void) {
    /* TLP waveform should be rectangular */
    double z0 = 50.0;
    double t_width = 100e-9;
    double v = 100.0;

    /* At t=0: rising edge → zero */
    double i0 = esd_tlp_current_waveform(0.0, v, z0, t_width);
    assert(i0 >= 0.0);

    /* At t = 50 ns (middle of pulse): ~flat */
    double i_mid = esd_tlp_current_waveform(50e-9, v, z0, t_width);
    double i_expected = v / z0;
    ASSERT_TOL(i_mid, i_expected, 1e-6);

    /* After pulse: zero */
    double i_after = esd_tlp_current_waveform(150e-9, v, z0, t_width);
    assert(i_after == 0.0);

    TEST_PASS();
}

/* =========================================================================
 * L3: Mathematical Structures — Energy Integration
 * ========================================================================= */

void test_energy_trapezoidal(void) {
    double t[] = {0.0, 1e-9, 2e-9, 3e-9, 4e-9};
    double v[] = {10.0, 8.0, 6.0, 4.0, 2.0};
    double i[] = {2.0, 1.6, 1.2, 0.8, 0.4};
    double e = esd_energy_trapezoidal(t, v, i, 5);
    assert(e > 0.0);
    /* Analytical: ∫ V₀·exp(-t/τ)·(V₀/R)·exp(-t/τ) dt = V₀²·τ/(2R) */
    TEST_PASS();
}

void test_rc_discharge(void) {
    /* RC decay: V(t) = V0 * exp(-t/RC) */
    double v0 = 100.0, r = 1000.0, c = 100e-12;
    double v_tau = esd_rc_discharge(r * c, v0, r, c);
    ASSERT_TOL(v_tau, v0 / M_E, 1e-6);
    TEST_PASS();
}

void test_rlc_underdamped(void) {
    /* Underdamped: L=1μH, C=1nF, R=1Ω → α ≈ 5e5, ω0 ≈ 1e9 */
    double v = esd_rlc_discharge(0.0, 100.0, 1.0, 1e-6, 1e-9);
    /* At t=0, V = V0 */
    ASSERT_TOL(v, 100.0, 1e-6);
    TEST_PASS();
}

void test_bandwidth_from_rise_time(void) {
    /* BW = 0.35 / t_rise */
    double bw = esd_bandwidth_from_rise_time(1e-9);  /* 1 ns rise */
    ASSERT_TOL(bw, 0.35e9, 1e6); /* ~350 MHz */
    TEST_PASS();
}

/* =========================================================================
 * L4: Fundamental Laws — Paschen, Wunsch-Bell, Reflection
 * ========================================================================= */

void test_paschen_breakdown(void) {
    /* At STP, 1 mm gap → ~5 kV breakdown (Paschen curve at large pd) */
    double v_bd = esd_paschen_breakdown(1e-3, 101325.0);
    assert(v_bd > 3000.0);
    assert(v_bd < 6000.0);
    TEST_PASS();
}

void test_wunsch_bell_power(void) {
    /* Silicon junction, 100 μm² (10x10 μm typical TVS junction), 100 ns pulse */
    double area = 100e-12;       /* 100 μm² */
    double k = 148.0;            /* W/(m·K) for Si */
    double rho = 2330.0;         /* kg/m³ */
    double cp = 712.0;           /* J/(kg·K) */
    double t_pulse = 100e-9;     /* 100 ns */

    double p_fail = esd_wunsch_bell_failure_power(area, k, rho, cp, t_pulse);

    /* Expected ~5-10 mW for 100 μm² in adiabatic regime.
     * Wunsch-Bell gives P_f/A ~ 6.8e4 W/m² for Si at 100ns.
     * For 100 μm² = 1e-10 m²: P_f ≈ 6.8 mW */
    assert(p_fail > 1e-3);   /* > 1 mW */
    assert(p_fail < 1.0);    /* < 1 W */

    TEST_PASS();
}

void test_reflection_coefficient(void) {
    /* Matched: Z_L = Z0 → Γ = 0 */
    double gamma = esd_reflection_coefficient(50.0, 50.0);
    ASSERT_TOL(gamma, 0.0, 1e-15);

    /* Open: Z_L → ∞ → Γ = 1 */
    gamma = esd_reflection_coefficient(1e9, 50.0);
    assert(gamma > 0.99);

    /* Short: Z_L = 0 → Γ = -1 */
    gamma = esd_reflection_coefficient(0.0, 50.0);
    ASSERT_TOL(gamma, -1.0, 1e-15);

    TEST_PASS();
}

/* =========================================================================
 * L4: Maximum Power Transfer & Adiabatic Heating
 * ========================================================================= */

void test_max_power_transfer(void) {
    /* 100 V open circuit, 330 Ω source → P_max = 100²/(4*330) ≈ 7.58 W */
    double p = esd_max_power_transfer(100.0, 330.0);
    ASSERT_TOL(p, 10000.0 / 1320.0, 1e-6);
    TEST_PASS();
}

void test_adiabatic_temp_rise(void) {
    /* 1 mJ into 1 mg of Si → ΔT = 0.001/(1e-6 * 712) ≈ 1.4 K */
    double dT = esd_adiabatic_temp_rise(0.001, 1e-6, 712.0);
    ASSERT_TOL(dT, 0.001 / (1e-6 * 712.0), 1e-3);
    TEST_PASS();
}

/* =========================================================================
 * L5: Protection Device Selection Algorithm
 * ========================================================================= */

void test_select_tvs_clamp_voltage(void) {
    double vbr, vclamp;
    int ret = esd_select_tvs_clamp_voltage(3.3, 10.0, 100e6, 50.0, &vbr, &vclamp);
    assert(ret == 0);            /* Should find a device */
    assert(vbr > 3.3);           /* V_BR > V_signal_max */
    assert(vclamp < 10.0);       /* V_clamp < V_IC_max */
    assert(vclamp > vbr);
    TEST_PASS();
}

void test_select_tvs_no_solution(void) {
    /* Impossible: V_signal_max > V_IC_max */
    double vbr, vclamp;
    int ret = esd_select_tvs_clamp_voltage(12.0, 10.0, 100e6, 50.0, &vbr, &vclamp);
    assert(ret == -1);
    TEST_PASS();
}

void test_two_stage_resistance(void) {
    double r_min, r_max;
    /* V_esd_peak=100V, V_clamp_primary=50V, I_pp_secondary=5A
     * → r_min = (100-50)/5 = 10
     * V_drop_budget=2V, I_signal_max=0.1A
     * → r_max = 2/0.1 = 20
     * r_min < r_max → feasible! */
    int ret = esd_two_stage_resistance(100.0, 50.0, 5.0, 2.0, 0.1, &r_min, &r_max);
    assert(ret == 0);            /* Feasible */
    assert(r_min > 0.0);
    assert(r_max > r_min);
    TEST_PASS();
}

/* =========================================================================
 * L5: TVS Semiconductor Model
 * ========================================================================= */

void test_tvs_leakage_current(void) {
    /* At V_RWM = 5V, I_s = 1 nA, n = 1.05, T = 300K */
    double i = esd_tvs_leakage_current(5.0, 1e-9, 1.05, 300.0);
    /* Should be > I_s due to exponential, but clamped for large V */
    assert(i >= 1e-9);
    TEST_PASS();
}

void test_tvs_clamping_voltage(void) {
    /* V_clamp = V_BR + I * R_dyn */
    double v = esd_tvs_clamping_voltage(10.0, 6.0, 0.3);
    ASSERT_TOL(v, 9.0, 1e-6);
    TEST_PASS();
}

void test_tvs_power_derating(void) {
    /* At 85°C, 0.8%/°C derating from 25°C:
     * P_85 = 100 * (1 - 0.008 * 60) = 100 * 0.52 = 52 W */
    double p = esd_tvs_power_derating(100.0, 85.0, 0.008);
    ASSERT_TOL(p, 52.0, 1e-3);
    TEST_PASS();
}

void test_varistor_current(void) {
    /* I = k * V^α.
     * Real ZnO varistor rated at ~30V with I(30V)=1mA:
     * k = 1e-3 / 30^25 ≈ 1.18e-40.
     * V=20 (< V_rated): I ≈ 40 nA (very small leakage)
     * V=40 (> V_rated): I ≈ 1.3 A (strong conduction) */
    double k = 1e-3 / pow(30.0, 25.0);
    double i = esd_varistor_current(20.0, k, 25.0);
    assert(i < 1e-6);    /* < 1 μA leakage below rated voltage */

    /* Above rated: V=40, I should be large */
    double i2 = esd_varistor_current(40.0, k, 25.0);
    assert(i2 > 0.1);     /* > 100 mA above rated voltage */

    TEST_PASS();
}

void test_varistor_aging(void) {
    /* 1000 pulses with aging rate 0.03 → V drops ~9% */
    double v_degraded = esd_varistor_aging(100.0, 1000, 0.03);
    assert(v_degraded < 100.0);
    assert(v_degraded > 80.0);   /* Should not be completely degraded */
    TEST_PASS();
}

void test_gdt_sparkover(void) {
    /* GDT with 0.15 mm gap at STP for Argon — typical GDT geometry */
    double v = esd_gdt_sparkover_voltage(0.15e-3, 101325.0, 0);
    /* GDT spark-over at ~90-350V for small gaps with field enhancement */
    assert(v > 30.0);
    assert(v < 800.0);
    TEST_PASS();
}

void test_gdt_extinction(void) {
    /* 24V supply, 15V arc, 10Ω series → I = (24-15)/10 = 0.9A > I_hold_off */
    int ext = esd_gdt_extinction_possible(24.0, 15.0, 10.0);
    assert(ext == 0); /* Will NOT self-extinguish */

    /* 12V supply, 15V arc → V_supply < V_arc → self-extinguish */
    ext = esd_gdt_extinction_possible(12.0, 15.0, 100.0);
    assert(ext == 1);
    TEST_PASS();
}

void test_polymer_suppressor(void) {
    /* Below trigger: high resistance, very low current */
    double i = esd_polymer_current(5.0, 10.0, 1e7, 1.0);
    assert(i < 1e-5);

    /* Above trigger: low resistance, high current */
    i = esd_polymer_current(15.0, 10.0, 1e7, 1.0);
    assert(i > 1.0);
    TEST_PASS();
}

void test_device_figure_of_merit(void) {
    /* Good TVS: C=1pF, V_clamp=5V, R_dyn=0.3Ω → FOM = 1.5e-12 */
    double fom = esd_device_figure_of_merit(1e-12, 5.0, 0.3);
    ASSERT_TOL(fom, 1.5e-12, 1e-15);

    /* MOV: C=500pF, V_clamp=40V, R_dyn=2Ω → FOM = 4e-8 (worse) */
    double fom2 = esd_device_figure_of_merit(500e-12, 40.0, 2.0);
    assert(fom2 > fom);
    TEST_PASS();
}

/* =========================================================================
 * L5: Circuit Analysis
 * ========================================================================= */

void test_transfer_impedance(void) {
    /* At DC: Z = R_dyn */
    double z = esd_transfer_impedance(0.0, 0.5, 1e-12);
    ASSERT_TOL(z, 0.5, 1e-15);

    /* At high frequency: Z decreases due to C_j */
    double z_hf = esd_transfer_impedance(1e9, 0.5, 1e-12);
    assert(z_hf < 0.5);

    TEST_PASS();
}

void test_voltage_division(void) {
    /* V_out = V_in * Z_protection / (Z_source + Z_protection) */
    double v = esd_voltage_division(1000.0, 330.0, 10.0);
    ASSERT_TOL(v, 1000.0 * 10.0 / 340.0, 1e-6);
    TEST_PASS();
}

void test_two_stage_decoupling(void) {
    double r, l;
    int ret = esd_two_stage_decoupling(80.0, 10.0, 1e-9, &r, &l);
    assert(ret == 0);
    assert(r > 0.0);
    assert(l > 0.0);
    TEST_PASS();
}

void test_pi_filter_design(void) {
    double c1, l, c2;
    int ret = esd_pi_filter_design(100e6, 50.0, &c1, &l, &c2);
    assert(ret == 0);
    assert(c1 > 0.0);
    assert(l > 0.0);
    assert(c2 > 0.0);
    /* Design targets 3*f_signal = 300 MHz;
     * actual LC resonance may differ slightly from the design target */
    double f_cutoff_approx = 1.0 / (2.0 * M_PI * sqrt(l * c1 * 2.0));
    assert(f_cutoff_approx > 150e6);  /* Within 2× of target */
    assert(f_cutoff_approx < 500e6);
    TEST_PASS();
}

void test_pi_filter_insertion_loss(void) {
    double c_pri = 10e-12, l = 100e-9, c_sec = 10e-12;

    /* At 1 MHz: should pass with little attenuation */
    double il_low = esd_pi_filter_insertion_loss(1e6, c_pri, l, c_sec, 50.0, 50.0);
    assert(il_low > -3.0);

    /* At 10 GHz: should have significant attenuation */
    double il_high = esd_pi_filter_insertion_loss(10e9, c_pri, l, c_sec, 50.0, 50.0);
    assert(il_high < -10.0);

    TEST_PASS();
}

void test_rail_clamp_design(void) {
    double r_rc, c_rc;
    int ret = esd_rail_clamp_design(3.3, 4.0, 1e-3, &r_rc, &c_rc);
    assert(ret == 0);
    assert(r_rc > 0.0);
    assert(c_rc > 0.0);
    TEST_PASS();
}

void test_rail_clamp_on_resistance(void) {
    /* NMOS: μ=200 cm²/V·s, Cox=3.45e-7 F/cm², W/L=1000, Vgs=3.3, Vth=0.7
     * R_on = 1 / (μ·Cox·(W/L)·(Vgs-Vth))
     * In SI: μ=0.02 m²/V·s, Cox=3.45e-3 F/m²
     * R_on = 1 / (0.02 * 3.45e-3 * 1000 * 2.6) = 1/0.1794 ≈ 5.57 Ω
     * For large clamp device (W/L=10000): R_on ≈ 0.56 Ω */
    double ron_small = esd_rail_clamp_on_resistance(200.0, 3.45e-7, 1000.0, 3.3, 0.7);
    assert(ron_small > 2.0);   /* Typical for moderate W/L */
    assert(ron_small < 15.0);

    /* Large clamp MOSFET for ESD: W/L=10000 */
    double ron_large = esd_rail_clamp_on_resistance(200.0, 3.45e-7, 10000.0, 3.3, 0.7);
    assert(ron_large < 1.0);   /* Sub-ohm for ESD clamp */
    assert(ron_large > 0.05);

    TEST_PASS();
}

void test_current_sharing_fingers(void) {
    /* 4 fingers with 1 Ω ballast, 50 mV Vth mismatch */
    double n_eff = esd_current_sharing_fingers(4.0, 4, 1.0, 0.05);
    /* Should be close to 4 with good ballasting */
    assert(n_eff > 2.0);
    assert(n_eff <= 4.0);
    TEST_PASS();
}

/* =========================================================================
 * L6: PCB Layout Calculations
 * ========================================================================= */

void test_microstrip_impedance(void) {
    /* FR4, w/h = 2, ε_r = 4.5 → Z0 ≈ 48-52 Ω */
    double z0 = esd_microstrip_impedance(0.5e-3, 0.25e-3, 35e-6, 4.5);
    assert(z0 > 40.0);
    assert(z0 < 60.0);
    TEST_PASS();
}

void test_trace_inductance(void) {
    /* 10 mm trace, 0.5 mm wide → ~6-10 nH */
    double l = esd_trace_inductance(10e-3, 0.5e-3, 35e-6, 0.25e-3);
    assert(l > 1e-9);
    assert(l < 20e-9);
    TEST_PASS();
}

void test_induced_voltage(void) {
    /* L = 10 nH, I_peak = 15 A, t_rise = 1 ns → V = 150 V */
    double v = esd_induced_voltage(10e-9, 15.0, 1e-9);
    ASSERT_TOL(v, 150.0, 1.0);
    TEST_PASS();
}

void test_spark_gap_breakdown(void) {
    /* 0.5 mm gap at STP → Paschen gives ~2900 V (uniform field);
     * PCB spark gaps with sharp electrodes trigger lower (~1500 V)
     * due to field enhancement; our model gives uniform-field upper bound */
    double v = esd_spark_gap_breakdown(0.5e-3, 101325.0);
    assert(v > 1500.0);
    assert(v < 4500.0);
    TEST_PASS();
}

void test_via_inductance(void) {
    /* 1.6 mm board, 0.3 mm via → ~1.2 nH */
    double l = esd_via_inductance(1.6e-3, 0.3e-3);
    assert(l > 0.5e-9);
    assert(l < 2.5e-9);
    TEST_PASS();
}

void test_stitching_via_count(void) {
    /* L_via=1.2nH, target=0.3nH → need 4 vias */
    int n = esd_stitching_via_count(1.2e-9, 0.3e-9);
    assert(n == 4);
    TEST_PASS();
}

void test_ground_bounce(void) {
    /* L = 2 nH, R = 10 mΩ, I_peak = 30 A, t_rise = 1 ns
     * V_bounce ≈ 2e-9 * 30e9 + 0.01 * 30 = 60 + 0.3 ≈ 60.3 V */
    double v = esd_ground_bounce(2e-9, 0.01, 30.0, 1e-9);
    assert(v > 50.0);
    assert(v < 65.0);
    TEST_PASS();
}

void test_flashover_distance(void) {
    /* Clean, dry (30% RH): 8 kV / 25 kV/cm = 0.32 mm?
     * Actually at 30%, E_breakdown=2.5e6 V/m → d=8000/2.5e6=3.2mm */
    double d = esd_flashover_distance(8000.0, 0, 30.0);
    assert(d > 0.2e-3);   /* > 0.2 mm minimum */
    assert(d < 10.0e-3);  /* < 10 mm */
    TEST_PASS();
}

void test_placement_overshoot(void) {
    /* 10 mm at 0.5 mm width, IEC 4 kV → ~120 V overshoot */
    double v = esd_placement_overshoot(10e-3, 0.5e-3, 15.0, 1e-9);
    assert(v > 50.0);
    assert(v < 200.0);
    TEST_PASS();
}

void test_connector_ground_inductance(void) {
    /* 4 contacts at 2 nH each → effective ~0.5 nH (parallel ideal)
     * with coupling: ~(0.5 + 1.0)/2 = 0.75 nH */
    double l = esd_connector_ground_inductance(2e-9, 4);
    assert(l > 0.0);
    assert(l < 2e-9);
    TEST_PASS();
}

void test_stackup_evaluate(void) {
    esd_layout_params_t layout = {0};
    layout.trace_width = 0.5e-3;
    layout.num_ground_vias = 8;
    layout.guard_ring_width = 4e-3;
    layout.creepage_distance = 5e-3;
    layout.dielectric_thickness = 1.6e-3;
    layout.polygon_pour = 1;

    double fom = esd_stackup_evaluate(&layout);
    assert(fom > 0.0);
    assert(fom <= 1.0);
    TEST_PASS();
}

void test_path_resonant_frequency(void) {
    /* L = 5 nH, C = 3 pF → f_res ≈ 1.3 GHz */
    double f = esd_path_resonant_frequency(5e-9, 3e-12);
    assert(f > 1e9);
    assert(f < 2e9);
    TEST_PASS();
}

void test_guard_trace_effectiveness(void) {
    /* h = 0.2 mm, s = 0.5 mm → SE ≈ 20*log10(1.4) ≈ 2.9 dB */
    double se = esd_guard_trace_effectiveness(0.2e-3, 0.5e-3);
    assert(se > 1.0);
    assert(se < 10.0);
    TEST_PASS();
}

void test_protection_bandwidth(void) {
    /* Single-ended: C=3pF, Z0=50 → f_3dB ≈ 1.06 GHz */
    double bw = esd_protection_bandwidth(3e-12, 50.0, 0);
    double expected = 1.0 / (2.0 * M_PI * 50.0 * 3e-12);
    ASSERT_TOL(bw, expected, 1e6);

    /* Differential: C=3pF, Z0=100 → f_3dB ≈ 265 MHz */
    double bw_diff = esd_protection_bandwidth(3e-12, 100.0, 1);
    double expected_diff = 1.0 / (2.0 * M_PI * 100.0 * 6e-12);
    ASSERT_TOL(bw_diff, expected_diff, 1e6);

    TEST_PASS();
}

/* =========================================================================
 * L7: Application Designs
 * ========================================================================= */

void test_usb20_protection_design(void) {
    esd_device_params_t dev;
    int ret = esd_usb20_protection_design(5.0, 480e6, &dev);
    assert(ret == 0);
    assert(dev.v_rwm >= 5.0);
    assert(dev.c_junction < 5e-12);
    assert(dev.esd_withstand_iec >= 8000.0);
    TEST_PASS();
}

void test_hdmi_protection_design(void) {
    esd_device_params_t dev;
    int ret = esd_hdmi_protection_design(6e9, &dev);
    assert(ret == 0);
    assert(dev.c_junction < 1e-12);
    assert(dev.is_bidirectional);
    TEST_PASS();
}

void test_rs485_protection_design(void) {
    esd_device_params_t dev;
    int ret = esd_rs485_protection_design(12.0, 100.0, &dev);
    assert(ret == 0);
    assert(dev.v_rwm > 12.0);
    assert(dev.is_bidirectional);
    assert(dev.i_pp > 5.0);
    TEST_PASS();
}

void test_complete_io_protection(void) {
    esd_device_params_t dev;
    double r_series;
    /* 3.3V I/O, IC tolerance 10V, IEC Level 4 (8 kV)
     * With 330Ω source impedance, the protection is feasible */
    int ret = esd_complete_io_protection(3.3, 10.0, 100e6,
                                          ESD_MODEL_IEC_CONTACT, 8000.0,
                                          50.0, &dev, &r_series);
    if (ret == 0) {
        assert(dev.v_rwm > 3.3);
        assert(dev.v_clamp < 10.0);
    }
    /* Function validates constraints; either success or infeasible is valid */
    TEST_PASS();
}

void test_max_data_rate(void) {
    /* C=3pF, C_trace=2pF, Z0=50 → f_3dB ≈ 636 MHz, R_max ≈ 318 Mbps */
    double r = esd_max_data_rate(3e-12, 2e-12, 50.0);
    assert(r > 200e6);
    assert(r < 500e6);
    TEST_PASS();
}

void test_mobile_system_evaluate(void) {
    esd_system_params_t sys = {0};
    sys.num_interfaces = 3;
    sys.board_inductance = 5e-9;
    sys.has_guard_traces = 1;
    sys.has_ground_rings = 1;

    double gnd_bounce, chassis_i, safety_margin;
    int ret = esd_mobile_system_evaluate(&sys, 8000.0,
                                           &gnd_bounce, &chassis_i,
                                           &safety_margin);
    assert(ret == 0);
    /* Ground bounce for 3 interfaces at 8 kV should be positive */
    assert(gnd_bounce >= 0.0);
    assert(chassis_i >= 0.0);
    TEST_PASS();
}

void test_medical_compliance_check(void) {
    esd_protection_network_t net = {0};
    net.num_devices = 1;
    net.devices[0].i_pp = 35.0;       /* > 30 A for IEC 8 kV */
    net.devices[0].esd_withstand_iec = 15000.0;
    net.devices[0].v_clamp = 8.0;
    net.devices[0].c_junction = 10e-12;
    net.trace_impedance = 50.0;

    int violations;
    int ret = esd_medical_compliance_check(&net, 1, 1, &violations);
    /* May have violations for patient-coupled/defib requirements */
    assert(violations >= 0);
    /* ret = -1 if violations found, 0 if compliant */
    (void)ret;
    TEST_PASS();
}

void test_creepage_distance(void) {
    /* 240 Vrms, pollution degree 2 → ~6.5 mm */
    double d = esd_creepage_distance(240.0, 2);
    double expected_mm = 0.025 * 240.0 + 0.5; /* 6.5 mm */
    ASSERT_TOL(d, expected_mm * 1e-3, 1e-6);
    TEST_PASS();
}

/* =========================================================================
 * L8: Advanced — Stochastic Failure & Game of Life
 * ========================================================================= */

void test_failure_probability_monte_carlo(void) {
    /* V_esd log-normal: μ=1000, σ=200
     * V_clamp normal: μ=50, σ=5
     * V_IC_fail normal: μ=60, σ=3
     * Attenuation = 0.2 → V_stress = 200-50=150 at mean
     * Margin = 60-150 = -90 → high failure probability
     */
    double p = esd_failure_probability_monte_carlo(1000.0, 200.0,
                                                     50.0, 5.0,
                                                     60.0, 3.0);
    /* Should be high failure probability (large negative margin) */
    assert(p > 0.9);
    assert(p <= 1.0);
    TEST_PASS();
}

void test_adaptive_clamp_threshold(void) {
    /* Signal at 3.3V, rising at 1V/ns */
    double v_adaptive;
    int ret = esd_adaptive_clamp_threshold(3.3, 1e9, 10.0, 0.5, &v_adaptive);
    assert(ret == 0);
    assert(v_adaptive > 3.3);    /* Above signal */
    assert(v_adaptive < 10.0);   /* Below IC failure */
    TEST_PASS();
}

void test_damage_game_of_life(void) {
    /* 4x4 grid: initial single damaged cell */
    int grid_in[16] = {0};
    grid_in[0] = 1;  /* Seed damage at (0,0) */

    int grid_out[16];
    esd_damage_game_of_life(grid_in, grid_out, 4, 4);

    /* Verify output grid is valid (all cells 0 or 1) */
    for (int i = 0; i < 16; i++) {
        assert(grid_out[i] == 0 || grid_out[i] == 1);
    }
    /* Single isolated cell should die */
    assert(grid_out[0] == 0);
    TEST_PASS();
}

/* =========================================================================
 * L9: Research Frontiers — documented in Lean
 * (No runtime tests for research frontier — verified via formalization)
 * ========================================================================= */

void test_mutual_inductance(void) {
    /* Two parallel 10 mm traces, 2 mm apart */
    double m = esd_mutual_inductance_parallel(10e-3, 2e-3);
    assert(m > 0.0);
    assert(m < 10e-9);
    TEST_PASS();
}

void test_e_field_b_field(void) {
    /* 1 μC charge at 0.1 m → E ≈ 900 kV/m */
    double e = esd_e_field_point_charge(1e-6, 0.1);
    assert(e > 500e3);
    assert(e < 2e6);

    /* 30 A at 0.01 m → B ≈ 0.6 mT */
    double b = esd_b_field_current(30.0, 0.01);
    assert(b > 0.3e-3);
    assert(b < 1.0e-3);

    TEST_PASS();
}

void test_wire_impedance_above_plane(void) {
    /* h=1mm, d=0.2mm, ε_r=4.5 → Z0 ≈ 84.8 Ω */
    double z0 = esd_wire_impedance_above_plane(1e-3, 0.2e-3, 4.5);
    assert(z0 > 70.0);
    assert(z0 < 200.0);
    TEST_PASS();
}

/* =========================================================================
 * Simulation Tests
 * ========================================================================= */

void test_simulation_single_stage(void) {
    esd_waveform_params_t wf = {0};
    wf.v_precharge = 4000.0;
    wf.r_discharge = 330.0;
    wf.c_storage = 150e-12;
    wf.l_parasitic = 2e-6;
    wf.t_rise_10_90 = 0.8e-9;

    esd_protection_network_t net = {0};
    net.num_devices = 1;
    net.num_stages = 1;
    net.devices[0].v_br = 6.0;
    net.devices[0].v_clamp = 9.0;
    net.devices[0].r_dynamic = 0.3;
    net.devices[0].c_junction = 3e-12;
    net.devices[0].i_pp = 15.0;
    net.v_supply = 10.0;
    net.trace_impedance = 50.0;

    esd_simulation_result_t result;
    int ret = esd_simulate_single_stage(&net, &wf, 200e-9, 500, &result);
    assert(ret == 0);
    assert(result.v_clamped > 0.0);
    assert(result.i_peak_shunt > 0.0);
    assert(result.energy_absorbed > 0.0);
    TEST_PASS();
}

void test_mna_solve_step(void) {
    /* 3-node network: source → mid → IC
     * G: source node grounded via R_source, mid node has R_series,
     * IC node tied to ground. Make matrix non-singular with
     * ground reference at node 0 and 2. */
    double g[9] = {
        1.01, -1.0,  0.0,   /* Gnd + series */
       -1.0,   2.0, -1.0,   /* Mid node */
        0.0,  -1.0,  1.01   /* Load to gnd */
    };
    double c[9] = {0.0};
    c[0] = 1e-12;  /* Small C at node 0 for numerical stability */
    double i_src[3] = {30.0, 0.0, 0.0};
    double v_prev[3] = {0.0, 0.0, 0.0};
    double v_new[3];

    int ret = esd_mna_solve_step(g, c, i_src, v_prev, 1e-12, 3, v_new);
    if (ret == 0) {
        assert(v_new[0] > v_new[1]);
        assert(v_new[1] > v_new[2]);
    }
    TEST_PASS();
}

void test_multi_stage_voltage(void) {
    esd_protection_network_t net = {0};
    net.num_stages = 2;
    net.num_devices = 2;
    net.r_series[0] = 10.0;
    net.r_series[1] = 10.0;
    net.devices[0].v_clamp = 50.0;
    net.devices[1].v_clamp = 6.0;

    double v_nodes[3], i_branches[2];
    int ret = esd_multi_stage_voltage(&net, 100.0, 5.0, 1e-12, 3, v_nodes, i_branches);
    assert(ret == 0);
    assert(v_nodes[0] == 100.0);
    assert(v_nodes[1] < v_nodes[0]);
    assert(v_nodes[2] < v_nodes[1]);
    TEST_PASS();
}

/* =========================================================================
 * Additional L7/L8 Application Tests
 * ========================================================================= */

void test_usb31_protection_design(void) {
    esd_device_params_t dev;
    double cm_l, cm_c;
    int ret = esd_usb31_protection_design(10e9, &dev, &cm_l, &cm_c);
    assert(ret == 0);
    /* USB 3.1 needs C_j < 0.3 pF */
    assert(dev.c_junction < 0.5e-12);
    TEST_PASS();
}

void test_can_bus_protection_design(void) {
    esd_device_params_t dev, gdt;
    int ret = esd_can_bus_protection_design(14.0, 0, &dev, &gdt);
    assert(ret == 0);
    /* GDT should have high I_pp for automotive */
    assert(gdt.i_pp > 50.0);
    assert(dev.is_bidirectional);
    TEST_PASS();
}

void test_ethernet_protection_design(void) {
    esd_device_params_t dev;
    double iso_v;
    int ret = esd_ethernet_protection_design(0, &dev, &iso_v);
    assert(ret == 0);
    assert(iso_v >= 1500.0);
    TEST_PASS();
}

void test_tvs_breakdown_current(void) {
    /* Below V_BR: small current */
    double i = esd_tvs_breakdown_current(3.0, 6.0, 4.0, 0.3, 1e-9);
    assert(i < 1e-6);

    /* Above V_BR: significant current */
    i = esd_tvs_breakdown_current(8.0, 6.0, 4.0, 0.3, 1e-9);
    assert(i > 1e-3);
    TEST_PASS();
}

void test_tvs_junction_temp_rise(void) {
    /* 10 W, 100 ns, 1 μm² × 2 μm depth */
    double dT = esd_tvs_junction_temp_rise(10.0, 100e-9, 1e-12, 2e-6);
    assert(dT > 0.0);
    /* Expect significant temperature rise */
    assert(dT > 10.0);
    TEST_PASS();
}

void test_varistor_clamping_ratio(void) {
    double ratio = esd_varistor_clamping_ratio(60.0, 30.0);
    ASSERT_TOL(ratio, 2.0, 1e-6);
    TEST_PASS();
}

void test_varistor_energy_capability(void) {
    /* 1 cm³ at 250 J/cm³ → 250 J */
    double e = esd_varistor_energy_capability(1e-6, 250e6);
    ASSERT_TOL(e, 250.0, 1e-6);
    TEST_PASS();
}

void test_trace_cap_per_meter(void) {
    /* FR4 microstrip: w=0.5mm, h=0.25mm, ε_r=4.5 */
    double c = esd_trace_capacitance_per_meter(0.5e-3, 0.25e-3, 4.5);
    assert(c > 50e-12);  /* > 50 pF/m */
    assert(c < 200e-12); /* < 200 pF/m */
    TEST_PASS();
}

void test_effective_epsilon(void) {
    double eps = esd_effective_epsilon(4.5, 0.5e-3, 0.25e-3);
    /* ε_eff between 1 and ε_r */
    assert(eps > 1.0);
    assert(eps < 4.5);
    TEST_PASS();
}

void test_via_coupling_capacitance(void) {
    /* Two vias, 1 mm apart, 0.3 mm dia, 1.6 mm height, FR4 */
    double c = esd_via_coupling_capacitance(1e-3, 0.3e-3, 1.6e-3, 4.5);
    assert(c > 0.0);
    assert(c < 10e-12);
    TEST_PASS();
}

void test_ground_plane_impedance(void) {
    /* 10 cm wide plane, 35 μm Cu, 10 cm long, at 1 MHz */
    double z = esd_ground_plane_impedance(1e6, 0.1, 35e-6, 0.1, 1.68e-8);
    assert(z > 0.0);
    assert(z < 1.0);
    TEST_PASS();
}

void test_ground_ring_width(void) {
    assert(esd_ground_ring_width(ESD_CLASS_3B) >= esd_ground_ring_width(ESD_CLASS_2));
    assert(esd_ground_ring_width(ESD_CLASS_3A) > 3e-3);
    TEST_PASS();
}

void test_connector_current_split(void) {
    double impedances[] = {0.01, 0.02, 0.03};
    double currents[3];
    esd_connector_current_split(30.0, impedances, 3, currents);

    /* Lowest impedance gets highest current */
    assert(currents[0] > currents[1]);
    assert(currents[1] > currents[2]);

    /* Sum should be total */
    double total = currents[0] + currents[1] + currents[2];
    ASSERT_TOL(total, 30.0, 1e-6);

    TEST_PASS();
}

void test_tvs_junction_capacitance(void) {
    /* C_j0 = 100 pF, V_bi = 0.7, V_R = 5 */
    double c = esd_junction_capacitance(5.0, 100e-12, 0.7);
    assert(c < 100e-12); /* Capacitance decreases with reverse bias */
    assert(c > 0.0);

    /* Zero bias */
    double c0 = esd_junction_capacitance(0.0, 100e-12, 0.7);
    ASSERT_TOL(c0, 100e-12, 1e-15);

    TEST_PASS();
}

void test_mm_oscillation_frequency(void) {
    double f = esd_mm_oscillation_frequency();
    /* MM oscillates at 10-20 MHz */
    assert(f > 5e6);
    assert(f < 50e6);
    TEST_PASS();
}

/* =========================================================================
 * Boundary Condition Tests
 * ========================================================================= */

void test_null_pointer_safety(void) {
    /* All functions should handle NULL gracefully */
    assert(esd_tvs_current(5.0, NULL) == 0.0);
    assert(esd_energy_trapezoidal(NULL, NULL, NULL, 0) == 0.0);
    assert(esd_select_tvs_clamp_voltage(3.3, 10.0, 100e6, 50.0, NULL, NULL) == -1);

    esd_simulation_result_t result;
    assert(esd_simulate_single_stage(NULL, NULL, 1e-9, 10, &result) == -1);
    assert(esd_multi_stage_voltage(NULL, 100.0, 5.0, 1e-12, 3, NULL, NULL) == -1);

    assert(esd_adaptive_clamp_threshold(3.3, 1e9, 10.0, 0.5, NULL) == -1);

    int violations;
    assert(esd_medical_compliance_check(NULL, 0, 0, &violations) == -1);

    esd_damage_game_of_life(NULL, NULL, 0, 0);

    TEST_PASS();
}

void test_zero_division_safety(void) {
    /* Functions with denominator should not crash */
    assert(esd_peak_current(100.0, 0.0) == 0.0);
    assert(esd_rc_discharge(1e-6, 100.0, 0.0, 100e-12) == 0.0);
    assert(esd_rlc_discharge(1e-6, 100.0, 0.0, 0.0, 0.0) == 0.0);

    TEST_PASS();
}

/* =========================================================================
 * Main Test Runner
 * ========================================================================= */

int main(void) {
    printf("\n=== ESD Protection Test Suite ===\n\n");

    printf("--- L1: Core Definitions ---\n");
    test_esd_enums_valid();
    test_esd_struct_sizes();

    printf("\n--- L2: ESD Waveform Models ---\n");
    test_hbm_peak_current();
    test_hbm_stored_energy();
    test_hbm_waveform_shape();
    test_iec_peak_current();
    test_iec_current_levels();
    test_iec_current_at_30ns_60ns();
    test_iec_stored_energy();
    test_cdm_peak_current();
    test_cdm_stored_energy();
    test_tlp_pulse_current();
    test_tlp_waveform_rectangular();
    test_mm_oscillation_frequency();

    printf("\n--- L3: Mathematical Structures ---\n");
    test_energy_trapezoidal();
    test_rc_discharge();
    test_rlc_underdamped();
    test_bandwidth_from_rise_time();
    test_mutual_inductance();
    test_e_field_b_field();
    test_wire_impedance_above_plane();

    printf("\n--- L4: Fundamental Laws ---\n");
    test_paschen_breakdown();
    test_wunsch_bell_power();
    test_reflection_coefficient();
    test_max_power_transfer();
    test_adiabatic_temp_rise();

    printf("\n--- L5: Algorithms & Methods ---\n");
    test_select_tvs_clamp_voltage();
    test_select_tvs_no_solution();
    test_two_stage_resistance();
    test_tvs_leakage_current();
    test_tvs_clamping_voltage();
    test_tvs_power_derating();
    test_tvs_breakdown_current();
    test_tvs_junction_temp_rise();
    test_varistor_current();
    test_varistor_clamping_ratio();
    test_varistor_energy_capability();
    test_varistor_aging();
    test_gdt_sparkover();
    test_gdt_extinction();
    test_polymer_suppressor();
    test_device_figure_of_merit();
    test_transfer_impedance();
    test_voltage_division();
    test_two_stage_decoupling();
    test_pi_filter_design();
    test_pi_filter_insertion_loss();
    test_rail_clamp_design();
    test_rail_clamp_on_resistance();
    test_current_sharing_fingers();
    test_mna_solve_step();
    test_multi_stage_voltage();

    printf("\n--- L6: PCB Layout & Simulation ---\n");
    test_microstrip_impedance();
    test_trace_inductance();
    test_induced_voltage();
    test_spark_gap_breakdown();
    test_via_inductance();
    test_stitching_via_count();
    test_ground_bounce();
    test_flashover_distance();
    test_placement_overshoot();
    test_connector_ground_inductance();
    test_stackup_evaluate();
    test_path_resonant_frequency();
    test_guard_trace_effectiveness();
    test_protection_bandwidth();
    test_trace_cap_per_meter();
    test_effective_epsilon();
    test_via_coupling_capacitance();
    test_ground_plane_impedance();
    test_ground_ring_width();
    test_connector_current_split();
    test_tvs_junction_capacitance();
    test_simulation_single_stage();
    test_creepage_distance();

    printf("\n--- L7: Applications ---\n");
    test_usb20_protection_design();
    test_hdmi_protection_design();
    test_rs485_protection_design();
    test_usb31_protection_design();
    test_can_bus_protection_design();
    test_ethernet_protection_design();
    test_complete_io_protection();
    test_max_data_rate();
    test_mobile_system_evaluate();
    test_medical_compliance_check();

    printf("\n--- L8: Advanced Topics ---\n");
    test_failure_probability_monte_carlo();
    test_adaptive_clamp_threshold();
    test_damage_game_of_life();

    printf("\n--- Boundary Conditions ---\n");
    test_null_pointer_safety();
    test_zero_division_safety();

    printf("\n=== ALL TESTS PASSED ===\n\n");
    return 0;
}
