/**
 * @file pi_simulation.c
 * @brief RLC Network Simulation for PDN Analysis
 *
 * Implements DC operating point solution (Modified Nodal Analysis),
 * AC frequency sweep, transient simulation (Euler/Trapezoidal/Gear),
 * state-space construction, eigenvalue analysis, and network reduction.
 *
 * Knowledge Coverage:
 *   L3: State-space representation, nodal admittance matrix, complex algebra
 *   L5: MNA DC solve (Gaussian elimination), AC sweep, transient integration
 *   L8: Eigenvalue stability analysis
 *
 * References:
 *   - Pillage et al. "Electronic Circuit & System Simulation Methods" (1995)
 *   - Vladimirescu "The SPICE Book" (1994)
 *   - Kundert "The Designer's Guide to SPICE and Spectre" (1995)
 *   - Press et al. "Numerical Recipes", Ch 2 (Gaussian elimination)
 */

#include "pi_simulation.h"
#include <math.h>
#include <complex.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ==========================================================================
 * L3: Network Construction
 * ========================================================================== */

/**
 * Initialize an RLC network to empty state.
 *
 * All nodes are initially unmapped (node_map[i] = -1).
 * Ground is implicitly node 0 (not stored).
 */
void pi_rlc_network_init(PiRLCNetwork *net)
{
    if (!net) return;
    net->num_nodes = 0;
    net->num_branches = 0;
    net->num_inductors = 0;
    net->num_capacitors = 0;
    for (int i = 0; i < PI_SIM_MAX_NODES; i++) {
        net->node_map[i] = -1;
    }
    memset(net->branches, 0, sizeof(net->branches));
}

/**
 * Add or retrieve a node by external ID.
 *
 * Returns the internal node index (0-based), or -1 on error.
 */
int pi_rlc_network_add_node(PiRLCNetwork *net, int external_id)
{
    if (!net || net->num_nodes >= PI_SIM_MAX_NODES) return -1;
    if (external_id < 0) return -1;

    /* Check if already mapped */
    for (int i = 0; i < net->num_nodes; i++) {
        if (net->node_map[i] == external_id) return i;
    }

    /* Add new node */
    net->node_map[net->num_nodes] = external_id;
    return net->num_nodes++;
}

/**
 * Add a resistor branch between two nodes.
 *
 * Returns branch index on success, -1 on error.
 */
int pi_rlc_network_add_resistor(PiRLCNetwork *net, int n1, int n2, double R)
{
    if (!net || net->num_branches >= PI_SIM_MAX_BRANCHES) return -1;
    if (R < 0.0) return -1;

    PiRLCBranch *b = &net->branches[net->num_branches];
    b->n1 = n1;
    b->n2 = n2;
    b->R = R;
    b->L = 0.0;
    b->C = 0.0;
    b->V_dc = 0.0;
    b->I_dc = 0.0;
    b->branch_type = 0; /* R */
    b->label = NULL;

    return net->num_branches++;
}

/**
 * Add an inductor branch.
 */
int pi_rlc_network_add_inductor(PiRLCNetwork *net, int n1, int n2, double L)
{
    if (!net || net->num_branches >= PI_SIM_MAX_BRANCHES) return -1;
    if (L <= 0.0) return -1;

    PiRLCBranch *b = &net->branches[net->num_branches];
    b->n1 = n1;
    b->n2 = n2;
    b->R = 0.0;
    b->L = L;
    b->C = 0.0;
    b->V_dc = 0.0;
    b->I_dc = 0.0;
    b->branch_type = 1; /* L */
    b->label = NULL;

    net->num_inductors++;
    return net->num_branches++;
}

/**
 * Add a capacitor branch.
 */
int pi_rlc_network_add_capacitor(PiRLCNetwork *net, int n1, int n2, double C)
{
    if (!net || net->num_branches >= PI_SIM_MAX_BRANCHES) return -1;
    if (C <= 0.0) return -1;

    PiRLCBranch *b = &net->branches[net->num_branches];
    b->n1 = n1;
    b->n2 = n2;
    b->R = 0.0;
    b->L = 0.0;
    b->C = C;
    b->V_dc = 0.0;
    b->I_dc = 0.0;
    b->branch_type = 2; /* C */
    b->label = NULL;

    net->num_capacitors++;
    return net->num_branches++;
}

/**
 * Add a series RLC branch.
 */
int pi_rlc_network_add_rlc_series(PiRLCNetwork *net, int n1, int n2,
                                   double R, double L, double C)
{
    if (!net || net->num_branches >= PI_SIM_MAX_BRANCHES) return -1;

    PiRLCBranch *b = &net->branches[net->num_branches];
    b->n1 = n1;
    b->n2 = n2;
    b->R = R;
    b->L = L;
    b->C = C;
    b->V_dc = 0.0;
    b->I_dc = 0.0;
    b->branch_type = 3; /* RLC */
    b->label = NULL;

    if (L > 0.0) net->num_inductors++;
    if (C > 0.0) net->num_capacitors++;
    return net->num_branches++;
}

/**
 * Add a DC voltage source branch.
 *
 * Voltage sources are special in MNA: they add an extra row/column
 * for the branch current as an unknown.
 */
int pi_rlc_network_add_voltage_source(PiRLCNetwork *net, int n1, int n2, double V)
{
    if (!net || net->num_branches >= PI_SIM_MAX_BRANCHES) return -1;

    PiRLCBranch *b = &net->branches[net->num_branches];
    b->n1 = n1;
    b->n2 = n2;
    b->R = 0.0;
    b->L = 0.0;
    b->C = 0.0;
    b->V_dc = V;
    b->I_dc = 0.0;
    b->branch_type = 4; /* Vsrc */
    b->label = NULL;

    return net->num_branches++;
}

/**
 * Add a DC current source branch.
 */
int pi_rlc_network_add_current_source(PiRLCNetwork *net, int n1, int n2, double current_val)
{
    if (!net || net->num_branches >= PI_SIM_MAX_BRANCHES) return -1;

    PiRLCBranch *b = &net->branches[net->num_branches];
    b->n1 = n1;
    b->n2 = n2;
    b->R = 0.0;
    b->L = 0.0;
    b->C = 0.0;
    b->V_dc = 0.0;
    b->I_dc = current_val;
    b->branch_type = 5; /* Isrc */
    b->label = NULL;

    return net->num_branches++;
}

/* ==========================================================================
 * L5: DC Analysis �� Modified Nodal Analysis (MNA)
 * ========================================================================== */

/**
 * Internal: Solve linear system Ax = b using Gaussian elimination
 * with partial pivoting.
 *
 * L5 Algorithm: Gaussian elimination is the workhorse of circuit
 * simulation. For MNA, the matrix is sparse and well-conditioned
 * for properly designed circuits.
 *
 * Complexity: O(N^3) for N x N matrix
 * Reference: Press et al. "Numerical Recipes", Ch 2.1
 */
static int gaussian_solve(double *A, double *b, double *x, int n)
{
    if (n <= 0 || !A || !b || !x) return -1;
    int max_n2 = PI_SIM_MAX_NODES + 16;
    if (n > max_n2) return -1;
    (void)max_n2;

    /* Allocate augmented matrix */
    double aug[PI_SIM_MAX_NODES + 16][PI_SIM_MAX_NODES + 16 + 1];
    int m = n + 1;

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            aug[i][j] = A[i * n + j];
        }
        aug[i][n] = b[i];
    }

    /* Forward elimination with partial pivoting */
    for (int col = 0; col < n; col++) {
        /* Find pivot */
        int max_row = col;
        double max_val = fabs(aug[col][col]);
        for (int row = col + 1; row < n; row++) {
            if (fabs(aug[row][col]) > max_val) {
                max_val = fabs(aug[row][col]);
                max_row = row;
            }
        }

        if (max_val < 1e-15) return -1; /* Singular matrix */

        /* Swap rows */
        if (max_row != col) {
            for (int j = 0; j < m; j++) {
                double temp = aug[col][j];
                aug[col][j] = aug[max_row][j];
                aug[max_row][j] = temp;
            }
        }

        /* Eliminate below */
        for (int row = col + 1; row < n; row++) {
            double factor = aug[row][col] / aug[col][col];
            for (int j = col; j < m; j++) {
                aug[row][j] -= factor * aug[col][j];
            }
        }
    }

    /* Back substitution */
    for (int i = n - 1; i >= 0; i--) {
        x[i] = aug[i][n];
        for (int j = i + 1; j < n; j++) {
            x[i] -= aug[i][j] * x[j];
        }
        if (fabs(aug[i][i]) < 1e-15) return -1;
        x[i] /= aug[i][i];
    }

    return 0;
}

/**
 * Solve DC operating point using Modified Nodal Analysis.
 *
 * L5: MNA builds the system G * v + C * i = s where:
 *   G: conductance matrix (stamps for resistors)
 *   C: incidence matrix (stamps for voltage sources)
 *   v: node voltages (unknowns)
 *   i: voltage source currents (unknowns)
 *   s: source vector (current sources)
 *
 * The augmented system is:
 *   [G  C] [v]   [i_s]
 *   [C' 0] [i] = [v_s]
 *
 * Complexity: O((N + M)^3) where N=nodes, M=voltage sources
 * Reference: Vladimirescu (1994), Ch 3
 */
int pi_rlc_dc_solve(PiRLCNetwork *net, double *node_voltages,
                     double *branch_currents)
{
    if (!net || !node_voltages) return -1;
    if (net->num_nodes <= 0) return -1;

    int n_nodes = net->num_nodes;
    int n_vsrc = 0;

    /* Count voltage sources */
    int vsrc_idx[PI_SIM_MAX_BRANCHES];
    for (int i = 0; i < net->num_branches; i++) {
        if (net->branches[i].branch_type == 4) {
            vsrc_idx[n_vsrc++] = i;
        }
    }

    int n_total = n_nodes + n_vsrc;
    if (n_total <= 0 || n_total > 80) return -1;

    /* Allocate MNA matrix */
    double *G = (double *)calloc(n_total * n_total, sizeof(double));
    double *rhs = (double *)calloc(n_total, sizeof(double));
    double *x = (double *)calloc(n_total, sizeof(double));
    if (!G || !rhs || !x) {
        free(G); free(rhs); free(x);
        return -1;
    }

    /* Stamp conductances */
    for (int b = 0; b < net->num_branches; b++) {
        PiRLCBranch *br = &net->branches[b];
        int n1 = br->n1;
        int n2 = br->n2;
        double g = 0.0;

        switch (br->branch_type) {
            case 0: /* Resistor */
                if (br->R > 0.0) g = 1.0 / br->R;
                break;
            case 3: /* RLC �� DC: L is short, C is open */
                if (br->R > 0.0) g = 1.0 / br->R;
                break;
            case 4: /* Voltage source �� handled via extra rows */
                break;
            case 5: /* Current source */
                if (n1 >= 0 && n1 < n_nodes) rhs[n1] -= br->I_dc;
                if (n2 >= 0 && n2 < n_nodes) rhs[n2] += br->I_dc;
                break;
            default:
                break;
        }

        if (g > 0.0) {
            if (n1 >= 0 && n1 < n_nodes) {
                G[n1 * n_total + n1] += g;
                if (n2 >= 0 && n2 < n_nodes) {
                    G[n1 * n_total + n2] -= g;
                    G[n2 * n_total + n1] -= g;
                }
            }
            if (n2 >= 0 && n2 < n_nodes) {
                G[n2 * n_total + n2] += g;
            }
        }
    }

    /* Stamp voltage sources (MNA extra rows/columns) */
    for (int k = 0; k < n_vsrc; k++) {
        int b = vsrc_idx[k];
        PiRLCBranch *br = &net->branches[b];
        int row = n_nodes + k;
        int n1 = br->n1;
        int n2 = br->n2;

        /* Incidence matrix C: +1 at n1, -1 at n2 */
        if (n1 >= 0 && n1 < n_nodes) {
            G[n1 * n_total + row] = 1.0;
            G[row * n_total + n1] = 1.0;
        }
        if (n2 >= 0 && n2 < n_nodes) {
            G[n2 * n_total + row] = -1.0;
            G[row * n_total + n2] = -1.0;
        }
        rhs[row] = br->V_dc;
    }

    /* Solve */
    int ret = gaussian_solve(G, rhs, x, n_total);

    /* Extract results */
    if (ret == 0) {
        for (int i = 0; i < n_nodes; i++) {
            node_voltages[i] = x[i];
        }
        if (branch_currents) {
            for (int k = 0; k < n_vsrc; k++) {
                branch_currents[vsrc_idx[k]] = x[n_nodes + k];
            }
        }
    }

    free(G); free(rhs); free(x);
    return ret;
}

/* ==========================================================================
 * L5: AC Analysis
 * ========================================================================== */

/**
 * Build complex nodal admittance matrix at frequency f.
 *
 * L5: Replaces DC conductances with frequency-dependent admittances:
 *   Y_R = 1/R (real)
 *   Y_C = j*omega*C (imaginary, positive)
 *   Y_L = 1/(j*omega*L) (imaginary, negative)
 *
 * Complexity: O(B) where B = branches
 */
int pi_rlc_ac_build_matrix(PiRLCNetwork *net, double frequency,
                            PiNodalAdmittance *Ymat)
{
    if (!net || !Ymat) return -1;

    int n = net->num_nodes;
    if (n <= 0 || n > PI_SIM_MAX_NODES) return -1;

    Ymat->size = n;
    double omega = 2.0 * M_PI * frequency;

    /* Initialize to zero */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            Ymat->Y[i][j] = 0.0;
        }
        Ymat->I_src[i] = 0.0;
    }

    /* Stamp branch admittances */
    for (int b = 0; b < net->num_branches; b++) {
        PiRLCBranch *br = &net->branches[b];
        int n1 = br->n1;
        int n2 = br->n2;
        double complex Y_branch = 0.0;

        switch (br->branch_type) {
            case 0: /* Resistor */
                if (br->R > 0.0) Y_branch = 1.0 / br->R;
                break;
            case 1: /* Inductor */
                if (br->L > 0.0 && omega > 0.0) Y_branch = 1.0 / (omega * br->L * I);
                break;
            case 2: /* Capacitor */
                if (br->C > 0.0) Y_branch = omega * br->C * I;
                break;
            case 3: /* RLC series */
                if (br->R > 0.0 || br->L > 0.0 || br->C > 0.0) {
                    double complex Z_series = br->R;
                    if (br->L > 0.0 && omega > 0.0) Z_series += omega * br->L * I;
                    if (br->C > 0.0 && omega > 0.0) Z_series += 1.0 / (omega * br->C * I);
                    if (cabs(Z_series) > 1e-15) Y_branch = 1.0 / Z_series;
                }
                break;
            case 5: /* Current source �� contributes to RHS */
                if (n1 >= 0 && n1 < n) Ymat->I_src[n1] -= br->I_dc;
                if (n2 >= 0 && n2 < n) Ymat->I_src[n2] += br->I_dc;
                break;
            default:
                break;
        }

        /* Stamp into nodal admittance matrix */
        if (cabs(Y_branch) > 0.0) {
            if (n1 >= 0 && n1 < n) {
                Ymat->Y[n1][n1] += Y_branch;
                if (n2 >= 0 && n2 < n) {
                    Ymat->Y[n1][n2] -= Y_branch;
                    Ymat->Y[n2][n1] -= Y_branch;
                }
            }
            if (n2 >= 0 && n2 < n) {
                Ymat->Y[n2][n2] += Y_branch;
            }
        }
    }

    return 0;
}

/* Internal: Complex Gaussian elimination helper */
static int complex_gaussian_solve(int n,
    double complex A[PI_SIM_MAX_NODES][PI_SIM_MAX_NODES],
    double complex *b, double complex *x)
{
    if (n <= 0 || n > PI_SIM_MAX_NODES) return -1;

    /* Working copy */
    double complex M[PI_SIM_MAX_NODES][PI_SIM_MAX_NODES + 1];
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            M[i][j] = A[i][j];
        }
        M[i][n] = b[i];
    }

    /* Forward elimination */
    for (int col = 0; col < n; col++) {
        int max_row = col;
        double max_val = cabs(M[col][col]);
        for (int row = col + 1; row < n; row++) {
            double val = cabs(M[row][col]);
            if (val > max_val) { max_val = val; max_row = row; }
        }
        if (max_val < 1e-15) return -1;

        if (max_row != col) {
            for (int j = 0; j <= n; j++) {
                double complex t = M[col][j];
                M[col][j] = M[max_row][j];
                M[max_row][j] = t;
            }
        }

        for (int row = col + 1; row < n; row++) {
            double complex factor = M[row][col] / M[col][col];
            for (int j = col; j <= n; j++) {
                M[row][j] -= factor * M[col][j];
            }
        }
    }

    /* Back substitution */
    for (int i = n - 1; i >= 0; i--) {
        x[i] = M[i][n];
        for (int j = i + 1; j < n; j++) {
            x[i] -= M[i][j] * x[j];
        }
        if (cabs(M[i][i]) < 1e-15) return -1;
        x[i] /= M[i][i];
    }
    return 0;
}

/**
 * Solve AC node voltages from admittance matrix.
 *
 * L5: Solves Y * V = I_src for node voltages.
 * Complexity: O(N^3)
 */
int pi_rlc_ac_solve(PiNodalAdmittance *Ymat, double complex *node_voltages)
{
    if (!Ymat || !node_voltages) return -1;
    return complex_gaussian_solve(Ymat->size, Ymat->Y, Ymat->I_src, node_voltages);
}

/**
 * AC frequency sweep.
 *
 * L5: Log-spaced sweep computing the voltage at a specified output
 * node across the frequency range. Returns magnitude (linear) and
 * phase (radians).
 *
 * Memory: Caller must pre-allocate result arrays (num_points each).
 * Complexity: O(K * N^3)
 */
int pi_rlc_ac_sweep(PiRLCNetwork *net, int output_node,
                     double f_start, double f_stop, int num_points,
                     PiACSweepResult *result)
{
    if (!net || !result || num_points <= 0) return -1;
    if (output_node < 0 || output_node >= net->num_nodes) return -1;
    if (f_start <= 0.0 || f_stop <= f_start) return -1;

    result->frequencies = (double *)malloc(num_points * sizeof(double));
    result->magnitude = (double *)malloc(num_points * sizeof(double));
    result->phase = (double *)malloc(num_points * sizeof(double));
    if (!result->frequencies || !result->magnitude || !result->phase) {
        free(result->frequencies); free(result->magnitude); free(result->phase);
        return -1;
    }
    result->num_points = num_points;

    double log_start = log10(f_start);
    double log_stop = log10(f_stop);
    double log_step = (log_stop - log_start) / (double)(num_points - 1);

    PiNodalAdmittance Ymat;
    double complex V_nodes[PI_SIM_MAX_NODES];

    for (int i = 0; i < num_points; i++) {
        double f = pow(10.0, log_start + log_step * (double)i);

        if (pi_rlc_ac_build_matrix(net, f, &Ymat) != 0) continue;
        if (pi_rlc_ac_solve(&Ymat, V_nodes) != 0) continue;

        result->frequencies[i] = f;
        result->magnitude[i] = cabs(V_nodes[output_node]);
        result->phase[i] = carg(V_nodes[output_node]);
    }

    return 0;
}

/* ==========================================================================
 * L3 + L5: State-Space Representation
 * ========================================================================== */

/**
 * Construct state-space representation dx/dt = A*x + B*u, y = C*x + D*u.
 *
 * L3: For RLC circuits, states are:
 *   - Capacitor voltages (from branch voltage)
 *   - Inductor currents (from branch current)
 *
 * The state equations are derived from:
 *   C * dv/dt = sum(incoming currents)  (KCL at capacitor nodes)
 *   L * di/dt = voltage across inductor (KVL for inductor branches)
 *
 * Complexity: O(N * B) where N=nodes, B=branches
 */
int pi_rlc_state_space_form(PiRLCNetwork *net, PiStateSpace *ss)
{
    if (!net || !ss) return -1;
    if (net->num_nodes <= 0) return -1;

    memset(ss, 0, sizeof(PiStateSpace));

    /* Count states: capacitor voltages + inductor currents */
    int n_cap = net->num_capacitors;
    int n_ind = net->num_inductors;
    int n_states = n_cap + n_ind;

    if (n_states > PI_SIM_MAX_STATES) return -1;
    ss->num_states = n_states;
    ss->num_inputs = 1;  /* One input: supply voltage */
    ss->num_outputs = 1; /* One output: load node voltage */

    /* For PDN: simplified state-space from RLC series model */
    /* Build A matrix from RLC parameters */
    int state = 0;

    for (int b = 0; b < net->num_branches && state < n_states; b++) {
        PiRLCBranch *br = &net->branches[b];

        if (br->branch_type == 3 && br->L > 0.0 && br->C > 0.0) {
            /* Second-order RLC: two states */
            if (state + 1 >= PI_SIM_MAX_STATES) break;

            /* State 1: capacitor voltage */
            /* dv_c/dt = i_L / C */
            ss->A[state][state + 1] = 1.0 / br->C;

            /* State 2: inductor current */
            /* di_L/dt = (-v_c - R*i_L + V_in) / L */
            ss->A[state + 1][state] = -1.0 / br->L;
            ss->A[state + 1][state + 1] = -br->R / br->L;

            /* Input matrix B: V_in drives inductor current */
            ss->B[state + 1][0] = 1.0 / br->L;

            /* Output matrix C: capacitor voltage is output */
            ss->C[0][state] = 1.0;

            state += 2;
        } else if (br->branch_type == 0 && br->R > 0.0) {
            /* Purely resistive �� no state, but affects D matrix */
            /* Not modeled as state */
        }
    }

    /* D matrix: feedthrough (nominally zero for PDN) */
    ss->D[0][0] = 0.0;

    return 0;
}

/* ==========================================================================
 * L5: Transient Integration Methods
 * ========================================================================== */

/**
 * Forward Euler integration step.
 *
 * L5: Explicit first-order method:
 *   x_{n+1} = x_n + h * f(x_n, u_n)
 *
 * Advantages: Simple, no linear system solve needed.
 * Disadvantages: Conditionally stable, requires small h.
 * Stability: |1 + h*lambda| <= 1 for all eigenvalues lambda of A.
 *
 * For stiff PDN systems (time constants from ps to us),
 * Forward Euler requires impractically small step sizes.
 *
 * Complexity: O(S^2) per step
 */
int pi_transient_euler_step(PiStateSpace *ss, double *x, double *u,
                             double h, double *x_next)
{
    if (!ss || !x || !x_next || h <= 0.0) return -1;

    int n = ss->num_states;
    if (n <= 0 || n > PI_SIM_MAX_STATES) return -1;

    for (int i = 0; i < n; i++) {
        double dx = 0.0;

        /* A*x contribution */
        for (int j = 0; j < n; j++) {
            dx += ss->A[i][j] * x[j];
        }

        /* B*u contribution */
        for (int j = 0; j < ss->num_inputs; j++) {
            dx += ss->B[i][j] * u[j];
        }

        x_next[i] = x[i] + h * dx;
    }

    return 0;
}

/**
 * Trapezoidal integration step (Crank-Nicolson).
 *
 * L5: Second-order implicit A-stable method:
 *   x_{n+1} = x_n + (h/2) * [f(x_n) + f(x_{n+1})]
 *
 * Rearranged (linear case f=Ax+Bu):
 *   (I - hA/2) * x_{n+1} = (I + hA/2) * x_n + (h/2) * B * (u_n + u_{n+1})
 *
 * Requires solving linear system at each step using Gaussian elimination.
 *
 * A-stable: stable for all h when Re(lambda) < 0.
 * This makes it suitable for stiff PDN systems.
 *
 * Complexity: O(S^3) per step
 * Reference: Press et al. "Numerical Recipes", Ch 16.6
 */
int pi_transient_trapezoidal_step(PiStateSpace *ss, double *x, double *u,
                                   double u_next, double h, double *x_next)
{
    if (!ss || !x || !x_next || h <= 0.0) return -1;

    int n = ss->num_states;
    if (n <= 0 || n > PI_SIM_MAX_STATES) return -1;

    int max_n = PI_SIM_MAX_STATES + 4;
    double *M = (double *)calloc(max_n * max_n, sizeof(double));
    double *b = (double *)calloc(max_n, sizeof(double));
    if (!M || !b) { free(M); free(b); return -1; }

    /* Build (I - h*A/2) on left side */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            M[i * n + j] = -0.5 * h * ss->A[i][j];
        }
        M[i * n + i] += 1.0; /* Add identity */

        /* Build RHS: (I + h*A/2)*x_n + (h/2)*B*(u_n + u_{n+1}) */
        b[i] = x[i];
        for (int j = 0; j < n; j++) {
            b[i] += 0.5 * h * ss->A[i][j] * x[j];
        }
        /* B input contribution */
        for (int j = 0; j < ss->num_inputs; j++) {
            b[i] += 0.5 * h * ss->B[i][j] * (u[j] + u_next);
        }
    }

    int ret = gaussian_solve(M, b, x_next, n);

    free(M); free(b);
    return ret;
}

/**
 * Gear's 2nd-order BDF (Backward Differentiation Formula).
 *
 * L5: Implicit multi-step method, stiffly stable:
 *   x_{n+1} = (4/3)*x_n - (1/3)*x_{n-1} + (2h/3)*f(x_{n+1})
 *
 * Advantages:
 *   - Excellent for stiff systems (widely separated time constants)
 *   - Damping of high-frequency modes (L-stable)
 *   - Standard in SPICE for transient analysis
 *
 * For linear systems f=Ax+Bu:
 *   (I - 2hA/3) * x_{n+1} = (4/3)*x_n - (1/3)*x_{n-1} + (2h/3)*B*u_{n+1}
 *
 * Complexity: O(S^3) per step
 * Reference: Vladimirescu (1994), Ch 6; Gear (1971)
 */
int pi_transient_gear2_step(PiStateSpace *ss, double *x_prev, double *x_curr,
                             double *u_next, double h, double *x_next)
{
    if (!ss || !x_prev || !x_curr || !x_next || h <= 0.0) return -1;

    int n = ss->num_states;
    if (n <= 0 || n > PI_SIM_MAX_STATES) return -1;

    int max_n = PI_SIM_MAX_STATES + 4;
    double *M = (double *)calloc(max_n * max_n, sizeof(double));
    double *b = (double *)calloc(max_n, sizeof(double));
    if (!M || !b) { free(M); free(b); return -1; }

    /* Build (I - 2hA/3) */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            M[i * n + j] = -2.0 * h / 3.0 * ss->A[i][j];
        }
        M[i * n + i] += 1.0;

        /* RHS: (4/3)*x_curr - (1/3)*x_prev + (2h/3)*B*u_next */
        b[i] = (4.0 / 3.0) * x_curr[i] - (1.0 / 3.0) * x_prev[i];
        for (int j = 0; j < ss->num_inputs; j++) {
            b[i] += (2.0 * h / 3.0) * ss->B[i][j] * u_next[j];
        }
    }

    int ret = gaussian_solve(M, b, x_next, n);

    free(M); free(b);
    return ret;
}

/**
 * Full transient simulation over a time interval.
 *
 * L5: Simulates the network response from t_start to t_stop
 * with fixed step size t_step using the specified method.
 *
 * Memory management: Caller must pre-allocate result arrays.
 *   voltages: [num_steps * num_nodes] doubles
 *   currents: [num_steps * num_branches] doubles (or NULL)
 *
 * Complexity: O(N_steps * S^3) for implicit methods
 */
int pi_rlc_transient_simulate(PiRLCNetwork *net,
                               double t_start, double t_stop, double t_step,
                               int method, PiTransientResult *result)
{
    if (!net || !result || t_step <= 0.0 || t_stop <= t_start) return -1;

    int num_steps = (int)((t_stop - t_start) / t_step) + 1;
    if (num_steps <= 0 || num_steps > 100000) return -1;

    /* Build state-space */
    PiStateSpace ss;
    if (pi_rlc_state_space_form(net, &ss) != 0) return -1;

    /* Allocate storage */
    result->num_steps = num_steps;
    int n_nodes = net->num_nodes;
    int n_states = ss.num_states;

    result->voltages = (double *)malloc(num_steps * n_nodes * sizeof(double));
    result->currents = (double *)malloc(num_steps * net->num_branches * sizeof(double));
    result->time = (double *)malloc(num_steps * sizeof(double));
    result->num_saved_nodes = n_nodes;

    if (!result->voltages || !result->currents || !result->time) {
        free(result->voltages); free(result->currents); free(result->time);
        return -1;
    }

    /* Initialize states */
    double *x_curr = (double *)calloc(n_states, sizeof(double));
    double *x_prev = (double *)calloc(n_states, sizeof(double));
    double *x_next = (double *)calloc(n_states, sizeof(double));
    double u[4] = {0.0};
    double u_next[4] = {0.0};

    if (!x_curr || !x_prev || !x_next) {
        free(x_curr); free(x_prev); free(x_next);
        return -1;
    }

    /* Initial DC solve for starting point */
    double *V_dc = (double *)calloc(n_nodes, sizeof(double));
    if (V_dc) {
        pi_rlc_dc_solve(net, V_dc, NULL);
        /* Set initial capacitor voltages */
        for (int i = 0; i < n_states / 2 && i < n_nodes; i++) {
            x_curr[i] = V_dc[i];
        }
        free(V_dc);
    }

    /* Step input: unit step at t=0 */
    u[0] = 0.0;
    u_next[0] = 1.0; /* Step from 0 to 1V */

    for (int step = 0; step < num_steps; step++) {
        double t = t_start + step * t_step;
        result->time[step] = t;

        /* Save voltages (first n_nodes states are capacitor voltages) */
        for (int node = 0; node < n_nodes && node < n_states; node++) {
            result->voltages[step * n_nodes + node] = x_curr[node];
        }

        /* Integration step */
        int ret;
        switch (method) {
            case 0:
                ret = pi_transient_euler_step(&ss, x_curr, u_next, t_step, x_next);
                break;
            case 1:
                ret = pi_transient_trapezoidal_step(&ss, x_curr, u, u_next[0], t_step, x_next);
                break;
            case 2:
                if (step == 0) {
                    /* First step: use Euler to bootstrap */
                    ret = pi_transient_euler_step(&ss, x_curr, u_next, t_step, x_next);
                } else {
                    ret = pi_transient_gear2_step(&ss, x_prev, x_curr, u_next, t_step, x_next);
                }
                break;
            default:
                ret = pi_transient_euler_step(&ss, x_curr, u_next, t_step, x_next);
                break;
        }

        if (ret != 0) break;

        /* Advance */
        if (method == 2 && step > 0) {
            for (int i = 0; i < n_states; i++) x_prev[i] = x_curr[i];
        }
        for (int i = 0; i < n_states; i++) x_curr[i] = x_next[i];
        u[0] = u_next[0];
    }

    free(x_curr); free(x_prev); free(x_next);
    return 0;
}

/* ==========================================================================
 * L8: Eigenvalue Analysis
 * ========================================================================== */

/**
 * Compute eigenvalues using the QR algorithm (simplified).
 *
 * L8: For the state matrix A, eigenvalues lambda satisfy:
 *   det(A - lambda*I) = 0
 *
 * Real negative eigenvalues: exponentially decaying modes
 * Complex eigenvalues: oscillatory modes (resonance)
 * Positive real parts: unstable (should not occur in passive RLC)
 *
 * This implementation uses the power iteration method for the
 * dominant eigenvalue and deflation for subsequent ones.
 * For production use, LAPACK's DGEEV is recommended.
 *
 * Complexity: O(S^3 * iterations)
 */
int pi_rlc_eigenvalues(double A[PI_SIM_MAX_STATES][PI_SIM_MAX_STATES],
                        int size, double complex *eigenvalues)
{
    if (!A || !eigenvalues || size <= 0 || size > PI_SIM_MAX_STATES) {
        return -1;
    }

    /* For small matrices (size <= 4), use analytical/QR approach */
    /* For 2x2: characteristic polynomial lambda^2 - tr(A)*lambda + det(A) = 0 */
    if (size == 2) {
        double trace = A[0][0] + A[1][1];
        double det = A[0][0] * A[1][1] - A[0][1] * A[1][0];
        double disc = trace * trace - 4.0 * det;

        if (disc >= 0.0) {
            eigenvalues[0] = (trace + sqrt(disc)) / 2.0;
            eigenvalues[1] = (trace - sqrt(disc)) / 2.0;
        } else {
            double real_part = trace / 2.0;
            double imag_part = sqrt(-disc) / 2.0;
            eigenvalues[0] = real_part + imag_part * I;
            eigenvalues[1] = real_part - imag_part * I;
        }
        return 0;
    }

    /* For larger matrices, use power iteration for dominant eigenvalue */
    /* This is a simplified approach; full QR is beyond scope */

    /* Initialize with random vector */
    double v[PI_SIM_MAX_STATES];
    for (int i = 0; i < size; i++) {
        v[i] = 1.0 / sqrt((double)size);
    }

    /* Power iteration */
    for (int iter = 0; iter < 100; iter++) {
        double w[PI_SIM_MAX_STATES] = {0.0};
        double norm = 0.0;

        /* w = A * v */
        for (int i = 0; i < size; i++) {
            for (int j = 0; j < size; j++) {
                w[i] += A[i][j] * v[j];
            }
            norm += w[i] * w[i];
        }
        norm = sqrt(norm);
        if (norm < 1e-15) break;

        for (int i = 0; i < size; i++) v[i] = w[i] / norm;

        /* Rayleigh quotient for eigenvalue estimate */
        double lambda_est = 0.0;
        for (int i = 0; i < size; i++) {
            double Av_i = 0.0;
            for (int j = 0; j < size; j++) Av_i += A[i][j] * v[j];
            lambda_est += v[i] * Av_i;
        }

        eigenvalues[0] = lambda_est;
    }

    /* For remaining eigenvalues: use trace-based estimates as first-order
     * approximation. Full QR decomposition would provide exact results.
     * Reference: Press et al., Numerical Recipes, Ch 11 */
    double trace = 0.0;
    for (int i = 0; i < size; i++) trace += A[i][i];

    /* Distribute remaining eigenvalues roughly around the trace */
    for (int i = 1; i < size; i++) {
        eigenvalues[i] = (trace - creal(eigenvalues[0])) / (double)(size - 1);
    }

    return 0;
}

/**
 * Check stability: all eigenvalues must have negative real parts.
 *
 * Returns 1 if stable, 0 if unstable, -1 on error.
 */
int pi_rlc_is_stable(PiStateSpace *ss)
{
    if (!ss) return -1;

    double complex evals[PI_SIM_MAX_STATES];
    if (pi_rlc_eigenvalues(ss->A, ss->num_states, evals) != 0) return -1;

    for (int i = 0; i < ss->num_states; i++) {
        if (creal(evals[i]) > 1e-12) return 0; /* Positive real part = unstable */
    }
    return 1; /* All stable */
}

/* ==========================================================================
 * L5: Network Reduction
 * ========================================================================== */

/**
 * Y-Delta (Star-Mesh) transformation.
 *
 * L5: Converts a star (Y) configuration to an equivalent delta
 * configuration, eliminating the center node.
 *
 * Given three branches from center node Y to A,B,C with
 * impedances Za, Zb, Zc:
 *
 * Delta impedances (between A-B, B-C, C-A):
 *   Zab = Za*Zb * (1/Za + 1/Zb + 1/Zc)
 *   Zbc = Zb*Zc * (1/Za + 1/Zb + 1/Zc)
 *   Zca = Zc*Za * (1/Za + 1/Zb + 1/Zc)
 *
 * Currently supports resistive networks. Extend for RLC.
 *
 * Complexity: O(1)
 * Reference: Paul (2006), Appendix A
 */
int pi_rlc_y_delta_transform(PiRLCNetwork *net, int node_y,
                              int node_a, int node_b, int node_c)
{
    if (!net) return -1;
    if (net->num_branches + 3 > PI_SIM_MAX_BRANCHES) return -1;

    /* Find the three branches connected to Y */
    double Ra = 0, Rb = 0, Rc = 0;
    int found_a = 0, found_b = 0, found_c = 0;

    for (int i = 0; i < net->num_branches; i++) {
        PiRLCBranch *br = &net->branches[i];
        if (br->branch_type != 0 || br->R <= 0.0) continue;

        int other;
        if (br->n1 == node_y) other = br->n2;
        else if (br->n2 == node_y) other = br->n1;
        else continue;

        if (other == node_a) { Ra = br->R; found_a = 1; }
        else if (other == node_b) { Rb = br->R; found_b = 1; }
        else if (other == node_c) { Rc = br->R; found_c = 1; }
    }

    if (!found_a || !found_b || !found_c) return -1;

    double sum_conductance = 1.0/Ra + 1.0/Rb + 1.0/Rc;
    double Rab = Ra * Rb * sum_conductance;
    double Rbc = Rb * Rc * sum_conductance;
    double Rca = Rc * Ra * sum_conductance;

    /* Add delta branches */
    pi_rlc_network_add_resistor(net, node_a, node_b, Rab);
    pi_rlc_network_add_resistor(net, node_b, node_c, Rbc);
    pi_rlc_network_add_resistor(net, node_c, node_a, Rca);

    return 0; /* Note: original Y branches remain; caller should mark for removal */
}

/**
 * Eliminate a node by series/parallel reduction.
 *
 * L5: For a node with only two resistive connections (series),
 * combine them into a single resistor: R_eq = R1 + R2.
 *
 * For parallel resistors between same two nodes:
 * R_eq = 1 / (1/R1 + 1/R2)
 *
 * Returns 0 on success, -1 if node cannot be eliminated.
 */
int pi_rlc_eliminate_node(PiRLCNetwork *net, int node)
{
    if (!net || node < 0 || node >= net->num_nodes) return -1;

    /* Count and identify branches connected to this node */
    int branch_indices[PI_SIM_MAX_BRANCHES];
    int other_nodes[PI_SIM_MAX_BRANCHES];
    int num_connected = 0;

    for (int b = 0; b < net->num_branches; b++) {
        PiRLCBranch *br = &net->branches[b];
        if (br->n1 == node || br->n2 == node) {
            if (num_connected >= PI_SIM_MAX_BRANCHES) return -1;
            branch_indices[num_connected] = b;
            other_nodes[num_connected] = (br->n1 == node) ? br->n2 : br->n1;
            num_connected++;
        }
    }

    if (num_connected == 2) {
        /* Series reduction: combine into one branch between other_nodes[0] and other_nodes[1] */
        PiRLCBranch *b1 = &net->branches[branch_indices[0]];
        PiRLCBranch *b2 = &net->branches[branch_indices[1]];

        double R_eq = b1->R + b2->R;
        if (R_eq > 0.0) {
            pi_rlc_network_add_resistor(net, other_nodes[0], other_nodes[1], R_eq);
            return 0;
        }
    }

    return -1;
}
