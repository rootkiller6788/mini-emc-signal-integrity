#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <complex.h>
#include <assert.h>
#include "../include/pi_simulation.h"

#define EPS 1e-9
int tp=0,tf=0;
#define T(n) printf("  TEST: %s ... ", n)
#define P() do{printf("PASS\n");tp++;}while(0)
#define F(m) do{printf("FAIL: %s\n",m);tf++;}while(0)
#define AN(a,b,t) if(fabs((a)-(b))>(t))F("val");else P()
#define AT(c) if(!(c))F("cond");else P()

int main(void) {
    printf("=== RLC Simulation Tests ===\n\n");

    printf("L3: Network Construction\n");
    PiRLCNetwork net;
    pi_rlc_network_init(&net);
    T("add node"); { int n=pi_rlc_network_add_node(&net,1); AT(n==0); }
    T("add node 2"); { int n=pi_rlc_network_add_node(&net,2); AT(n==1); }
    T("add resistor"); { int b=pi_rlc_network_add_resistor(&net,0,1,0.01); AT(b>=0); }
    T("add capacitor"); { int b=pi_rlc_network_add_capacitor(&net,1,-1,10e-6); AT(b>=0); }
    T("add voltage source"); { int b=pi_rlc_network_add_voltage_source(&net,0,-1,1.0); AT(b>=0); }

    /* DC Solve */
    printf("\nL5: DC Analysis\n");
    T("DC operating point solve");
    {
        double V_nodes[PI_SIM_MAX_NODES] = {0};
        int ret = pi_rlc_dc_solve(&net, V_nodes, NULL);
        AT(ret == 0);
        AN(V_nodes[0], 1.0, 0.01);
    }

    /* AC Analysis */
    printf("\nL5: AC Analysis\n");
    T("AC admittance matrix build");
    {
        PiNodalAdmittance Ymat;
        int ret = pi_rlc_ac_build_matrix(&net, 1e6, &Ymat);
        AT(ret == 0);
        AT(Ymat.size == net.num_nodes);
    }

    T("AC sweep");
    {
        PiACSweepResult result;
        int ret = pi_rlc_ac_sweep(&net, 0, 1e3, 1e6, 20, &result);
        AT(ret == 0);
        AT(result.num_points == 20);
        AN(result.frequencies[0], 1e3, 1.0);
        AN(result.frequencies[19], 1e6, 1000.0);
        free(result.frequencies); free(result.magnitude); free(result.phase);
    }

    /* State-space */
    printf("\nL3: State-Space Tests\n");
    T("State-space form construction");
    {
        PiStateSpace ss;
        int ret = pi_rlc_state_space_form(&net, &ss);
        AT(ret == 0);
        AT(ss.num_states >= 0);
    }

    /* Stability */
    printf("\nL8: Stability Tests\n");
    T("Stability check on small network");
    {
        double A[PI_SIM_MAX_STATES][PI_SIM_MAX_STATES] = {{-1, 0}, {0, -2}};
        double complex evals[PI_SIM_MAX_STATES];
        pi_rlc_eigenvalues(A, 2, evals);
        AT(creal(evals[0]) < 0.0);
        AT(creal(evals[1]) < 0.0);
    }

    printf("\n=== Results: %d passed, %d failed ===\n", tp, tf);
    return tf > 0 ? 1 : 0;
}
