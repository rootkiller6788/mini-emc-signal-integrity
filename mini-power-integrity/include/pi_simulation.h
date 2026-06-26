#ifndef PI_SIMULATION_H
#define PI_SIMULATION_H

/**
 * @file pi_simulation.h
 * @brief RLC Network Simulation for PDN Transient and AC Analysis
 *
 * L3 Mathematical Structures:
 *   - State-space representation of RLC networks
 *   - Nodal admittance matrix formulation
 *   - Eigenvalue analysis for stability
 *
 * L5 Algorithms:
 *   - AC frequency sweep (small-signal analysis)
 *   - Transient simulation (Euler, Trapezoidal, Gear BDF)
 *   - DC operating point solution (Newton-Raphson)
 *   - Network reduction (Y-Delta transforms)
 *
 * References:
 *   - Pillage, Rohrer, Visweswariah "Electronic Circuit & System Simulation Methods" (1995)
 *   - Vladimirescu "The SPICE Book" (1994)
 */

#include <stddef.h>
#include <complex.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PI_SIM_MAX_NODES    64
#define PI_SIM_MAX_BRANCHES 128
#define PI_SIM_MAX_STATES   32

/* ==========================================================================
 * L1: Data Types
 * ========================================================================== */

/**
 * @brief RLC Branch Element
 *
 * A branch connects two nodes with series R, L, C elements
 * and an optional independent voltage or current source.
 */
typedef struct {
    int n1;              /* From node index (-1 for ground)         */
    int n2;              /* To node index (-1 for ground)           */
    double R;            /* Resistance (Ohm), 0 if absent           */
    double L;            /* Inductance (H), 0 if absent             */
    double C;            /* Capacitance (F), 0 if absent            */
    double V_dc;         /* DC voltage source (V)                   */
    double I_dc;         /* DC current source (A)                   */
    int branch_type;     /* 0=R, 1=RL, 2=RC, 3=RLC, 4=Vsrc, 5=Isrc */
    const char *label;   /* Optional label                          */
} PiRLCBranch;

/**
 * @brief RLC Network
 *
 * L3: A linear RLC network defined by nodes and branches.
 * Used for PDN simulation including both DC and transient.
 */
typedef struct {
    int num_nodes;                        /* Number of non-ground nodes    */
    int num_branches;                     /* Number of branches            */
    int num_inductors;                    /* Count of inductive branches   */
    int num_capacitors;                   /* Count of capacitive branches  */
    PiRLCBranch branches[PI_SIM_MAX_BRANCHES];
    int node_map[PI_SIM_MAX_NODES];       /* External -> internal node map */
} PiRLCNetwork;

/**
 * @brief Complex Nodal Admittance Matrix
 *
 * L3: Y_n * V_n = I_s for AC analysis.
 * Y_n(i,j) at frequency f gives the complex admittance.
 */
typedef struct {
    int size;                                        /* Matrix dimension   */
    double complex Y[PI_SIM_MAX_NODES][PI_SIM_MAX_NODES];
    double complex I_src[PI_SIM_MAX_NODES];          /* Current source vector */
} PiNodalAdmittance;

/**
 * @brief State-Space Representation
 *
 * L3: dx/dt = A*x + B*u
 *      y    = C*x + D*u
 *
 * For RLC circuits, states are inductor currents and capacitor voltages.
 */
typedef struct {
    int num_states;                               /* Number of state variables */
    int num_inputs;                               /* Number of inputs          */
    int num_outputs;                              /* Number of outputs         */
    double A[PI_SIM_MAX_STATES][PI_SIM_MAX_STATES];
    double B[PI_SIM_MAX_STATES][4];
    double C[4][PI_SIM_MAX_STATES];
    double D[4][4];
} PiStateSpace;

/**
 * @brief Transient Simulation Result
 */
typedef struct {
    double *time;          /* Time points array (caller-allocated)     */
    double *voltages;      /* Node voltages [num_steps * num_nodes]    */
    double *currents;      /* Branch currents [num_steps * num_branches] */
    int num_steps;         /* Number of time points                    */
    int num_saved_nodes;   /* Number of voltage outputs saved          */
} PiTransientResult;

/**
 * @brief AC Sweep Result
 */
typedef struct {
    double *frequencies;   /* Frequency points (Hz)           */
    double *magnitude;     /* Voltage magnitude at output node */
    double *phase;         /* Voltage phase (radians)          */
    int num_points;        /* Number of frequency points       */
} PiACSweepResult;

/* ==========================================================================
 * L3: Network Construction
 * ========================================================================== */

void pi_rlc_network_init(PiRLCNetwork *net);
int pi_rlc_network_add_node(PiRLCNetwork *net, int external_id);
int pi_rlc_network_add_resistor(PiRLCNetwork *net, int n1, int n2, double R);
int pi_rlc_network_add_inductor(PiRLCNetwork *net, int n1, int n2, double L);
int pi_rlc_network_add_capacitor(PiRLCNetwork *net, int n1, int n2, double C);
int pi_rlc_network_add_rlc_series(PiRLCNetwork *net, int n1, int n2,
                                   double R, double L, double C);
int pi_rlc_network_add_voltage_source(PiRLCNetwork *net, int n1, int n2, double V);
int pi_rlc_network_add_current_source(PiRLCNetwork *net, int n1, int n2, double current_val);

/* ==========================================================================
 * L5: DC Analysis
 * ========================================================================== */

/**
 * Solve DC operating point using Modified Nodal Analysis (MNA).
 *
 * Algorithm: Builds the MNA matrix G*x = b where G contains
 * conductances and voltage source stamps, then solves via
 * Gaussian elimination with partial pivoting.
 *
 * Complexity: O(N^3) where N = nodes + voltage sources
 */
int pi_rlc_dc_solve(PiRLCNetwork *net, double *node_voltages,
                     double *branch_currents);

/* ==========================================================================
 * L5: AC Analysis
 * ========================================================================== */

/**
 * Build complex nodal admittance matrix at frequency f.
 *
 * L5: For AC analysis, capacitors become j*omega*C, inductors become
 * 1/(j*omega*L), and the system Y*V = I is solved.
 *
 * Complexity: O(N^3) per frequency point
 */
int pi_rlc_ac_build_matrix(PiRLCNetwork *net, double frequency,
                            PiNodalAdmittance *Ymat);

/**
 * Solve AC node voltages from admittance matrix.
 *
 * Uses complex Gaussian elimination.
 * Complexity: O(N^3)
 */
int pi_rlc_ac_solve(PiNodalAdmittance *Ymat, double complex *node_voltages);

/**
 * Perform AC frequency sweep.
 *
 * L5 Algorithm: Sweeps frequency logarithmically, solving the
 * complex nodal equations at each point.
 *
 * Complexity: O(K * N^3) where K = num_points, N = nodes
 */
int pi_rlc_ac_sweep(PiRLCNetwork *net, int output_node,
                     double f_start, double f_stop, int num_points,
                     PiACSweepResult *result);

/* ==========================================================================
 * L5: Transient Analysis
 * ========================================================================== */

/**
 * Construct state-space representation of an RLC network.
 *
 * L3 + L5: Extracts the A, B, C, D matrices for the linear system.
 * States: capacitor voltages and inductor currents.
 *
 * Complexity: O(N + B)
 */
int pi_rlc_state_space_form(PiRLCNetwork *net, PiStateSpace *ss);

/**
 * Forward Euler integration step.
 *
 * L5: x_{n+1} = x_n + h * (A*x_n + B*u_n)
 *
 * First-order explicit method. Simple but requires small h for stability.
 * Complexity: O(S^2) per step where S = number of states
 */
int pi_transient_euler_step(PiStateSpace *ss, double *x, double *u,
                             double h, double *x_next);

/**
 * Trapezoidal integration step.
 *
 * L5: Second-order implicit method (A-stable).
 * x_{n+1} = x_n + (h/2) * [f(x_n) + f(x_{n+1})]
 *
 * Requires solving linear system at each step.
 * Complexity: O(S^3) per step
 */
int pi_transient_trapezoidal_step(PiStateSpace *ss, double *x, double *u,
                                   double u_next, double h, double *x_next);

/**
 * Gear's 2nd-order BDF (Backward Differentiation Formula).
 *
 * L5: Implicit multi-step method, A-stable, suitable for stiff systems.
 * x_{n+1} = (4/3)*x_n - (1/3)*x_{n-1} + (2h/3)*f(x_{n+1})
 *
 * Particularly useful for PDN with widely separated time constants
 * (VRM ~ us, on-die capacitance ~ ps).
 *
 * Complexity: O(S^3) per step
 */
int pi_transient_gear2_step(PiStateSpace *ss, double *x_prev, double *x_curr,
                             double *u_next, double h, double *x_next);

/**
 * Run full transient simulation.
 *
 * L5: Simulates step response with configurable integration method.
 *   method: 0=Euler, 1=Trapezoidal, 2=Gear2
 *
 * Complexity: O(N_steps * S^3)
 */
int pi_rlc_transient_simulate(PiRLCNetwork *net,
                               double t_start, double t_stop, double t_step,
                               int method, PiTransientResult *result);

/* ==========================================================================
 * L8: Eigenvalue Analysis
 * ========================================================================== */

/**
 * Compute eigenvalues of the state matrix A.
 *
 * L8 Advanced: Eigenvalues reveal:
 *   - Natural frequencies (imaginary parts)
 *   - Damping factors (negative real parts)
 *   - Stability (all eigenvalues in left half-plane)
 *
 * Uses QR algorithm for real matrices.
 *
 * Complexity: O(S^3)
 */
int pi_rlc_eigenvalues(double A[PI_SIM_MAX_STATES][PI_SIM_MAX_STATES],
                        int size, double complex *eigenvalues);

/**
 * Check if the linear system is stable.
 *
 * Returns 1 if all eigenvalues have negative real parts.
 */
int pi_rlc_is_stable(PiStateSpace *ss);

/* ==========================================================================
 * L5: Network Reduction
 * ========================================================================== */

/**
 * Perform star-mesh (Y-Delta) transformation on a 3-node subnetwork.
 *
 * L5: Reduces number of nodes by eliminating internal nodes.
 * Useful for simplifying PDN models.
 */
int pi_rlc_y_delta_transform(PiRLCNetwork *net, int node_y,
                              int node_a, int node_b, int node_c);

/**
 * Eliminate an internal node by series/parallel reduction.
 *
 * Returns 0 on success, -1 if node cannot be eliminated.
 */
int pi_rlc_eliminate_node(PiRLCNetwork *net, int node);

#ifdef __cplusplus
}
#endif

#endif /* PI_SIMULATION_H */
