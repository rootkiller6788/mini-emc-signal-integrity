# Course Alignment — mini-emc-compliance

## Nine-School Curriculum Mapping

### MIT
- **6.003 Signal Processing**: Fourier analysis of clock harmonics → `src/emc_emission.c`
- **6.630 EM Waves**: Wave impedance, near/far field, shielding → `src/emc_compliance.c`
- **6.450 Digital Comm**: EMI as noise in communication channel

### Stanford
- **EE102A Signal Processing**: dB conversions, frequency domain analysis → `src/emc_compliance.c`
- **EE359 Wireless**: Radiated coupling, Friis equation → `src/emc_compliance.c`
- **EE247 Optical**: Shielding, absorption, skin depth

### Berkeley
- **EE117 Electromagnetics**: Coupling mechanisms, Maxwell-based models → `src/emc_coupling.c`
- **EE123 DSP**: Filter design, transfer functions → `src/emc_filter.c`
- **EE16A/B Circuits**: PDN design, decoupling capacitors → `src/emc_pcb.c`

### Illinois
- **ECE 310 DSP**: Clock spectrum analysis
- **ECE 451 EM**: Transmission line crosstalk (NEXT/FEXT) → `src/emc_coupling.c`

### Michigan
- **EECS 411 Microwave**: Microstrip/stripline, impedance control → `src/emc_pcb.c`
- **EECS 455 Comm**: Automotive wireless (DSRC, C-V2X) → `src/emc_automotive.c`

### Georgia Tech
- **ECE 4270 DSP**: EMI filter design, s-domain → `src/emc_filter.c`
- **ECE 6350 EM**: Shielding theory, Schelkunoff model → Lean theorems

### TU Munich
- **High-Frequency Engineering**: Antenna factor, wave impedance, EMC measurement

### ETH Zurich
- **227-0455 EM**: Shielding effectiveness, skin depth → `src/emc_compliance.c`
- **227-0427 Signal Processing**: Pre-compliance scan algorithms

### Tsinghua University
- **信号与系统**: Fourier analysis, harmonic prediction
- **电磁场**: Coupling, shielding, grounding → `src/emc_coupling.c`, `src/emc_grounding.c`
- **通信原理**: EMI impact on BER/SNR

## Textbook Mapping

| Textbook | Chapter | Implementation |
|----------|---------|---------------|
| Paul, "Introduction to EMC" (2006) | Ch.2: EM Fundamentals | Wave impedance, near/far field |
| | Ch.3: Signal Spectra | Clock harmonics, Fourier |
| | Ch.4: Transmission Lines | NEXT, FEXT, microstrip |
| | Ch.5: Shielding | SE = R + A + B, skin depth |
| | Ch.6: Crosstalk | Capacitive/inductive coupling |
| | Ch.7: ESD/Transients | ESD waveform, EFT, Surge |
| | Ch.8: Filters | EMI filter design |
| Ott, "EMC Engineering" (2009) | Ch.2-3: Coupling | Mutual C/M formulas |
| | Ch.4: Grounding | Ground impedance, ground loops |
| | Ch.6: Shielding | Material comparison, SE |
| | Ch.11-12: Emissions | DM/CM radiation, clock EMI |
| | Ch.16: PCB Layout | 20H rule, 3W rule, stackup |
| Ozenbaugh, "EMI Filter Design" (2012) | Ch.3-5: Filter design | LC/Pi/T calculations |
| Bogatin, "Signal & Power Integrity" (2010) | Ch.8-10: PDN | Target impedance, decoupling |
| Johnson, "High-Speed Digital Design" (1993) | Ch.5: Crosstalk | NEXT/FEXT |
| CISPR 16/22/25/32 | All | Limit evaluation |
| IEC 61000-4-x | All | Immunity testing |
| IEC 60601-1-2 | All | Medical EMC |
