/**
 * @file test_pdn.c
 * @brief Tests for PDN core model (pi_pdn.h / pi_pdn.c)
 *
 * Tests L1-L6: Target impedance, IR drop, plane capacitance,
 * impedance computation, resonance, and transient response.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <complex.h>
#include <assert.h>
#include "../include/pi_pdn.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EPS 1e-9

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) do { printf("  TEST: %s ... ", name); } while(0)
#define PASS() do { printf("PASS\n"); tests_passed++; } while(0)
#define FAIL(msg) do { printf("FAIL: %s\n", msg); tests_failed++; } while(0)
#define ASSERT_NEAR(a, b, tol) do { \
    if (fabs((a) - (b)) > (tol)) { FAIL("value mismatch"); } else { PASS(); } \
} while(0)
#define ASSERT_TRUE(cond) do { \
    if (!(cond)) { FAIL("condition false"); } else { PASS(); } \
} while(0)

int main(void)
{
    printf("=== PDN Core Tests ===\n\n");

    /* L4: Target Impedance */
    printf("L4: Target Impedance Tests\n");
    TEST("Z_target = (1.0*0.05)/10.0 = 0.005 Ohm");
    ASSERT_NEAR(pi_pdn_target_impedance(1.0, 0.05, 10.0, 1.0), 0.005, EPS);

    TEST("Z_target with safety factor 0.5");
    ASSERT_NEAR(pi_pdn_target_impedance(1.0, 0.05, 10.0, 0.5), 0.0025, EPS);

    TEST("Z_target zero current returns 0");
    ASSERT_NEAR(pi_pdn_target_impedance(1.0, 0.05, 0.0, 1.0), 0.0, EPS);

    TEST("Z_target vs frequency below break");
    ASSERT_NEAR(pi_pdn_target_impedance_vs_freq(0.01, 1e6, 10e6), 0.01, EPS);

    TEST("Z_target vs frequency above break");
    {
        double Z = pi_pdn_target_impedance_vs_freq(0.01, 20e6, 10e6);
        ASSERT_NEAR(Z, 0.02, EPS);
    }

    /* L2: Plane Capacitance */
    printf("\nL2: Plane Capacitance Tests\n");
    TEST("Plane cap: 100x100mm FR4 0.2mm");
    {
        PiPlaneModel plane = {0.01, 0.0002, 4.5, 0, 0, 0, 0.02};
        pi_pdn_plane_capacitance_compute(&plane);
        /* C = 8.854e-12 * 4.5 * 0.01 / 0.0002 = 1.99e-9 F = 1.99 nF */
        ASSERT_NEAR(plane.C_plane, 1.99e-9, 1e-10);
    }

    /* L4: IR Drop */
    printf("\nL4: IR Drop Tests\n");
    TEST("IR drop: 1 oz Cu plane, 100x100mm, 10A at 25C");
    {
        PiPlaneModel plane = {0.01, 35e-6, 4.5, 0, 0, 0, 0.02};
        double R = pi_pdn_plane_dc_resistance(&plane, 25.0);
        /* Sheet resistance of 1 oz Cu ~ 0.5 mOhm/sq */
        ASSERT_NEAR(R, 0.00049, 0.0001);
        double V_drop = pi_pdn_ir_drop(&plane, 10.0, 25.0);
        ASSERT_NEAR(V_drop, 10.0 * 0.00049, 0.01);
    }

    /* L3: Complex Impedance */
    printf("\nL3: Impedance Computation Tests\n");
    TEST("RLC series Z at DC");
    {
        double complex Z = pi_pdn_rlc_series_impedance(0.01, 1e-9, 1e-6, 0.0);
        ASSERT_NEAR(creal(Z), 1e12, 1e10); /* Capacitor open at DC */
    }

    TEST("RLC series Z at resonance");
    {
        /* R=0.01, L=1nH, C=1uF -> f_res = 1/(2*pi*sqrt(1e-9*1e-6)) = 5.03 MHz */
        double f_res = pi_pdn_series_resonance(1e-9, 1e-6);
        double complex Z = pi_pdn_rlc_series_impedance(0.01, 1e-9, 1e-6, f_res);
        /* At resonance: Z = R */
        ASSERT_NEAR(cabs(Z), 0.01, 0.001);
        ASSERT_NEAR(cimag(Z), 0.0, 0.001);
    }

    TEST("RLC parallel Z at resonance");
    {
        double f_res = pi_pdn_series_resonance(1e-9, 1e-6);
        double complex Z = pi_pdn_rlc_parallel_impedance(100.0, 1e-9, 1e-6, f_res);
        /* At parallel resonance: |Z| = R */
        ASSERT_NEAR(cabs(Z), 100.0, 1.0);
    }

    /* L4: Resonance */
    printf("\nL4: Resonance Tests\n");
    TEST("Series resonance frequency");
    {
        double f = pi_pdn_series_resonance(1e-9, 1e-6);
        ASSERT_NEAR(f, 5.032921e6, 1e3);
    }

    TEST("Q factor series");
    {
        double Q = pi_pdn_q_factor_series(0.01, 1e-9, 1e-6);
        ASSERT_NEAR(Q, 3.162, 0.01);
    }

    TEST("Damping factor");
    {
        double zeta = pi_pdn_damping_factor(0.01, 1e-9, 1e-6);
        /* zeta = (0.01/2) * sqrt(1e-6/1e-9) = 0.005 * 31.62 = 0.158 */
        ASSERT_NEAR(zeta, 0.158, 0.01);
    }

    /* L2: Anti-resonance */
    printf("\nL2: Anti-Resonance Tests\n");
    TEST("Anti-resonance between bulk and ceramic caps");
    {
        double f_anti, Z_peak;
        /* Bulk: 10uF, ESR=50m, ESL=5nH */
        /* Ceramic: 0.1uF, ESR=10m, ESL=0.5nH */
        pi_pdn_anti_resonance(0.05, 5e-9, 10e-6,
                              0.01, 0.5e-9, 0.1e-6,
                              &f_anti, &Z_peak);
        /* f_anti = 1/(2*pi*sqrt(5nH * 0.1uF)) = 7.12 MHz */
        ASSERT_NEAR(f_anti, 7.117e6, 1e5);
        /* Z_peak should be an amplified impedance */
        ASSERT_TRUE(Z_peak > 0.06);
    }

    /* L6: Step Response */
    printf("\nL6: Step Response Tests\n");
    TEST("Overshoot for underdamped system");
    {
        double overshoot = pi_pdn_overshoot_percent(0.01, 1e-9, 1e-6);
        /* zeta ~ 0.158: overshoot ~ 60% */
        ASSERT_TRUE(overshoot > 50.0 && overshoot < 70.0);
    }

    TEST("No overshoot for overdamped system");
    {
        double overshoot = pi_pdn_overshoot_percent(10.0, 1e-9, 1e-6);
        ASSERT_NEAR(overshoot, 0.0, EPS);
    }

    TEST("Settling time for underdamped system");
    {
        double ts = pi_pdn_settling_time(0.01, 1e-9, 1e-6);
        /* ts = 4/(zeta*omega0) = 4/(0.158*1e7) = 2.53 us */
        ASSERT_TRUE(ts > 1e-7 && ts < 1e-3);
    }

    /* L2: PDN model */
    printf("\nL2: PDN Model Tests\n");
    TEST("Multi-stage PDN impedance");
    {
        PiPDNModel pdn;
        pdn.num_stages = 3;
        pdn.stages[0] = (PiPDNStage){0.001, 100e-9, 1000e-6, 1, 1e3, "VRM"};
        pdn.stages[1] = (PiPDNStage){0.01, 5e-9, 22e-6, 1e3, 1e6, "Bulk"};
        pdn.stages[2] = (PiPDNStage){0.02, 0.5e-9, 0.1e-6, 1e6, 100e6, "Ceramic"};
        pdn.V_supply = 1.0;
        pdn.V_tolerance = 0.05;
        pdn.Z_target = 0.005;
        pdn.I_transient = 10.0;
        pdn.f_max = 100e6;

        double complex Z = pi_pdn_impedance_at_freq(&pdn, 1e6);
        ASSERT_TRUE(cabs(Z) > 0.0 && cabs(Z) < 1.0);
    }

    TEST("Impedance profile generation");
    {
        PiPDNModel pdn;
        pdn.num_stages = 2;
        pdn.stages[0] = (PiPDNStage){0.01, 1e-9, 10e-6, 100, 10e6, "Stage1"};
        pdn.stages[1] = (PiPDNStage){0.02, 0.2e-9, 0.1e-6, 1e6, 500e6, "Stage2"};
        pdn.Z_target = 0.1;

        PiPDNProfilePoint profile[100];
        pi_pdn_impedance_profile(&pdn, 1e3, 100e6, 100, profile);

        ASSERT_NEAR(profile[0].frequency, 1e3, 1.0);
        ASSERT_NEAR(profile[99].frequency, 100e6, 1e6);
        ASSERT_TRUE(profile[0].Z_magnitude > 0.0);
    }

    /* L2: Voltage ripple */
    printf("\nL2: Voltage Ripple Tests\n");
    TEST("Voltage ripple at clock frequency");
    {
        PiPDNModel pdn;
        pdn.num_stages = 2;
        pdn.stages[0] = (PiPDNStage){0.01, 1e-9, 10e-6, 100, 10e6, "Stage1"};
        pdn.stages[1] = (PiPDNStage){0.02, 0.2e-9, 0.1e-6, 1e6, 500e6, "Stage2"};

        double Vripple = pi_pdn_voltage_ripple(&pdn, 2.0, 100e6, 0.5);
        printf("Vripple=%.6f V ", Vripple); ASSERT_TRUE(Vripple >= 0.0);
    }

    /* Spread inductance */
    printf("\nL2: Spreading Inductance Tests\n");
    TEST("Spreading inductance computation");
    {
        PiPlaneModel plane = {0.01, 0.0002, 4.5, 0, 0, 0, 0.02};
        double L = pi_pdn_spreading_inductance(&plane, 0.15e-3, 2.0e-3);
        ASSERT_TRUE(L > 0.0 && L < 1e-6);
    }

    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
