/*
 * test_emc_shielding.c - Tests for EMC Shielding Effectiveness (L3-L5)
 */
#include "emc_shielding.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>

static int tests_run = 0;
static int tests_passed = 0;
#define EPS 1e-6
#define TEST(name) do { tests_run++; printf("  TEST %s... ", #name); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define CHECK(cond) do { if(!(cond)) { printf("FAIL at %s:%d\n", __FILE__, __LINE__); return; } } while(0)

static void test_skin_depth(void) {
    TEST(skin_depth);
    /* Copper at 1 MHz: ~66 um */
    double delta = emc_skin_depth(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER);
    CHECK(delta > 1e-5 && delta < 1e-3);
    /* Steel at 60 Hz: skin depth limited by lower conductivity despite high mu_r */
    double delta_steel = emc_skin_depth(60.0, EMC_SIGMA_STEEL, EMC_MUR_STEEL);
    CHECK(delta_steel > 1e-5 && delta_steel < 1e-2);
    PASS();
}

static void test_skin_depth_ratio(void) {
    TEST(skin_depth_ratio);
    /* 0.1mm copper at 1 MHz */
    double ratio = emc_skin_depth_ratio(0.0001, 1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER);
    CHECK(ratio > 0.0);
    PASS();
}

static void test_material_properties(void) {
    TEST(material_properties);
    double sigma, mur;
    emc_material_get_properties(EMC_MATERIAL_COPPER, &sigma, &mur);
    CHECK(fabs(sigma - EMC_SIGMA_COPPER) < EPS);
    CHECK(fabs(mur - EMC_MUR_COPPER) < EPS);
    emc_material_get_properties(EMC_MATERIAL_STEEL, &sigma, &mur);
    CHECK(sigma > 0.0);
    CHECK(mur > 1.0);
    PASS();
}

static void test_reflection_loss(void) {
    TEST(reflection_loss);
    double r_db = emc_shielding_reflection_loss(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER);
    CHECK(r_db > 0.0);
    CHECK(r_db < 200.0);
    PASS();
}

static void test_absorption_loss(void) {
    TEST(absorption_loss);
    /* 0.1mm copper at 1 MHz: t/delta ~ 1.5 ? A ~ 13 dB */
    double a_db = emc_shielding_absorption_loss(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER, 0.0001);
    CHECK(a_db > 0.0);
    /* Thicker = more absorption */
    double a_db_thick = emc_shielding_absorption_loss(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER, 0.001);
    CHECK(a_db_thick > a_db);
    PASS();
}

static void test_multiple_reflection(void) {
    TEST(multiple_reflection);
    /* Thin shield: B < 0 */
    double b_db = emc_shielding_multiple_reflection(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER, 0.00001);
    CHECK(b_db <= 0.0);
    /* Thick shield: B ? 0 */
    b_db = emc_shielding_multiple_reflection(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER, 0.001);
    CHECK(fabs(b_db) < 0.1);
    PASS();
}

static void test_plane_wave_se(void) {
    TEST(plane_wave_se);
    double se = emc_shielding_effectiveness_plane_wave(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER, 0.0001);
    CHECK(se > 0.0);
    /* 0.1mm copper at 1 MHz should provide decent SE */
    CHECK(se > 50.0);
    PASS();
}

static void test_e_field_se(void) {
    TEST(e_field_se);
    double se = emc_shielding_effectiveness_e_field(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER, 0.0001, 1.0);
    CHECK(se > 0.0);
    PASS();
}

static void test_h_field_se(void) {
    TEST(h_field_se);
    double se = emc_shielding_effectiveness_h_field(1e6, EMC_SIGMA_COPPER, EMC_MUR_COPPER, 0.0001, 1.0);
    CHECK(se > 0.0);
    PASS();
}

static void test_aperture_se(void) {
    TEST(aperture_se);
    /* 100 MHz through 10 cm slot: lambda=3m, SE=20*log10(3/0.2)=23.5 dB */
    double se = emc_aperture_se_slot(100e6, 0.1);
    CHECK(se > 0.0);
    CHECK(se < 40.0);
    /* Smaller aperture = more SE */
    double se_small = emc_aperture_se_slot(100e6, 0.01);
    CHECK(se_small > se);
    PASS();
}

static void test_honeycomb_se(void) {
    TEST(honeycomb_se);
    double se = emc_aperture_se_honeycomb(0.013, 0.0032);
    CHECK(se > 0.0);
    PASS();
}

static void test_seam_se(void) {
    TEST(seam_se);
    double se = emc_seam_se(100e6, 0.001, 3.0);
    CHECK(se > 0.0);
    PASS();
}

static void test_enclosure_se_combined(void) {
    TEST(enclosure_se_combined);
    emc_db_t apertures[] = { emc_aperture_se_slot(100e6, 0.05) };
    double se = emc_enclosure_se_combined(100.0, apertures, 1);
    CHECK(se > 0.0);
    CHECK(se < 100.0);
    PASS();
}

static void test_cavity_resonance(void) {
    TEST(cavity_resonance);
    double f = emc_cavity_resonant_frequency(0.3, 0.2, 0.1, 1, 0, 1);
    CHECK(f > 0.0);
    CHECK(f < 3e9);
    double q = emc_cavity_q_factor(0.006, 0.22, emc_skin_depth(f, EMC_SIGMA_ALUMINUM, EMC_MUR_ALUMINUM));
    CHECK(q > 1.0);
    CHECK(q < 50000.0);
    PASS();
}

static void test_braided_shield_se(void) {
    TEST(braided_shield_se);
    double se = emc_braided_shield_se(100.0, 85.0, 1.0);
    CHECK(se > 0.0);
    /* 95% coverage should be better than 85% */
    double se_better = emc_braided_shield_se(100.0, 95.0, 1.0);
    CHECK(se_better > se);
    PASS();
}

static void test_cable_shield_grounding(void) {
    TEST(cable_shield_grounding);
    double f1 = emc_cable_shield_grounding_factor(100.0, 1.0, 0, 0.01);
    CHECK(fabs(f1 - 1.0) < EPS);
    double f2 = emc_cable_shield_grounding_factor(100e6, 1.0, 1, 0.01);
    CHECK(f2 < 1.0);
    PASS();
}

int main(void) {
    printf("=== emc_shielding Test Suite ===\n");
    test_skin_depth();
    test_skin_depth_ratio();
    test_material_properties();
    test_reflection_loss();
    test_absorption_loss();
    test_multiple_reflection();
    test_plane_wave_se();
    test_e_field_se();
    test_h_field_se();
    test_aperture_se();
    test_honeycomb_se();
    test_seam_se();
    test_enclosure_se_combined();
    test_cavity_resonance();
    test_braided_shield_se();
    test_cable_shield_grounding();
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}