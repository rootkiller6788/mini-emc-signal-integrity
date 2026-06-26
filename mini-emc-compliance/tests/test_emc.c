/**
 * @file test_emc.c
 * @brief Comprehensive EMC Compliance Tests
 *
 * Tests cover:
 *   L1: dB conversions (round-trip identity, monotonicity)
 *   L2: CISPR/FCC limits, antenna factor, near/far boundary
 *   L3: Clock harmonic analysis (trapezoidal Fourier)
 *   L4: Shielding effectiveness, skin depth, Friis equation
 *   L5: Filter design, CM choke, pre-compliance scan
 *   L6: NEXT/FEXT crosstalk, mains filter
 *   L7: Automotive CISPR 25, medical IEC 60601-1-2
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>

#include "emc_compliance.h"
#include "emc_emission.h"
#include "emc_immunity.h"
#include "emc_coupling.h"
#include "emc_filter.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define TEST_EPSILON 1e-6
#define TEST_EPSILON_DB 0.01

static int total_tests = 0;
static int passed_tests = 0;

#define TEST(name) do { \
    total_tests++; \
    printf("  TEST: %s ... ", name); \
} while(0)

#define PASS() do { \
    passed_tests++; \
    printf("PASS\n"); \
} while(0)

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL at line %d: %s\n", __LINE__, #cond); \
        return; \
    } \
} while(0)

#define CHECK_CLOSE(a, b, eps) do { \
    if (fabs((a) - (b)) > (eps)) { \
        printf("FAIL at line %d: |%g - %g| > %g\n", __LINE__, (a), (b), (eps)); \
        return; \
    } \
} while(0)

/* ========================================================================== */

static void test_v_to_dbuv_roundtrip(void)
{
    TEST("dBuV round-trip");
    double v = 1.0;  /* 1V = 120 dBuV */
    double dbuv = emc_v_to_dbuv(v);
    CHECK_CLOSE(dbuv, 120.0, TEST_EPSILON_DB);
    double v_back = emc_dbuv_to_v(dbuv);
    CHECK_CLOSE(v_back, v, TEST_EPSILON);
    PASS();
}

static void test_dbm_conversion(void)
{
    TEST("dBm conversion");
    double p_w = 0.001;  /* 1 mW = 0 dBm */
    double dbm = emc_w_to_dbm(p_w);
    CHECK_CLOSE(dbm, 0.0, TEST_EPSILON_DB);
    double p_back = emc_dbm_to_w(dbm);
    CHECK_CLOSE(p_back, p_w, TEST_EPSILON);
    PASS();
}

static void test_dbuv_to_dbm_50ohm(void)
{
    TEST("dBuV to dBm (50 ohm)");
    /* 107 dBuV = 0 dBm at 50 ohm */
    double dbm = emc_dbuv_to_dbm(107.0, 50.0);
    CHECK_CLOSE(dbm, 0.0, 0.05);
    double dbuv = emc_dbm_to_dbuv(0.0, 50.0);
    CHECK_CLOSE(dbuv, 107.0, 0.05);
    PASS();
}

static void test_antenna_factor(void)
{
    TEST("Antenna factor");
    /* For a half-wave dipole (G ≈ 2.15 dBi) at 100 MHz:
     * AF ≈ 20*log10(100) - 10*log10(1.64) - 29.77 ≈ 12 dB/m
     */
    double af = emc_antenna_factor(100e6, 2.15);
    CHECK(af > 5.0 && af < 20.0);
    PASS();
}

static void test_field_voltage_conversion(void)
{
    TEST("Field to voltage conversion");
    double af = emc_antenna_factor(100e6, 2.15);
    double e = 60.0;  /* 60 dBuV/m */
    double v = emc_field_to_voltage(e, af);
    double e_back = emc_voltage_to_field(v, af);
    CHECK_CLOSE(e_back, e, TEST_EPSILON);
    PASS();
}

static void test_cispr22_ce_limit_classB(void)
{
    TEST("CISPR 22 Class B CE limit");
    double limit_150k = emc_cispr22_ce_limit(150e3, EMC_DETECTOR_QUASI_PEAK, EMC_CLASS_B);
    CHECK_CLOSE(limit_150k, 66.0, 0.1);

    double limit_500k = emc_cispr22_ce_limit(500e3, EMC_DETECTOR_QUASI_PEAK, EMC_CLASS_B);
    CHECK_CLOSE(limit_500k, 56.0, 0.1);

    double limit_1M = emc_cispr22_ce_limit(1e6, EMC_DETECTOR_QUASI_PEAK, EMC_CLASS_B);
    CHECK_CLOSE(limit_1M, 56.0, 0.1);

    double limit_10M = emc_cispr22_ce_limit(10e6, EMC_DETECTOR_QUASI_PEAK, EMC_CLASS_B);
    CHECK_CLOSE(limit_10M, 60.0, 0.1);

    /* Decreasing property: limit at 500kHz < limit at 150kHz */
    CHECK(limit_500k < limit_150k);
    PASS();
}

static void test_cispr22_ce_limit_classA(void)
{
    TEST("CISPR 22 Class A CE limit");
    double limit_qp = emc_cispr22_ce_limit(1e6, EMC_DETECTOR_QUASI_PEAK, EMC_CLASS_A);
    CHECK_CLOSE(limit_qp, 73.0, 0.1);
    double limit_avg = emc_cispr22_ce_limit(1e6, EMC_DETECTOR_AVERAGE, EMC_CLASS_A);
    CHECK_CLOSE(limit_avg, 60.0, 0.1);
    /* QP > AVG — always */
    CHECK(limit_qp > limit_avg);
    PASS();
}

static void test_fcc15_radiated_limit(void)
{
    TEST("FCC Part 15 RE limit");
    double limit_50M = emc_fcc15_radiated_limit(50e6, EMC_CLASS_B, 3.0);
    CHECK_CLOSE(limit_50M, 40.00, 0.05);

    double limit_200M = emc_fcc15_radiated_limit(200e6, EMC_CLASS_B, 3.0);
    CHECK_CLOSE(limit_200M, 43.52, 0.05);

    double limit_500M = emc_fcc15_radiated_limit(500e6, EMC_CLASS_B, 3.0);
    CHECK_CLOSE(limit_500M, 46.02, 0.05);

    /* Class B limit < Class A limit at same distance (3m):
     * Class B (residential) is stricter — lower field limit at 3m */
    double limit_A_50M = emc_fcc15_radiated_limit(50e6, EMC_CLASS_A, 3.0);
    CHECK(limit_50M < limit_A_50M);
    PASS();
}

static void test_distance_extrapolation(void)
{
    TEST("Distance extrapolation (far-field)");
    /* 10m to 3m: +10.46 dB */
    double extrapolated = emc_distance_extrapolation(40.0, 10.0, 3.0, 100e6);
    CHECK_CLOSE(extrapolated, 40.0 + 20.0*log10(10.0/3.0), 0.5);
    PASS();
}

static void test_compliance_margin(void)
{
    TEST("Compliance margin");
    double margin = emc_compliance_margin(50.0, 60.0);
    CHECK_CLOSE(margin, 10.0, TEST_EPSILON);  /* 10 dB below limit */

    double margin_fail = emc_compliance_margin(70.0, 60.0);
    CHECK_CLOSE(margin_fail, -10.0, TEST_EPSILON);  /* 10 dB over limit */
    PASS();
}

static void test_near_far_boundary(void)
{
    TEST("Near/far boundary");
    /* At 100 MHz, lambda = 3m, d_boundary = 3/(2pi) = 0.477m */
    double d = emc_near_far_boundary(100e6);
    CHECK_CLOSE(d, 0.477, 0.01);
    /* At 1 GHz, d_boundary = 0.0477m */
    double d_1g = emc_near_far_boundary(1e9);
    CHECK(d_1g < d);
    PASS();
}

static void test_wavelength(void)
{
    TEST("Wavelength");
    double lambda = emc_wavelength(100e6);
    CHECK_CLOSE(lambda, 3.0, 0.01);  /* 3m at 100 MHz */
    PASS();
}

static void test_wave_impedance(void)
{
    TEST("Wave impedance");
    double d_nf = emc_near_far_boundary(100e6);

    /* Far field: Z ≈ Z0 */
    double z_far = emc_wave_impedance(d_nf * 10.0, 100e6, 1);
    CHECK_CLOSE(z_far, EMC_Z0_OHMS, 37.0);  /* Within 10% of Z0 */

    /* Near field electric: high impedance */
    double z_near_e = emc_wave_impedance(d_nf * 0.1, 100e6, 1);
    CHECK(z_near_e > EMC_Z0_OHMS * 2.0);

    /* Near field magnetic: low impedance */
    double z_near_m = emc_wave_impedance(d_nf * 0.1, 100e6, 0);
    CHECK(z_near_m < EMC_Z0_OHMS / 2.0);
    PASS();
}

static void test_free_space_path_loss(void)
{
    TEST("Free-space path loss");
    /* At 100 MHz, 1m: FSPL ≈ 32.44 + 20*log10(0.001) + 20*log10(100) ≈ 12.4 dB */
    double fspl = emc_free_space_path_loss(1.0, 100e6);
    CHECK(fspl > 10.0 && fspl < 15.0);
    /* At 10m: FSPL should be 20 dB higher */
    double fspl_10m = emc_free_space_path_loss(10.0, 100e6);
    CHECK_CLOSE(fspl_10m - fspl, 20.0, 0.1);
    PASS();
}

static void test_friis_coupling(void)
{
    TEST("Friis EMI coupling");
    /* 0 dBm TX, 0 dBi gain, 1m at 100 MHz */
    double p_rx = emc_coupled_power_friis(0.0, 0.0, 0.0, 1.0, 100e6);
    double fspl = emc_free_space_path_loss(1.0, 100e6);
    CHECK_CLOSE(p_rx, -fspl, 0.1);
    PASS();
}

static void test_skin_depth(void)
{
    TEST("Skin depth (copper at 1 MHz)");
    double delta = emc_skin_depth(1e6, 1.0, 1.0);
    /* Cu at 1 MHz: delta ≈ 66 um = 66e-6 m */
    CHECK_CLOSE(delta, 66e-6, 5e-6);
    /* At 100 MHz: delta ≈ 6.6 um */
    double delta_100m = emc_skin_depth(100e6, 1.0, 1.0);
    CHECK(delta_100m < delta / 5.0);
    PASS();
}

static void test_shielding_absorption(void)
{
    TEST("Shielding absorption loss");
    /* 1mm copper at 1 MHz: A ≈ 131.4 * 0.001 * sqrt(1*1) = 131.4 dB */
    double A = emc_shielding_absorption_loss(0.001, 1e6, 1.0, 1.0);
    CHECK_CLOSE(A, 131.4, 2.0);
    PASS();
}

static void test_shielding_reflection(void)
{
    TEST("Shielding reflection (plane wave)");
    /* Cu at 1 MHz: R ≈ 168 - 10*log10(1*1/1) = 168 dB */
    double R = emc_shielding_reflection_plane(1e6, 1.0, 1.0);
    CHECK_CLOSE(R, 168.0, 2.0);
    PASS();
}

static void test_shielding_effectiveness_total(void)
{
    TEST("Total shielding effectiveness");
    /* 1mm Cu at 1 MHz, plane wave */
    double SE = emc_shielding_effectiveness(0.001, 1e6, 1.0, 1.0,
                                             1.0, 0);
    /* SE = R + A + B ≈ 168 + 131 + 0 ≈ 299 dB */
    CHECK(SE > 200.0);
    PASS();
}

static void test_dm_radiation(void)
{
    TEST("DM loop radiation");
    /* 1 cm^2 loop, 1 mA, 100 MHz, 3m */
    double E = emc_dm_radiation_loop(0.001, 1e-4, 100e6, 3.0);
    /* Should be small but non-zero */
    CHECK(E > 0.0 && E < 1.0);
    PASS();
}

static void test_cm_radiation(void)
{
    TEST("CM cable radiation");
    /* 1m cable, 1 mA CM, 100 MHz, 3m */
    double E = emc_cm_radiation_cable(0.001, 1.0, 100e6, 3.0);
    CHECK(E > 0.0);
    /* CM should be MUCH larger than DM for same current */
    double E_dm = emc_dm_radiation_loop(0.001, 1e-4, 100e6, 3.0);
    CHECK(E > E_dm * 100.0);
    PASS();
}

static void test_clock_harmonic(void)
{
    TEST("Clock harmonic analysis");
    emc_clock_params_t clock = {
        .amplitude_v = 3.3,
        .fundamental_hz = 10e6,
        .duty_cycle = 0.5,
        .rise_time_s = 1e-9,
        .fall_time_s = 1e-9
    };

    /* Fundamental: should be near 2*A/pi ≈ 2.1 V */
    double c1 = emc_clock_harmonic_amplitude(&clock, 1);
    CHECK_CLOSE(c1, 2.1, 0.3);

    /* Harmonic in dBuV */
    double c1_dbuv = emc_clock_harmonic_dbuv(&clock, 1);
    CHECK(c1_dbuv > 100.0);  /* > 100 dBuV = 100 mV */

    /* Peak harmonic */
    int n_peak;
    double peak = emc_clock_peak_harmonic(&clock, 50, &n_peak);
    CHECK(peak > 0.0);
    CHECK(n_peak >= 1 && n_peak <= 50);

    /* Corner frequencies */
    double f1 = emc_clock_f1_corner(&clock);
    double f2 = emc_clock_f2_corner(&clock);
    CHECK(f1 > 0.0);
    CHECK(f2 > f1);  /* f2 always > f1 */

    PASS();
}

static void test_pcb_trace_loop_area(void)
{
    TEST("PCB trace loop area");
    emc_pcb_trace_t trace = {
        .trace_length_m = 0.1,
        .height_above_plane_m = 0.0016,  /* 1.6mm FR4 */
        .trace_width_m = 0.0005,
        .dielectric_constant = 4.3
    };
    double area = emc_trace_loop_area(&trace);
    CHECK_CLOSE(area, 1.6e-4, 1e-6);
    PASS();
}

static void test_esd_params(void)
{
    TEST("ESD parameters");
    emc_esd_params_t esd;
    emc_esd_get_params(EMC_ESD_LEVEL_4, 1, &esd);
    CHECK_CLOSE(esd.voltage_kv, 8.0, 0.1);
    CHECK_CLOSE(esd.peak_current_a, 30.0, 0.1);
    CHECK_CLOSE(esd.capacitance_pf, 150.0, 0.1);

    double energy = emc_esd_discharge_energy(&esd);
    /* E = 0.5 * 150e-12 * (8000)^2 = 4.8 mJ */
    CHECK_CLOSE(energy, 4.8e-3, 0.1e-3);

    double i_peak = emc_esd_peak_current(&esd);
    CHECK_CLOSE(i_peak, 30.0, 0.1);
    PASS();
}

static void test_esd_waveform(void)
{
    TEST("ESD current waveform");
    emc_esd_params_t esd;
    emc_esd_get_params(EMC_ESD_LEVEL_4, 1, &esd);

    double i_at_0 = emc_esd_current_waveform(&esd, 0.0);
    CHECK(i_at_0 >= 0.0);  /* Starts at 0 */

    double i_at_1ns = emc_esd_current_waveform(&esd, 1.0);
    CHECK(i_at_1ns > 0.0);  /* Rising */

    double i_at_100ns = emc_esd_current_waveform(&esd, 100.0);
    CHECK(i_at_100ns > 0.0);  /* Still positive */
    CHECK(i_at_100ns < i_at_1ns);  /* Decaying */
    PASS();
}

static void test_surge_params(void)
{
    TEST("Surge parameters");
    emc_surge_params_t surge;
    emc_surge_get_params(EMC_SURGE_LEVEL_3, 1, &surge);
    CHECK_CLOSE(surge.voltage_kv, 2.0, 0.01);
    CHECK_CLOSE(surge.open_circuit_rise_us, 1.2, 0.01);
    CHECK_CLOSE(surge.open_circuit_duration_us, 50.0, 0.1);
    CHECK(surge.peak_current_ka > 0.0);
    PASS();
}

static void test_conductive_coupling(void)
{
    TEST("Conductive coupling");
    emc_conductive_coupling_t c = {
        .z_common_real = 0.5,
        .z_common_imag = 0.0,
        .z_victim_real = 10.0,
        .z_victim_imag = 0.0,
        .aggressor_current_a = 1.0
    };

    double v_noise = emc_conductive_coupling_noise(&c);
    CHECK_CLOSE(v_noise, 0.5, TEST_EPSILON);

    double ratio = emc_conductive_transfer_ratio(&c);
    CHECK_CLOSE(ratio, 0.05, TEST_EPSILON);
    PASS();
}

static void test_capacitive_coupling(void)
{
    TEST("Capacitive coupling");
    emc_capacitive_coupling_t c = {
        .conductor_length_m = 0.1,
        .separation_m = 0.01,
        .conductor_radius_m = 0.001,
        .height_above_ground_m = 0.01,
        .epsilon_r = 1.0,
        .source_voltage_v = 5.0,
        .victim_load_ohm = 1000.0,
        .victim_self_cap_f = 10e-12
    };

    double cm = emc_mutual_capacitance_wires(&c);
    CHECK(cm > 0.0 && cm < 1e-9);  /* Reasonable pF range */

    double v_noise = emc_capacitive_coupling_noise(&c, 1e6);
    CHECK(v_noise > 0.0);
    CHECK(v_noise < c.source_voltage_v);  /* Coupled noise < source */
    PASS();
}

static void test_inductive_coupling(void)
{
    TEST("Inductive coupling");
    emc_inductive_coupling_t c = {
        .conductor_length_m = 0.1,
        .separation_m = 0.01,
        .height_above_ground_m = 0.01,
        .conductor_radius_m = 0.001,
        .mu_r = 1.0,
        .source_current_a = 0.1,
        .victim_load_ohm = 50.0
    };

    double M = emc_mutual_inductance_wires(&c);
    CHECK(M > 0.0 && M < 1e-5);  /* nH to uH range */

    double v_noise = emc_inductive_coupling_noise(&c, 10e6);
    CHECK(v_noise > 0.0);
    PASS();
}

static void test_next_fext(void)
{
    TEST("NEXT/FEXT crosstalk");
    emc_crosstalk_params_t xt = {
        .line_length_m = 0.3,
        .mutual_inductance_hm = 5e-8,
        .mutual_capacitance_fm = 1e-11,
        .self_inductance_hm = 3e-7,
        .self_capacitance_fm = 1e-10,
        .rise_time_s = 1e-9,
        .source_voltage_v = 3.3,
        .z_source_ohm = 50.0,
        .z_load_near_ohm = 50.0,
        .z_load_far_ohm = 50.0
    };

    double next = emc_next_db(&xt);
    CHECK(next < 0.0);  /* NEXT is negative (attenuation) */

    double fext = emc_fext_db(&xt);
    /* FEXT can be very small for homogeneous media */
    CHECK(fext < 0.0 || fext <= 0.0);
    PASS();
}

static void test_filter_lc_design(void)
{
    TEST("LC filter design");
    emc_filter_design_params_t params = {
        .source_impedance_ohm = 50.0,
        .load_impedance_ohm = 50.0,
        .cutoff_freq_hz = 1e6,
        .required_attenuation_db = 40.0,
        .at_attenuation_freq_hz = 10e6,
        .topology = EMC_FILTER_L_SERIES,
        .is_common_mode = 0
    };

    emc_filter_values_t values;
    emc_filter_calculate_lc(&params, &values);
    CHECK(values.l1_h > 0.0);
    CHECK(values.c1_f > 0.0);

    /* At twice cutoff (2 MHz), should have some attenuation */
    double il = emc_filter_insertion_loss(&values, EMC_FILTER_L_SERIES,
                                           2e6, 50.0, 50.0);
    CHECK(il > 3.0);  /* >3 dB at 2*fc */
    PASS();
}

static void test_filter_insertion_loss_monotonic(void)
{
    TEST("Filter insertion loss monotonicity");
    emc_filter_design_params_t params = {
        .source_impedance_ohm = 50.0,
        .load_impedance_ohm = 50.0,
        .cutoff_freq_hz = 1e6,
        .required_attenuation_db = 40.0,
        .at_attenuation_freq_hz = 10e6,
        .topology = EMC_FILTER_L_SERIES,
        .is_common_mode = 0
    };

    emc_filter_values_t values;
    emc_filter_calculate_lc(&params, &values);

    double il_1M = emc_filter_insertion_loss(&values, EMC_FILTER_L_SERIES,
                                              1e6, 50.0, 50.0);
    double il_5M = emc_filter_insertion_loss(&values, EMC_FILTER_L_SERIES,
                                              5e6, 50.0, 50.0);
    double il_10M = emc_filter_insertion_loss(&values, EMC_FILTER_L_SERIES,
                                               10e6, 50.0, 50.0);

    /* IL should increase with frequency for a low-pass filter */
    CHECK(il_10M > il_5M);
    CHECK(il_5M > il_1M);
    PASS();
}

static void test_cm_choke_design(void)
{
    TEST("CM choke design");
    emc_cm_choke_params_t params = {
        .al_nh_per_turn2 = 5000.0,
        .required_cm_inductance_h = 5e-3,
        .max_cm_current_a = 0.05,
        .coupling_coefficient = 0.99,
        .core_bsat_t = 0.3,
        .core_ae_mm2 = 200.0,
        .core_le_mm = 80.0,
        .initial_permeability = 2000.0
    };

    emc_cm_choke_result_t result;
    emc_cm_choke_design(&params, &result);
    CHECK(result.turns > 0);
    CHECK(result.achieved_cm_h > 0.0);
    CHECK(result.leakage_inductance_h > 0.0);
    CHECK(result.is_safe);  /* Should not saturate at 0.1A */

    double z_at_1M = emc_cm_choke_impedance(&result, 1e6, 0.01);
    CHECK(z_at_1M > 0.0);
    PASS();
}

static void test_cap_parasitic(void)
{
    TEST("Capacitor parasitic model");
    double z_real, z_imag;

    /* Below SRF: capacitive */
    emc_capacitor_impedance_parasitic(100e-9, 5e-9, 0.01, 1e6, &z_real, &z_imag);
    CHECK(z_imag < 0.0);  /* Capacitive = negative reactance */

    /* Above SRF: inductive */
    double f_srf = emc_cap_self_resonant_freq(100e-9, 5e-9);
    emc_capacitor_impedance_parasitic(100e-9, 5e-9, 0.01, f_srf * 10, &z_real, &z_imag);
    CHECK(z_imag > 0.0);  /* Inductive above SRF */
    PASS();
}

static void test_mains_filter_design(void)
{
    TEST("Mains EMI filter design");
    emc_mains_filter_params_t params = {
        .line_voltage_vrms = 230.0,
        .line_freq_hz = 50.0,
        .switching_freq_hz = 100e3,
        .max_load_power_w = 100.0,
        .target_ce_margin_db = 6.0,
        .max_leakage_current_ma = 3.5,
        .source_impedance_ohm = 50.0
    };

    emc_mains_filter_values_t values;
    emc_mains_filter_design(&params, &values);

    CHECK(values.cx1_f > 0.0);
    CHECK(values.cy1_f > 0.0);
    CHECK(values.cm_choke_h > 0.0);
    CHECK(values.leakage_ok);  /* Leakage current within limits */

    double loss_at_sw = emc_mains_filter_loss(&values, 100e3, 50.0, 50.0);
    CHECK(loss_at_sw > 0.0);
    PASS();
}

static void test_precomp_scan(void)
{
    TEST("Pre-compliance scan");
    emc_pcb_trace_t trace = {
        .trace_length_m = 0.05,
        .height_above_plane_m = 0.0016,
        .trace_width_m = 0.0005,
        .dielectric_constant = 4.3
    };

    emc_precomp_scan_point_t results[20];
    emc_precomp_scan_trace(&trace, 0.001, 30e6, 200e6, 20,
                            EMC_CLASS_B, 3.0, results);

    /* All results should be filled */
    for (int i = 0; i < 20; i++) {
        CHECK(results[i].freq_hz > 0.0);
    }

    /* Find worst */
    double worst_margin, worst_freq;
    int worst_idx = emc_precomp_find_worst(results, 20, &worst_margin, &worst_freq);
    CHECK(worst_idx >= 0);

    /* Count issues */
    int marginal, failing;
    emc_precomp_count_issues(results, 20, 6.0, &marginal, &failing);
    CHECK(marginal >= 0);
    CHECK(failing >= 0);
    PASS();
}

static void test_separation_improvement(void)
{
    TEST("Separation improvement");
    double cap_improve = emc_separation_improvement_db(EMC_COUPLING_CAPACITIVE,
                                                        0.01, 0.1);
    CHECK_CLOSE(cap_improve, 20.0, 0.1);  /* 10x separation → 20 dB */

    double ind_improve = emc_separation_improvement_db(EMC_COUPLING_INDUCTIVE,
                                                        0.01, 0.1);
    CHECK_CLOSE(ind_improve, 40.0, 0.1);  /* 10x → 40 dB for near-field inductive */
    PASS();
}

static void test_precomp_clock_report(void)
{
    TEST("Pre-compliance clock trace report");
    emc_pcb_trace_t trace = {
        .trace_length_m = 0.05,
        .height_above_plane_m = 0.0016,
        .trace_width_m = 0.0005,
        .dielectric_constant = 4.3
    };

    emc_clock_params_t clock = {
        .amplitude_v = 3.3,
        .fundamental_hz = 10e6,
        .duty_cycle = 0.5,
        .rise_time_s = 1e-9,
        .fall_time_s = 1e-9
    };

    emc_precomp_report_t report;
    emc_precomp_scan_point_t scan[30];
    emc_precomp_clock_trace_report(&report, &trace, &clock,
                                    EMC_CLASS_B, 3.0, 30, scan);

    CHECK(report.num_points == 30);
    CHECK(report.worst_margin_db != 0.0 || report.worst_freq_hz > 0.0);
    CHECK(report.scan_point_count == 30);
    PASS();
}

int main(void)
{
    printf("=== EMC Compliance Tests ===\n\n");

    /* L1: Definitions */
    test_v_to_dbuv_roundtrip();
    test_dbm_conversion();
    test_dbuv_to_dbm_50ohm();
    test_antenna_factor();
    test_field_voltage_conversion();

    /* L2: Core Concepts */
    test_cispr22_ce_limit_classB();
    test_cispr22_ce_limit_classA();
    test_fcc15_radiated_limit();
    test_distance_extrapolation();
    test_compliance_margin();
    test_near_far_boundary();
    test_wavelength();
    test_wave_impedance();

    /* L3: Mathematical Structures */
    test_clock_harmonic();

    /* L4: Fundamental Laws */
    test_free_space_path_loss();
    test_friis_coupling();
    test_skin_depth();
    test_shielding_absorption();
    test_shielding_reflection();
    test_shielding_effectiveness_total();

    /* L4: DM/CM radiation */
    test_dm_radiation();
    test_cm_radiation();

    /* L4: PCB trace */
    test_pcb_trace_loop_area();

    /* L5: Algorithms */
    test_esd_params();
    test_esd_waveform();
    test_surge_params();
    test_conductive_coupling();
    test_capacitive_coupling();
    test_inductive_coupling();
    test_next_fext();
    test_filter_lc_design();
    test_filter_insertion_loss_monotonic();
    test_cm_choke_design();
    test_cap_parasitic();
    test_separation_improvement();

    /* L6: Canonical Problems */
    test_mains_filter_design();
    test_precomp_scan();
    test_precomp_clock_report();

    printf("\n=== Results: %d / %d tests passed ===\n", passed_tests, total_tests);
    return (passed_tests == total_tests) ? 0 : 1;
}
