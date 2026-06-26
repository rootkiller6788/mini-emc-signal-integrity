#ifndef ESD_PROTECTION_H
#define ESD_PROTECTION_H
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_E
#define M_E  2.71828182845904523536
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * L1: Core Definitions — ESD Event Classifications & Parameters
 * Reference: IEC 61000-4-2, ANSI/ESDA/JEDEC JS-001, Paul (2006) Ch. 15
 * ========================================================================= */

/** ESD discharge model type */
typedef enum {
    ESD_MODEL_HBM           = 0,  /* Human Body Model (MIL-STD-883, JS-001) */
    ESD_MODEL_CDM           = 1,  /* Charged Device Model (JESD22-C101) */
    ESD_MODEL_MM            = 2,  /* Machine Model (EIA/JESD22-A115) */
    ESD_MODEL_IEC_AIR       = 3,  /* IEC 61000-4-2 Air Discharge */
    ESD_MODEL_IEC_CONTACT   = 4,  /* IEC 61000-4-2 Contact Discharge */
    ESD_MODEL_TLP           = 5,  /* Transmission Line Pulse (ANSI/ESD STM5.5.1) */
    ESD_MODEL_VF_TLP        = 6,  /* Very-Fast TLP */
    ESD_MODEL_CUSTOM        = 7   /* User-defined waveform */
} esd_model_t;

/** ESD stress level (IEC sensitivity classification) */
typedef enum {
    ESD_CLASS_0  = 0,   /* < 250 V */
    ESD_CLASS_1A = 1,   /* 250 V to < 500 V */
    ESD_CLASS_1B = 2,   /* 500 V to < 1000 V */
    ESD_CLASS_1C = 3,   /* 1000 V to < 2000 V */
    ESD_CLASS_2  = 4,   /* 2000 V to < 4000 V */
    ESD_CLASS_3A = 5,   /* 4000 V to < 8000 V */
    ESD_CLASS_3B = 6    /* >= 8000 V */
} esd_sensitivity_class_t;

/** ESD protection device type taxonomy */
typedef enum {
    ESD_DEV_TVS_UNIDIRECTIONAL   = 0,  /* Unidirectional TVS diode */
    ESD_DEV_TVS_BIDIRECTIONAL    = 1,  /* Bidirectional TVS diode */
    ESD_DEV_TVS_RAIL_CLAMP       = 2,  /* Rail-to-rail TVS clamp array */
    ESD_DEV_MOV                  = 3,  /* Metal Oxide Varistor */
    ESD_DEV_MLV                  = 4,  /* Multi-Layer Varistor */
    ESD_DEV_POLYMER_SUPPRESSOR   = 5,  /* Polymer ESD suppressor (PESD) */
    ESD_DEV_GDT                  = 6,  /* Gas Discharge Tube */
    ESD_DEV_THYRISTOR            = 7,  /* Thyristor surge protector (TSPD) */
    ESD_DEV_SCHOTTKY_CLAMP       = 8,  /* Schottky diode clamp network */
    ESD_DEV_ACTIVE_CLAMP         = 9,  /* Active (MOSFET-based) clamp */
    ESD_DEV_RC_SNUBBER           = 10, /* RC snubber network */
    ESD_DEV_CM_CHOKE             = 11  /* Common-mode choke */
} esd_device_type_t;

/** Protection circuit topology */
typedef enum {
    ESD_TOPOLOGY_SINGLE_STAGE    = 0,  /* Single protection element */
    ESD_TOPOLOGY_TWO_STAGE       = 1,  /* Primary + secondary with decoupling */
    ESD_TOPOLOGY_PI_FILTER       = 2,  /* C-L-C pi filter protection */
    ESD_TOPOLOGY_T_FILTER        = 3,  /* L-C-L T filter protection */
    ESD_TOPOLOGY_COMMON_MODE     = 4,  /* Common-mode + differential protection */
    ESD_TOPOLOGY_BACK_TO_BACK    = 5,  /* Back-to-back TVS for differential lines */
    ESD_TOPOLOGY_RAIL_CLAMP      = 6   /* VDD-VSS rail clamp with ESD diodes */
} esd_topology_t;

/** ESD protection zone (per IEC 61340-5-1) */
typedef enum {
    ESD_ZONE_EPA           = 0,  /* ESD Protected Area */
    ESD_ZONE_UNPROTECTED   = 1,  /* Unprotected area */
    ESD_ZONE_PROCESS       = 2   /* Process-required area */
} esd_zone_t;

/** PCB stackup material category */
typedef enum {
    ESD_PCB_FR4_STANDARD   = 0,
    ESD_PCB_FR4_HIGH_TG    = 1,
    ESD_PCB_POLYIMIDE      = 2,
    ESD_PCB_PTFE           = 3,
    ESD_PCB_CERAMIC        = 4
} esd_pcb_material_t;

/* =========================================================================
 * L1: ESD Waveform Parameter Structures
 * ========================================================================= */

/**
 * @brief Double-exponential ESD current waveform parameters
 *
 * IEC 61000-4-2 standard waveform:
 *   I(t) = I1 * (1 - exp(-t/tau_r1))^k1 * exp(-t/tau_d1)
 *        + I2 * (1 - exp(-t/tau_r2))^k2 * exp(-t/tau_d2)
 *
 * For HBM (JS-001): I(t) = I_peak * (exp(-t/tau_d) - exp(-t/tau_r))
 *   tau_r = 2-10 ns, tau_d = 130-170 ns
 */
typedef struct {
    double i_peak;           /* Peak discharge current (A) */
    double v_precharge;      /* Precharge voltage (V) */
    double tau_rise;         /* Rise time constant (s) */
    double tau_decay;        /* Decay time constant (s) */
    double t_rise_10_90;     /* 10%-90% rise time (s) */
    double t_decay_37;       /* 37% decay time (s)  */
    double r_discharge;      /* Discharge path resistance (ohm) */
    double c_storage;        /* Storage capacitance (F) */
    double l_parasitic;      /* Parasitic inductance (H) */
    double energy_total;     /* Total discharge energy (J) */
} esd_waveform_params_t;

/**
 * @brief ESD gun equivalent circuit (IEC 61000-4-2)
 *
 * R = 330 ohm, C = 150 pF for standard IEC gun.
 * Contact discharge: direct metal-to-metal.
 * Air discharge: arc breakdown through air gap.
 */
typedef struct {
    double r_charge;         /* Charging resistor (ohm) — typically 50-100M */
    double r_discharge;      /* Discharge resistor (ohm) — typically 330 */
    double c_energy;         /* Energy storage capacitor (F) — typically 150p */
    double l_loop;           /* Loop inductance (H) */
    double arc_resistance;   /* Arc impedance (ohm, air discharge only) */
    double arc_breakdown_v;  /* Air breakdown voltage ~ 3kV/mm */
    double gap_distance;     /* Air gap distance (m) */
} esd_gun_params_t;

/**
 * @brief ESD protection device electrical characteristics
 *
 * Defines the I-V curve, parasitic elements, and failure limits
 * for a single protection device.
 */
typedef struct {
    esd_device_type_t type;          /* Device type */
    double v_rwm;                    /* Reverse working max voltage (V) */
    double v_br;                     /* Breakdown voltage (V) */
    double v_clamp;                  /* Clamping voltage at i_pp (V) */
    double i_pp;                     /* Peak pulse current rating (A) */
    double i_leakage;                /* Leakage current at v_rwm (A) */
    double c_junction;               /* Junction capacitance (F) */
    double r_dynamic;                /* Dynamic resistance in breakdown (ohm) */
    double tau_response;             /* Response time (s) */
    double p_peak;                   /* Peak pulse power rating (W) */
    double p_avg;                    /* Average power dissipation (W) */
    double t_clamp;                  /* Clamping response time (s) */
    double esd_withstand_hbm;        /* HBM withstand voltage (V) */
    double esd_withstand_iec;        /* IEC contact withstand voltage (V) */
    double snapon_voltage;           /* Snap-back holding voltage (for thyristors) */
    double snapon_current;           /* Snap-back holding current */
    int    is_bidirectional;         /* 1 = bidirectional, 0 = unidirectional */
    double temp_coefficient;         /* Temperature coefficient of v_br (V/°C) */
} esd_device_params_t;

/**
 * @brief Protection network configuration
 *
 * Describes a complete ESD protection circuit with one or more stages.
 */
typedef struct {
    esd_topology_t topology;
    int          num_stages;               /* Number of protection stages */
    int          num_devices;              /* Total number of devices in network */
    esd_device_params_t devices[8];        /* Device parameters (max 8) */
    double       r_series[8];              /* Series impedance between stages (ohm) */
    double       l_parasitic[8];           /* Parasitic inductance per stage (H) */
    double       c_parasitic[8];           /* Parasitic capacitance per stage (F) */
    double       trace_impedance;          /* PCB trace characteristic impedance (ohm) */
    double       v_signal_max;             /* Maximum signal voltage (V) */
    double       v_supply;                 /* Supply rail voltage (V) */
    double       f_signal_max;             /* Maximum signal frequency (Hz) */
    double       data_rate;                /* Data rate for digital lines (bps) */
} esd_protection_network_t;

/**
 * @brief ESD event simulation results
 */
typedef struct {
    double v_clamped;            /* Clamped voltage at protected node (V) */
    double i_peak_shunt;         /* Peak current through protection device (A) */
    double i_peak_survivor;      /* Residual current reaching protected IC (A) */
    double energy_absorbed;      /* Energy absorbed by protection (J) */
    double energy_residual;      /* Residual energy reaching protected IC (J) */
    double t_clamp_rise;         /* Time to reach clamp voltage (s) */
    double t_overstress;         /* Duration of overstress condition (s) */
    double v_overshoot;          /* Voltage overshoot above clamp (V) */
    int    is_safe;              /* 1 = protected, 0 = overstressed */
    double margin_db;            /* Safety margin in dB */
} esd_simulation_result_t;

/**
 * @brief PCB layout parameters for ESD protection
 */
typedef struct {
    double trace_width;          /* Trace width (m) */
    double trace_spacing;        /* Trace spacing (m) */
    double copper_weight;        /* Copper weight (oz, 1 oz = 35μm) */
    double plane_spacing;        /* Distance to reference plane (m) */
    double via_diameter;         /* Via diameter (m) */
    double via_pad_diameter;     /* Via pad diameter (m) */
    double guard_ring_width;     /* Guard ring trace width (m) */
    double spark_gap;            /* Spark gap distance (m) */
    double ground_stitch_pitch;  /* Ground via stitching pitch (m) */
    double chassis_gap;          /* Gap to chassis ground (m) */
    double creepage_distance;    /* Minimum creepage distance (m) */
    double clearance_distance;   /* Minimum clearance distance (m) */
    int    num_ground_vias;      /* Number of ground vias near connector */
    int    polygon_pour;         /* 1 = use copper pour, 0 = trace only */
    double dielectric_thickness; /* PCB dielectric thickness (m) */
    double epsilon_r;            /* Relative permittivity of dielectric */
} esd_layout_params_t;

/**
 * @brief ESD test configuration
 */
typedef struct {
    esd_model_t model;
    double      test_voltage;         /* Test voltage level (V) */
    int         num_pulses;           /* Number of pulses per polarity */
    double      pulse_interval;       /* Interval between pulses (s) */
    int         both_polarities;      /* 1 = test both + and - */
    int         contact_mode;         /* 1 = contact, 0 = air discharge */
    double      temperature;          /* Ambient temperature (°C) */
    double      humidity;             /* Relative humidity (%) */
    double      pressure;             /* Atmospheric pressure (hPa) */
    int         esd_gun_ground;       /* Ground reference type */
    char        test_points[16][32];  /* Test point names */
    int         num_test_points;      /* Number of test points */
    int         performance_criteria; /* A/B/C/D per IEC 61000-4-2 */
} esd_test_config_t;

/**
 * @brief System-level ESD co-design parameters
 */
typedef struct {
    int    num_interfaces;        /* Number of external interfaces */
    int    num_connectors;        /* Number of connectors */
    int    num_ic_pins;           /* Number of IC pins exposed */
    double enclosure_shielding;   /* Shielding effectiveness (dB) */
    double cable_shielding;       /* Cable shielding coverage (%) */
    double chassis_impedance;     /* Chassis ground impedance at 1 MHz (ohm) */
    double board_inductance;      /* PCB ground plane inductance (H) */
    int    has_guard_traces;      /* 1 = guard traces present */
    int    has_ground_rings;      /* 1 = ground rings around board */
    int    has_segmented_ground;  /* 1 = segmented ground planes */
    double io_filter_cutoff;      /* I/O filter cutoff frequency (Hz) */
} esd_system_params_t;

/* =========================================================================
 * L2: Transient Voltage Suppressor (TVS) Transfer Function
 * ========================================================================= */

/**
 * @brief TVS diode approximated I-V characteristic
 *
 * Regions:
 *   V < 0         : Forward conduction (≈ -0.7V)
 *   0 < V < V_BR  : Reverse leakage, I = I_s * (exp(V/nV_T) - 1)
 *   V_BR < V      : Avalanche/Zener breakdown
 *   V > V_CLAMP   : Snap-back (thyristor-type) or high conduction
 *
 * @param v    Applied voltage (V)
 * @param dev  Device parameters
 * @return     Device current (A), positive into anode
 */
double esd_tvs_current(double v, const esd_device_params_t *dev);

/**
 * @brief TVS junction capacitance vs. reverse voltage
 *
 * C_j(V_R) = C_j0 / sqrt(1 + V_R / V_bi)  (abrupt junction)
 *
 * @param v_r    Reverse bias voltage (V, positive = reverse bias)
 * @param c_j0   Zero-bias junction capacitance (F)
 * @param v_bi   Built-in potential (V, typically 0.6-0.8 for Si)
 * @return       Junction capacitance (F)
 */
double esd_junction_capacitance(double v_r, double c_j0, double v_bi);

/* =========================================================================
 * L2: ESD Waveform Generators
 * ========================================================================= */

/**
 * @brief Generate IEC 61000-4-2 current waveform at time t
 *
 * Based on the analytical model from IEC 61000-4-2 Ed. 2.0:
 * For contact discharge at 4 kV level:
 *   I1 ≈ 15 A, tau_r1 ≈ 0.7-1.0 ns, tau_d1 ≈ 60 ns
 *   I2 ≈ 7.5 A, tau_r2 ≈ 2-5 ns, tau_d2 ≈ 25 ns
 *
 * @param t        Time (s)
 * @param v_level  ESD test voltage (V)
 * @return         Instantaneous current (A)
 */
double esd_iec_current_waveform(double t, double v_level);

/**
 * @brief Generate HBM current waveform
 *
 * MIL-STD-883 Method 3015.7 / JS-001-2017:
 *   R = 1500 ohm, C = 100 pF
 *   I_peak = V / 1500
 *   I(t) ≈ I_peak * [exp(-t/(R*C))] for t > t_rise
 *
 * @param t        Time (s)
 * @param v_level  Precharge voltage (V)
 * @return         Instantaneous current (A)
 */
double esd_hbm_current_waveform(double t, double v_level);

/**
 * @brief Generate CDM current waveform (JESD22-C101)
 *
 * C = device capacitance to ground plane (~4-30 pF), R ≈ 1 ohm
 * Extremely fast: tr < 400 ps, peak current up to 15 A at 500V
 *
 * @param t         Time (s)
 * @param v_level   Test voltage (V)
 * @param c_device  Device capacitance to ground (F)
 * @return          Instantaneous current (A)
 */
double esd_cdm_current_waveform(double t, double v_level, double c_device);

/**
 * @brief Transmission Line Pulse (TLP) rectangular pulse
 *
 * ANSI/ESD STM5.5.1: 100 ns width, rise time < 200 ps
 * Used for device characterization (I-V curve measurement)
 *
 * @param t        Time (s)
 * @param v_level  Charge voltage (V)
 * @param z0       TLP system impedance (ohm, typically 50)
 * @param t_width  Pulse width (s, typically 100e-9)
 * @return         Instantaneous current (A)
 */
double esd_tlp_current_waveform(double t, double v_level, double z0, double t_width);

/* =========================================================================
 * L3: Mathematical Structures — Convolution & Integration
 * ========================================================================= */

/**
 * @brief Compute discharge energy
 *   E = ∫_0^∞ v(t) * i(t) dt ≈ ∫_0^T v(t) * i(t) dt
 *
 * @param t     Time array (s), length n
 * @param v     Voltage array (V), length n
 * @param i     Current array (A), length n
 * @param n     Number of samples
 * @return      Total energy (J)
 */
double esd_energy_trapezoidal(const double *t, const double *v,
                              const double *i, size_t n);

/**
 * @brief RC discharge exponential decay
 *   V(t) = V0 * exp(-t / (R*C))
 *
 * @param t   Time (s)
 * @param v0  Initial voltage (V)
 * @param r   Resistance (ohm)
 * @param c   Capacitance (F)
 * @return    Voltage at time t (V)
 */
double esd_rc_discharge(double t, double v0, double r, double c);

/**
 * @brief RLC underdamped discharge
 *   V(t) = V0 * exp(-α*t) * [cos(ω_d*t) + (α/ω_d)*sin(ω_d*t)]
 *   α = R/(2L), ω_0 = 1/√(LC), ω_d = √(ω_0² - α²)
 *
 * @param t   Time (s)
 * @param v0  Initial voltage (V)
 * @param r   Resistance (ohm)
 * @param l   Inductance (H)
 * @param c   Capacitance (F)
 * @return    Voltage at time t (V)
 */
double esd_rlc_discharge(double t, double v0, double r, double l, double c);

/**
 * @brief Estimate peak current from precharge voltage
 *
 * For HBM:   I_peak ≈ V_HBM / R_HBM = V_HBM / 1500
 * For IEC contact: I_peak ≈ k * V_IEC where k ≈ 3.75 A/kV
 *
 * @param v_precharge  Precharge voltage (V)
 * @param r_body       Body/source resistance (ohm)
 * @return             Peak current (A)
 */
double esd_peak_current(double v_precharge, double r_body);

/**
 * @brief Compute the Fourier spectrum of an ESD pulse
 *
 * |I(f)| = magnitude of FFT of i(t)
 * ESD pulses have significant energy up to 1-3 GHz (IEC) or
 * 300 MHz (HBM) depending on rise time.
 *
 * Bandwidth estimate: BW ≈ 0.35 / t_rise
 *
 * @param t_rise_10_90  10%-90% rise time (s)
 * @return              -3 dB bandwidth estimate (Hz)
 */
double esd_bandwidth_from_rise_time(double t_rise_10_90);

/* =========================================================================
 * L4: Fundamental Laws — ESD Energy & Power Theorems
 * ========================================================================= */

/**
 * @brief Maximum power transfer to protection device
 *
 * When source impedance R_s equals TVS dynamic resistance R_dyn,
 * maximum power is transferred: P_max = V_oc² / (4 * R_s)
 *
 * @param v_open_circuit  Open-circuit ESD voltage (V)
 * @param r_source        Source impedance (ohm)
 * @return                Maximum transferable power (W)
 */
double esd_max_power_transfer(double v_open_circuit, double r_source);

/**
 * @brief Joule heating: temperature rise from ESD pulse
 *
 * ΔT = E_absorbed / (m * c_p)
 * where m = mass of protection device active region,
 * c_p = specific heat capacity.
 *
 * Failure occurs when ΔT exceeds melting point.
 *
 * @param energy       Absorbed energy (J)
 * @param mass         Active region mass (kg)
 * @param specific_heat Specific heat capacity (J/(kg·K))
 * @return             Temperature rise (K)
 */
double esd_adiabatic_temp_rise(double energy, double mass, double specific_heat);

/**
 * @brief Wunsch-Bell model for semiconductor ESD failure power
 *
 * P_failure ≈ A * √(K * ρ * c_p / t_pulse)
 * for adiabatic regime (t_pulse < heat diffusion time).
 *
 * Reference: Wunsch & Bell, "Determination of Threshold Failure
 * Levels of Semiconductor Diodes..." IEEE TNS, 1968.
 *
 * @param area           Junction area (m²)
 * @param k_thermal      Thermal conductivity (W/(m·K))
 * @param rho_density    Density (kg/m³)
 * @param cp_specific    Specific heat (J/(kg·K))
 * @param t_pulse        Pulse duration (s)
 * @return               Failure power threshold (W)
 */
double esd_wunsch_bell_failure_power(double area, double k_thermal,
                                      double rho_density, double cp_specific,
                                      double t_pulse);

/**
 * @brief Paschen's Law: air breakdown voltage for ESD gap
 *
 * V_breakdown = B * p * d / (ln(A * p * d) - ln(ln(1 + 1/γ)))
 * Simplified for air at STP:
 *   V_bd(d) ≈ 3000 * d + 1.35  (d in mm, V_bd in V for d > 5 μm)
 *
 * Reference: F. Paschen, Annalen der Physik, 1889.
 *
 * @param gap_distance  Electrode gap distance (m)
 * @param pressure      Gas pressure (Pa)
 * @return              Breakdown voltage (V)
 */
double esd_paschen_breakdown(double gap_distance, double pressure);

/**
 * @brief Transmission line reflection at ESD protection boundary
 *
 * Γ = (Z_load - Z0) / (Z_load + Z0)
 *
 * Mismatch causes ringing. Critical for high-speed lines (> 100 MHz).
 *
 * @param z_load  Load impedance (ohm)
 * @param z0      Characteristic impedance (ohm)
 * @return        Reflection coefficient (dimensionless, -1 to +1)
 */
double esd_reflection_coefficient(double z_load, double z0);

/* =========================================================================
 * L5: Algorithms — Protection Device Selection & Optimization
 * ========================================================================= */

/**
 * @brief Select optimal TVS clamping voltage for a signal line
 *
 * Algorithm:
 *   1. v_clamp_min = v_signal_max + margin (typically 10%)
 *   2. v_rwm > v_signal_max  (to avoid leakage during normal operation)
 *   3. v_clamp < v_ic_max    (to protect the IC)
 *   4. C_j < C_max for signal integrity (BW limit)
 *
 * @param v_signal_max    Maximum signal voltage (V)
 * @param v_ic_max        IC maximum tolerable voltage (V)
 * @param f_signal        Maximum signal frequency (Hz)
 * @param z_line          Transmission line impedance (ohm)
 * @param selected_vbr    Output: recommended breakdown voltage (V)
 * @param selected_vclamp Output: resulting clamping voltage (V)
 * @return                0 on success, -1 if no device meets constraints
 */
int esd_select_tvs_clamp_voltage(double v_signal_max, double v_ic_max,
                                  double f_signal, double z_line,
                                  double *selected_vbr, double *selected_vclamp);

/**
 * @brief Compute required series resistance for two-stage protection
 *
 * The series element (R or ferrite bead) must:
 *   1. Limit current to secondary stage I_pp rating
 *   2. Not exceed DC voltage drop budget
 *   3. Have sufficient impedance at ESD frequencies (BW_ESD ≈ 0.35/t_r)
 *
 * R_series_min = (V_esd_peak - V_clamp_primary) / I_pp_secondary
 * R_series_max = V_drop_budget / I_signal_max
 *
 * @param v_esd_peak        Peak ESD voltage (V)
 * @param v_clamp_primary   Primary clamp voltage (V)
 * @param i_pp_secondary    Secondary device peak current rating (A)
 * @param v_drop_budget     Max allowed DC voltage drop (V)
 * @param i_signal_max      Max signal current (A)
 * @param r_min             Output: minimum resistance (ohm)
 * @param r_max             Output: maximum resistance (ohm)
 * @return                  0 if feasible range exists, -1 if infeasible
 */
int esd_two_stage_resistance(double v_esd_peak, double v_clamp_primary,
                              double i_pp_secondary, double v_drop_budget,
                              double i_signal_max, double *r_min, double *r_max);

/**
 * @brief PCB trace inductance estimation for ESD path
 *
 * L ≈ 2 * l * [ln(2l / (w + t)) + 0.5 + (w + t) / (3l)] (nH)
 * for l, w, t in cm.
 *
 * Reference: Grover, "Inductance Calculations", 1946.
 *
 * @param length_m         Trace length (m)
 * @param width_m          Trace width (m)
 * @param thickness_m      Copper thickness (m)
 * @param height_above_plane Height above reference plane (m)
 * @return                 Trace inductance (H)
 */
double esd_trace_inductance(double length_m, double width_m,
                             double thickness_m, double height_above_plane);

/**
 * @brief Estimate ESD-induced voltage on PCB trace
 *
 * V_induced = L * dI/dt + M * dI_adjacent/dt
 * For ESD: dI/dt ≈ I_peak / t_rise ≈ 15 A / 1 ns = 15×10⁹ A/s
 *
 * @param inductance      Trace inductance (H)
 * @param i_peak          Peak ESD current (A)
 * @param t_rise          ESD rise time (s)
 * @return                Induced voltage (V)
 */
double esd_induced_voltage(double inductance, double i_peak, double t_rise);

/**
 * @brief Microstrip characteristic impedance
 *
 * Z0 = (87 / √(ε_r + 1.41)) * ln(5.98 * h / (0.8 * w + t))
 *
 * Reference: IPC-2141, Hammerstad & Jensen (1980)
 *
 * @param w          Trace width (m)
 * @param h          Substrate height (m)
 * @param t          Copper thickness (m)
 * @param epsilon_r  Relative permittivity
 * @return           Characteristic impedance (ohm)
 */
double esd_microstrip_impedance(double w, double h, double t, double epsilon_r);

/**
 * @brief Stitching capacitor selection for ESD return path
 *
 * C_stitch = 1 / (2π * f_esd * X_c_target)
 * where f_esd = 0.35 / t_rise ≈ 350 MHz for 1 ns rise
 *
 * Multiple capacitors in parallel reduce ESL.
 *
 * @param f_esd_max    Maximum ESD frequency component (Hz)
 * @param xc_target    Target capacitive reactance (ohm, typ. < 1 ohm)
 * @return             Recommended capacitance (F)
 */
double esd_stitching_capacitance(double f_esd_max, double xc_target);

/**
 * @brief Compute creepage distance per IEC 60664-1
 *
 * Creepage = f(working voltage, pollution degree, material group)
 *
 * Simplified linear model for pollution degree 2, material group IIIa:
 *   d_creepage(mm) ≈ 0.025 * V_working + 0.5
 *
 * @param v_working   Working voltage RMS (V)
 * @param pollution   Pollution degree (1-4)
 * @return            Minimum creepage distance (m)
 */
double esd_creepage_distance(double v_working, int pollution_degree);

/* =========================================================================
 * L5: ESD Protection Network Simulation
 * ========================================================================= */

/**
 * @brief Simulate single-stage ESD protection clamping
 *
 * Solves the coupled differential equations for ESD source + TVS:
 *   V_esd(t) - I(t) * R_s - L_s * dI/dt - V_tvs(I) = 0
 *
 * Uses trapezoidal integration with Newton-Raphson at each time step.
 *
 * @param network    Protection network configuration
 * @param waveform   ESD waveform parameters
 * @param t_end      Simulation end time (s)
 * @param n_steps    Number of time steps
 * @param result     Output simulation result
 * @return           0 on success, -1 on convergence failure
 */
int esd_simulate_single_stage(const esd_protection_network_t *network,
                               const esd_waveform_params_t *waveform,
                               double t_end, size_t n_steps,
                               esd_simulation_result_t *result);

/**
 * @brief Compute voltage at each node in a multi-stage protection network
 *
 * Solves the lumped-element network with:
 *   V_node[k] = V_node[k-1] - I_branch[k] * R_series[k] - L_par[k] * dI/dt
 *
 * @param network    Multi-stage protection network
 * @param v_input    Input ESD voltage (V)
 * @param i_input    Input ESD current (A)
 * @param dt         Time step (s)
 * @param n_nodes    Number of nodes
 * @param v_nodes    Output: node voltages (V), length n_nodes
 * @param i_branches Output: branch currents (A), length n_nodes-1
 * @return           0 on success
 */
int esd_multi_stage_voltage(const esd_protection_network_t *network,
                             double v_input, double i_input, double dt,
                             size_t n_nodes, double *v_nodes, double *i_branches);

/* =========================================================================
 * L6: PCB Layout — Critical Rules for ESD Immunity
 * ========================================================================= */

/**
 * @brief Compute minimum trace width for ESD current handling
 *
 * Based on IPC-2221: I = k * ΔT^0.44 * A^0.725
 * where A = cross-sectional area in sq mils.
 *
 * For pulse conditions, derate by duty cycle.
 *
 * @param i_peak          Peak current (A)
 * @param t_pulse         Pulse duration (s)
 * @param temp_rise_max   Max allowed temperature rise (°C)
 * @param copper_weight   Copper weight (oz, 1 = 35μm)
 * @return                Minimum trace width (m)
 */
double esd_min_trace_width(double i_peak, double t_pulse,
                            double temp_rise_max, double copper_weight);

/**
 * @brief Compute guard trace effectiveness
 *
 * Guard traces reduce crosstalk by intercepting E-field.
 * Effectiveness ≈ 20 * log10(1 + h_g / s_g) for microstrip.
 *
 * @param height_guard   Guard trace height above plane (m)
 * @param spacing_guard   Guard trace to victim spacing (m)
 * @return               Crosstalk reduction (dB)
 */
double esd_guard_trace_effectiveness(double height_guard, double spacing_guard);

/**
 * @brief Compute recommended ground via count for ESD return path
 *
 * Each via has ~0.5-1.5 nH inductance. For ESD, want total L * dI/dt < V_margin.
 * N_min = (L_via * I_peak / t_rise) / V_margin
 *
 * @param i_peak         Peak ESD current (A)
 * @param t_rise          ESD rise time (s)
 * @param l_per_via       Inductance per via (H)
 * @param v_margin        Voltage margin budget (V)
 * @return                Minimum number of ground vias
 */
int esd_ground_via_count(double i_peak, double t_rise,
                          double l_per_via, double v_margin);

/**
 * @brief Signal integrity impact of ESD protection capacitance
 *
 * The protection device capacitance forms a low-pass filter:
 *   f_3dB = 1 / (2π * Z0 * C_total / 2) for differential
 *   f_3dB = 1 / (2π * Z0 * C_total) for single-ended
 *
 * @param c_protection   Protection device capacitance (F)
 * @param z_line         Transmission line impedance (ohm)
 * @param is_differential 1 = differential pair, 0 = single-ended
 * @return               -3 dB bandwidth (Hz)
 */
double esd_protection_bandwidth(double c_protection, double z_line,
                                 int is_differential);

/* =========================================================================
 * L7: Application — USB 2.0 ESD Protection Design
 * ========================================================================= */

/**
 * @brief Design ESD protection for USB 2.0 interface
 *
 * USB 2.0: V_diff = ±400 mV, V_CM = 0-3.6V, data rate = 480 Mbps
 *
 * Requirements:
 *   - C_j < 2.5 pF (to pass eye diagram at 480 Mbps)
 *   - V_RWM > 5V (covers VBUS)
 *   - IEC 61000-4-2 Level 4 (±8 kV contact)
 *
 * @param v_bus       VBUS voltage (V)
 * @param data_rate   Data rate (bps)
 * @param device      Output: recommended device parameters
 * @return            0 on success
 */
int esd_usb20_protection_design(double v_bus, double data_rate,
                                 esd_device_params_t *device);

/**
 * @brief Design ESD protection for HDMI 2.0 interface
 *
 * HDMI 2.0: TMDS differential, up to 6 Gbps/lane
 * C_j < 0.5 pF critical for signal integrity
 *
 * @param data_rate_per_lane  Data rate per lane (bps)
 * @param device             Output: recommended device parameters
 * @return                   0 on success
 */
int esd_hdmi_protection_design(double data_rate_per_lane,
                                esd_device_params_t *device);

/**
 * @brief Design ESD protection for RS-485 industrial interface
 *
 * RS-485: V_CM = -7 to +12 V, robust ESD required
 * High-energy pulses due to long cable runs and outdoor exposure.
 *
 * @param v_common_mode   Maximum common-mode voltage (V)
 * @param cable_length    Cable length (m)
 * @param device          Output: recommended device parameters
 * @return                0 on success
 */
int esd_rs485_protection_design(double v_common_mode, double cable_length,
                                 esd_device_params_t *device);

/* =========================================================================
 * L7: Advanced Application — USB 3.1, CAN, Ethernet, Medical
 * ========================================================================= */

/**
 * @brief Design ESD protection for USB 3.1 Gen 2 (10 Gbps)
 */
int esd_usb31_protection_design(double data_rate, esd_device_params_t *device,
                                 double *cm_choke_l, double *cm_choke_c);

/**
 * @brief Design ESD protection for automotive CAN bus (ISO 10605)
 */
int esd_can_bus_protection_design(double v_battery, int is_24v_system,
                                   esd_device_params_t *device,
                                   esd_device_params_t *gdt);

/**
 * @brief Design ESD protection for Gigabit Ethernet (1000BASE-T)
 */
int esd_ethernet_protection_design(int is_poE, esd_device_params_t *device,
                                    double *transformer_isolation_v);

/**
 * @brief Evaluate system-level ESD robustness for mobile device
 */
int esd_mobile_system_evaluate(const esd_system_params_t *sys,
                                double esd_level, double *ground_bounce,
                                double *chassis_current, double *safety_margin);

/**
 * @brief Verify ESD protection meets IEC 60601-1-2 medical requirements
 */
int esd_medical_compliance_check(const esd_protection_network_t *network,
                                  int is_patient_coupled,
                                  int is_defibrillator_proof,
                                  int *violations);

/* =========================================================================
 * L8: Advanced Topics
 * ========================================================================= */

/**
 * @brief Estimate ESD failure probability using analytic overlap
 *
 * Monte Carlo principle: overlap integral of V_stress and V_failure distributions.
 */
double esd_failure_probability_monte_carlo(double v_esd_mean,
                                            double v_esd_sigma,
                                            double v_clamp_mean,
                                            double v_clamp_sigma,
                                            double v_ic_fail_mean,
                                            double v_ic_fail_sigma);

/**
 * @brief Lyapunov-stable adaptive ESD clamping threshold
 */
int esd_adaptive_clamp_threshold(double v_signal, double dv_signal_dt,
                                  double ic_failure_v, double noise_margin,
                                  double *v_clamp_adaptive);

/**
 * @brief Conway's Game of Life for ESD-induced lattice damage propagation
 *
 * Models semiconductor lattice damage propagation with modified rules.
 */
void esd_damage_game_of_life(const int *grid_in, int *grid_out,
                              int rows, int cols);

#ifdef __cplusplus
}
#endif
#endif /* ESD_PROTECTION_H */
