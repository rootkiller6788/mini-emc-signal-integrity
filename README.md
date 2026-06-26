# Mini EMC & Signal Integrity

A collection of **from-scratch, zero-dependency C implementations** of university-level electromagnetic compatibility (EMC), signal integrity (SI), and power integrity (PI) theory. Each module maps to MIT (and other top-tier university) courses, bridging theory and practice by translating textbook equations into runnable C code.

## Sub-Modules

| Sub-Module | Topics | Key Courses |
|------------|--------|-------------|
| [mini-emc-basics](mini-emc-basics/) | EMC fundamentals, decibel math, signal spectra (trapezoidal), near/far-field, shielding effectiveness, filtering, measurement (LISN, spectrum analyzer) | MIT 6.630, Stanford EE247, Illinois ECE 451 |
| [mini-emc-compliance](mini-emc-compliance/) | EMC compliance framework, conductive/capacitive/inductive/radiative coupling, conducted & radiated emissions, filter design, immunity testing (ESD, EFT, Surge) | Georgia Tech ECE 6350, TU Munich HF Eng. |
| [mini-emi-suppression](mini-emi-suppression/) | EMI filter synthesis (L/C/LC/CL/PI/T topologies), ferrite beads, CM chokes, X/Y capacitors, switching converter noise, CISPR/FCC/MIL-STD standards | MIT 6.630, Berkeley EE117, Michigan EECS 411 |
| [mini-esd-protection](mini-esd-protection/) | ESD discharge models (HBM, CDM, MM), TVS diode/varistor device physics, protection circuit topologies, ESD-optimized PCB layout, IEC 61000-4-2 | MIT 6.630, Stanford EE247 |
| [mini-grounding-shielding](mini-grounding-shielding/) | Grounding systems (single/multi-point, hybrid), shielding theory (SE = R + A + B), aperture leakage, cavity resonance, gasket & transfer impedance | MIT 6.630, Stanford EE247, TU Munich HF Eng. |
| [mini-high-speed-si](mini-high-speed-si/) | Transmission line theory, crosstalk (NEXT/FEXT), differential signaling, equalization (CTLE/DFE), eye diagram, jitter decomposition, S-parameters, PDN | Stanford EE247, Illinois ECE 451, Georgia Tech ECE 6350 |
| [mini-pcb-layout](mini-pcb-layout/) | Ground plane design & return path, I/O connector filter layout, zone partitioning, component placement, trace routing (3W/20H rules), via fences & guard rings | MIT 6.630, Stanford EE247 |
| [mini-power-integrity](mini-power-integrity/) | PDN frequency analysis, decoupling capacitor models & selection, target impedance, RLC network simulation, noise coupling & optimization | Stanford EE247, Illinois ECE 451 |

## Design Philosophy

- **Zero external dependencies** — pure C (C99/C11), only `libc` and `libm`
- **Self-contained modules** — each directory has its own `Makefile`, `include/`, `src/`, `examples/`, `demos/`, `tests/`
- **Theory-to-code mapping** — every module includes `docs/` with course-alignment notes
- **Practical demos** — LISN measurement simulation, EMI filter design tools, eye diagram analyzers, PDN impedance profilers, and more

## Building

Each module is standalone. Navigate to a module directory and run:

```bash
cd mini-emc-basics
make all    # build everything
make test   # run tests
```

Requires **GCC** and **GNU Make**.

## Project Structure

```
mini-emc-signal-integrity/
├── mini-emc-basics/              # EMC fundamentals: dB math, spectra, near/far field, shielding, filtering, measurement
├── mini-emc-compliance/          # EMC compliance: coupling mechanisms, emission modeling, filter design, immunity testing
├── mini-emi-suppression/         # EMI suppression: filter synthesis, ferrite beads, CM chokes, noise analysis, standards
├── mini-esd-protection/          # ESD protection: discharge models, TVS devices, protection circuits, PCB layout
├── mini-grounding-shielding/     # Grounding & shielding: system topology, SE theory, aperture leakage, gaskets
├── mini-high-speed-si/           # High-speed SI: transmission lines, crosstalk, equalization, eye diagrams, jitter
├── mini-pcb-layout/              # PCB layout: ground planes, I/O filtering, partitioning, placement, routing, shielding
└── mini-power-integrity/         # Power integrity: PDN analysis, decoupling capacitors, RLC simulation, optimization
```

## License

MIT
