/*
 * test_emc_basics.c - Tests for Core EMC Functions (L1-L2)
 *
 * Tests: dB math, wavelength, field regions, bandwidth, trapezoidal harmonics,
 *        common impedance coupling, antenna factor, crosstalk basics.
 */
#include "emc_basics.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>

#define EPS 1e-6

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  TEST %s... ", #name); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define CHECK(cond) do { if (!(cond)) { printf("FAIL at %s:%d\n", __FILE__, __LINE__); return; } } while(0)

/* ======== dB Math Tests ======== */
static void test_db_power_ratio(void) {
    TEST(db_power_ratio);
    CHECK(fabs(emc_db_power_ratio(1.0, 1.0)) < EPS);           /* 0 dB */
    CHECK(fabs(emc_db_power_ratio(10.0, 1.0) - 10.0) < EPS);  /* 10 dB */
    CHECK(fabs(emc_db_power_ratio(1.0, 10.0) + 10.0) < EPS);  /* -10 dB */
    CHECK(emc_db_power_ratio(0.0, 1.0) == 0.0);                /* invalid input */
    PASS();
}

static void test_db_amplitude_ratio(void) {
    TEST(db_amplitude_ratio);
    CHECK(fabs(emc_db_amplitude_ratio(1.0, 1.0)) < EPS);
    CHECK(fabs(emc_db_amplitude_ratio(10.0, 1.0) - 20.0) < EPS);
    CHECK(fabs(emc_db_amplitude_ratio(1.0, 2.0) + 6.0206) < 0.01);
    PASS();
}

static void test_dbm_dbuv_conversions(void) {
    TEST(dbm_dbuv_conversions);
    /* 0 dBm into 50 Ohm = 107 dBuV */
    double dbuv = emc_dbm_to_dbuv(0.0, 50.0);
    CHECK(fabs(dbuv - 107.0) < 0.1);
    /* Round trip */
    double dbm_back = emc_dbuv_to_dbm(dbuv, 50.0);
    CHECK(fabs(dbm_back) < 0.01);
    /* 1 mW = 0 dBm */
    CHECK(fabs(emc_watts_to_dbm(0.001)) < 0.01);
    CHECK(fabs(emc_dbm_to_watts(0.0) - 0.001) < 1e-9);
    PASS();
}

static void test_db_to_linear(void) {
    TEST(db_to_linear);
    CHECK(fabs(emc_db_to_linear_power(10.0) - 10.0) < EPS);
    CHECK(fabs(emc_db_to_linear_power(-10.0) - 0.1) < EPS);
    CHECK(fabs(emc_db_to_linear_amplitude(20.0) - 10.0) < EPS);
    CHECK(fabs(emc_db_to_linear_amplitude(-6.0) - 0.501) < 0.01);
    PASS();
}

static void test_voltage_current_db_units(void) {
    TEST(voltage_current_db_units);
    /* 1 V = 120 dBuV */
    CHECK(fabs(emc_voltage_to_dbuv(1.0) - 120.0) < 0.1);
    CHECK(fabs(emc_dbuv_to_voltage(120.0) - 1.0) < 1e-6);
    /* 1 A = 120 dBuA */
    CHECK(fabs(emc_current_to_dbua(1.0) - 120.0) < 0.1);
    CHECK(fabs(emc_dbua_to_current(120.0) - 1.0) < 1e-6);
    PASS();
}

static void test_field_db_units(void) {
    TEST(field_db_units);
    /* 1 V/m = 120 dBuV/m */
    CHECK(fabs(emc_field_to_dbuv_per_m(1.0) - 120.0) < 0.1);
    CHECK(fabs(emc_dbuv_per_m_to_field(120.0) - 1.0) < 1e-6);
    PASS();
}

/* ======== Wavelength and Field Regions ======== */
static void test_wavelength(void) {
    TEST(wavelength);
    /* 100 MHz ? lambda = 2.9979 m */
    double lam = emc_wavelength(100e6);
    CHECK(fabs(lam - 2.99792458) < 0.01);
    /* 1 GHz ? lambda = 0.3 m */
    lam = emc_wavelength(1e9);
    CHECK(fabs(lam - 0.29979) < 0.001);
    /* Round trip */
    double f = emc_frequency_from_wavelength(lam);
    CHECK(fabs(f - 1e9) < 2e6);
    PASS();
}

static void test_field_region_determination(void) {
    TEST(field_region);
    /* 100 MHz, dMax=0.1m: r_reactive ~ 0.477m, r_far ~ 0.0067m */
    emc_field_region_t region;
    /* Very close: should be reactive near field */
    region = emc_determine_field_region(100e6, 0.01, 0.1);
    CHECK(region == EMC_FIELD_REGION_REACTIVE_NEAR);
    /* Far away: should be far field */
    region = emc_determine_field_region(100e6, 10.0, 0.1);
    CHECK(region == EMC_FIELD_REGION_FAR);
    /* Reactive near field boundary */
    double r_rn = emc_reactive_near_field_boundary(100e6);
    CHECK(r_rn > 0.0 && r_rn < 2.0);
    PASS();
}

static void test_wave_impedance_near_field(void) {
    TEST(wave_impedance_near_field);
    /* Far field: wave impedance approaches 377 Ohm */
    double zw = emc_wave_impedance_near_field(100e6, 30.0, 1);
    CHECK(fabs(zw - 377.0) < 10.0);
    /* Electric source in near field: high impedance */
    zw = emc_wave_impedance_near_field(100e6, 0.01, 1);
    CHECK(zw > 377.0);  /* Electric source creates high-Z near field */
    /* Magnetic source in near field: low impedance */
    zw = emc_wave_impedance_near_field(100e6, 0.01, 0);
    CHECK(zw < 377.0);  /* Magnetic source creates low-Z near field */
    PASS();
}

/* ======== Bandwidth Estimation ======== */
static void test_bandwidth_from_rise_time(void) {
    TEST(bandwidth_from_rise_time);
    /* 1 ns rise time ? BW = 0.35/1e-9 = 350 MHz */
    double bw = emc_bandwidth_from_rise_time_035(1e-9);
    CHECK(fabs(bw - 350e6) < 1e6);
    /* Conservative: 500 MHz */
    bw = emc_bandwidth_from_rise_time_05(1e-9);
    CHECK(fabs(bw - 500e6) < 1e6);
    /* Knee frequency */
    double fknee = emc_knee_frequency(1e-9);
    CHECK(fabs(fknee - 500e6) < 1e6);
    PASS();
}

static void test_max_harmonic(void) {
    TEST(max_harmonic);
    /* 10 MHz clock, 1 ns rise ? Fknee=500MHz ? N_max=50 */
    int n = emc_max_harmonic_index(10e6, 500e6);
    CHECK(n == 50);
    /* 100 MHz clock, 1 ns rise ? N_max=5 */
    n = emc_max_harmonic_index(100e6, 500e6);
    CHECK(n == 5);
    PASS();
}

/* ======== Trapezoidal Waveform Harmonics ======== */
static void test_trapezoidal_harmonic(void) {
    TEST(trapezoidal_harmonic);
    emc_digital_signal_t *sig = emc_digital_signal_create(10e6, 3.3, 1e-9, 0.5);
    CHECK(sig != NULL);

    /* Fundamental (n=1) of 10 MHz, 50% duty, 3.3V, 1ns rise */
    double mag, phase;
    emc_trapezoidal_harmonic(sig, 1, &mag, &phase);
    CHECK(mag > 0.0);
    /* Fundamental should be approximately 2*3.3*0.5/pi ? 1.05 V */
    CHECK(fabs(mag - 2.1) < 0.5);

    /* 3rd harmonic should be smaller */
    double mag3;
    emc_trapezoidal_harmonic(sig, 3, &mag3, NULL);
    CHECK(mag3 < mag);

    emc_digital_signal_free(sig);
    PASS();
}

static void test_spectral_envelope(void) {
    TEST(spectral_envelope);
    emc_digital_signal_t *sig = emc_digital_signal_create(10e6, 3.3, 1e-9, 0.5);
    CHECK(sig != NULL);

    /* Below first breakpoint: flat */
    double env_1mhz = emc_trapezoidal_spectral_envelope(sig, 1e6);
    double env_10mhz = emc_trapezoidal_spectral_envelope(sig, 10e6);
    CHECK(env_10mhz <= env_1mhz);  /* Envelope should decrease or stay flat */

    /* Above knee frequency: much lower */
    double env_1ghz = emc_trapezoidal_spectral_envelope(sig, 1e9);
    CHECK(env_1ghz < env_10mhz * 0.1);

    emc_digital_signal_free(sig);
    PASS();
}

/* ======== Common Impedance Coupling ======== */
static void test_common_impedance_noise(void) {
    TEST(common_impedance_noise);
    /* 100 mA through 0.1 Ohm ? 10 mV noise */
    double v = emc_common_impedance_noise(0.1, 0.1);
    CHECK(fabs(v - 0.01) < 1e-4);
    /* Zero current ? zero noise */
    v = emc_common_impedance_noise(0.0, 10.0);
    CHECK(fabs(v) < EPS);
    PASS();
}

static void test_ground_loop_current(void) {
    TEST(ground_loop_current);
    /* 100 mV ground difference, 1+1+1 Ohm ? 33.3 mA */
    double i = emc_ground_loop_current(0.1, 1.0, 1.0, 1.0);
    CHECK(fabs(i - 0.0333) < 0.001);
    PASS();
}

/* ======== Antenna Factor ======== */
static void test_antenna_factor(void) {
    TEST(antenna_factor);
    /* 100 MHz, half-wave dipole (G?2.15 dBi) ? AF ? 20*log10(100)-31.92 ? 8.08 dB/m */
    double af = emc_antenna_factor_db(100.0, 2.15);
    CHECK(fabs(af - 8.08) < 0.2);
    /* 1 GHz: AF ? 20*log10(1000)-31.92 ? 28.08 dB/m */
    af = emc_antenna_factor_db(1000.0, 2.15);
    CHECK(fabs(af - 28.08) < 0.3);
    PASS();
}

/* ======== Crosstalk Basics ======== */
static void test_crosstalk_coefficients(void) {
    TEST(crosstalk_coefficients);
    /* K_C = C_m/(C_m+C_g) */
    double kc = emc_capacitive_crosstalk_coeff(1e-12, 9e-12);
    CHECK(fabs(kc - 0.1) < 0.01);
    /* K_L = L_m/L_s */
    double kl = emc_inductive_crosstalk_coeff(1e-9, 10e-9);
    CHECK(fabs(kl - 0.1) < 0.01);
    PASS();
}

static void test_next_fext(void) {
    TEST(next_fext);
    /* K_C=0.1, K_L=0.1, V_source=3.3V ? NEXT = 0.25*0.2*3.3 = 0.165V */
    double vnext = emc_next_voltage(0.1, 0.1, 3.3);
    CHECK(fabs(vnext - 0.165) < 0.01);
    /* FEXT for 10cm trace, tr=1ns, vp=0.15m/ns */
    double vfext = emc_fext_voltage(0.1, 0.1, 3.3, 0.1, 1e-9, 1.5e8);
    CHECK(vfext >= 0.0);  /* K_C=K_L ? FEXT near zero */
    PASS();
}

/* ======== Memory Management ======== */
static void test_spectrum_alloc_free(void) {
    TEST(spectrum_alloc_free);
    emc_emission_spectrum_t *s = emc_spectrum_alloc(100);
    CHECK(s != NULL);
    CHECK(s->num_points == 100);
    CHECK(s->points != NULL);
    emc_spectrum_free(s);
    /* NULL safety */
    emc_spectrum_free(NULL);
    PASS();
}

static void test_digital_signal_create_free(void) {
    TEST(digital_signal_create);
    emc_digital_signal_t *sig = emc_digital_signal_create(100e6, 3.3, 0.5e-9, 0.5);
    CHECK(sig != NULL);
    CHECK(fabs(sig->clock_freq - 100e6) < EPS);
    CHECK(fabs(sig->amplitude - 3.3) < EPS);
    CHECK(fabs(sig->duty_cycle - 0.5) < EPS);
    emc_digital_signal_free(sig);
    PASS();
}

int main(void) {
    printf("=== emc_basics Test Suite ===\n");

    test_db_power_ratio();
    test_db_amplitude_ratio();
    test_dbm_dbuv_conversions();
    test_db_to_linear();
    test_voltage_current_db_units();
    test_field_db_units();
    test_wavelength();
    test_field_region_determination();
    test_wave_impedance_near_field();
    test_bandwidth_from_rise_time();
    test_max_harmonic();
    test_trapezoidal_harmonic();
    test_spectral_envelope();
    test_common_impedance_noise();
    test_ground_loop_current();
    test_antenna_factor();
    test_crosstalk_coefficients();
    test_next_fext();
    test_spectrum_alloc_free();
    test_digital_signal_create_free();

    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}