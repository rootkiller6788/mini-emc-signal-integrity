# Course Tree ? EMC Basics Prerequisites

## Pre-requisite Knowledge

```
Basic Circuit Theory (KVL/KCL, Ohm's Law)
    ?? Analog Electronics (amplifiers, filters)
    ?? Digital Electronics (logic, switching)
    ?? Electromagnetic Theory (fields, waves)
        ?? Signal Theory (Fourier, spectrum)
            ?? Transmission Line Theory
                ?? Signal Integrity
                    ?? EMC BASICS ? YOU ARE HERE
                        ?? mini-emc-compliance (standards, testing)
                        ?? mini-emi-suppression (filtering, snubbers)
                        ?? mini-esd-protection
                        ?? mini-grounding-shielding
                        ?? mini-high-speed-si
                        ?? mini-pcb-layout
                        ?? mini-power-integrity
```

## Dependency Graph

| Module | Depends On | Knowledge Transfer |
|--------|-----------|-------------------|
| mini-emc-basics | mini-signal-basis, mini-circuit-analysis, mini-electromagnetic-wave | Fourier, circuits, fields |
| mini-emc-compliance | mini-emc-basics | Limits, measurement chain |
| mini-emi-suppression | mini-emc-basics, mini-analog-electronics | Filtering, coupling |
| mini-grounding-shielding | mini-emc-basics, mini-electromagnetic-wave | SE theory, materials |
| mini-high-speed-si | mini-emc-basics, mini-digital-electronics | TL, crosstalk, termination |
| mini-pcb-layout | mini-emc-basics, mini-high-speed-si | Z0 control, stackup, routing |
| mini-power-integrity | mini-emc-basics, mini-circuit-analysis | PDN, decoupling |

## Knowledge Flow into This Module

1. **Signal Theory** ? Fourier spectrum of digital signals, bandwidth concepts
2. **Circuit Analysis** ? Impedance, transfer functions, filter design
3. **EM Theory** ? Maxwell equations, plane waves, skin depth, wave impedance
4. **Analog Electronics** ? Filter topologies, amplifier noise coupling
5. **Digital Electronics** ? Rise time, switching noise, simultaneous switching