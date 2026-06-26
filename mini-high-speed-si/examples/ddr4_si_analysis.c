/**
 * @file ddr4_si_analysis.c
 * @brief DDR4 Memory Interface Signal Integrity Analysis
 *
 * Demonstrates: transmission line parameters for DDR4 routing,
 *   timing budget analysis, crosstalk estimation.
 *
 * Reference: JEDEC JESD79-4 DDR4 SDRAM Specification
 */
#include "si_core.h"
#include "si_transmission.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    printf("=== DDR4-3200 Signal Integrity Analysis ===

");
    double data_rate_gbps = 3.2;
    double ui_ps = si_unit_interval(data_rate_gbps);
    printf("Data Rate: %.1f Gbps, UI: %.1f ps
", data_rate_gbps, ui_ps);

    #define um (1.0)

    si_tl_geometry_t geom = {
        .type = SI_TL_STRIPLINE,
        .trace_width_um = 100.0 * um,
        .trace_thickness_um = 35.0 * um,
        .dielectric_height_um = 150.0 * um,
        .dielectric_er = 4.0,
        .loss_tangent = 0.015,
        .copper_conductivity = 5.8e7,
        .surface_roughness_um = 2.0,
    };

    si_tl_parameters_t params;
    if (si_tl_parameters_compute(&geom, 1.6e9, &params) == 0) {
        printf("Z0 = %.1f Ohms
", cabs(params.z0));
        printf("Delay = %.3f ns/m
", params.delay_per_meter_ns);
        printf("Loss = %.2f dB/m at 1.6 GHz (Nyquist)
", params.alpha_db_per_m);
    }

    double length_m = 0.0762;
    double il_db = si_insertion_loss(&geom, length_m, 1.6e9);
    printf("Trace length: %.1f mm, IL = %.2f dB
", length_m * 1000, -il_db);

    double tr_ps = 50.0;
    double delay_ns_per_m = params.delay_per_meter_ns;
    double crit_len = si_critical_length(tr_ps, delay_ns_per_m);
    printf("Rise time: %.1f ps, Critical length: %.1f mm
", tr_ps, crit_len * 1000);
    printf("%.1f mm trace is %s long
", length_m * 1000,
           si_is_electrically_long(length_m, delay_ns_per_m, tr_ps) ? "electrically" : "NOT electrically");

    double bw_req = 0.35 / (tr_ps * 1e-12) * 1e-9;
    printf("Required BW: %.2f GHz
", bw_req);

    double z0_target = 40.0;
    double w_um = si_microstrip_width_for_z0(z0_target, 100.0, 35.0, 4.0);
    printf("For Z0=%.0f Ohm microstrip (h=100um): W = %.1f um
", z0_target, w_um);

    printf("
=== Analysis Complete ===
");
    return 0;
}
