# Course Tree — mini-emc-compliance

## Prerequisite Knowledge Dependencies

```
                    ┌─────────────────┐
                    │  EM Wave Theory │
                    │  (Maxwell Eq.)  │
                    └────────┬────────┘
                             │
              ┌──────────────┼──────────────┐
              ▼              ▼              ▼
    ┌─────────────┐  ┌─────────────┐  ┌─────────────┐
    │ Circuit     │  │ Signal      │  │ Antenna     │
    │ Theory      │  │ Processing  │  │ Theory      │
    └──────┬──────┘  └──────┬──────┘  └──────┬──────┘
           │                │                │
    ┌──────┴──────┐  ┌──────┴──────┐  ┌──────┴──────┐
    │ PCB Design  │  │ Fourier     │  │ Radiation   │
    │ (Z0, PDN)   │  │ Analysis    │  │ Models      │
    └──────┬──────┘  └──────┬──────┘  └──────┬──────┘
           │                │                │
           └────────────────┼────────────────┘
                            │
                  ┌─────────┴─────────┐
                  │                   │
         ┌────────▼────────┐  ┌───────▼────────┐
         │ EMISSION        │  │ IMMUNITY       │
         │ - CE Limits     │  │ - ESD Models   │
         │ - RE Limits     │  │ - EFT/Surge    │
         │ - Clock EMI     │  │ - RF Immunity  │
         │ - PCB Radiation │  │ - Protection   │
         └────────┬────────┘  └───────┬────────┘
                  │                   │
         ┌────────▼────────┐  ┌───────▼────────┐
         │ COUPLING        │  │ FILTERING      │
         │ - Conductive    │  │ - LC/Pi/T      │
         │ - Capacitive    │  │ - CM Choke     │
         │ - Inductive     │  │ - Mains EMI    │
         │ - NEXT/FEXT     │  │ - Parasitics   │
         └────────┬────────┘  └───────┬────────┘
                  │                   │
         ┌────────▼────────┐  ┌───────▼────────┐
         │ SHIELDING       │  │ GROUNDING      │
         │ - SE = R+A+B    │  │ - Ground loops │
         │ - Skin Depth    │  │ - Bonding      │
         │ - Material Sel  │  │ - Safety gnd   │
         └────────┬────────┘  └───────┬────────┘
                  │                   │
                  └─────────┬─────────┘
                            │
              ┌─────────────┼─────────────┐
              ▼             ▼             ▼
    ┌──────────────┐ ┌──────────────┐ ┌──────────────┐
    │ Automotive   │ │ Medical      │ │ System-Level │
    │ (CISPR 25,   │ │ (IEC 60601,  │ │ Pre-Compliance│
    │  ISO 7637)   │ │  ISO 14971)  │ │ Scan + Report│
    └──────────────┘ └──────────────┘ └──────────────┘
```

## Module Internal Dependency Graph

```
emc_compliance.h ◄── (all modules depend on this)
      │
      ├── emc_emission.h/c   (L1-L6: clock, trace, pre-compliance)
      ├── emc_immunity.h/c   (L1-L4: ESD, EFT, surge, RF immunity)
      ├── emc_coupling.h/c   (L3-L6: C/M coupling, NEXT/FEXT)
      ├── emc_filter.h/c     (L1-L6: LC filter, CM choke, mains)
      ├── emc_pcb.c          (L2-L7: PCB layout, PDN, stackup)
      ├── emc_grounding.c    (L2-L7: grounding, bonding, EMC)
      ├── emc_automotive.c   (L7: CISPR 25, ISO 7637, EV/HEV)
      ├── emc_medical.c      (L7-L8: IEC 60601-1-2, risk mgmt)
      └── emc_compliance.lean (L4: formal verification)
```

## Knowledge Level Prerequisites

Each level depends on the previous:
- **L1** → No prerequisites (definitions stand alone)
- **L2** → L1 (concepts require terminology)
- **L3** → L1, L2 (math needs physics definitions)
- **L4** → L1, L3 (laws need math + definitions)
- **L5** → L3, L4 (algorithms need laws + math)
- **L6** → L5 (problems need algorithms to solve)
- **L7** → L1-L6 (applications need all foundations)
- **L8** → L7 (advanced needs application context)
- **L9** → L8 (research needs advanced methods)
