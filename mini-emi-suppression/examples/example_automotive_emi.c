#include "emi_suppression_basis.h"
#include "emi_filter_core.h"
#include "emi_component_models.h"
#include "emi_suppression_applications.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(void) {
    printf("=== Automotive EMI Filter Design (CISPR 25) ===\n\n");
    double Vin=24.0, Pout=120.0, fsw=400000.0, tr=30e-9;
    printf("Specs: 24V battery, 120W output, fsw=%.0fkHz\n\n", fsw/1000.0);
    emi_suppression_system_t sys;
    int r = emi_design_automotive_emi_filter(Vin, Pout, fsw, tr, &sys);
    if(r<0){printf("Design failed!\n");return 1;}
    printf("L=%.2fuH C=%.2fuF R=%.2fohm\n",
        sys.filter_values.L_series_1_H*1e6,sys.filter_values.C_shunt_1_F*1e6,
        sys.filter_values.R_damping_ohm);
    printf("CM Choke: L_cm=%.1fmH L_leak=%.1fuH SRF=%.1fMHz\n",
        sys.cm_choke.L_cm_H*1e3,sys.cm_choke.L_leakage_H*1e6,
        sys.cm_choke.SRF_hz/1e6);
    printf("Ferrite: Z@100MHz=%.0fohm\n",sys.ferrite.Z_at_100MHz_ohm);
    printf("Total IL@%.0fkHz=%.1fdB\n",fsw/1000.0,sys.total_insertion_loss_db);
    return 0;
}
