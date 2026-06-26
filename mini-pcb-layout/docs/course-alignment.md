# Course Alignment — mini-pcb-layout

## MIT
- **6.630 Electromagnetic Waves**: Transmission line theory, S-parameters → routing_analyze, ground plane impedance
- **6.002 Circuits and Electronics**: Impedance, resonance, filtering → filter_design_rc/lc/pi

## Stanford
- **EE359 Wireless Communications**: EMI in wireless systems, shielding → shielding_effectiveness
- **EE247 Optical Fiber Communications** (EMC aspects): Cable shielding → shield_termination_se

## Berkeley
- **EE117 Electromagnetic Fields and Waves**: Cavity resonances, slot antennas → cavity_resonance_frequencies, slot_antenna_resonance
- **EE123 Digital Signal Processing** (EMC perspective): Filter design → filter_cutoff_freq, filter_insertion_loss

## Illinois
- **ECE 451 Electromagnetic Fields**: Skin depth, shielding theory → absorption_loss, reflection_loss
- **ECE 310 Digital Signal Processing**: Filter synthesis → design_rc/lc/pi

## Michigan
- **EECS 411 Microwave Circuits**: Impedance matching, transmission lines → routing_analyze, bend_reflection
- **EECS 455 Communications** (EMC): Cable emissions → cable_emission_estimate

## Georgia Tech
- **ECE 6350 Applied Electromagnetics**: Aperture theory, via fences → via_fence_se, aperture_se
- **ECE 6601 Digital Communications**: Signal integrity → signal_quality_assess

## TU Munich
- **High-Frequency Engineering**: Microstrip, stripline, CPW → routing_geometry_init
- **EMC of Electronic Systems**: PCB layout for EMC → partition_validate, decap_effective_radius

## ETH Zurich
- **227-0455 Electromagnetic Compatibility**: Grounding, shielding, filtering → ground_plane_impedance, shielding_se, io_emc_assess
- **227-0427 Signal Processing**: Filter theory → filter_insertion_loss

## Tsinghua (清华)
- **Electromagnetic Fields and Waves (电磁场与电磁波)**: Cavity modes, slot antennas → plane_resonant_frequencies
- **EMC Principles (电磁兼容原理)**: PCB layout, partitioning, grounding → full module coverage
- **Digital Signal Processing (数字信号处理)**: Filter design → filter_design_*

## Common Thread Across All Schools
1. **Impedance control and transmission lines** — universal in all microwave/EM courses
2. **Grounding and return paths** — fundamental in all EMC courses
3. **Shielding theory** — core topic in all advanced EM courses
4. **Filtering** — universal in both signal processing and EMC courses
5. **PCB layout as EMC discipline** — taught at all 9 schools
