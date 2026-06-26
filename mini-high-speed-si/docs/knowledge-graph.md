# Knowledge Graph — High-Speed Signal Integrity

## L1: Definitions (Complete)

| Term | Definition | Code Location |
|------|-----------|---------------|
| Characteristic Impedance Z0 | sqrt((R+jwL)/(G+jwC)) | si_transmission.h/c |
| S-Parameters Sij | Scattering parameters | si_s_parameters.h/c |
| Eye Height/Width | Eye diagram metrics | si_eye.h/c |
| Jitter (RJ,DJ,PJ,DDJ,DCD,BUJ,TJ) | Timing uncertainty taxonomy | si_core.h/c, si_jitter.h/c |
| BER | Bit Error Rate | si_core.h/c |
| Insertion Loss | -20*log10(|S21|) | si_s_parameters.h/c |
| Return Loss | -20*log10(|S11|) | si_core.h/c |
| NEXT/FEXT | Near-End/Far-End Crosstalk | si_crosstalk.h/c |
| Differential Impedance | Z_diff = 2*Z_odd | si_differential.h/c |
| PDN Target Impedance | Vdd*ripple%/(I_transient*0.5) | si_power_integrity.h/c |
| Skin Depth | delta = 1/sqrt(pi*f*mu*sigma) | si_core.h/c |
| Dielectric Constant/Loss Tangent | er, tan_d | si_core.h/c |
| Rise/Fall Time, Knee Frequency | tr, tf, f_knee=0.5/tr | si_core.h/c |
| Q-Function | Gaussian tail probability | si_core.h/c |
| VSWR | (1+|Gamma|)/(1-|Gamma|) | si_core.h/c |
| Reflection Coefficient | (ZL-Z0)/(ZL+Z0) | si_core.h/c |

## L2: Core Concepts (Complete)

| Concept | Code Location |
|---------|---------------|
| Transmission Line Theory | si_transmission.h/c |
| Impedance Matching & Termination | si_core.h/c |
| Signal Propagation on PCBs | si_transmission.h/c |
| Differential Signaling (LVDS/CML) | si_differential.h/c |
| Equalization (FFE/CTLE/DFE) | si_equalization.h/c |
| Power Integrity & PDN Design | si_power_integrity.h/c |
| Crosstalk Mechanisms | si_crosstalk.h/c |
| Jitter & Clock Recovery | si_jitter.h/c |

## L3: Mathematical Structures (Complete)

| Structure | Code Location |
|-----------|---------------|
| RLCG Per-Unit-Length (Telegrapher) | si_transmission.h/c |
| S-Parameter Matrix Algebra | si_s_parameters.h/c |
| Mixed-Mode S-Parameters | si_s_parameters.h/c |
| Jitter PDF/CDF (Dual-Dirac) | si_jitter.h/c |
| Channel Impulse Response | si_transmission.h/c, si_equalization.h/c |
| Transfer Functions H(s), H(f) | si_equalization.h/c |
| Toeplitz Matrix (Equalizer) | si_equalization.h/c |
| Odd/Even Mode Decomposition | si_transmission.h/c, si_differential.h/c |

## L4: Fundamental Laws (Complete)

| Law | Formula | Code Location |
|-----|---------|---------------|
| Shannon-Hartley | C = B*log2(1+SNR) | si_formal.lean |
| Nyquist ISI Criterion | Zero ISI at sampling points | si_equalization.h/c |
| Reflection Coefficient | Gamma=(ZL-Z0)/(ZL+Z0) | si_core.h/c, si_formal.lean |
| Characteristic Impedance | Z0=sqrt(L/C) | si_transmission.h/c, si_formal.lean |
| Johnson Knee Frequency | f_knee=0.5/tr | si_core.h/c |
| Bandwidth-Rise Time | BW=0.35/tr | si_core.h/c, si_formal.lean |
| Skin Depth | delta=1/sqrt(pi*f*mu*sigma) | si_core.h/c, si_formal.lean |
| Dual-Dirac Jitter | TJ=2*Qinv(BER/2)*sigma+DJ | si_jitter.h/c, si_formal.lean |
| Propagation Delay | td = L*sqrt(er_eff)/c | si_transmission.h/c |

## L5: Algorithms/Methods (Complete)

| Algorithm | Code Location |
|-----------|---------------|
| S<->T Parameter Conversion | si_s_parameters.h/c |
| S<->Z Parameter Conversion | si_s_parameters.h/c |
| Mixed-Mode Transformation | si_s_parameters.h/c |
| Eye Diagram from PRBS | si_eye.h/c |
| Statistical Eye from SBR | si_eye.h/c |
| Bathtub Curve Generation | si_jitter.h/c |
| Tail-Fit Jitter Decomposition | si_jitter.h/c |
| Spectral PJ Detection | si_jitter.h/c |
| DDJ Extraction | si_jitter.h/c |
| Phase Noise to Jitter Integration | si_jitter.h/c |
| Zero-Forcing Equalizer Design | si_equalization.h/c |
| LMS Adaptive Equalization | si_equalization.h/c |
| CTLE Design (Pole-Zero) | si_equalization.h/c |
| PDN Impedance Profile | si_power_integrity.h/c |
| Greedy Decap Selection | si_power_integrity.h/c |
| TDR Impedance Profiling | si_transmission.h/c |
| Lattice Diagram | si_transmission.h/c |
| Microstrip Z0 (Hammerstad) | si_transmission.h/c |
| Inverse Microstrip (Width from Z0) | si_transmission.h/c |
| PAM4 Equalization | si_equalization.h/c |
| COM Computation | si_s_parameters.h/c |
| LVDS Link Analysis | si_differential.h/c |
| Clock Jitter Analysis | si_jitter.h/c |
| FFE+DFE MMSE Optimization | si_equalization.h/c |
| Bus Crosstalk Analysis | si_crosstalk.h/c |

## L6: Canonical Problems (Complete)

| Problem | Code Location |
|---------|---------------|
| DDR4 Memory SI | examples/ddr4_si_analysis.c |
| 25G SerDes Link Budget | examples/serdes_link_budget.c |
| Eye Diagram + Mask Testing | examples/eye_diagram_demo.c, si_eye.h/c |
| LVDS Link Design | si_differential.h/c |
| PDN Decoupling Design | si_power_integrity.h/c |
| SSN Analysis | si_power_integrity.h/c |
| Via Stub Compensation | si_differential.h/c |
| Parallel Bus Crosstalk | si_crosstalk.h/c |
| COM (IEEE 802.3) | si_s_parameters.h/c |

## L7: Applications (Partial+)

- DDR4/5 Memory SI (JEDEC standards)
- 25G/50G/100G SerDes (IEEE 802.3 Ethernet)
- PCIe 5.0/6.0 (32 GT/s, PAM4)
- USB 3.x SuperSpeed channel analysis

## L8: Advanced Topics (Partial+)

- PAM4 Equalization with Multi-Threshold DFE (si_equalization.h/c)
- Differential Via Optimization (si_differential.h/c)
- MMSE Joint FFE+DFE Optimization (si_equalization.h/c)
- Statistical Eye/Link Simulation (si_eye.h/c)

## L9: Research Frontiers (Documented)

- 112G/224G PAM4 SerDes
- ML-assisted Channel Equalization
- COM-based Automated Link Optimization
- Die-to-die interconnect (UCIe)
