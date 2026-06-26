# Course Tree — High-Speed Signal Integrity

## Prerequisites

```
mini-high-speed-si
  ├── Algebra (complex numbers, linear algebra, matrix algebra)
  ├── Calculus (ODE, PDE for Telegrapher equations)
  ├── Probability (Gaussian, Q-function, confidence intervals)
  ├── Circuit Analysis (RLC circuits, Thevenin/Norton)
  ├── EM Theory (Maxwell equations, wave propagation)
  ├── Signal Processing (Fourier/Laplace transforms, sampling theory)
  └── Communication Theory (modulation, BER, channel capacity)
```

## Internal Dependencies

```
si_core (materials, BER, jitter, reflection, termination)
  ├── si_transmission (Z0, RLCG, TDR, lattice diagram)
  │   └── si_differential (diff pairs, skew, LVDS, link budget)
  ├── si_eye (eye diagram, mask testing, PRBS)
  ├── si_jitter (TIE, bathtub, decomposition, DDJ, clock jitter, phase noise)
  ├── si_s_parameters (S/T/Z conversion, mixed-mode, cascade, COM)
  ├── si_power_integrity (PDN, decap selection, SSN, plane resonance)
  ├── si_equalization (FFE, CTLE, DFE, ZF, LMS, PAM4)
  ├── si_crosstalk (NEXT, FEXT, bus analysis, mitigation)
  └── si_formal.lean (theorem statements and proofs)
```

## Research Frontiers (L9)
- 112G/224G PAM4: ADC-based vs analog SerDes architectures
- COM-based Automated Link Optimization (IEEE 802.3ck)
- ML-assisted Channel Equalization (neural network DFE)
- Die-to-Die Interconnect (UCIe standard)
- 6G Sub-THz Interconnect: dielectric waveguide, plasmonic TL
