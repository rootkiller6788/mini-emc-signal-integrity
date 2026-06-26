#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <complex.h>
#include <assert.h>
#include "../include/pi_analysis.h"

#define EPS 1e-9

int tests_passed = 0, tests_failed = 0;
#define TEST(n) printf("  TEST: %s ... ", n)
#define PASS() do { printf("PASS\n"); tests_passed++; } while(0)
#define FAIL(m) do { printf("FAIL: %s\n", m); tests_failed++; } while(0)
#define ASSERT_NEAR(a,b,t) if(fabs((a)-(b))>(t))FAIL("value");else PASS()
#define ASSERT_TRUE(c) if(!(c))FAIL("cond");else PASS()

int main(void) {
    printf("=== Analysis Tests ===\n\n");

    /* L3: S-parameter conversion */
    printf("L3: S-Parameter Tests\n");
    TEST("S11 to Z for matched load");
    {
        double complex Z = pi_sparam_s11_to_impedance(0.0, 50.0);
        ASSERT_NEAR(cabs(Z), 50.0, 0.1);
    }

    TEST("S11 to Z for short circuit");
    {
        double complex Z = pi_sparam_s11_to_impedance(-1.0 + 0.0*I, 50.0);
        ASSERT_NEAR(cabs(Z), 0.0, 0.01);
    }

    TEST("Z to S11 round-trip");
    {
        double complex S = pi_impedance_to_sparam_s11(50.0, 50.0);
        ASSERT_NEAR(cabs(S), 0.0, 0.01);
    }

    TEST("S to Z matrix conversion (ideal through)");
    {
        double complex Z11, Z12, Z21, Z22;
        /* Ideal through: S11=S22=0, S21=S12=1, Z0=50 -> Z11=Z22=50 */
        pi_sparam_to_z_matrix(0.0, 0.0, 1.0, 0.0, 50.0,
                              &Z11, &Z12, &Z21, &Z22);
        ASSERT_NEAR(creal(Z11), 50.0, 5.0);
        ASSERT_NEAR(cimag(Z11), 0.0, 5.0);
    }

    TEST("S-parameter cascade");
    {
        double complex S11t, S12t, S21t, S22t;
        pi_sparam_cascade(0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0,
                          &S11t, &S12t, &S21t, &S22t);
        ASSERT_NEAR(cabs(S21t), 1.0, 0.01);
    }

    /* L6: SSN */
    printf("\nL6: SSN Analysis Tests\n");
    TEST("SSN voltage computation");
    {
        PiSSNAnalysis ssn = {32, 0.05, 0.5e-9, 0.5e-9, 0.005, 1.0, 0, 0, 0};
        pi_ssn_analyze(&ssn);
        /* V_SSN = 32 * 0.5nH * 0.05A / 0.5ns = 32 * 0.05 = 1.6V */
        ASSERT_TRUE(ssn.V_ssn_peak > 0.5);
        ASSERT_TRUE(ssn.V_ssn_peak < 5.0);
    }

    /* L6: Eye diagram */
    printf("\nL6: Eye Diagram Tests\n");
    TEST("Eye from supply noise");
    {
        PiEyeMetrics metrics;
        pi_eye_from_supply_noise(1.0, 100e-12, 0.02, 10e9, &metrics);
        ASSERT_TRUE(metrics.eye_height_V > 0.0 && metrics.eye_height_V < 1.0);
        ASSERT_TRUE(metrics.jitter_rms_sec > 0.0);
    }

    /* L5: Decoupling effectiveness */
    printf("\nL5: Effectiveness Tests\n");
    TEST("Effectiveness with all compliant");
    {
        double f[5] = {1e3, 1e4, 1e5, 1e6, 1e7};
        double Z[5] = {0.001, 0.002, 0.003, 0.004, 0.005};
        double eff = pi_decoupling_effectiveness(f, Z, 5, 0.01);
        ASSERT_NEAR(eff, 1.0, EPS);
    }

    TEST("Effectiveness with some violations");
    {
        double f[5] = {1e3, 1e4, 1e5, 1e6, 1e7};
        double Z[5] = {0.001, 0.02, 0.003, 0.015, 0.005};
        double eff = pi_decoupling_effectiveness(f, Z, 5, 0.01);
        ASSERT_NEAR(eff, 0.6, EPS);
    }

    TEST("PDN FOM");
    {
        double fom = pi_pdn_figure_of_merit(100e-6, 5e-9, 0.01);
        ASSERT_TRUE(fom > 0.0);
    }

    /* L5: Peak finding */
    printf("\nL5: Peak Finding Tests\n");
    TEST("Find impedance peaks");
    {
        double f[10] = {1e3,2e3,5e3,1e4,2e4,5e4,1e5,2e5,5e5,1e6};
        double Z[10] = {0.1,0.08,0.15,0.3,0.5,1.0,0.5,0.3,0.15,0.1};
        PiImpedancePeak peaks[5];
        int n = pi_find_impedance_peaks(f, Z, 10, peaks, 5);
        ASSERT_TRUE(n > 0);
        ASSERT_NEAR(peaks[0].frequency, 50000.0, 1000.0);
    }

    printf("\n=== Results: %d passed, %d failed ===\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
