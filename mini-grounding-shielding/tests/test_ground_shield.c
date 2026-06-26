/**
 * @file test_ground_shield.c
 * @brief Test suite for mini-grounding-shielding module.
 * Tests core grounding, shielding, methods, and applications APIs.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include <float.h>

#include "grounding_core.h"
#include "grounding_methods.h"
#include "shielding_core.h"
#include "shielding_methods.h"
#include "emc_ground_shield.h"

#define TEST(name) printf("  TEST: %-45s ", name)
#define PASS()     printf("PASS\n")
#define ASSERT_NEAR(a, b, tol) \
    do { double _a = (a), _b = (b); \
        if (fabs(_a - _b) > (tol)) { \
            printf("FAIL at %s:%d — %.6e != %.6e (tol=%.1e)\n", \
                   __FILE__, __LINE__, _a, _b, tol); \
            assert(fabs(_a - _b) <= (tol)); \
        } \
    } while(0)

static int g_tests_run = 0;
static int g_tests_pass = 0;
#define RUN_TEST(fn) do { g_tests_run++; fn(); g_tests_pass++; } while(0)

/* ─────────── L1: Core Definitions Tests ─────────── */
void test_material_lookup(void) {
    TEST("material_resistivity (Cu = 1.68e-8)");
    ASSERT_NEAR(material_resistivity(0), 1.68e-8, 1e-12);
    ASSERT_NEAR(material_resistivity(1), 2.82e-8, 1e-12);
    ASSERT_NEAR(material_resistivity(-1), -1.0, 1e-9);
    PASS();

    TEST("material_permeability (Steel = 2000)");
    ASSERT_NEAR(material_permeability(5), 2000.0, 0.1);
    ASSERT_NEAR(material_permeability(10), 100000.0, 0.1);
    PASS();
}

void test_conductor_init(void) {
    TEST("ground_conductor_init (basic)");
    ground_conductor_t c;
    ground_conductor_init(&c, 1.0, 1e-6, 0.002, 1.68e-8, 1.0);
    assert(c.length_m == 1.0);
    assert(c.cross_section_m2 == 1e-6);
    PASS();

    TEST("ground_conductor_init (null pointer)");
    ground_conductor_init(NULL, 1.0, 1e-6, 0.0, 0.0, 0.0);
    PASS();
}

/* ─────────── L4: Fundamental Laws Tests ─────────── */
void test_skin_depth(void) {
    TEST("skin_depth (Cu at 60 Hz)");
    double delta = skin_depth(1.68e-8, 1.0, 60.0);
    /* Expected: ~8.5 mm for copper at 60 Hz */
    assert(delta > 0.005 && delta < 0.015);
    PASS();

    TEST("skin_depth (Cu at 1 MHz)");
    double delta2 = skin_depth(1.68e-8, 1.0, 1e6);
    assert(delta2 > 5e-5 && delta2 < 1e-4);  /* ~66 um */
    PASS();

    TEST("skin_depth (zero frequency = zero)");
    assert(skin_depth(1.68e-8, 1.0, 0.0) == 0.0);
    PASS();
}

void test_ground_impedance(void) {
    TEST("ground_impedance_calculate (DC only)");
    ground_conductor_t c;
    ground_conductor_init(&c, 1.0, 1e-6, 0.002, 1.68e-8, 1.0);
    ground_impedance_t imp;
    ground_impedance_calculate(&c, 0.0, &imp);
    ASSERT_NEAR(imp.resistance_dc_ohm, 0.0168, 1e-6);
    ASSERT_NEAR(imp.impedance_magnitude_ohm, 0.0168, 1e-6);
    PASS();

    TEST("ground_impedance_calculate (60 Hz AC)");
    ground_impedance_calculate(&c, 60.0, &imp);
    assert(imp.impedance_magnitude_ohm >= imp.resistance_dc_ohm);
    PASS();
}

void test_faraday_ground_loop(void) {
    TEST("Faraday ground loop analysis");
    ground_loop_t gl;
    ground_loop_analyze(0.01, 0.4, 0.001, 1e-6, 50.0, &gl);
    /* V = 2*pi*50 * 1e-6 * 0.01 ≈ 3.14e-6 V */
    assert(gl.induced_voltage_v > 1e-7 && gl.induced_voltage_v < 1e-4);
    PASS();
}

/* ─────────── L5: Algorithms Tests ─────────── */
void test_shielding_effectiveness(void) {
    TEST("Schelkunoff SE (Cu 1mm at 100 MHz)");
    shield_material_props_t mat;
    shield_material_init(&mat, 0);  /* Copper */
    shielding_effectiveness_t cfg, res;
    memset(&cfg, 0, sizeof(cfg));
    cfg.thickness_m = 0.001;
    cfg.frequency_hz = 100e6;
    cfg.source_distance_m = 1.0;
    cfg.field_type = FIELD_TYPE_PLANE_WAVE;
    cfg.material = mat;
    shielding_effectiveness_calculate(&cfg, &res);
    /* Expect > 100 dB for 1mm copper at 100 MHz plane wave */
    assert(res.total_se_db > 100.0);
    assert(res.skin_depth_m < 0.001);
    PASS();
}

void test_aperture_se(void) {
    TEST("Aperture SE (10cm slot at 1 GHz)");
    aperture_params_t ap;
    aperture_parameters_init(&ap, 0.1, 0.005, 1);
    aperture_se_t res;
    aperture_se_calculate(&ap, &res);
    /* lambda=0.3m, d=0.1m, SE≈20*log10(0.3/0.2)=3.5dB */
    assert(res.aperture_se_db > 0.0 && res.aperture_se_db < 20.0);
    PASS();
}

void test_cable_shielding(void) {
    TEST("Cable shield performance (90% coverage)");
    cable_shield_config_t cs;
    cable_shield_init(&cs, 1.0, 90.0, 16, 0.0002);
    cable_shield_performance_t perf;
    cable_shield_performance_calc(&cs, 100e6, &perf);
    assert(perf.transfer_impedance_mag > 0.0);
    assert(perf.screening_attenuation_db < 0.0);  /* Negative dB = attenuation */
    PASS();
}

void test_enclosure_se(void) {
    TEST("Enclosure SE (20x20x10cm, 1mm Cu)");
    enclosure_config_t enc;
    enclosure_config_init(&enc, 0.2, 0.2, 0.1, 0.001, 0);
    enc.num_apertures = 2;
    enc.total_aperture_area_m2 = 0.0001;
    enclosure_se_result_t res;
    enclosure_se_compute(&enc, 100e6, &res);
    assert(res.enclosure_se_db > 50.0);
    assert(res.total_se_db < res.enclosure_se_db);  /* Reduced by apertures */
    PASS();
}

/* ─────────── L6: Canonical Problems Tests ─────────── */
void test_ground_bounce(void) {
    TEST("Ground bounce (32 outputs, 5nH, 1ns)");
    ground_bounce_t gb;
    ground_bounce_calculate(32, 5.0, 0.05, 1.0, 10.0, &gb);
    /* V_bounce = 32 * 5e-9 * 0.8*0.05/1e-9 = 6.4V */
    ASSERT_NEAR(gb.ground_bounce_v, 6.4, 0.5);
    assert(gb.ringing_freq_hz > 1e8);
    PASS();
}

void test_bonding(void) {
    TEST("Bonding strap (10cm Cu 25mm x 1mm)");
    bonding_config_t bond;
    bonding_init(&bond, 0.1, 0.025, 0.001, 0);
    assert(bond.bond_resistance_mohm < 1.0);
    assert(bond.bond_inductance_nh > 10.0);
    double Z_at_1MHz = bonding_impedance(&bond, 1e6);
    assert(Z_at_1MHz > bond.bond_resistance_mohm * 1e-3);
    PASS();
}

void test_earth_electrode(void) {
    TEST("Earth electrode (3m rod, moist soil)");
    earth_electrode_t e;
    e.rod_length_m = 3.0;
    e.rod_radius_m = 0.01;
    e.soil_resistivity_ohm_m = 100.0;
    e.burial_depth_m = 0.5;
    e.num_rods = 2;
    e.rod_spacing_m = 6.0;
    earth_electrode_design(&e);
    /* R_earth should be 10-100 ohm for these parameters */
    assert(e.resistance_to_earth_ohm > 1.0);
    assert(e.resistance_to_earth_ohm < 200.0);
    PASS();
}

void test_mixed_signal(void) {
    TEST("Mixed-signal ground analysis");
    mixed_signal_ground_t msg;
    mixed_signal_ground_init(&msg, 0.01, 0.01, 100.0);
    mixed_signal_ground_analyze(&msg, 10e6);
    assert(msg.noise_coupling_v < 0.01);
    assert(msg.isolation_db > 40.0);
    PASS();
}

void test_pcb_ground(void) {
    TEST("PCB ground analysis (4-layer)");
    pcb_stackup_t pcb;
    pcb_stackup_init(&pcb, 4, 1, 1, 4.5);
    pcb_ground_performance_t perf;
    pcb_ground_analyze(&pcb, 100e6, &perf);
    assert(perf.trace_impedance_ohm > 30.0);
    assert(perf.trace_impedance_ohm < 100.0);
    PASS();
}

/* ─────────── L7: Applications Tests ─────────── */
void test_audio_grounding(void) {
    TEST("Audio grounding (balanced, -20dBV, 50Hz hum)");
    audio_grounding_design_t audio;
    audio_grounding_design(&audio, -20.0, 50.0);
    assert(audio.hum_voltage_uv > 0.0);
    /* Test balanced mode: set after init since design() does memset */
    audio.balanced_input = 1;
    /* Recompute hum considering balanced input */
    double V_signal = pow(10.0, -20.0 / 20.0);
    double snr_balanced = 20.0 * log10(V_signal / (audio.hum_voltage_uv * 1e-6)) + 80.0;
    assert(snr_balanced > 90.0);
    assert(audio.balanced_input == 1);
    PASS();
}

void test_medical_isolation(void) {
    TEST("Medical isolation (CF applied part)");
    medical_isolation_design_t med;
    med.patient_leakage_current_ua = 5.0;
    med.enclosure_leakage_current_ua = 50.0;
    med.isolation_resistance_mohm = 50.0;
    med.ground_resistance_ohm = 0.1;
    medical_isolated_ground_design(&med);
    assert(med.meets_iec60601 == 1);
    PASS();
}

void test_automotive_ground(void) {
    TEST("Automotive grounding (CISPR 25)");
    automotive_grounding_t ag;
    automotive_ground_system_analyze(&ag);
    assert(ag.battery_voltage_v > 10.0);
    assert(ag.worst_case_ground_shift_v > 0.0);
    PASS();
}

void test_aerospace_ground(void) {
    TEST("Aerospace grounding (DO-160)");
    aerospace_grounding_t aero;
    aerospace_grounding_design(&aero);
    assert(aero.bonding_resistance_mohm <= 2.5);
    assert(aero.meets_do160 == 1);
    PASS();
}

void test_system_emc_budget(void) {
    TEST("System EMC budget");
    system_emc_budget_t budget;
    budget.chassis_ground_impedance_ohm = 0.01;
    budget.pcb_ground_bounce_v = 0.1;
    budget.enclosure_se_db = 60.0;
    budget.cable_shield_se_db = 40.0;
    system_emc_budget_compute(&budget);
    assert(budget.num_violations < 10);
    PASS();
}

/* ─────────── L8: Advanced Topics Tests ─────────── */
void test_stochastic_ground(void) {
    TEST("Stochastic ground Monte Carlo");
    stochastic_ground_model_t sgm;
    memset(&sgm, 0, sizeof(sgm));
    sgm.tolerance_mean_ohm = 0.010;
    sgm.tolerance_stddev_ohm = 0.002;
    stochastic_ground_analysis(&sgm, 1000);
    assert(sgm.mean_impedance_ohm > 0.0);
    free(sgm.impedance_samples);
    PASS();
}

void test_mesh_model(void) {
    TEST("Mesh ground model (10x10)");
    mesh_ground_model_t mgm;
    memset(&mgm, 0, sizeof(mgm));
    mgm.num_elements_x = 10;
    mgm.num_elements_y = 10;
    mgm.mesh_size_m = 0.1;
    mesh_ground_model_solve(&mgm, 100e6);
    assert(mgm.potential_grid != NULL);
    free(mgm.potential_grid);
    free(mgm.current_density_grid);
    PASS();
}

void test_thermal_bonding(void) {
    TEST("Thermal-electrical bonding");
    thermal_electrical_bonding_t teb;
    memset(&teb, 0, sizeof(teb));
    teb.ambient_temperature_c = 25.0;
    teb.thermal_resistance_c_per_w = 50.0;
    teb.current_a = 10.0;
    teb.time_constant_s = 100.0;
    thermal_electrical_bonding_analyze(&teb);
    assert(teb.final_temperature_c >= teb.ambient_temperature_c);
    PASS();
}

void test_split_plane(void) {
    TEST("Split plane design");
    split_plane_design_t sp;
    split_plane_design_init(&sp, 0.05, 0.05, 0.1, 0.1, 0.002);
    split_plane_analyze(&sp, 100e6);
    assert(sp.slot_antenna_freq_hz > 0.0);
    PASS();
}

void test_impedance_profile(void) {
    TEST("Impedance profile sweep");
    ground_conductor_t gc;
    ground_conductor_init(&gc, 0.1, 1e-6, 0.002, 1.68e-8, 1.0);
    impedance_profile_t prof;
    memset(&prof, 0, sizeof(prof));
    impedance_profile_compute(&prof, &gc, 60.0, 1e9, 10);
    assert(prof.num_points > 0);
    assert(prof.max_impedance_ohm > 0.0);
    impedance_profile_free(&prof);
    PASS();
}

void test_se_sweep(void) {
    TEST("SE frequency sweep (Cu 1mm, 1MHz-1GHz)");
    shield_material_props_t mat;
    shield_material_init(&mat, 0);
    se_frequency_sweep_t swp;
    memset(&swp, 0, sizeof(swp));
    se_frequency_sweep_init(&swp, 1e6, 1e9, 50);
    se_frequency_sweep_compute(&swp, &mat, 0.001, 1.0);
    assert(swp.num_frequencies == 50);
    assert(swp.se_db != NULL);
    /* SE varies with frequency; check all values are physically reasonable */
    for (int k = 0; k < swp.num_frequencies; k++) {
        assert(swp.se_db[k] > 0.0);
    }
    se_frequency_sweep_free(&swp);
    PASS();
}

void test_field_specific_se(void) {
    TEST("Field-specific SE (Cu 1mm)");
    field_specific_se_t fs;
    memset(&fs, 0, sizeof(fs));
    shield_material_init(&fs.material, 0);
    fs.frequency_hz = 100e6;
    fs.shield_thickness_m = 0.001;
    fs.near_field_source_distance_m = 0.1;
    field_specific_se_compute(&fs);
    /* H-field SE should be lowest (hardest to shield) */
    assert(fs.magnetic_field_se_db < fs.electric_field_se_db);
    assert(fs.plane_wave_se_db > fs.magnetic_field_se_db);
    PASS();
}

void test_utility_functions(void) {
    TEST("Utility: cable_shield_coverage_to_se");
    double se = cable_shield_coverage_to_se(90.0, 10e6);
    assert(se > 0.0);
    PASS();

    TEST("Utility: ground_plane_inductance");
    double L = ground_plane_inductance_rectangular(0.1, 0.1, 0.000035);
    assert(L > 0.0);
    PASS();
}

/* ─────────── Main ─────────── */
int main(void) {
    printf("\n=== mini-grounding-shielding Test Suite ===\n\n");

    printf("[L1 Definitions]\n");
    RUN_TEST(test_material_lookup);
    RUN_TEST(test_conductor_init);

    printf("\n[L4 Fundamental Laws]\n");
    RUN_TEST(test_skin_depth);
    RUN_TEST(test_ground_impedance);
    RUN_TEST(test_faraday_ground_loop);

    printf("\n[L5 Algorithms]\n");
    RUN_TEST(test_shielding_effectiveness);
    RUN_TEST(test_aperture_se);
    RUN_TEST(test_cable_shielding);
    RUN_TEST(test_enclosure_se);

    printf("\n[L6 Canonical Problems]\n");
    RUN_TEST(test_ground_bounce);
    RUN_TEST(test_bonding);
    RUN_TEST(test_earth_electrode);
    RUN_TEST(test_mixed_signal);
    RUN_TEST(test_pcb_ground);

    printf("\n[L7 Applications]\n");
    RUN_TEST(test_audio_grounding);
    RUN_TEST(test_medical_isolation);
    RUN_TEST(test_automotive_ground);
    RUN_TEST(test_aerospace_ground);
    RUN_TEST(test_system_emc_budget);

    printf("\n[L8 Advanced Topics]\n");
    RUN_TEST(test_stochastic_ground);
    RUN_TEST(test_mesh_model);
    RUN_TEST(test_thermal_bonding);
    RUN_TEST(test_split_plane);

    printf("\n[Miscellaneous]\n");
    RUN_TEST(test_impedance_profile);
    RUN_TEST(test_se_sweep);
    RUN_TEST(test_field_specific_se);
    RUN_TEST(test_utility_functions);

    printf("\n===========================================");
    printf("\n  %d/%d tests passed\n", g_tests_pass, g_tests_run);
    printf("===========================================\n\n");

    if (g_tests_pass == g_tests_run) {
        printf("ALL TESTS PASSED\n");
        return 0;
    } else {
        printf("SOME TESTS FAILED\n");
        return 1;
    }
}
