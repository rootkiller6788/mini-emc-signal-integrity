/*
 * test_emc_coupling.c - Tests for EMC Coupling Mechanisms (L2-L4)
 */
#include "emc_coupling.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>

static int tests_run = 0;
static int tests_passed = 0;
#define EPS 1e-6
#define TEST(name) do { tests_run++; printf("  TEST %s... ", #name); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define CHECK(cond) do { if(!(cond)) { printf("FAIL at %s:%d\n", __FILE__, __LINE__); return; } } while(0)

static void test_mutual_capacitance(void) {
    TEST(mutual_capacitance);
    double cm = emc_mutual_capacitance_parallel_wires(1.0, 0.01, 0.001, 0.05, 1.0);
    CHECK(cm > 0.0);
    CHECK(cm < 1e-9);
    PASS();
}

static void test_capacitive_coupling_voltage(void) {
    TEST(capacitive_coupling);
    double v = emc_capacitive_coupling_voltage(5.0, 10e6, 1e-12, 1000.0);
    CHECK(v > 0.0);
    CHECK(v < 5.0);
    PASS();
}

static void test_capacitive_shield_factor(void) {
    TEST(capacitive_shield);
    double sf = emc_capacitive_shield_factor(1e-12, 1e-10);
    CHECK(sf > 0.0 && sf < 1.0);
    CHECK(sf > 0.9);
    PASS();
}

static void test_mutual_inductance(void) {
    TEST(mutual_inductance);
    double m = emc_mutual_inductance_parallel_wires(1.0, 0.01);
    CHECK(m > 0.0);
    CHECK(m < 1e-5);
    PASS();
}

static void test_inductive_coupling_voltage(void) {
    TEST(inductive_coupling);
    double v = emc_inductive_coupling_voltage(1.0, 10e6, 1e-7);
    CHECK(v > 0.0);
    PASS();
}

static void test_loop_induced_voltage(void) {
    TEST(loop_induced);
    double v = emc_loop_induced_voltage(1e6, 1e-6, 0.01);
    CHECK(v > 0.0);
    PASS();
}

static void test_conductive_coupling(void) {
    TEST(conductive_coupling);
    emc_current_t currents[] = {0.1, 0.2, 0.05};
    double v = emc_conductive_coupling_voltage(currents, 3, 0.1);
    CHECK(fabs(v - 0.035) < 0.001);
    PASS();
}

static void test_microstrip_impedance(void) {
    TEST(microstrip_z0);
    double z0 = emc_microstrip_impedance(4.5, 0.0016, 0.003, 0.000035);
    CHECK(z0 > 30.0 && z0 < 80.0);
    PASS();
}

static void test_trace_ac_resistance(void) {
    TEST(trace_ac_resistance);
    double rdc = emc_trace_ac_resistance(1.68e-8, 0.1, 0.001, 0.000035, 0.0);
    CHECK(rdc > 0.0);
    double rac = emc_trace_ac_resistance(1.68e-8, 0.1, 0.001, 0.000035, 100e6);
    CHECK(rac >= rdc);
    PASS();
}

static void test_ground_bounce(void) {
    TEST(ground_bounce);
    double v = emc_ground_bounce_voltage(5e-9, 32, 10e6);
    CHECK(fabs(v - 1.6) < 0.1);
    PASS();
}

static void test_dm_cm_decompose(void) {
    TEST(dm_cm_decompose);
    emc_current_t i_dm, i_cm;
    emc_dm_cm_decompose_current(1.0, 0.5, &i_dm, &i_cm);
    CHECK(fabs(i_dm - 0.25) < EPS);
    CHECK(fabs(i_cm - 0.75) < EPS);

    emc_voltage_t v_dm, v_cm;
    emc_dm_cm_decompose_voltage(3.0, 1.0, &v_dm, &v_cm);
    CHECK(fabs(v_dm - 2.0) < EPS);
    CHECK(fabs(v_cm - 2.0) < EPS);
    PASS();
}

static void test_cm_radiation(void) {
    TEST(cm_radiation);
    double e = emc_cm_radiation_field(100.0, 1.0, 5e-6, 3.0);
    CHECK(e > 0.0);
    PASS();
}

static void test_dm_radiation(void) {
    TEST(dm_radiation);
    double e = emc_dm_radiation_field(100.0, 1e-4, 0.02, 3.0);
    CHECK(e > 0.0);
    PASS();
}

static void test_crosstalk_freq(void) {
    TEST(crosstalk_freq);
    emc_crosstalk_params_t p = {
        .l_self = 5e-7, .l_mutual = 5e-8,
        .c_self = 1e-10, .c_mutual = 1e-11,
        .z0 = 50.0, .velocity = 1.5e8, .length = 0.1
    };
    double vnext = emc_next_voltage_freq(&p, 3.3, 100e6);
    CHECK(vnext > 0.0);
    CHECK(vnext < 3.3);
    double vfext = emc_fext_voltage_freq(&p, 3.3, 100e6);
    CHECK(vfext >= 0.0);
    PASS();
}

static void test_friis(void) {
    TEST(friis);
    double fspl = emc_free_space_path_loss(1.0, 100.0);
    CHECK(fspl > 0.0);
    double pr = emc_friis_received_power(1.0, 1.0, 1.0, 1.0, 100e6);
    CHECK(pr > 0.0 && pr < 1.0);
    PASS();
}

static void test_near_field_sources(void) {
    TEST(near_field_sources);
    emc_field_e_t e = emc_near_field_electric_dipole(0.1, 0.1, 0.05);
    CHECK(e > 0.0);
    emc_field_h_t h = emc_near_field_magnetic_loop(0.1, 0.001, 0.05);
    CHECK(h > 0.0);
    PASS();
}

int main(void) {
    printf("=== emc_coupling Test Suite ===\n");
    test_mutual_capacitance();
    test_capacitive_coupling_voltage();
    test_capacitive_shield_factor();
    test_mutual_inductance();
    test_inductive_coupling_voltage();
    test_loop_induced_voltage();
    test_conductive_coupling();
    test_microstrip_impedance();
    test_trace_ac_resistance();
    test_ground_bounce();
    test_dm_cm_decompose();
    test_cm_radiation();
    test_dm_radiation();
    test_crosstalk_freq();
    test_friis();
    test_near_field_sources();
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}