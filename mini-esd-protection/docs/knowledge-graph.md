# Knowledge Graph — mini-esd-protection

## L1: Definitions
| # | Term | Definition | C Location | Lean Location |
|---|------|-----------|------------|---------------|
| 1 | ESD Model | Discharge classification (HBM, CDM, MM, IEC, TLP) | `esd_model_t` enum in `esd_protection.h` | `ESDModel` inductive |
| 2 | TVS Device | Transient Voltage Suppressor diode parameters | `esd_device_params_t` in `esd_protection.h` | `TVSDeviceParams` structure |
| 3 | ESD Waveform | Double-exponential current waveform parameters | `esd_waveform_params_t` | `ESDWaveform` structure |
| 4 | Protection Network | Multi-stage ESD protection circuit | `esd_protection_network_t` | `ProtectionNetworkSafe` |
| 5 | PCB Layout | ESD-optimized PCB geometry parameters | `esd_layout_params_t` | — |
| 6 | ESD Gun | IEC 61000-4-2 ESD simulator circuit params | `esd_gun_params_t` | — |
| 7 | ESD Class | Sensitivity classification (0, 1A-1C, 2, 3A, 3B) | `esd_sensitivity_class_t` | — |
| 8 | Clamping Condition | V_clamp < V_IC_failure for effective protection | — | `ClampingCondition` |
| 9 | Signal Integrity Compat | ESD protection not degrading signal BW | — | `SignalIntegrityCompat` |

## L2: Core Concepts
| # | Concept | Description | Implementation |
|---|---------|-------------|---------------|
| 1 | HBM Discharge | Human Body Model: 1.5kΩ, 100pF | `esd_hbm_current_waveform()` |
| 2 | CDM Discharge | Charged Device Model: ~1Ω discharge | `esd_cdm_current_waveform()` |
| 3 | IEC Waveform | Two-exponential model per IEC 61000-4-2 | `esd_iec_current_waveform()` |
| 4 | TLP Measurement | Transmission Line Pulse for device I-V | `esd_tlp_current_waveform()` |
| 5 | TVS I-V Curve | Leakage → Breakdown → Clamping regions | `esd_tvs_current()` |
| 6 | Varistor Nonlinearity | I = k·V^α with α >> 1 | `esd_varistor_current()` |
| 7 | GDT Arc | Gas discharge tube spark-over and arc | `esd_gdt_sparkover_voltage()` |
| 8 | Polymer Trigger | Voltage-triggered insulator-conductor transition | `esd_polymer_current()` |
| 9 | Transfer Impedance | Protection circuit impedance vs frequency | `esd_transfer_impedance()` |
| 10 | Voltage Division | ESD voltage split between source and protection | `esd_voltage_division()` |
| 11 | Two-Stage Protection | Coarse + fine protection with decoupling | `esd_two_stage_decoupling()` |
| 12 | Rail Clamp | Active MOSFET VDD-VSS clamp | `esd_rail_clamp_design()` |

## L3: Mathematical Structures
| # | Structure | Description | Implementation |
|---|-----------|-------------|---------------|
| 1 | Double-Exponential | I(t) = I_pk·(e^{-t/τd} - e^{-t/τr}) | Waveform generation functions |
| 2 | Trapezoidal Integration | E = ∫ v(t)·i(t) dt | `esd_energy_trapezoidal()` |
| 3 | RC Discharge | V(t) = V₀·e^{-t/RC} | `esd_rc_discharge()` |
| 4 | RLC Transient | Underdamped/overdamped/critically damped | `esd_rlc_discharge()` |
| 5 | Jones Calculus | 2×2 matrix for ESD field transmission | — (L9) |
| 6 | Miller Multiplication | M = 1/(1-(V/V_BR)^m) | `esd_tvs_breakdown_current()` |
| 7 | MNA Solver | Modified Nodal Analysis for transient | `esd_mna_solve_step()` |
| 8 | Field Coupling | E-field, B-field from ESD source | `esd_e_field_point_charge()`, `esd_b_field_current()` |
| 9 | Mutual Inductance | M between parallel PCB traces | `esd_mutual_inductance_parallel()` |
| 10 | Microstrip Model | Z₀, ε_eff, C', L' for microstrip | `esd_microstrip_impedance()` |

## L4: Fundamental Laws
| # | Law | Formula | Implementation |
|---|-----|---------|---------------|
| 1 | Paschen's Law | V_bd = B·p·d / ln(A·p·d) - ln(ln(1+1/γ)) | `esd_paschen_breakdown()` |
| 2 | Wunsch-Bell | P_fail = A·√(π·κ·ρ·c_p / t) | `esd_wunsch_bell_failure_power()` |
| 3 | Max Power Transfer | P_max = V_oc²/(4·R_s) | `esd_max_power_transfer()` |
| 4 | Adiabatic Heating | ΔT = E/(m·c_p) | `esd_adiabatic_temp_rise()` |
| 5 | Reflection Coefficient | Γ = (Z_L-Z₀)/(Z_L+Z₀) | `esd_reflection_coefficient()` |
| 6 | Faraday's Law | V = L·dI/dt (induced voltage) | `esd_induced_voltage()` |
| 7 | Ampere's Law | B = μ₀·I/(2π·r) | `esd_b_field_current()` |
| 8 | Coulomb's Law | E = Q/(4π·ε₀·r²) | `esd_e_field_point_charge()` |
| 9 | Shockley Equation | I = I_s·(e^{V/nV_T} - 1) | `esd_tvs_leakage_current()` |
| 10 | Bandwidth-Rise Time | BW = 0.35/t_rise | `esd_bandwidth_from_rise_time()` |

## L5: Algorithms/Methods
| # | Algorithm | Description | Implementation |
|---|-----------|-------------|---------------|
| 1 | TVS Selection | Optimal V_RWM/V_clamp for signal line | `esd_select_tvs_clamp_voltage()` |
| 2 | Two-Stage Sizing | Decoupling R/L computation | `esd_two_stage_resistance()` |
| 3 | PI Filter Design | C-L-C filter for ESD + signal integrity | `esd_pi_filter_design()` |
| 4 | RC Clamp Design | Rail clamp RC trigger timing | `esd_rail_clamp_design()` |
| 5 | Via Count Optimization | N vias for target inductance | `esd_stitching_via_count()` |
| 6 | Stackup Evaluation | Weighted FOM scoring | `esd_stackup_evaluate()` |
| 7 | Current Sharing | Multi-finger ballast analysis | `esd_current_sharing_fingers()` |
| 8 | Device Comparison | Weighted multi-criteria scoring | `esd_compare_devices()` |
| 9 | Connector Current Split | Admittance-based division | `esd_connector_current_split()` |
| 10 | Complete IO Protection | End-to-end synthesis | `esd_complete_io_protection()` |

## L6: Canonical Problems
| # | Problem | Description | Example |
|---|---------|-------------|---------|
| 1 | USB 2.0 ESD | 480 Mbps, C_j < 3 pF, IEC Level 4 | `example_usb_esd_design.c` |
| 2 | Automotive CAN ESD | ISO 10605, 24V tolerant | `example_auto_can_esd.c` |
| 3 | PCB Stackup ESD | Multi-layer stackup immunity comparison | `example_pcb_stackup_esd.c` |
| 4 | IEC Level 4 Protection | 8 kV contact, 30 A clamping | `iecLevel4ProtectOK` in Lean |
| 5 | HDMI ESD Protection | 6 Gbps, C_j < 0.5 pF | `esd_hdmi_protection_design()` |
| 6 | RS-485 Industrial ESD | Long cable, high energy | `esd_rs485_protection_design()` |

## L7: Applications
| # | Application | Key Technologies | Implementation |
|---|-------------|-----------------|----------------|
| 1 | USB 3.1 Gen 2 ESD | 10 Gbps, C_j < 0.3 pF, CM choke | `esd_usb31_protection_design()` |
| 2 | Automotive CAN Bus | GDT + TVS, ISO 10605, aging model | `esd_can_bus_protection_design()` |
| 3 | Gigabit Ethernet | Transformer + TVS, PoE handling | `esd_ethernet_protection_design()` |
| 4 | Mobile Phone System | Multi-interface ESD current budget | `esd_mobile_system_evaluate()` |
| 5 | Medical Device ESD | IEC 60601-1-2, patient-coupled | `esd_medical_compliance_check()` |

## L8: Advanced Topics
| # | Topic | Description | Implementation |
|---|-------|-------------|---------------|
| 1 | Stochastic Failure | Monte Carlo ESD margin analysis | `esd_failure_probability_monte_carlo()` |
| 2 | Adaptive Clamp | Lyapunov-stable adaptive threshold | `esd_adaptive_clamp_threshold()` |
| 3 | Damage Propagation | Game of Life model for lattice damage | `esd_damage_game_of_life()` |
| 4 | Markov Blanket | ESD fault isolation graph | `markovBlanket` in Lean |
| 5 | Balanced Partitioning | Equal-attenuation multi-stage design | `balancedAttenuation` in Lean |

## L9: Research Frontiers
| # | Topic | Description | Location |
|---|-------|-------------|----------|
| 1 | RIS ESD Cancellation | Reconfigurable Intelligent Surface for active ESD field nulling | `RISforESDProtection` in Lean |
| 2 | THz ESD Detection | Sub-ps ESD current sensing for CDM | Documented in course-tree.md |
| 3 | Quantum ESD Protection | Single-photon avalanche ESD triggering | Documented in course-tree.md |
