# Power Integrity ¡ª Course Dependency Tree

## Prerequisites

Circuit Analysis (DC/AC)
  - Ohm's Law -> IR Drop
  - KVL/KCL -> MNA, nodal analysis
  - RLC Circuits -> Impedance, resonance, Q factor

Electromagnetic Theory
  - Maxwell's Equations -> Plane capacitance
  - Transmission Line Theory -> PDN as distributed system
  - S-Parameters -> VNA measurement of PDN impedance

Signals and Systems
  - Fourier Transform -> Frequency-domain PDN analysis
  - Laplace Transform -> Transfer functions, stability
  - State-Space -> Transient simulation

Numerical Methods
  - Gaussian Elimination -> MNA DC/AC solve
  - Numerical Integration -> Transient simulation
  - Optimization -> Capacitor selection

Power Electronics
  - VRM Design -> PDN first stage
  - DC-DC Converters -> Switching noise
  - Feedback Control -> VRM output impedance

## Internal Dependencies

pi_pdn.h -> pi_pdn.c + pi_formal.lean
pi_decoupling.h -> pi_decoupling.c
pi_simulation.h -> pi_simulation.c
pi_analysis.h -> pi_analysis.c
pi_optimization.h -> pi_optimization.c

## Application Dependencies

example_fpga_pdn.c -> pi_pdn.h + pi_decoupling.h
example_ddr_pdn.c -> pi_pdn.h + pi_decoupling.h + pi_analysis.h
example_decoupling_opt.c -> pi_optimization.h
