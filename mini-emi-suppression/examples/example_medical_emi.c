#include "emi_suppression_basis.h"
#include "emi_filter_core.h"
#include "emi_component_models.h"
#include "emi_suppression_applications.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(void) {
    printf("=== Medical EMI Filter Design (IEC 60601-1-2) ===\n\n");
    double Vin=230.0, Pout=50.0, max_leak=100.0;
    printf("Specs: 230VAC, 50W, max leakage=%.0fuA (Type BF)\n\n",max_leak);
    double f_line=50.0;
    double C_y_max=(max_leak*1e-6)/(2.0*M_PI*f_line*Vin);
    printf("Maximum Y-cap: %.1f nF (limited by leakage)\n",C_y_max*1e9);
    emi_suppression_system_t sys;
    emi_design_medical_emi_filter(Vin,Pout,max_leak,&sys);
    printf("LC Filter: L=%.2fmH C=%.2fuF\n",
        sys.filter_values.L_series_1_H*1e3,sys.filter_values.C_shunt_1_F*1e6);
    printf("CM Choke: L_cm=%.0fmH SRF=%.1fkHz\n",
        sys.cm_choke.L_cm_H*1e3,sys.cm_choke.SRF_hz/1e3);
    printf("Target IL: %.1fdB@150kHz\n",sys.total_insertion_loss_db);
    printf("\nMedical EMI filter design complete.\n");
    return 0;
}
