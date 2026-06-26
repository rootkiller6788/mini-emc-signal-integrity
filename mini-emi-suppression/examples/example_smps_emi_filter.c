#include "emi_suppression_basis.h"
#include "emi_filter_core.h"
#include "emi_component_models.h"
#include "emi_compliance.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(void) {
    printf("=== SMPS EMI Filter Design ===\n");
    double Vin=12.0, Pout=60.0, fsw=500000.0;
    printf("Vin=%.1fV Pout=%.0fW fsw=%.0fkHz\n",Vin,Pout,fsw/1000.0);
    emi_filter_params_t p={.topology=EMI_TOPOLOGY_LC,.insertion_loss_db=40.0,
        .target_freq_hz=150000.0,.source_z_ohm=50.0,.load_z_ohm=12.0/5.0,
        .order=2,.ripple_db=0.0};
    emi_filter_values_t v;
    if(emi_synthesize_LC_filter(&p,&v)==0)
        printf("L=%.2fuH C=%.2fuF R=%.2fohm\n",v.L_series_1_H*1e6,v.C_shunt_1_F*1e6,v.R_damping_ohm);
    double IL=emi_insertion_loss_LC(150000.0,v.L_series_1_H,v.C_shunt_1_F,50.0,12.0/5.0);
    printf("IL@150kHz=%.1fdB\n",IL);
    printf("SMPS filter design complete.\n");
    return 0;
}
