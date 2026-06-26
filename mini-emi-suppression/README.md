# mini-emi-suppression - EMI Suppression Techniques

## Module Status: COMPLETE

| Level | Name | Status |
|-------|------|--------|
| L1 | Definitions | **Complete** - 12 type aliases, 9 enums, 13 structs, 6 unit conversions |
| L2 | Core Concepts | **Complete** - DM/CM separation, impedance/frequency, filter topologies, noise analysis |
| L3 | Math Structures | **Complete** - ABCD matrices, complex impedance, transfer functions, harmonic analysis |
| L4 | Fundamental Laws | **Complete** - Insertion loss theorem, impedance matching, skin effect, radiation formulas |
| L5 | Algorithms/Methods | **Complete** - LC/PI/T filter synthesis, ferrite bead selection, CM choke design, IL sweep |
| L6 | Canonical Problems | **Complete** - SMPS filter design, USB ferrite selection, automotive/motor drive filters |
| L7 | Applications | **Complete** - Medical IEC 60601, Automotive CISPR 25, Motor drive dv/dt, USB 3.0 |
| L8 | Advanced Topics | **Partial** - Spread-spectrum clocking (1 topic), Active EMI filtering (1 topic) |
| L9 | Research Frontiers | **Partial** - documented in knowledge graph |

## Core Definitions (L1)

- **EMI Types**: Conducted emission (150 kHz - 30 MHz), Radiated emission (30 MHz - 40 GHz), Near-field
- **Noise Modes**: Differential-mode (DM), Common-mode (CM), Mixed mode
- **Component Types**: Ferrite bead, CM choke, X-capacitor, Y-capacitor, DM inductor, RC snubber, TVS diode, LC/PI/T filter
- **Filter Topologies**: Series-L, Shunt-C, LC, CL, PI (C-L-C), T (L-C-L), Multi-stage
- **Regulatory Standards**: CISPR 11/22/32, FCC Part 15, MIL-STD-461, CISPR 25, IEC 61000
- **Key Parameters**: Impedance (ohm), Insertion Loss (dB), Cutoff Frequency (Hz), Q Factor, SRF

## Core Theorems (L4)

- **Insertion Loss Theorem**: IL = 20 log10(|V_without| / |V_with|) = 20 log10(|A*ZL + B + ZS*(C*ZL + D)| / |ZS + ZL|)
- **Mismatch Principle**: EMI filter effectiveness depends critically on source/load impedance ratios
- **Skin Effect**: delta = sqrt(rho / (pi * f * mu_0 * mu_r)) - determines shielding effectiveness
- **Trapezoidal Spectrum**: Harmonic envelope = 2A(tau/T) * |sinc(n*pi*tr/T)| * |sinc(n*pi*tau/T)|
- **Cable Radiation**: E_max = (60*I_cm*L) / (d*lambda) for electrically short dipoles
- **CM/DM Decomposition**: I_DM = (I_A - I_B)/2, I_CM = (I_A + I_B)/2

## Core Algorithms (L5)

- **LC Filter Synthesis**: fc = f_target / sqrt(10^(IL/20)), L = R/(2*pi*fc), C = 1/(2*pi*fc*R)
- **PI Filter Synthesis**: 3rd order C-L-C with -60 dB/decade rolloff
- **T Filter Synthesis**: 3rd order L-C-L for low-impedance environments
- **Ferrite Bead Selection**: Z_bead >= (10^(IL/20) - 1) * (Zs + Zl), material by frequency
- **CM Choke Design**: L_cm = Z_total * (10^(IL/20) - 1) / (2*pi*f_target)
- **Insertion Loss Sweep**: IL vs frequency for compliance verification
- **Worst-Case IL Analysis**: Corner-case impedance checking

## Canonical Problems (L6)

- **SMPS EMI Filter Design**: Complete filter for 12V/5A buck converter meeting CISPR 32 Class B
- **USB Ferrite Bead Selection**: Ferrite bead analysis and selection for USB 2.0 data lines
- **Automotive EMI Filter**: CISPR 25-compliant filter for 24V automotive DC-DC converter
- **Medical EMI Filter**: IEC 60601 ultra-low leakage filter for patient-connected equipment
- **Motor Drive dv/dt Filter**: PWM output filter to limit voltage slew rate

## Course Mapping

| School | Course | Key Topics |
|--------|--------|------------|
| MIT | 6.630 EM Waves | Shielding, skin effect, wave impedance |
| Stanford | EE247 Optical & EM | High-frequency design, parasitics |
| Berkeley | EE117 EM | Transmission lines, crosstalk, coupling |
| Illinois | ECE 451 EM | Filter theory, impedance matching |
| Michigan | EECS 411 Microwave | S-parameters, filter synthesis |
| Georgia Tech | ECE 6350 EM | System EMC design |
| TU Munich | HF Engineering | Component parasitics, suppression design |
| ETH | 227-0455 EM | Wave propagation, shielding theory |
| Tsinghua | EM Compatibility | EMC standards, compliance testing |

## File Structure

```
mini-emi-suppression/
  Makefile              # make test / make examples / make bench
  README.md             # This file
  include/              # 6 header files
    emi_suppression_basis.h         # L1: Types, enums, unit conversions
    emi_filter_core.h               # L2-5: Filter theory, ABCD, synthesis
    emi_component_models.h          # L2-5: Ferrite, choke, capacitor models
    emi_compliance.h                # L2-6: CISPR/FCC/MIL limits, assessment
    emi_noise_analysis.h            # L2-5: Switching noise, clock, cable, crosstalk
    emi_suppression_applications.h  # L6-8: USB, automotive, medical, motor, SSC
  src/                  # 6 C implementations + 1 Lean formalization
    emi_suppression_basis.c         # Core types, unit conversions, DM/CM, impedance
    emi_filter_core.c               # Filter transfer, ABCD, IL, synthesis
    emi_component_models.c          # Ferrite bead, CM choke, capacitor models
    emi_compliance.c                # Regulatory limits, compliance assessment
    emi_noise_analysis.c            # Switching noise, clock spectrum, cable, LISN
    emi_suppression_applications.c  # USB, automotive, medical, motor, SSC, active
    emi_suppression.lean            # Lean 4 formalization
  tests/                # Test suites
  examples/             # 4 end-to-end applications
  benches/              # Performance benchmarks
  demos/                # Visualization scripts
  docs/                 # Knowledge documentation
```

## Build and Test

```bash
make clean    # Clean build artifacts
make test     # Build and run all tests
make examples # Build and run all examples
make bench    # Build and run benchmarks
```

## References

- Paul, C.R. "Introduction to Electromagnetic Compatibility" (2006)
- Ott, H.W. "Electromagnetic Compatibility Engineering" (2009)
- Williams, T. "EMC for Product Designers" (2017)
- Erickson & Maksimovic "Fundamentals of Power Electronics" (2001)
- CISPR 32 / FCC Part 15 / MIL-STD-461 / CISPR 25 / IEC 60601-1-2

**include/ + src/ total lines >= 3000**
