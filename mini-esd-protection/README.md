# mini-esd-protection

ESD (Electrostatic Discharge) Protection Theory & Implementation — Models, devices, circuit design, PCB layout, and system-level co-design in C with Lean 4 formalization.

## Module Status: COMPLETE ✅

- **L1-L6**: Complete
- **L7**: Complete (5 applications: USB 3.1, CAN, Ethernet, Mobile, Medical)
- **L8**: Partial (3/5 runtime implemented + 2/5 Lean-formalized)
- **L9**: Partial (documented in Lean, no runtime implementation per SKILL.md)

| Level | Status | Score |
|-------|--------|-------|
| L1 — Definitions | Complete | 2 |
| L2 — Core Concepts | Complete | 2 |
| L3 — Math Structures | Complete | 2 |
| L4 — Fundamental Laws | Complete | 2 |
| L5 — Algorithms/Methods | Complete | 2 |
| L6 — Canonical Problems | Complete | 2 |
| L7 — Applications | Complete | 2 |
| L8 — Advanced Topics | Partial | 1 |
| L9 — Research Frontiers | Partial | 1 |
| **Total** | | **16/18** |

**Line Count**: include/ + src/ = **5005 lines** (threshold: 3000) ✅

---

## Core Definitions

### ESD Models
| Model | Standard | R_source | C_storage | Key Feature |
|-------|----------|----------|-----------|-------------|
| HBM | JS-001 | 1500 Ω | 100 pF | Human body static discharge |
| CDM | JESD22-C101 | ~1 Ω | 4-30 pF | Device self-discharge (fastest) |
| MM | JESD22-A115 | ~0 Ω | 200 pF | Machine model (oscillatory) |
| IEC Contact | IEC 61000-4-2 | 330 Ω | 150 pF | System-level ESD |
| IEC Air | IEC 61000-4-2 | 330 Ω + arc | 150 pF | Air discharge |
| TLP | ANSI/ESD STM5.5.1 | 50 Ω | — | Device characterization |

### Protection Device Types
| Type | V_clamp Range | C_j Range | Response Time | Key Application |
|------|---------------|-----------|---------------|-----------------|
| TVS Uni | 3-400 V | 0.3-500 pF | < 1 ps | General I/O |
| TVS Bi | 3-400 V | 0.3-500 pF | < 1 ps | Differential pairs |
| MOV | 10-1000 V | 50-5000 pF | 500 ps-5 ns | Power lines |
| GDT | 10-30 V (arc) | 1-5 pF | 50-500 ns | Telecom/Power |
| Polymer | 5-30 V | 0.05-1 pF | < 1 ns | High-speed data |
| Thyristor | 5-200 V | 10-100 pF | 1-5 ns | Telecom protection |

## Core Theorems

### Wunsch-Bell Thermal Failure (1968)
```
P_failure = A · √(π · K · ρ · C_p / t_pulse)

For Si at 100 ns: P_f ≈ 8.8 mW/μm²
Adiabatic regime: t_pulse < d²/α (heat diffusion time)
```

### Paschen's Law for ESD Spark Gap (1889)
```
V_bd = B · p · d / [ln(A · p · d) - ln(ln(1 + 1/γ))]

For air (STP): V_bd ≈ 3.0 × 10⁶ · d (d in meters, d >> 7.5 μm)
Minimum breakdown: ~327 V at d ≈ 7.5 μm
```

### Maximum Power Transfer (ESD Context)
```
P_max = V_oc² / (4 · R_source)

Matched condition: R_load = R_source for maximum energy delivery
Guide: choose TVS R_dyn to minimize not maximize power transfer
```

### ESD Bandwidth
```
BW_ESD ≈ 0.35 / t_rise

HBM (t_rise ≈ 2 ns): BW ≈ 175 MHz
CDM (t_rise ≈ 200 ps): BW ≈ 1.75 GHz
IEC (t_rise ≈ 0.8 ns): BW ≈ 437 MHz
```

### Adiabatic Heating
```
ΔT = E_absorbed / (m · c_p)

Si: c_p = 712 J/(kg·K), ρ = 2330 kg/m³, T_melt = 1687 K
ESD failure at T_junction > T_melt
```

### Ground Bounce from ESD
```
V_bounce = L_gnd · dI/dt + R_gnd · I

IEC 8 kV: I_peak = 30 A, t_rise = 1 ns
→ dI/dt = 30 GA/s
→ V_bounce = 60 V for L_gnd = 2 nH (dangerous!)
```

## Core Algorithms

| Algorithm | Formula | Complexity | Implementation |
|-----------|---------|------------|----------------|
| TVS Clamp Selection | V_RWM > V_sig, V_clamp < V_IC, C_j < C_max | O(n) over candidates | `esd_select_tvs_clamp_voltage()` |
| Two-Stage Decoupling | R = (V_1 - V_2) / I_pp2 | O(1) | `esd_two_stage_resistance()` |
| PI Filter Design | C = 1/(π·Z0·f_cutoff), L = Z0/(π·f_cutoff) | O(1) | `esd_pi_filter_design()` |
| MNA Transient Solver | (G + C/dt)·V_new = I + C/dt·V_old | O(n³) for dense | `esd_mna_solve_step()` |
| Via Count Optimization | N = ceil(L_via / L_target) | O(1) | `esd_stitching_via_count()` |
| Stackup FOM | Weighted score: 6 metrics | O(1) | `esd_stackup_evaluate()` |
| Device Comparison | Multi-criteria weighted scoring | O(1) | `esd_compare_devices()` |
| HBM Peak Current | I = V / 1500 | O(1) | `esd_hbm_peak_current()` |
| IEC Peak Current | I = 3.75 · V_kV | O(1) | `esd_iec_peak_current()` |
| CDM Peak Current | I = V · √(C / L) | O(1) | `esd_cdm_peak_current()` |

## Classic Problems

1. **USB 2.0 ESD Protection** — 480 Mbps, C_j < 3 pF, IEC Level 4 (±8 kV)
2. **Automotive CAN Bus ESD** — ISO 10605 ±25 kV, 24V-tolerant, GDT+TVS cascade
3. **Gigabit Ethernet ESD** — Transformer isolation, PoE, Bob Smith termination
4. **PCB Stackup ESD Evaluation** — Multi-layer comparison, via optimization, flashover
5. **HDMI 2.0 ESD Protection** — 6 Gbps/lane, C_j < 0.5 pF
6. **RS-485 Industrial ESD** — Long cable, outdoor, high-energy surge

## Course Mapping

| School | Courses | ESD Topics |
|--------|---------|------------|
| **MIT** | 6.630 EM, 6.002 Circuits, 6.004 Comp. Structures | ESD field coupling, TVS clamping, I/O ESD design |
| **Stanford** | EE247, EE314, EE315 | Optical ESD, RF ESD, gate oxide reliability |
| **Berkeley** | EE16A/B, EE117, EE225D, EE290C | Basic ESD, field theory, on-chip protection, CDM |
| **Illinois** | ECE 451, ECE 482, ECE 483 | EM coupling, MOV surge, snapback physics |
| **Michigan** | EECS 411, EECS 413, EECS 522 | Microwave ESD, automotive, TCAD simulation |
| **Georgia Tech** | ECE 6350, ECE 6412, ECE 6422 | EM modeling, failure analysis, power clamp |
| **TU Munich** | HF Engineering, Electronic Circuits, EMC | mm-wave ESD, device physics, IEC compliance |
| **ETH Zurich** | 227-0455, 227-0166, 227-0110 | Paschen's Law, chip-level ESD, PCB ESD design |
| **Tsinghua** | 电磁场, 模拟IC, 电磁兼容 | ESD Maxwell, snapback, system-level test |

## Build & Test

```bash
make          # Build library and test binary
make test     # Build and run all tests (>60 test cases)
make examples # Build all 3 examples
make clean    # Remove artifacts
```

## File Structure

```
mini-esd-protection/
├── Makefile                              # GCC build system
├── README.md                             # This file (COMPLETE ✅)
├── include/
│   ├── esd_protection.h                  # Core types, enums, API (500+ lines)
│   ├── esd_models.h                      # ESD model waveforms (200+ lines)
│   ├── esd_devices.h                     # Protection device models (200+ lines)
│   ├── esd_circuit.h                     # Protection circuit analysis (250+ lines)
│   └── esd_layout.h                      # PCB layout design rules (250+ lines)
├── src/
│   ├── esd_protection_core.c             # Waveform, energy, simulation, algorithms
│   ├── esd_models_impl.c                 # HBM, CDM, MM, IEC, TLP models
│   ├── esd_devices_impl.c                # TVS, MOV, GDT, polymer device physics
│   ├── esd_circuit_impl.c                # MNA, pi-filter, rail clamp, IO synthesis
│   ├── esd_layout_impl.c                 # Trace, via, plane, connector analysis
│   ├── esd_applications.c                # USB 3.1, CAN, Ethernet, Medical, Mobile
│   └── esd_formal.lean                   # Lean 4 formalization (no sorries!)
├── tests/
│   └── test_esd_protection.c             # 60+ test cases, all L1-L8 covered
├── examples/
│   ├── example_usb_esd_design.c          # USB 2.0 complete ESD design
│   ├── example_auto_can_esd.c            # Automotive CAN bus ISO 10605 design
│   └── example_pcb_stackup_esd.c         # PCB stackup ESD immunity evaluation
├── docs/
│   ├── knowledge-graph.md                # L1-L9 knowledge coverage table
│   ├── coverage-report.md                # Coverage assessment
│   ├── gap-report.md                     # Missing items & priorities
│   ├── course-alignment.md               # Nine-school course mapping
│   └── course-tree.md                    # Prerequisite dependency tree
├── benches/
└── demos/
```

## References

- Paul, C.R. (2006). *Introduction to Electromagnetic Compatibility*, 2nd ed. Wiley.
- Ott, H.W. (2009). *Electromagnetic Compatibility Engineering*. Wiley.
- Duvvury, C. & Amerasekera, A. (2002). *ESD in Silicon Integrated Circuits*, 2nd ed. Wiley.
- Voldman, S.H. (2004). *ESD: Physics and Devices*. Wiley.
- IEC 61000-4-2: Electromagnetic Compatibility — Testing and Measurement — ESD Immunity Test.
- ANSI/ESDA/JEDEC JS-001-2017: Human Body Model (HBM).
- JESD22-C101: Charged Device Model (CDM).
- ISO 10605: Road vehicles — Test methods for electrical disturbances from ESD.
- IEC 60601-1-2: Medical Electrical Equipment — EMC Requirements.
- Wunsch, D.C. & Bell, R.R. (1968). "Determination of Threshold Failure Levels of Semiconductor Diodes..." *IEEE TNS*, 15(6).
- Paschen, F. (1889). "Ueber die zum Funkenübergang..." *Annalen der Physik*, 273(5).
- Widrow, B. & Hoff, M.E. (1960). "Adaptive Switching Circuits". *IRE WESCON*.
