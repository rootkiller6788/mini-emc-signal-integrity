# Power Integrity — Knowledge Graph (L1-L9)

## L1: Definitions — COMPLETE
- Target Impedance (Z_target): pi_pdn_target_impedance()
- Power Distribution Network (PDN): PiPDNModel struct
- Voltage Regulator Module (VRM): PiVRMModel struct
- IR Drop: pi_pdn_ir_drop()
- Plane Capacitance: PiPlaneModel struct + pi_pdn_plane_capacitance_compute()
- Loop Inductance: pi_pdn_loop_inductance()
- Voltage Ripple: pi_pdn_voltage_ripple()
- Transient Current Demand: pi_pdn_transient_droop()
- Decoupling Capacitor: PiCapacitorModel struct
- ESR / ESL: PiCapacitorModel.ESR/ESL
- Self-Resonant Frequency (SRF): pi_cap_srf()
- Mounting Inductance: pi_cap_mounting_inductance()
- Simultaneous Switching Noise (SSN): PiSSNAnalysis struct
- S-Parameters: PiSParamPoint, PiSParamSweep structs
- Eye Diagram: PiEyeMetrics struct

## L2: Core Concepts — COMPLETE
- PDN impedance profile: pi_pdn_impedance_profile()
- Multi-stage PDN hierarchy: PiPDNModel + pi_pdn_impedance_at_freq()
- Decoupling hierarchy (bulk/ceramic/on-die): PiCapBank + capacitor classification
- Resonance and anti-resonance: pi_pdn_anti_resonance()
- Target impedance as design constraint: pi_pdn_target_impedance()
- Capacitor derating (DC bias, temperature): pi_cap_effective_capacitance(), pi_cap_temperature_derating()
- Via inductance effects: pi_cap_via_inductance()
- Spreading inductance: pi_pdn_spreading_inductance()
- Simultaneous Switching Noise (SSN): pi_ssn_analyze()

## L3: Mathematical Structures — COMPLETE
- Complex impedance (R+jX): pi_pdn_rlc_series_impedance(), pi_pdn_rlc_parallel_impedance()
- Frequency-domain analysis: pi_pdn_impedance_profile(), pi_rlc_ac_sweep()
- State-space representation: PiStateSpace + pi_rlc_state_space_form()
- Nodal admittance matrix: PiNodalAdmittance + pi_rlc_ac_build_matrix()
- S/Z/Y parameter matrices: pi_sparam_to_z_matrix(), pi_z_to_sparam_matrix()
- Signal flow graphs: pi_sparam_cascade()
- Eigenvalue decomposition: pi_rlc_eigenvalues()

## L4: Fundamental Laws — COMPLETE
- Target Impedance Law: Z_target = ΔV / I_transient — C + Lean
- Ohm's Law (IR Drop): V = I×R — C + Lean
- Resonance Formula: f = 1/(2π√(LC)) — C + Lean
- Q Factor Formula: Q = (1/R)√(L/C) — C + Lean
- Maxwell (plane capacitance): C = ε₀εᵣA/d — C + Lean
- Temperature-resistivity: ρ(T) = ρ₀[1+α(T-T₀)]
- Damping Formula: ζ = (R/2)√(C/L) — C + Lean
- Gauss's Law → Plane Cap: C computation from first principles

## L5: Algorithms/Methods — COMPLETE
- Frequency sweep (log-spaced)
- MNA DC solve (Gaussian elimination with partial pivoting)
- AC nodal analysis (complex Gaussian elimination)
- Transient integration (Euler, Trapezoidal, Gear BDF2)
- Brute-force capacitor enumeration
- Greedy capacitor selection
- Gradient descent for impedance minimization
- Y-Delta network transform
- Impedance peak finding
- Q from 3dB bandwidth

## L6: Canonical Problems — COMPLETE
- FPGA Core PDN Design: examples/example_fpga_pdn.c
- DDR4 Memory PDN Design: examples/example_ddr_pdn.c
- Cost-Optimized Decoupling: examples/example_decoupling_opt.c
- Step response (overshoot, settling time)
- SSN (Simultaneous Switching Noise) analysis
- Eye diagram from supply noise

## L7: Applications — COMPLETE (4+)
- FPGA core voltage PDN (1.0V, 20A)
- DDR4 memory PDN (VDD/VDDQ, 32 DQ lines)
- Cost-optimized BOM selection
- High-speed digital board PDN (generic)
- ISO 7637 automotive power transient relevance (in analysis)
- FPGA PDN with on-die capacitance

## L8: Advanced Topics — COMPLETE (7+)
- Monte Carlo tolerance analysis (Box-Muller Gaussian)
- Genetic algorithm for capacitor selection
- Eigenvalue stability analysis (power iteration)
- Pareto multi-objective optimization (cost vs performance)
- Sensitivity analysis (finite difference)
- Worst-case corner analysis (fast/slow process)
- Middlebrook stability criterion for cascaded PDN
- Gear's BDF2 for stiff PDN systems

## L9: Research Frontiers — PARTIAL
- AI-driven PDN optimization (documented in headers)
- 3D-IC power delivery (on-die capacitance model)
- GaN/SiC power integrity (high-frequency PDN)
- 6G THz power delivery (conceptual)
- Quantum cryogenic power delivery (referenced)
- Machine learning PDN impedance prediction (GA foundation)