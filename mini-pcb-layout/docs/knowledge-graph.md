# Knowledge Graph — mini-pcb-layout

## L1: Definitions (Complete)
- Zone types: analog, digital, power, I/O, sensitive, quiet_digital, mixed
- Isolation types: none, functional, basic, reinforced
- Bridge types: stitch_cap, ferrite_bead, common_mode, narrow_trace, isolator
- Signal classes: noisy_fast, noisy_power, sensitive, quiet_digital, external_IO, rf
- Ground plane topologies: solid, hatched, split, moated
- Ground bounce voltage, SSN, effective inductance
- Return path inductance, return current spread
- Routing parameters: 3W rule, 20H rule, bend types, length match styles
- Component EMC classes: noisy_digital, noisy_power, sensitive_analog, sensitive_rf, passive, connector, mechanical
- Decap types: MLCC, tantalum, aluminum, film, super_cap
- Shielding types: metal_can, conductive_foam, absorber, via_fence, edge_plating
- Guard ring types: passive, driven, AC_coupled
- I/O types: USB, Ethernet, HDMI, GPIO, analog_in, analog_out, power_in, CAN/RS485
- Filter topologies: RC_LP, LC_LP, CLC_pi, LCL_T, CM_choke, ferrite, TVS_ESD
- Shield termination: 360-degree, pigtail, capacitive, floating
- CM choke parameters: inductance, saturation, SRF, leakage inductance
- Ferrite bead parameters: Z@100MHz, rated current, derating

## L2: Core Concepts (Complete)
- Mixed-signal PCB partitioning strategy
- Star-ground vs multi-point grounding
- Return current path and image theory
- Ground plane resonance (cavity modes)
- Decap placement proximity rule
- Crystal oscillator keepout zones
- Connector "dirty box" isolation
- 3W spacing rule for microstrip crosstalk control
- 20H power plane pullback for edge radiation
- Right-angle bend effects and miter optimization
- Differential pair routing (tight vs loose coupling)
- Length matching for parallel buses (serpentine, trombone)
- Layer transition and reference plane switching
- Via stub effect on high-speed signals
- Shielding effectiveness (reflection + absorption)
- Via fence as bandgap structure for cavity suppression
- Guard ring for sensitive node protection
- I/O filter placement (as close to connector as possible)
- CM choke vs ferrite bead selection criteria
- Cable shield termination: 360-degree vs pigtail

## L3: Mathematical Structures (Complete)
- Partition adjacency graph (undirected weighted)
- Zone constraint satisfaction problem
- PEEC (Partial Element Equivalent Circuit) for ground planes
- 2D cavity resonator model for plane pairs (TM_mn modes)
- Coupled transmission line theory (odd/even mode decomposition)
- Telegrapher's equations for differential pairs
- 2D placement optimization cost function
- Bethe's small aperture coupling theory
- Via fence as periodic structure with bandgap
- Filter transfer functions with parasitic models
- Connector pin coupling matrix (capacitive and inductive)
- Ferrite bead impedance model (frequency + bias dependent)
- CM choke two-port network model

## L4: Fundamental Laws (Complete)
1. **IPC-2221 Creepage/Clearance**: gap >= f(V, pollution_degree, CTI)
2. **IEC 60664-1 Isolation**: clearance/creepage tables for basic/reinforced
3. **Faraday's Law**: induced voltage in ground loops = dPhi/dt
4. **Ampere's Law**: magnetic field around signal-return loop
5. **Image Theory**: return current distribution J(y) = (I0/pi*h)*(1/(1+(y/h)^2))
6. **Plane Cavity Resonance**: f_mn = c0/(2*sqrt(er))*sqrt((m/a)^2+(n/b)^2)
7. **Skin Depth**: delta = sqrt(rho/(pi*f*mu0))
8. **Loop Antenna Radiation**: E ~ eta0*pi*I*A/(lambda^2*r)
9. **3W Rule**: NEXT < 10% for s >= 3w (microstrip)
10. **20H Rule**: ~70% edge radiation reduction at 20H pullback
11. **Differential Impedance**: Z_diff = 2*Z_odd
12. **Bend Reflection**: Gamma ~ C_miter * (w/lambda)
13. **Shielding Effectiveness**: SE = R_dB + A_dB + B_dB
14. **Bethe Aperture Theory**: SE_aperture = 20*log10(lambda/(2*L_max))
15. **Slot Antenna Resonance**: f_res = c0/(2*L_slot*sqrt(er))
16. **Filter Cutoff**: f_c = 1/(2*pi*R*C) for RC, f_c = 1/(2*pi*sqrt(L*C)) for LC
17. **Decap Radius of Effectiveness**: r_eff < lambda/4 = c0/(4*f_max*sqrt(er))
18. **Decap Self-Resonance**: f_srf = 1/(2*pi*sqrt(ESL*C))
19. **Ground Bounce**: V_gb = N * L_gnd * di/dt
20. **Via Stub Resonance**: f_notch = c0/(4*L_stub*sqrt(er_eff))

## L5: Algorithms/Methods (Complete)
1. Zone adjacency graph construction and validation
2. Bridge position optimization for slot suppression
3. Partition quality scoring (5-factor weighted metric)
4. Ground plane impedance frequency sweep
5. Return current distribution computation
6. Plane cavity resonance mode enumeration
7. Ground bounce estimation from switching parameters
8. Minimum ground via calculation
9. Hatched plane impedance penalty computation
10. Routing geometry analysis (IPC-2141 + analytical)
11. Crosstalk spacing solver (inverse NEXT equation)
12. Bend excess capacitance and reflection analysis
13. Serpentine design for length matching
14. Signal quality eye diagram estimation
15. Decap effective radius computation
16. Loop area radiation estimation
17. Optimal decap count determination
18. Component segregation and spacing computation
19. Thermal-EMC tradeoff scoring
20. Shielding effectiveness (reflection + absorption + aperture)
21. Via fence SE and bandgap analysis
22. Cavity resonance frequency enumeration
23. Cavity resonance suppression (absorber placement)
24. Guard ring attenuation computation
25. Edge stitching via count optimization
26. Filter design (RC, LC, Pi, T topologies)
27. Filter insertion loss vs frequency
28. Pin crosstalk estimation and coupling matrix
29. Optimal pin assignment (greedy greedy)
30. Ferrite bead impedance vs frequency and DC bias
31. CM choke CM/DM impedance analysis
32. System-level I/O EMC assessment
33. Cable common-mode emission estimation

## L6: Canonical Problems (Complete)
1. Mixed-signal ADC partition design (Digital/Sensitive/IO zones)
2. 4-layer PDN decoupling network design for 32-bit MCU
3. Ground bounce analysis for high-pin-count digital ICs
4. High-speed differential pair routing (impedance, length match, bend)
5. Via fence design for cavity resonance suppression
6. Board-edge shielding and stitching optimization
7. USB 2.0 high-speed I/O connector EMC compliance assessment
8. DC-DC power stage hot loop minimization

## L7: Applications (Complete — 3+ examples)
- Mixed-signal ADC system partition (example_mixed_signal_partition.c)
- PDN design for STM32H7 at 200 MHz (example_pdn_decap_placement.c)
- USB 2.0 full I/O EMC design (example_usb_io_emc.c)

## L8: Advanced Topics (Partial)
- Multi-region cavity resonance suppression with absorbers
- Cavity Q factor analysis for lossy FR-4 substrates
- Thermal-EMC joint optimization (Pareto tradeoff)
- PEEC concepts for ground plane transfer impedance

## L9: Research Frontiers (Partial — documented)
- AI-driven PCB placement optimization for EMC
- 3D-printed conformal shielding structures
- Machine learning for EMI filter synthesis
- Metamaterial-based PCB shielding
