/**
 * @file test_si_core.c
 * @brief Comprehensive tests for SI core functions
 */
#include "si_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include <complex.h>

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  TEST: %s ... ", #name); } while(0)
#define PASS() do { printf("PASS\n"); tests_passed++; } while(0)

int main(void) {
    printf("=== SI Core Test Suite ===\n\n");

    TEST(dielectric_lookup);
    {
        const si_dielectric_t *mat = si_dielectric_lookup(SI_MAT_FR4_STANDARD);
        assert(mat != NULL);
        assert(fabs(mat->epsilon_r - 4.30) < 0.01);
        PASS();
    }

    TEST(conductor_lookup);
    {
        const si_conductor_t *cu = si_conductor_lookup(SI_CONDUCTOR_COPPER);
        assert(cu != NULL);
        assert(fabs(cu->conductivity_s_per_m - 5.80e7) < 1e6);
        PASS();
    }

    TEST(skin_depth_1ghz);
    {
        const si_conductor_t *cu = si_conductor_lookup(SI_CONDUCTOR_COPPER);
        double d = si_skin_depth(cu, 1.0e9);
        assert(d > 1.8e-6 && d < 2.5e-6);
        PASS();
    }

    TEST(bandwidth_from_risetime);
    {
        double bw = si_bandwidth_from_rise_time(100.0);
        assert(fabs(bw - 3.5) < 0.1);
        PASS();
    }

    TEST(knee_frequency);
    {
        double fk = si_knee_frequency(100.0);
        assert(fabs(fk - 5.0) < 0.2);
        PASS();
    }

    TEST(q_function_properties);
    {
        assert(fabs(si_q_function(0.0) - 0.5) < 0.001);
        assert(si_q_function(7.0) < 1e-10);
        double q2 = si_q_function(2.0);
        double qn2 = si_q_function(-2.0);
        assert(fabs(q2 + qn2 - 1.0) < 0.001);
        PASS();
    }

    TEST(inverse_q_roundtrip);
    {
        double x = 4.0;
        double qx = si_q_function(x);
        double xb = si_q_inverse(qx);
        assert(fabs(xb - x) < 0.5);  /* Q-inv approximation tolerance */
        PASS();
    }

    TEST(ber_snr_relation);
    {
        /* BER at 0 dB SNR: Q(sqrt(2)) ~ 0.079 */
        double ber0 = si_ber_from_snr(0.0);
        assert(ber0 > 0.05 && ber0 < 0.10);
        /* SNR for BER=1e-12: ~13.5 dB */
        double snr12 = si_snr_from_ber(1e-12);
        assert(snr12 > 13.0 && snr12 < 15.0);
        PASS();
    }

    TEST(thermal_noise);
    {
        double pn = si_thermal_noise_power(290.0, 1.0e6);
        assert(pn > 3.9e-15 && pn < 4.1e-15);
        double vn = si_noise_voltage_rms(290.0, 1.0e6, 50.0);
        assert(vn > 0.5e-6 && vn < 1.5e-6);
        PASS();
    }

    TEST(reflection_coefficient);
    {
        double complex gm = si_reflection_coefficient(50.0, 0.0, 50.0);
        assert(cabs(gm) < 1e-9);
        double complex go = si_reflection_coefficient(1e12, 0.0, 50.0);
        assert(fabs(creal(go) - 1.0) < 0.001);
        double complex gs = si_reflection_coefficient(0.001, 0.0, 50.0);
        assert(fabs(creal(gs) + 1.0) < 0.01);
        PASS();
    }

    TEST(vswr_and_return_loss);
    {
        assert(fabs(si_vswr_from_gamma(0.0) - 1.0) < 0.001);
        assert(fabs(si_vswr_from_gamma(0.333) - 2.0) < 0.02);
        assert(fabs(si_return_loss_from_gamma(0.1) - 20.0) < 0.1);
        PASS();
    }

    TEST(power_delivered);
    {
        double complex gamma = 0.5 + 0.0*I;
        double pd = si_delivered_power(gamma, 1.0);
        assert(fabs(pd - 0.75) < 0.01);
        PASS();
    }

    TEST(termination_networks);
    {
        assert(fabs(si_series_termination_resistor(50.0, 20.0) - 30.0) < 0.01);
        double r1, r2;
        si_thevenin_termination(50.0, 3.3, 1.5, &r1, &r2);
        assert(fabs(r1 - 110.0) < 1.0);
        double zth, vth;
        si_thevenin_equivalent(100.0, 100.0, 3.3, &zth, &vth);
        assert(fabs(zth - 50.0) < 0.1);
        assert(fabs(vth - 1.65) < 0.01);
        PASS();
    }

    TEST(jitter_budget);
    {
        double ui = si_unit_interval(10.0);
        assert(fabs(ui - 100.0) < 0.1);
        double tj = si_tj_at_ber(1.0, 10.0, 1e-12);
        assert(tj > 20.0 && tj < 30.0);
        double ew = si_eye_width(100.0, 30.0);
        assert(fabs(ew - 70.0) < 0.1);
        double ew_closed = si_eye_width(50.0, 60.0);
        assert(fabs(ew_closed - 0.0) < 0.001);
        PASS();
    }

    TEST(electrically_long);
    {
        /* 0.5m at 5ns/m: delay=2.5ns. tr=10ps: tr/6=1.67ns < 2.5ns -> IS long */
        assert(si_is_electrically_long(0.5, 5.0, 10.0) == 1);
        /* 0.5m, tr=20ps: tr/6=3.33ns > 2.5ns -> NOT long */
        assert(si_is_electrically_long(0.5, 5.0, 100.0) == 0);
        PASS();
    }

    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
