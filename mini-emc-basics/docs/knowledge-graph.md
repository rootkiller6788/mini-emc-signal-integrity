# EMC Basics ? Knowledge Graph (L1-L9)

## L1: Definitions ? Complete ?
- EMC, EMI, EMS terminology
- Conducted vs radiated emission
- Source-Victim-Path model
- Coupling mechanism types: conductive, capacitive, inductive, radiative, common-impedance
- Field regions: reactive near, radiating near, far field
- Decibel mathematics: dB, dBm, dBuV, dBuA, dBW
- Free-space constants: eta0, c, mu0, epsilon0
- Material properties: conductivity, permeability, permittivity
- Digital signal parameters: clock, amplitude, rise time, duty cycle
- Emission spectrum point and envelope

## L2: Core Concepts ? Complete ?
- All four coupling paths with physical mechanisms
- Near-field / far-field boundary determination
- Wave impedance in reactive near field
- Bandwidth estimation: 0.35/tr and 0.5/tr rules
- Knee frequency concept
- Fourier spectrum of trapezoidal waveform
- Common impedance coupling (ground bounce)
- Ground loop analysis
- Cable shield transfer impedance
- Antenna factor for field strength conversion
- Crosstalk: NEXT and FEXT fundamentals
- Differential mode / Common mode decomposition

## L3: Mathematical Structures ? Complete ?
- Capacitive coupling (mutual capacitance formulas)
- Inductive coupling (mutual inductance, Faraday law)
- Conductive coupling (superposition of currents)
- Trapezoidal waveform Fourier coefficients
- Skin depth formula and properties
- Transmission line RLCG parameters
- Propagation constant (alpha + j*beta)
- Characteristic impedance formulas (microstrip, stripline, twisted pair)
- Reflection coefficient, VSWR
- DM/CM current and voltage decomposition
- Filter transfer functions and insertion loss

## L4: Fundamental Laws ? Complete ?
- Shielding effectiveness: SE = R + A + B
- Reflection loss at conductor interface
- Absorption loss (proportional to t/delta)
- Multiple-reflection correction factor
- Near-field E-field and H-field SE
- Friis transmission equation for radiative coupling
- Free-space path loss formula
- NEXT/FEXT coupling equations for weak coupling
- Ground loop current equation
- Faraday law for loop induction
- Reflection coefficient: Gamma = (ZL-Z0)/(ZL+Z0)
- VSWR from reflection coefficient
- Return loss and mismatch loss

## L5: Algorithms/Methods ? Complete ?
- Plane-wave SE calculation (R + A + B)
- Near-field SE for E-field and H-field sources
- Aperture/slot SE computation
- Waveguide-below-cutoff (honeycomb) SE
- Seam/gasket SE estimation
- Enclosure SE combining multiple leakage paths
- Cavity resonance frequency calculation
- Braided cable shield SE
- Ferrite bead impedance modeling
- Common-mode choke design and IL computation
- Power line filter DM/CM analysis
- Cascaded filter insertion loss
- TDR impedance and distance-to-fault
- Termination design (series, parallel, Thevenin, AC)
- Eye height and ISI estimation

## L6: Canonical Problems ? Complete ?
- Digital clock spectrum analysis for EMC predication ? example
- Enclosure shielding design with material and aperture trade-offs ? example
- Conducted emission compliance check against FCC/CISPR limits ? example
- PCB crosstalk NEXT/FEXT analysis ? example
- Ground bounce estimation for simultaneous switching
- Pre-compliance vs full compliance margin analysis
- Cable shield grounding strategy selection

## L7: Applications ? Complete ?
- FCC Part 15 Class A/B conducted and radiated emission limits ? implemented
- CISPR 22/32 emission limits ? implemented
- CISPR 16 RBW and detector requirements ? implemented
- IEC 61000-4-2 ESD test levels ? implemented
- IEC 61000-4-3 radiated immunity levels ? implemented
- IEC 61000-4-4 EFT/Burst test levels ? implemented
- MIL-STD-461 limits (conducted CE102) ? implemented
- Automotive CISPR 25 Class 5 ? implemented
- Pre-compliance testing methodology ? implemented
- Power line EMI filter design with safety limits ? implemented

## L8: Advanced Topics ? Partial ?
- Near-field to far-field estimation ? implemented
- Cavity Q factor and resonance degradation ? implemented
- Eddy-current magnetic shielding (frequency-dependent) ? implemented
- Multi-stage cascaded filter design ? implemented
- Impedance mismatch effects on filter performance ? implemented
- AC termination for high-speed signals ? implemented
- Differential pair impedance design ? implemented
- Skin effect in PCB traces ? implemented
- Statistical EMC margin analysis ? documented
- 3D full-wave simulation concepts ? documented

## L9: Research Frontiers ? Partial (documented) ?
- IC-level EMC (on-chip decoupling, substrate coupling) ? documented
- Near-field scanning for emission source localization ? documented
- Machine learning for EMC pre-compliance prediction ? documented
- 6G and millimeter-wave EMC challenges ? documented