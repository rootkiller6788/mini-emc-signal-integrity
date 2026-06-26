#include "emi_suppression_basis.h"
#include "emi_component_models.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(void) {
    printf("=== Ferrite Bead Selection for USB 2.0 ===\n\n");
    emi_ferrite_bead_t bead = {
        .Z_at_100MHz_ohm = 120.0, .R_dc_ohm = 0.15, .I_rated_A = 0.5,
        .Z_cross_freq_hz = 5000000.0, .L_parasitic_H = 0.3e-6,
        .C_parasitic_F = 0.5e-12, .material = EMI_FERRITE_NI_ZN
    };
    printf("Ferrite bead: Z(100MHz)=%.0f ohm, Rdc=%.3f ohm\n",
           bead.Z_at_100MHz_ohm, bead.R_dc_ohm);
    printf("Material: %s\n", bead.material==EMI_FERRITE_NI_ZN?"Ni-Zn":"Mn-Zn");
    double SRF = emi_ferrite_SRF(&bead);
    printf("SRF: %.1f MHz\n\n", SRF/1e6);

    double freqs[] = {1e6, 10e6, 50e6, 100e6, 240e6, 500e6, 1000e6};
    int n = sizeof(freqs)/sizeof(freqs[0]);
    printf("Impedance vs Frequency:\n");
    for (int i = 0; i < n; i++) {
        double Z = emi_ferrite_impedance_at_freq(&bead, freqs[i]);
        double IL = emi_ferrite_insertion_loss(&bead, freqs[i], 45.0, 45.0);
        printf("  f=%.0f MHz: |Z|=%.1f ohm  IL=%.1f dB\n", freqs[i]/1e6, Z, IL);
    }
    double IL_240 = emi_ferrite_insertion_loss(&bead, 240e6, 50.0, 50.0);
    double IL_target = 6.0;
    printf("\nUSB 2.0 CM noise at 240 MHz: IL=%.1f dB\n", IL_240);
    printf("Target: %.0f dB -> %s\n", IL_target, IL_240>=IL_target?"PASS":"FAIL");
    return 0;
}
