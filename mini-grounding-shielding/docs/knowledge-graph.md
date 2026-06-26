# Knowledge Graph — mini-grounding-shielding

## L1: Definitions (Complete ✅)
| # | Definition | C Type | Location |
|---|-----------|--------|----------|
| 1 | Ground Type Classification (IEC 60364) | `ground_type_t` | grounding_core.h |
| 2 | Ground Topology | `ground_topology_t` | grounding_core.h |
| 3 | Ground Conductor Geometry | `ground_conductor_t` | grounding_core.h |
| 4 | Ground Impedance (DC+AC) | `ground_impedance_t` | grounding_core.h |
| 5 | Ground Plane Parameters | `ground_plane_t` | grounding_core.h |
| 6 | Ground Loop (Faraday) | `ground_loop_t` | grounding_core.h |
| 7 | Return Current Path | `return_current_path_t` | grounding_core.h |
| 8 | Ground Bounce (SSN) | `ground_bounce_t` | grounding_core.h |
| 9 | Bonding Configuration | `bonding_config_t` | grounding_core.h |
| 10 | Earth Electrode System | `earth_electrode_t` | grounding_core.h |
| 11 | Shield Material Properties | `shield_material_props_t` | shielding_core.h |
| 12 | Shielding Effectiveness | `shielding_effectiveness_t` | shielding_core.h |
| 13 | Aperture Parameters | `aperture_params_t` | shielding_core.h |
| 14 | Enclosure Configuration | `enclosure_config_t` | shielding_core.h |
| 15 | Cable Shield Configuration | `cable_shield_config_t` | shielding_core.h |
| 16 | Cable Shield Performance | `cable_shield_performance_t` | shielding_core.h |
| 17 | Field-Specific SE | `field_specific_se_t` | shielding_core.h |

## L2: Core Concepts (Complete ✅)
- Single-point vs. multi-point vs. hybrid grounding
- Skin effect and AC resistance
- Return current path physics (R → L transition)
- Ground loop formation (Faraday's law)
- Simultaneous switching noise (SSN)
- Electric / magnetic / plane wave shielding
- Schelkunoff decomposition (R + A + B)
- Wave impedance in near/far field
- Aperture leakage (slot antenna model)
- Cable transfer impedance Z_T
- Pigtail effect degradation
- Bonding for equipotential surfaces
- Earth electrode resistance

## L3: Mathematical Structures (Complete ✅)
- Complex impedance: Z(f) = R + jωL
- Skin depth: δ = √(ρ/(π·f·μ₀·μ_r))
- Shielding effectiveness: SE = R + A + B [dB]
- Absorption: A = 8.686·t/δ
- dB/linear conversion: G = 10^(dB/20)
- Wave impedance: Zw = E/H
- Near-field: Zw_E = Z₀·λ/(2πr), Zw_H = Z₀·2πr/λ
- Aperture SE = 20·log₁₀(λ/(2d))
- Transfer impedance: Z_T = V_out/(I_in·L)
- Power-sum combination for composite SE
- Inductance formulas (Grover): round wire, flat strap
- Microstrip impedance approximation

## L4: Fundamental Laws (Complete ✅)
| # | Theorem | Formula | Implementation |
|---|---------|---------|---------------|
| 1 | Schelkunoff Shielding | SE = R + A + B [dB] | `shielding_effectiveness_calculate()` |
| 2 | Faraday's Law (Ground Loop) | V_ind = -dΦ/dt = ω·B·A | `ground_loop_analyze()` |
| 3 | Skin Effect | J(d) = J₀·e^(-d/δ) | `skin_depth()` |
| 4 | Ampere's Law (Return Current) | Current spread J ∝ 1/(1+(d/h)²) | `return_current_path_calculate()` |
| 5 | Image Theory | L_reduced ≈ L_isolated/2 over plane | `wire_inductance_above_plane()` |
| 6 | Maximum Power Transfer | Z_match for minimum reflection | Stated in Lean |
| 7 | Reciprocity Theorem | Z_ij = Z_ji (coupling matrix) | Stated in Lean |

## L5: Algorithms (Complete ✅)
| # | Algorithm | Complexity | Implementation |
|---|-----------|-----------|---------------|
| 1 | Ground impedance Z(f) computation | O(1) | `ground_impedance_calculate()` |
| 2 | Schelkunoff SE computation | O(1) | `shielding_effectiveness_calculate()` |
| 3 | SE frequency sweep | O(N) | `se_frequency_sweep_compute()` |
| 4 | Wave impedance estimation | O(1) | `wave_impedance_estimate()` |
| 5 | Aperture SE analysis | O(1) | `aperture_se_calculate()` |
| 6 | Enclosure composite SE | O(1) | `enclosure_se_compute()` |
| 7 | Cable Z_T + pigtail analysis | O(1) | `cable_shield_performance_calc()` |
| 8 | Field-specific SE (E/H/PW) | O(1) | `field_specific_se_compute()` |
| 9 | Material optimization | O(1) | `material_optimization_calculate()` |
| 10 | Gasket SE design | O(1) | `gasket_se_calculate()` |
| 11 | Seam leakage analysis | O(1) | `seam_leakage_calculate()` |
| 12 | Waveguide-below-cutoff design | O(1) | `waveguide_below_cutoff_design()` |
| 13 | Vent shield design | O(1) | `ventilation_shield_design()` |
| 14 | Mesh shield calculation | O(1) | `mesh_shield_calculate()` |
| 15 | Earth electrode design | O(1) | `earth_electrode_design()` |
| 16 | Ground network analysis | O(N·F) | `grounding_network_analyze()` |
| 17 | PCB stackup analysis | O(1) | `pcb_ground_analyze()` |
| 18 | Impedance profile sweep | O(N) | `impedance_profile_compute()` |
| 19 | Conductor sizing | O(1) | `ground_conductor_size()` |

## L6: Canonical Problems (Complete ✅)
| # | Problem | Example |
|---|---------|---------|
| 1 | Faraday cage design | `example_faraday_cage.c` |
| 2 | PCB ground plane + SSN | `example_pcb_grounding.c` |
| 3 | Cable shield + pigtail vs. 360° | `example_cable_shielding.c` |
| 4 | Mixed-signal split plane | `split_plane_design_init/analyze()` |
| 5 | Enclosure with apertures/seams | `enclosure_se_compute()` |
| 6 | Earth electrode system | `earth_electrode_design()` |
| 7 | Ground loop in audio system | `audio_grounding_design()` |
| 8 | Chassis grounding | `chassis_ground_design()` |

## L7: Applications (Complete ✅)
| # | Application | Standard | Implementation |
|---|-------------|----------|---------------|
| 1 | Audio equipment grounding | AES48 | `audio_grounding_design()` |
| 2 | Medical device isolation | IEC 60601-1 | `medical_isolated_ground_design()` |
| 3 | Automotive EMC grounding | CISPR 25 | `automotive_ground_system_analyze()` |
| 4 | Aerospace grounding | DO-160, MIL-STD-464 | `aerospace_grounding_design()` |
| 5 | System EMC budget | MIL-STD-464C | `system_emc_budget_compute()` |

## L8: Advanced Topics (Complete ✅)
| # | Topic | Implementation |
|---|-------|---------------|
| 1 | Stochastic Monte Carlo grounding | `stochastic_ground_analysis()` |
| 2 | 2D mesh ground model (FDM) | `mesh_ground_model_solve()` |
| 3 | Thermal-electrical bonding | `thermal_electrical_bonding_analyze()` |
| 4 | Mixed-signal partitioning optimization | `mixed_signal_partitioning_optimize()` |

## L9: Research Frontiers (Partial ⚠️)
- Nanomaterial shielding (graphene, CNT) — documented
- Metamaterial shielding surfaces — documented
- Reconfigurable active shielding — documented
