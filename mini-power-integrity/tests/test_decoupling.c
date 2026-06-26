#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <complex.h>
#include <assert.h>
#include "../include/pi_decoupling.h"

#define EPS 1e-9
#define M_PI 3.14159265358979323846

int tests_passed = 0, tests_failed = 0;
#define TEST(name) printf("  TEST: %s ... ", name)
#define PASS() do { printf("PASS\n"); tests_passed++; } while(0)
#define FAIL(m) do { printf("FAIL: %s\n", m); tests_failed++; } while(0)
#define ASSERT_NEAR(a,b,t) if(fabs((a)-(b))>(t))FAIL("value");else PASS()
#define ASSERT_TRUE(c) if(!(c))FAIL("cond");else PASS()

int main(void) {
    printf("=== Decoupling Capacitor Tests ===\n\n");

    /* L1: Capacitor model */
    printf("L1: Capacitor Model Tests\n");
    PiCapacitorModel cap = {10e-6, 0.05, 5e-9, 6.3, 0.5, -2000.0, 0, "ceramic", "0805", 1.0, 0};
    cap.SRF = pi_cap_srf(&cap);

    TEST("SRF computation");
    /* SRF = 1/(2*pi*sqrt(5nH*10uF)) = 712 kHz */
    ASSERT_NEAR(cap.SRF, 711762.0, 1000.0);

    TEST("Impedance at SRF equals ESR");
    {
        double complex Z = pi_cap_impedance(&cap, cap.SRF, 0.0);
        ASSERT_NEAR(cabs(Z), 0.05, 0.01);
    }

    TEST("DC bias derating at 5V");
    {
        double Ceff = pi_cap_effective_capacitance(&cap, 5.0);
        /* 5V/6.3V = 0.79, derating = 1 - 0.5*0.79 = 0.603 */
        ASSERT_NEAR(Ceff, 10e-6 * 0.603, 1e-6);
    }

    TEST("Temperature derating at 85C");
    {
        double Ceff = pi_cap_temperature_derating(&cap, 85.0);
        ASSERT_TRUE(Ceff < cap.C_nominal);
    }

    /* L2: Mounting inductance */
    printf("\nL2: Mounting Inductance Tests\n");
    TEST("End-to-end via mounting L");
    {
        double L = pi_cap_mounting_inductance(2e-3, 1.25e-3, 0.2e-3, 0);
        ASSERT_TRUE(L > 0.0 && L < 10e-9);
    }

    TEST("Via inductance");
    {
        double L = pi_cap_via_inductance(1.6e-3, 0.15e-3);
        ASSERT_TRUE(L > 0.5e-9 && L < 2.0e-9);
    }

    TEST("Total loop inductance");
    {
        double L = pi_cap_total_inductance(&cap, 0.5e-9, 1.0e-9);
        ASSERT_NEAR(L, 5e-9 + 0.5e-9 + 1.0e-9, EPS);
    }

    /* L5: Cap bank */
    printf("\nL5: Capacitor Bank Tests\n");
    TEST("Bank impedance at low frequency");
    {
        PiCapacitorModel caps[3] = {
            {10e-6, 0.05, 5e-9, 6.3, 0.5, -2000, 0, "ceramic", "0805", 1.0, 0},
            {0.1e-6, 0.02, 0.5e-9, 10, 0.3, -1000, 0, "ceramic", "0402", 0.3, 0},
            {100e-6, 0.1, 20e-9, 16, 0.6, -3000, 0, "bulk", "1210", 2.0, 0}
        };
        int cnts[3] = {4, 10, 2};
        PiCapBank bank = {caps, 3, cnts, 0.01, 1e3, 100e6};
        double complex Z = pi_cap_bank_impedance(&bank, 100e3, 3.3);
        ASSERT_TRUE(cabs(Z) < 1.0);
    }

    TEST("Figure of merit");
    {
        double fom = pi_cap_figure_of_merit(&cap);
        ASSERT_TRUE(fom > 0.0);
    }

    TEST("Cap count estimate");
    {
        int n = pi_cap_count_estimate(&cap, 0.01, 3.3);
        ASSERT_TRUE(n > 0);
    }

    printf("\n=== Results: %d passed, %d failed ===\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
