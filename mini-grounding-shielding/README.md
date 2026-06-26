# mini-grounding-shielding

Grounding & Shielding — complete implementation of grounding theory (impedance, loops, planes, earth electrodes) and electromagnetic shielding (Schelkunoff theory, apertures, enclosures, cables, gaskets).

## Module Status: COMPLETE ✅

- **L1 Definitions**: Complete (17 core data structures)
- **L2 Core Concepts**: Complete (13 concepts)
- **L3 Mathematical Structures**: Complete (12 mathematical models)
- **L4 Fundamental Laws**: Complete (7 theorems — Schelkunoff, Faraday, skin effect, image theory)
- **L5 Algorithms**: Complete (19 algorithms)
- **L6 Canonical Problems**: Complete (8 problems, 3 end-to-end examples)
- **L7 Applications**: Complete (5 real-world applications — audio, medical, automotive, aerospace, system budget)
- **L8 Advanced Topics**: Complete (4 topics — stochastic, mesh FDM, thermal, partitioning)
- **L9 Research Frontiers**: Partial (documented)

## Code Metrics

| Metric | Value |
|--------|-------|
| Header files (.h) | 5 files, 837 lines |
| Source files (.c) | 5 files, 2779 lines |
| Lean 4 formalization | 1 file, 200+ lines |
| **include/ + src/ total** | **~3800 lines** |
| Test coverage | 27 tests, all passing |
| Examples | 3 end-to-end examples |

## Core Definitions (L1)

| Definition | C Type | Description |
|-----------|--------|-------------|
| Ground Type | `ground_type_t` | Safety, signal, chassis, earth, lightning |
| Ground Topology | `ground_topology_t` | Single/multi-point, hybrid, floating |
| Ground Conductor | `ground_conductor_t` | Geometry + material properties |
| Ground Impedance | `ground_impedance_t` | Z(f) = R_DC + R_AC(f) + jωL |
| Ground Plane | `ground_plane_t` | PCB plane: DC/AC resistance, resonance |
| Ground Loop | `ground_loop_t` | Area, B-field, induced V/I |
| Return Current Path | `return_current_path_t` | Current spread, loop inductance |
| Ground Bounce (SSN) | `ground_bounce_t` | V = N·L·di/dt |
| Bonding Config | `bonding_config_t` | Strap geometry, corrosion potential |
| Earth Electrode | `earth_electrode_t` | Rod, soil resistivity, grid |
| Shield Material | `shield_material_props_t` | sigma, mu_r, epsilon_r |
| Shielding Effectiveness | `shielding_effectiveness_t` | SE = R + A + B [dB] |
| Aperture Parameters | `aperture_params_t` | Slot/circular, cutoff frequency |
| Enclosure Config | `enclosure_config_t` | Dimensions, seams, gaskets |
| Cable Shield | `cable_shield_config_t` | Braid coverage, Z_T |
| Field-Specific SE | `field_specific_se_t` | E-field/H-field/plane-wave SE |

## Core Theorems (L4)

| Theorem | Formula | Implementation |
|---------|---------|---------------|
| Schelkunoff Shielding | SE = R + A + B = 168-10log(μf/σ) + 8.686t/δ + B [dB] | `shielding_effectiveness_calculate()` |
| Faraday's Law | V_ind = ω·B·A | `ground_loop_analyze()` |
| Skin Effect | J(d) = J₀·e^(-d/δ) | `skin_depth()` |
| Image Theory | L ≈ (μ₀L/2π)·ln(2h/r) | `wire_inductance_above_plane()` |
| Absorption Loss | A = 8.686·t/δ | `shielding_effectiveness_calculate()` |
| Aperture SE | SE = 20·log₁₀(λ/(2d)) | `aperture_se_calculate()` |
| Reciprocity | Z_ij = Z_ji | Lean formalization |

## Core Algorithms (L5)

| Algorithm | Complexity | Location |
|-----------|-----------|----------|
| Z(f) impedance computation | O(1) | `ground_impedance_calculate()` |
| Schelkunoff SE (full model) | O(1) | `shielding_effectiveness_calculate()` |
| SE frequency sweep | O(N) | `se_frequency_sweep_compute()` |
| Field-specific SE (E/H/PW) | O(1) | `field_specific_se_compute()` |
| Enclosure composite SE | O(1) | `enclosure_se_compute()` |
| Cable Z_T + pigtail | O(1) | `cable_shield_performance_calc()` |
| Material optimization | O(1) | `material_optimization_calculate()` |
| Earth electrode design | O(1) | `earth_electrode_design()` |
| Ground bounce (SSN) | O(1) | `ground_bounce_calculate()` |
| PCB stackup impedance | O(1) | `pcb_ground_analyze()` |
| Stochastic Monte Carlo | O(N) | `stochastic_ground_analysis()` |
| 2D mesh FDM solver | O(N·iter) | `mesh_ground_model_solve()` |
| Impedance profile sweep | O(N) | `impedance_profile_compute()` |

## Classic Problems (L6)

| Problem | Example File |
|---------|-------------|
| Faraday cage design | `examples/example_faraday_cage.c` |
| PCB grounding + SSN | `examples/example_pcb_grounding.c` |
| Cable shield + pigtail vs. 360° | `examples/example_cable_shielding.c` |

## Nine-School Curriculum Mapping

| School | Course | Topics |
|--------|--------|--------|
| MIT | 6.013 EM Waves | Wave impedance, shielding, Faraday |
| Stanford | EE247 | Skin depth, material SE |
| Berkeley | EE117 EM | Ground planes, image theory |
| Michigan | EECS 411 | Enclosure design, waveguide cutoff |
| Georgia Tech | ECE 6350 EM | Aperture + seam theory |
| TU Munich | HF Engineering | Cable shielding, connectors |
| ETH | 227-0455 EM | Schelkunoff theory |
| Tsinghua | Electromagnetic Fields | Grounding fundamentals |

## Build & Run

```bash
make          # Build tests + all examples
make test     # Run test suite (27 tests)
make examples # Build examples only
make clean    # Clean build artifacts

./tests/test_ground_shield          # Run tests
./examples/example_faraday_cage     # Faraday cage SE design
./examples/example_pcb_grounding    # PCB grounding analysis
./examples/example_cable_shielding  # Cable shielding + pigtail
```

## File Structure

```
mini-grounding-shielding/
├── README.md              # This file
├── Makefile               # Build system
├── include/               # 5 header files
│   ├── grounding_core.h
│   ├── shielding_core.h
│   ├── grounding_methods.h
│   ├── shielding_methods.h
│   └── emc_ground_shield.h
├── src/                   # 5 C files + 1 Lean file
│   ├── grounding_core.c
│   ├── shielding_core.c
│   ├── grounding_methods.c
│   ├── shielding_methods.c
│   ├── emc_applications.c
│   └── ground_shield_lean.lean
├── tests/
│   └── test_ground_shield.c
├── examples/              # 3 end-to-end examples
│   ├── example_faraday_cage.c
│   ├── example_pcb_grounding.c
│   └── example_cable_shielding.c
├── docs/                  # 5 knowledge documents
│   ├── knowledge-graph.md
│   ├── coverage-report.md
│   ├── gap-report.md
│   ├── course-alignment.md
│   └── course-tree.md
├── demos/
└── benches/
```

## References

- Paul, C.R., *Introduction to Electromagnetic Compatibility*, 2nd ed., Wiley, 2006.
- Ott, H.W., *Electromagnetic Compatibility Engineering*, Wiley, 2009.
- Schelkunoff, S.A., *Electromagnetic Waves*, Van Nostrand, 1943.
- Johnson, H. & Graham, M., *High-Speed Digital Design*, Prentice Hall, 1993.
- Bogatin, E., *Signal and Power Integrity — Simplified*, 2nd ed., Prentice Hall, 2010.
- IEEE Std 80-2013, *Guide for Safety in AC Substation Grounding*.
- MIL-STD-464C, *Electromagnetic Environmental Effects*.
- IEC 60601-1:2005, *Medical Electrical Equipment Safety*.
- CISPR 25:2016, *Vehicles — Radio Disturbance Characteristics*.

---

*Built to SKILL.md standard — knowledge-first, code-as-carrier.*
