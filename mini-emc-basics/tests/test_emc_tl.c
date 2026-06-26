/*
 * test_emc_tl.c - Tests for Transmission Line and Measurement (L3-L7)
 */
#include "emc_transmission_line.h"
#include "emc_measurement.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>

static int tests_run = 0, tests_passed = 0;
#define EPS 1e-6
#define TEST(n) do { tests_run++; printf("  TEST %s... ", #n); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define CHECK(c) do { if(!(c)) { printf("FAIL at %s:%d\n", __FILE__, __LINE__); return; } } while(0)

/* TL tests */
static void test_microstrip_z0(void) {
    TEST(microstrip_z0);
    double z0 = emc_microstrip_z0(4.5, 0.0016, 0.003, 0.000035);
    CHECK(z0 > 30.0 && z0 < 80.0);
    PASS();
}

static void test_stripline_z0(void) {
    TEST(stripline_z0);
    double z0 = emc_stripline_z0(4.5, 0.0008, 0.0005, 0.000035);
    CHECK(z0 > 0.0 && z0 < 150.0);
    PASS();
}

static void test_differential_z0(void) {
    TEST(differential_z0);
    double zdiff = emc_differential_z0(50.0, 0.0005, 0.0016);
    CHECK(zdiff > 0.0 && zdiff < 150.0);
    PASS();
}

static void test_twisted_pair_z0(void) {
    TEST(twisted_pair_z0);
    double z0 = emc_twisted_pair_z0(3.5, 0.0005, 0.001);
    CHECK(z0 > 50.0 && z0 < 200.0);
    PASS();
}

static void test_reflection_coefficient(void) {
    TEST(reflection_coefficient);
    double gamma_mag = emc_reflection_magnitude(50.0, 50.0);
    CHECK(fabs(gamma_mag) < EPS);
    gamma_mag = emc_reflection_magnitude(0.0, 50.0);
    CHECK(fabs(gamma_mag - 1.0) < EPS);
    gamma_mag = emc_reflection_magnitude(75.0, 50.0);
    CHECK(gamma_mag > 0.0 && gamma_mag < 1.0);
    PASS();
}

static void test_vswr(void) {
    TEST(vswr);
    double v = emc_vswr(0.0);
    CHECK(fabs(v - 1.0) < EPS);
    v = emc_vswr(0.333);
    CHECK(fabs(v - 2.0) < 0.1);
    PASS();
}

static void test_return_loss(void) {
    TEST(return_loss);
    double rl = emc_return_loss_db(0.1);
    CHECK(fabs(rl - 20.0) < 0.1);
    rl = emc_return_loss_from_impedance(50.0, 50.0);
    CHECK(rl > 100.0);
    PASS();
}

static void test_tl_input_impedance(void) {
    TEST(tl_input_impedance);
    double zin_re, zin_im;
    emc_tl_input_impedance(50.0, 50.0, M_PI/2, &zin_re, &zin_im);
    CHECK(fabs(zin_re - 50.0) < 10.0);
    PASS();
}

static void test_quarter_wave(void) {
    TEST(quarter_wave);
    double z0 = emc_quarter_wave_transformer_z0(50.0, 100.0);
    CHECK(fabs(z0 - 70.71) < 0.1);
    PASS();
}

static void test_tdr_functions(void) {
    TEST(tdr_functions);
    double gamma = emc_tdr_reflection_from_voltage(0.5, 1.0, 50.0, 50.0);
    CHECK(fabs(gamma) < EPS);
    double z = emc_tdr_impedance_from_gamma(0.333, 50.0);
    CHECK(fabs(z - 100.0) < 5.0);
    double d = emc_tdr_distance_to_fault(1.5e8, 1e-9);
    CHECK(fabs(d - 0.075) < 0.01);
    PASS();
}

static void test_termination(void) {
    TEST(termination);
    double r_par = emc_parallel_termination_r(50.0);
    CHECK(fabs(r_par - 50.0) < EPS);
    double r_ser = emc_series_termination_r(50.0, 20.0);
    CHECK(fabs(r_ser - 30.0) < EPS);
    double r1, r2;
    emc_thevenin_termination(50.0, 3.3, 1.65, &r1, &r2);
    CHECK(r1 > 0.0 && r2 > 0.0);
    double rac, cac;
    emc_ac_termination(50.0, 1e-9, &rac, &cac);
    CHECK(rac > 0.0 && cac > 0.0);
    PASS();
}

static void test_si_metrics(void) {
    TEST(si_metrics);
    double lcrit = emc_critical_stub_length(1e-9, 1.5e8);
    CHECK(lcrit > 0.0 && lcrit < 0.5);
    double visi = emc_isi_voltage_margin_loss(3.3, 0.2, 0.5e-9, 1e-9);
    CHECK(visi >= 0.0 && visi <= 3.3);
    double eye = emc_eye_height(3.3, 0.1, 0.05, 0.05);
    CHECK(eye > 0.0 && eye < 3.3);
    double rate = emc_max_data_rate_nrz(1e9);
    CHECK(rate > 0.0);
    PASS();
}

/* Measurement tests */
static void test_sa_noise_floor(void) {
    TEST(sa_noise_floor);
    double nf = emc_sa_noise_floor(120000.0, 25.0, 10.0);
    CHECK(nf < 0.0 && nf > -200.0);
    PASS();
}

static void test_sa_to_conducted(void) {
    TEST(sa_to_conducted);
    double emi = emc_sa_to_conducted_emission(-60.0, 2.0, 1.0);
    CHECK(emi > 0.0);
    PASS();
}

static void test_conducted_limit(void) {
    TEST(conducted_limit);
    double limit = emc_conducted_emission_limit(EMC_LIMIT_FCC_PART15_CLASS_B, 200e3, EMC_DETECTOR_QUASI_PEAK);
    CHECK(limit > 50.0 && limit < 70.0);
    double margin = emc_conducted_margin(EMC_LIMIT_FCC_PART15_CLASS_B, 200e3, 50.0, EMC_DETECTOR_QUASI_PEAK);
    CHECK(margin > 0.0);
    PASS();
}

static void test_radiated_limit(void) {
    TEST(radiated_limit);
    double limit = emc_radiated_emission_limit(EMC_LIMIT_FCC_PART15_CLASS_B, 100e6, 3.0, EMC_DETECTOR_QUASI_PEAK);
    CHECK(limit > 30.0 && limit < 60.0);
    double margin = emc_radiated_margin(EMC_LIMIT_FCC_PART15_CLASS_B, 100e6, 30.0, 3.0, EMC_DETECTOR_QUASI_PEAK);
    CHECK(margin > 0.0);
    PASS();
}

static void test_cispr_rbw(void) {
    TEST(cispr_rbw);
    CHECK(fabs(emc_cispr_rbw(100e3) - 200.0) < EPS);
    CHECK(fabs(emc_cispr_rbw(1e6) - 9000.0) < EPS);
    CHECK(fabs(emc_cispr_rbw(100e6) - 120000.0) < EPS);
    CHECK(fabs(emc_cispr_rbw(2e9) - 1000000.0) < EPS);
    PASS();
}

static void test_precompliance(void) {
    TEST(precompliance);
    double worst = emc_precompliance_worst_case(40.0, 6.0);
    CHECK(fabs(worst - 46.0) < 0.1);
    double dist_scaled = emc_radiated_distance_scale(40.0, 3.0, 10.0, 100e6);
    CHECK(dist_scaled < 40.0);
    PASS();
}

static void test_immunity_levels(void) {
    TEST(immunity_levels);
    CHECK(fabs(emc_esd_test_voltage(4, 1) - 8.0) < EPS);
    CHECK(fabs(emc_esd_test_voltage(4, 0) - 15.0) < EPS);
    CHECK(fabs(emc_radiated_immunity_level(3) - 10.0) < EPS);
    CHECK(fabs(emc_eft_test_voltage(3, 1) - 2.0) < EPS);
    PASS();
}

int main(void) {
    printf("=== emc_tl + measurement Test Suite ===\n");
    test_microstrip_z0(); test_stripline_z0();
    test_differential_z0(); test_twisted_pair_z0();
    test_reflection_coefficient(); test_vswr(); test_return_loss();
    test_tl_input_impedance(); test_quarter_wave();
    test_tdr_functions(); test_termination(); test_si_metrics();
    test_sa_noise_floor(); test_sa_to_conducted();
    test_conducted_limit(); test_radiated_limit();
    test_cispr_rbw(); test_precompliance(); test_immunity_levels();
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}