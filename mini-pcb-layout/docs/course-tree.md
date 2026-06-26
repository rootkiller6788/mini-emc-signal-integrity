# Course Tree — mini-pcb-layout

## Prerequisites (What You Need Before This Module)

```
mini-pcb-layout
├── mini-emc-basics (EMC fundamentals: emissions, susceptibility, coupling paths)
├── mini-grounding-shielding (grounding theory, Faraday cage principles)
├── mini-high-speed-si (signal integrity: impedance, reflections, crosstalk)
├── mini-power-integrity (PDN design: target impedance, decoupling)
├── mini-emc-compliance (EMC standards: FCC, CISPR, IEC 61000)
└── mini-emi-suppression (filtering, ferrites, CM chokes)
```

## Knowledge Dependencies (Topic-Level)

### Partitioning
- Depends on: EMC basics (coupling paths), grounding theory
- Teaches: Zone types, adjacency rules, bridge optimization

### Ground Plane Design
- Depends on: EM field theory (image currents, skin depth)
- Teaches: Plane impedance, return path analysis, cavity resonance

### EMC Routing
- Depends on: Transmission line theory, crosstalk analysis
- Teaches: 3W/20H rules, bend analysis, length matching

### Component Placement
- Depends on: Decoupling theory, thermal management
- Teaches: Decap placement radius, loop area minimization

### Shielding
- Depends on: EM shielding theory, aperture theory
- Teaches: Via fence design, guard rings, edge stitching

### I/O Filtering
- Depends on: Filter theory, connector/cable EM modeling
- Teaches: Filter design, pin assignment, ferrite selection

## What This Module Enables (Downstream)

```
mini-pcb-layout
├── mini-4layer-high-speed-layout (practical 4-layer stackup design)
├── mini-component-placement-strategy (advanced placement algorithms)
├── mini-power-supply-design-practice (practical DC-DC layout)
├── mini-emc-emi-test-practice (pre-compliance testing)
└── mini-rf-circuit-debugging (RF layout issues)
```
