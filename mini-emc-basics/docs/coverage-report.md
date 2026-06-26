# Coverage Report ? mini-emc-basics

| Level | Name | Status | Details |
|-------|------|--------|---------|
| L1 | Definitions | **Complete** | 8 enums, 8 data structures, 11 type aliases, 14 dB conversion functions |
| L2 | Core Concepts | **Complete** | Coupling paths, field regions, wave impedance, bandwidth, signal spectrum, crosstalk |
| L3 | Math Structures | **Complete** | Mutual C/L formulas, skin depth, TL RLCG, propagation, Z0 formulas, DM/CM, filter TF |
| L4 | Fundamental Laws | **Complete** | SE=R+A+B, reflection, absorption, multiple-reflection, Friis, FSPL, NEXT/FEXT, Gamma, VSWR |
| L5 | Algorithms | **Complete** | Plane-wave/H-field/E-field SE, aperture SE, cavity resonance, ferrite, CM choke, PLF, TDR, termination |
| L6 | Canonical Problems | **Complete** | 4 end-to-end examples: signal spectrum, shielding design, conducted emission, crosstalk |
| L7 | Applications | **Complete** | FCC/CISPR limits, CISPR 16 parameters, IEC immunity levels, MIL-STD, automotive, pre-compliance |
| L8 | Advanced Topics | **Partial** | 8 implemented (near-field?far-field, cavity Q, eddy-current, cascaded filters, etc.), 2 documented |
| L9 | Research Frontiers | **Partial** | 4 topics documented (IC-level EMC, near-field scanning, ML prediction, mm-wave EMC) |

## Score: 16/18 ? COMPLETE

- Complete (2 pts): L1, L2, L3, L4, L5, L6, L7 ? 14 pts
- Partial (1 pt): L8, L9 ? 2 pts
- Missing (0 pts): none ? 0 pts

## Line Count
- include/ (6 headers): 2,235 lines
- src/ (6 C + 1 Lean): 3,556 lines  
- **Total include/ + src/: 5,791 lines ? 3,000** ?

## File Count
- include/*.h: 6 ? 4 ?
- src/*.c: 6 ? 4 ?
- src/*.lean: 1 ? 1 ?
- tests/*.c: 5 ? 4 ?
- examples/*.c: 4 ? 3 ?
- docs/*.md: 5 ?