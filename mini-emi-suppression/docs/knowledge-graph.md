# Knowledge Graph - EMI Suppression

## L1: Definitions
- emi_freq_t, emi_impedance_t, emi_loss_db_t, emi_amplitude_dbuV_t (type aliases)
- emi_voltage_t, emi_current_t, emi_power_t, emi_capacitance_t, emi_inductance_t, emi_resistance_t
- EMI emission types: conducted, radiated, near-field
- Noise modes: differential-mode (DM), common-mode (CM), mixed
- Component types: ferrite bead, CM choke, X-cap, Y-cap, DM inductor, snubber, TVS, LC/PI/T filter
- Filter topologies: L, C, LC, CL, PI, T, multistage
- Regulatory standards: CISPR 11/22/32, FCC Part 15, MIL-STD-461, CISPR 25, IEC 61000
- Emission classes: Class A (industrial), Class B (residential)
- Ferrite materials: Mn-Zn, Ni-Zn
- Capacitor dielectrics: X7R, NP0/C0G, Y5V, Film
- Insertion loss (dB), return loss, S-parameters
- Near-field/far-field boundary

## L2: Core Concepts
- DM/CM noise mode separation and CMRR
- Impedance vs frequency: capacitive reactance decreases, inductive increases
- Filter transfer functions: |H(f)| for each topology
- Insertion loss concept: 20*log10(|V_without|/|V_with|)
- Source/load impedance effects on filter performance
- Ferrite bead impedance characteristics (inductive->resistive->capacitive)
- CM choke: high Z for CM, low Z for DM
- X-cap (line-to-line) and Y-cap (line-to-ground) safety requirements
- LISN impedance standardization
- Clock spectral envelope (three-region model)
- Cable as unintentional antenna
- Skin effect in conductors

## L3: Mathematical Structures
- ABCD (chain/transmission) matrix for cascade analysis
- Complex impedance: Z = R + jX, magnitude and phase
- S-parameters: S21 from ABCD, insertion loss
- Filter transfer functions in s-domain
- Trapezoidal waveform Fourier series
- Small-loop antenna radiation resistance
- Mutual inductance and capacitance for crosstalk
- dB/dBuV/dBm/dBuV/m unit conversions

## L4: Fundamental Laws
- Insertion loss theorem: IL = 20*log10(|AZL+B+Zs(CZL+D)|/|Zs+ZL|)
- Impedance mismatch principle for maximum attenuation
- Skin effect formula: delta = sqrt(rho/(pi*f*mu))
- Cable radiation formula: E_max = 60*I_cm*L/(d*lambda)
- Trapezoidal harmonic envelope: |cn| = 2A(tau/T)*|sinc(...)|
- DM/CM decomposition: I_DM=(I_A-I_B)/2, I_CM=(I_A+I_B)/2
- CMRR = 20*log10(|A_dm|/|A_cm|)
- Self-resonant frequency: SRF = 1/(2*pi*sqrt(L*C))
- Free-space impedance: 377 ohms

## L5: Algorithms/Methods
- LC filter synthesis from target insertion loss
- PI filter (C-L-C) synthesis algorithm
- T filter (L-C-L) synthesis algorithm
- Ferrite bead selection algorithm (material, Z_target)
- CM choke required inductance calculation
- Capacitor SRF and effective frequency range
- Y-capacitor leakage current validation
- Insertion loss frequency sweep
- Worst-case insertion loss over impedance range
- Regulatory limit lookup and compliance checking

## L6: Canonical Problems
- SMPS EMI filter design for buck converter
- USB 2.0/3.0 ferrite bead selection
- Automotive CISPR 25 filter design
- Medical IEC 60601 ultra-low leakage filter
- Motor drive dv/dt output filter
- Compliance assessment with CISPR 32 limits

## L7: Applications
- USB 3.0 SuperSpeed common-mode choke (implemented)
- Automotive DC-DC converter EMI CISPR 25 Class 5 (implemented)
- Medical power supply IEC 60601-1-2 Type BF (implemented)
- Industrial motor drive dv/dt filter IEC 61800-3 (implemented)

## L8: Advanced Topics
- Spread-spectrum clocking for EMI reduction (Hershey-Kiss profile) - implemented
- Active EMI filtering (effective inductance multiplication) - implemented
- Bayesian optimization of filter parameters - documented only

## L9: Research Frontiers
- Metamaterial EMI absorbers - documented only
- AI-driven EMI filter auto-design - documented only
- 3D-printed EMI shielding structures - documented only
