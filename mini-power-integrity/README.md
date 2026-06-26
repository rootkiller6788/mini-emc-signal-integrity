# mini-power-integrity — Power Integrity Module

Power Distribution Network (PDN) design, analysis, and optimization.
From VRM to die — ensuring stable power delivery for modern electronics.

## Module Status: COMPLETE ✅

- **L1-L6**: Complete
- **L7**: Complete (4 applications: FPGA, DDR4, BOM optimization, high-speed digital)
- **L8**: Complete (7 advanced topics: Monte Carlo, genetic algorithm, eigenvalue, Pareto, sensitivity, worst-case, Middlebrook stability)
- **L9**: Partial (research frontiers documented, AI/ML PDN concept referenced)

**Total Score: 17/18**

## Nine-Layer Knowledge Coverage

| Level | Name | Status |
|-------|------|--------|
| L1 | Definitions | COMPLETE |
| L2 | Core Concepts | COMPLETE |
| L3 | Math Structures | COMPLETE |
| L4 | Fundamental Laws | COMPLETE |
| L5 | Algorithms/Methods | COMPLETE |
| L6 | Canonical Problems | COMPLETE |
| L7 | Applications | COMPLETE (4+) |
| L8 | Advanced Topics | COMPLETE (7+) |
| L9 | Research Frontiers | PARTIAL |

## Core Definitions (L1)

| Term | Symbol | Definition |
|------|--------|------------|
| Target Impedance | Z_target | Maximum allowable PDN impedance: ΔV_allowed / I_transient |
| PDN | — | Network from VRM to die including planes, vias, capacitors |
| IR Drop | V_drop | DC voltage loss across power planes: I_load × R_plane |
| Plane Capacitance | C_plane | ε₀εᵣA/d from parallel-plate geometry |
| Loop Inductance | L_loop | Total series inductance from VRM to load |
| ESR | R_esr | Equivalent Series Resistance of a capacitor |
| ESL | L_esl | Equivalent Series Inductance of a capacitor |
| SRF | f_srf | Self-Resonant Frequency: 1/(2π√(ESL×C)) |
| SSN | V_ssn | Simultaneous Switching Noise: N×L_eff×dI/dt |

## Core Theorems (L4)

| Theorem | Formula | Verification |
|---------|---------|-------------|
| Target Impedance Law | Z_target = (V×tol)/I_transient | `pi_pdn_target_impedance()` + Lean |
| Ohm's Law (IR Drop) | V_drop = I×R | `pi_pdn_ir_drop()` + Lean `ir_drop_positive` |
| Series Resonance | f₀ = 1/(2π√(LC)) | `pi_pdn_series_resonance()` + Lean |
| Q Factor (Series) | Q = (1/R)×√(L/C) | `pi_pdn_q_factor_series()` + Lean |
| Q Factor (Parallel) | Q = R×√(C/L) | `pi_pdn_q_factor_parallel()` |
| Damping Factor | ζ = (R/2)×√(C/L) | `pi_pdn_damping_factor()` + Lean |
| Plane Capacitance | C = ε₀εᵣA/d | `pi_pdn_plane_capacitance_compute()` + Lean |
| Temperature-Resistivity | ρ(T) = ρ₀[1+α(T-T₀)] | `copper_resistivity()` |
| S11 to Impedance | Z = Z₀×(1+S11)/(1-S11) | `pi_sparam_s11_to_impedance()` |
| Anti-Resonance | f_anti = 1/(2π√(L₁C₂)) | `pi_pdn_anti_resonance()` |

## Core Algorithms (L5)

1. **Frequency Sweep** — Log-spaced PDN impedance profile computation
2. **MNA DC Solve** — Modified Nodal Analysis with Gaussian elimination
3. **AC Sweep** — Complex nodal admittance frequency response
4. **Transient Integration** — Euler, Trapezoidal (Crank-Nicolson), Gear BDF2
5. **Greedy Capacitor Selection** — Iterative impedance reduction
6. **Brute-force Enumeration** — Exhaustive search for optimal BOM
7. **Gradient Descent** — RLC impedance minimization
8. **Impedance Peak Finding** — 3-point detection with 3dB bandwidth
9. **Y-Delta Transform** — Network reduction for PDN simplification
10. **Q from 3dB Bandwidth** — Resonance sharpness estimation

## Classical Problems (L6)

1. **FPGA Core PDN**: 1.0V, 20A, 500MHz → `example_fpga_pdn.c`
2. **DDR4 Memory PDN**: 1.2V, VDDQ, 32 DQ lines → `example_ddr_pdn.c`
3. **Cost-Optimized BOM**: Capacitor selection Pareto front → `example_decoupling_opt.c`
4. **Step Response**: Overshoot and settling time for 2nd-order RLC
5. **SSN Analysis**: Delta-I noise from simultaneous switching
6. **Eye Diagram**: Power-aware eye closure prediction

## Nine-School Course Mapping

| School | Key Courses | Module Coverage |
|--------|------------|-----------------|
| MIT | 6.002, 6.003, 6.334 | RLC impedance, frequency analysis, VRM |
| Stanford | EE101A/B, EE292 | MNA simulation, PDN methodology |
| Berkeley | EE16A/B, EE105, EE117 | Complex impedance, cap modeling, EM |
| Illinois | ECE 310, ECE 342, ECE 451 | DSP, RLC circuits, S-parameters |
| Michigan | EECS 215, EECS 411 | State-space, microwave S-params |
| Georgia Tech | ECE 2040, ECE 6350 | Nodal analysis, planar EM |
| TU Munich | Signal Processing, HF Engineering | Fourier, distributed PDN |
| ETH Zurich | 227-0427, 227-0455 | Complex analysis, Maxwell |
| Tsinghua | Signals and Systems, EM Fields | Time-freq duality, plane pairs |

## Build & Test

```bash
make test        # Build and run all tests
make examples    # Build and run examples
make demo        # Run impedance profile demo
make bench       # Run performance benchmark
make all         # Build everything
make clean       # Remove binaries
```

## File Structure

```
mini-power-integrity/
├── Makefile
├── README.md
├── include/          (5 headers, ~1180 lines)
│   ├── pi_pdn.h
│   ├── pi_decoupling.h
│   ├── pi_simulation.h
│   ├── pi_analysis.h
│   └── pi_optimization.h
├── src/              (6 files, ~3300 lines)
│   ├── pi_pdn.c
│   ├── pi_decoupling.c
│   ├── pi_simulation.c
│   ├── pi_analysis.c
│   ├── pi_optimization.c
│   └── pi_formal.lean
├── tests/            (4 test files)
├── examples/         (3 end-to-end examples)
├── demos/            (1 demo)
├── benches/          (1 benchmark)
└── docs/             (5 knowledge documents)
```

## Reference Textbooks

- Paul, C.R. "Introduction to Electromagnetic Compatibility" (2006)
- Bogatin, E. "Signal and Power Integrity — Simplified" (2018)
- Smith, L.D. & Bogatin, E. "Principles of Power Integrity for PDN Design" (2017)
- Erickson & Maksimovic "Fundamentals of Power Electronics" (2001)
- Pozar "Microwave Engineering" (2012), Ch 4
- Pillage et al. "Electronic Circuit & System Simulation Methods" (1995)
- Vladimirescu "The SPICE Book" (1994)