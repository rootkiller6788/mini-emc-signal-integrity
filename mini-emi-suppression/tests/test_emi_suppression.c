#include "emi_suppression_basis.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

static int tests_run = 0;
static int tests_passed = 0;
#define TEST(n) do { tests_run++; printf("  TEST %s... ", n); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define FAIL(m) do { printf("FAIL: %s\n", m); } while(0)

int main(void) {
    printf("=== test_emi_suppression ===\n");

    TEST("dBuV to volts"); {
        double V = emi_dBuV_to_volts(120.0);
        assert(fabs(V - 1.0) < 1e-9); PASS();
    }
    TEST("volts to dBuV"); {
        double dbuV = emi_volts_to_dBuV(1.0);
        assert(fabs(dbuV - 120.0) < 0.01); PASS();
    }
    TEST("dBm conversion"); {
        double P = emi_dBm_to_watts(0.0);
        assert(fabs(P - 0.001) < 1e-12); PASS();
    }
    TEST("wavelength"); {
        double lam = emi_wavelength(100000000.0);
        assert(fabs(lam - 2.998) < 0.01); PASS();
    }
    TEST("near field boundary"); {
        double d = emi_near_field_boundary(100000000.0);
        assert(d > 0.0 && d < 1.0); PASS();
    }
    TEST("free space impedance"); {
        double eta = emi_free_space_impedance();
        assert(fabs(eta - 377.0) < 1.0); PASS();
    }
    TEST("skin depth"); {
        double delta = emi_skin_depth(1000000.0, 1.68e-8, 1.0);
        assert(delta > 1e-6 && delta < 1e-3); PASS();
    }
    TEST("dB voltage ratio"); {
        double dB = emi_dB_voltage_ratio(10.0, 1.0);
        assert(fabs(dB - 20.0) < 0.01); PASS();
    }
    TEST("DM/CM current sep"); {
        double Idm, Icm;
        emi_separate_dm_cm_from_currents(1.0, 0.0, &Idm, &Icm);
        assert(fabs(Idm - 0.5) < 1e-9 && fabs(Icm - 0.5) < 1e-9); PASS();
    }
    TEST("DM/CM voltage sep"); {
        double Vdm, Vcm;
        emi_separate_dm_cm_from_voltages(5.0, 5.0, &Vdm, &Vcm);
        assert(fabs(Vdm) < 1e-9 && fabs(Vcm - 5.0) < 1e-9); PASS();
    }
    TEST("capacitive reactance"); {
        double Xc = emi_reactance_capacitor(1000000.0, 100e-9);
        assert(fabs(Xc - 1.59) < 0.1); PASS();
    }
    TEST("inductive reactance"); {
        double Xl = emi_reactance_inductor(1000000.0, 10e-6);
        assert(fabs(Xl - 62.83) < 0.5); PASS();
    }
    TEST("impedance magnitude"); {
        double Z = emi_impedance_magnitude(3.0, 4.0);
        assert(fabs(Z - 5.0) < 1e-9); PASS();
    }
    TEST("parallel impedance"); {
        double Z = emi_impedance_parallel(100.0, 100.0);
        assert(fabs(Z - 50.0) < 1e-9); PASS();
    }
    TEST("self resonant freq"); {
        double SRF = emi_self_resonant_freq(10e-6, 100e-12);
        assert(SRF > 1e6 && SRF < 1e9); PASS();
    }
    TEST("CMRR calculation"); {
        double cmrr = emi_cmrr_dB(100.0, 1.0);
        assert(fabs(cmrr - 40.0) < 0.1); PASS();
    }

    printf("\nResults: %d/%d tests passed\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
