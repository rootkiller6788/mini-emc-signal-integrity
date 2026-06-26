/*
 * test_emc_filtering.c - Tests for EMC Filtering (L5-L6)
 */
#include "emc_filtering.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>

static int tests_run = 0, tests_passed = 0;
#define EPS 1e-6
#define TEST(n) do { tests_run++; printf("  TEST %s... ", #n); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define CHECK(c) do { if(!(c)) { printf("FAIL at %s:%d\n", __FILE__, __LINE__); return; } } while(0)

static void test_rc_cutoff(void) {
    TEST(rc_cutoff);
    double fc = emc_rc_cutoff_frequency(1000.0, 1e-6);
    CHECK(fc > 100.0 && fc < 200.0);
    PASS();
}

static void test_lc_cutoff(void) {
    TEST(lc_cutoff);
    double fc = emc_lc_cutoff_frequency(1e-3, 1e-6);
    CHECK(fc > 4000.0 && fc < 6000.0);
    PASS();
}

static void test_capacitor_impedance(void) {
    TEST(capacitor_impedance);
    double z = emc_capacitor_impedance(1e6, 100e-9, 0.0);
    CHECK(z > 0.0 && z < 100.0);
    double z_hf = emc_capacitor_impedance(1e6, 100e-9, 1e-9);
    CHECK(z_hf >= 0.0);
    PASS();
}

static void test_inductor_impedance(void) {
    TEST(inductor_impedance);
    double z = emc_inductor_impedance(1e6, 10e-6, 0.0);
    CHECK(z > 0.0 && z < 200.0);
    PASS();
}

static void test_ferrite_impedance(void) {
    TEST(ferrite_impedance);
    emc_ferrite_bead_t bead = { .impedance_at_100mhz = 120.0, .dc_resistance = 0.01,
        .rated_current = 0.5, .peak_frequency = 100e6, .inductance_low_freq = 0.5e-6 };
    double r, x;
    emc_ferrite_impedance(&bead, 100e6, &r, &x);
    CHECK(r > 0.0);
    CHECK(x > 0.0);
    emc_ferrite_impedance(&bead, 0.0, &r, &x);
    CHECK(fabs(r - 0.01) < 0.01);
    PASS();
}

static void test_ferrite_il(void) {
    TEST(ferrite_il);
    emc_ferrite_bead_t bead = { .impedance_at_100mhz = 120.0, .dc_resistance = 0.01,
        .rated_current = 0.5, .peak_frequency = 100e6, .inductance_low_freq = 0.5e-6 };
    double il = emc_ferrite_insertion_loss(&bead, 100e6, 50.0);
    CHECK(il > 0.0);
    PASS();
}

static void test_ferrite_turns(void) {
    TEST(ferrite_turns);
    int n = emc_ferrite_optimal_turns(500.0, 120.0);
    CHECK(n >= 1 && n <= 10);
    PASS();
}

static void test_cm_choke(void) {
    TEST(cm_choke);
    emc_cm_choke_t choke = { .inductance_cm = 1e-3, .leakage_inductance = 1e-5,
        .winding_resistance = 0.1, .winding_capacitance = 1e-12,
        .core_material_mur = 10000.0, .core_cross_section = 1e-5,
        .core_path_length = 0.05, .num_turns = 10 };
    double l = emc_cm_choke_inductance(&choke);
    CHECK(l > 0.0);
    double il_cm = emc_cm_choke_cm_insertion_loss(&choke, 1e6, 50.0);
    CHECK(il_cm > 0.0);
    double il_dm = emc_cm_choke_dm_insertion_loss(&choke, 1e6, 50.0);
    CHECK(il_dm < il_cm);
    PASS();
}

static void test_plf_dm_il(void) {
    TEST(plf_dm_il);
    emc_power_line_filter_t plf = { .cx1 = 0.1e-6, .cx2 = 0.1e-6, .cy1 = 2.2e-9,
        .cy2 = 2.2e-9, .l_cm = 10e-3, .l_dm = 100e-6, .r_discharge = 1e6,
        .lisn_impedance = 50.0 };
    double il = emc_plf_dm_insertion_loss(&plf, 150e3);
    CHECK(il >= 0.0);
    PASS();
}

static void test_plf_cm_il(void) {
    TEST(plf_cm_il);
    emc_power_line_filter_t plf = { .cx1 = 0.1e-6, .cx2 = 0.1e-6, .cy1 = 2.2e-9,
        .cy2 = 2.2e-9, .l_cm = 10e-3, .l_dm = 100e-6, .r_discharge = 1e6,
        .lisn_impedance = 50.0 };
    double il = emc_plf_cm_insertion_loss(&plf, 150e3);
    CHECK(il >= 0.0);
    PASS();
}

static void test_y_cap_limit(void) {
    TEST(y_cap_limit);
    double cy = emc_max_y_capacitance(0.5e-3, 50.0, 230.0);
    CHECK(cy > 0.0 && cy < 10e-6);
    PASS();
}

static void test_x_cap_discharge(void) {
    TEST(x_cap_discharge);
    double tau = emc_x_cap_discharge_time(1e6, 0.1e-6);
    CHECK(fabs(tau - 0.1) < 0.01);
    PASS();
}

static void test_filter_transfer(void) {
    TEST(filter_transfer);
    emc_filter_spec_t filter = { .filter_type = EMC_FILTER_LOWPASS,
        .topology = EMC_FILTER_TOPOLOGY_LC, .num_elements = 2,
        .source_impedance = 50.0, .load_impedance = 50.0 };
    filter.elements[0].type = EMC_FILTER_ELEMENT_L;
    filter.elements[0].value = 10e-6;
    filter.elements[1].type = EMC_FILTER_ELEMENT_C;
    filter.elements[1].value = 100e-9;
    /* LC filter near resonance may have mag > 1 */
    double mag = emc_filter_transfer_magnitude(&filter, 100e3);
    CHECK(mag >= 0.0 && mag <= 3.0);
    double il = emc_filter_insertion_loss(&filter, 10e6);
    CHECK(il > 0.0);
    PASS();
}

static void test_cascaded_il(void) {
    TEST(cascaded_il);
    emc_db_t stages[] = {10.0, 15.0, 8.0};
    double total = emc_cascaded_il(stages, 3);
    CHECK(fabs(total - 33.0) < 0.1);
    PASS();
}

static void test_impedance_mismatch(void) {
    TEST(impedance_mismatch);
    /* Mismatch from 50 Ohm design to 10 Ohm system: significant deviation */
    double loss = emc_filter_impedance_mismatch_loss(10.0, 50.0);
    CHECK(fabs(loss) > 0.1);  /* Non-zero effect from impedance mismatch */
    PASS();
}

int main(void) {
    printf("=== emc_filtering Test Suite ===\n");
    test_rc_cutoff(); test_lc_cutoff();
    test_capacitor_impedance(); test_inductor_impedance();
    test_ferrite_impedance(); test_ferrite_il(); test_ferrite_turns();
    test_cm_choke(); test_plf_dm_il(); test_plf_cm_il();
    test_y_cap_limit(); test_x_cap_discharge();
    test_filter_transfer(); test_cascaded_il(); test_impedance_mismatch();
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}