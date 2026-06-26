# Course Tree — mini-esd-protection

## Prerequisites (What You Must Know First)

```
                    ┌─────────────────────────────────────────┐
                    │       mini-esd-protection               │
                    │   (ESD Protection Theory & Design)       │
                    └─────────────────────────────────────────┘
                                      │
              ┌───────────────────────┼───────────────────────┐
              │                       │                       │
    ┌─────────▼─────────┐  ┌─────────▼─────────┐  ┌─────────▼─────────┐
    │ mini-circuit-     │  │ mini-signal-      │  │ mini-electro-     │
    │ analysis          │  │ system-theory     │  │ magnetic-wave     │
    │ (KVL/KCL, RLC)    │  │ (Fourier, BW)     │  │ (Maxwell, Fields) │
    └───────────────────┘  └───────────────────┘  └───────────────────┘
              │                       │                       │
    ┌─────────▼─────────┐  ┌─────────▼─────────┐  ┌─────────▼─────────┐
    │ mini-semiconductor│  │ mini-filter-theory│  │ mini-pcb-layout   │
    │ physics (PN, MOS) │  │ (LP/HP/BP design) │  │ (transmission line)│
    └───────────────────┘  └───────────────────┘  └───────────────────┘
```

## Knowledge Dependency Tree

### Layer 0: Prerequisites
- DC circuit analysis (Ohm's Law, KVL, KCL)
- Semiconductor physics (PN junction, MOS capacitor)
- Electromagnetic theory (Maxwell's equations, wave propagation)
- Transmission line theory (characteristic impedance, reflection)

### Layer 1: ESD Fundamentals (mini-esd-protection L1-L3)
- ESD models: HBM, CDM, MM, IEC, TLP
- Discharge waveform mathematics (double-exponential)
- Protection device physics (TVS, MOV, GDT, polymer)

### Layer 2: Protection Design (mini-esd-protection L4-L6)
- Paschen's Law → spark gap design
- Wunsch-Bell model → device failure limits
- Maximum power transfer → impedance matching
- PCB layout: via design, guard traces, ground planes

### Layer 3: Applications (mini-esd-protection L7)
- USB protection (2.0, 3.1, Type-C)
- Automotive CAN/LIN/FlexRay (ISO 10605)
- Ethernet (PoE, 10GBASE-T)
- Medical devices (IEC 60601-1-2)
- Mobile phones (system-level co-design)

### Layer 4: Advanced Topics (mini-esd-protection L8-L9)
- Stochastic failure rate (Monte Carlo)
- Adaptive clamping (Lyapunov stability)
- Markov blanket fault isolation
- RIS-based active ESD cancellation (research)

## Related Modules in mini-electronic-info

```
18. mini-emc-signal-integrity/
├── mini-emc-basics/          ← EMC fundamentals
├── mini-emi-suppression/     ← EMI filtering (complementary to ESD)
├── mini-esd-protection/      ← THIS MODULE
├── mini-grounding-shielding/ ← Ground design for ESD
├── mini-high-speed-si/       ← Signal integrity vs. ESD capacitance
├── mini-pcb-layout/          ← PCB implementation of ESD rules
├── mini-power-integrity/     ← Power rail clamp design
└── mini-emc-compliance/      ← IEC 61000-4-2 certification
```

## Research Frontiers (L9)

1. **RIS for ESD Field Cancellation** — Reconfigurable Intelligent Surfaces that actively shape the near-field to create E-field nulls at protected ICs. Requires sub-wavelength element spacing at ESD bandwidth (~350 MHz → λ ≈ 0.86 m → elements < 5 cm feasible with PCB metasurfaces).

2. **THz ESD Detection** — CDM pulses have < 400 ps rise time → bandwidth > 875 GHz. Ultrafast sampling oscilloscopes (equivalent-time) can now characterize CDM; real-time THz ESD detection remains a research topic.

3. **Quantum ESD Protection** — Single-photon avalanche diode (SPAD) structures modified for ESD triggering. The dark count rate of SPADs could provide a natural ESD "early warning" mechanism with sub-ps response times.
