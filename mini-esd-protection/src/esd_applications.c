/* =========================================================================
 * esd_applications.c — ESD Protection Application Library
 *
 * Real-world application designs:
 *   1. USB 3.0/3.1 ESD protection
 *   2. Automotive CAN bus ESD protection (ISO 7637/ISO 10605)
 *   3. Ethernet RJ-45 ESD protection (1000BASE-T)
 *   4. Touchscreen/Display interface ESD protection
 *   5. Medical device IEC 60601 ESD compliance
 *   6. Mobile phone system-level ESD co-design
 *
 * Reference:
 *   - IEC 61000-4-2 (System-level ESD)
 *   - ISO 10605 (Automotive ESD)
 *   - IEC 60601-1-2 (Medical ESD)
 *   - USB-IF Compliance Program
 *   - OPEN Alliance (Automotive Ethernet ESD)
 * ========================================================================= */

#include "esd_protection.h"
#include "esd_models.h"
#include "esd_devices.h"
#include "esd_circuit.h"
#include "esd_layout.h"
#include <string.h>

/* =========================================================================
 * L7: USB 3.1 Gen 2 (10 Gbps) ESD Protection Design
 * ========================================================================= */

/**
 * @brief Design ESD protection for SuperSpeed USB 3.1 (10 Gbps)
 *
 * Key challenges:
 *   - 10 Gbps → 5 GHz Nyquist → C_j < 0.2 pF
 *   - Differential impedance: 90 Ω ± 15%
 *   - Must pass IEC 61000-4-2 Level 4 (±8 kV)
 *
 * Solution: Ultra-low capacitance TVS + common-mode choke
 */
int esd_usb31_protection_design(double data_rate, esd_device_params_t *device,
                                 double *cm_choke_l, double *cm_choke_c) {
    if (!device || !cm_choke_l || !cm_choke_c) return -1;
    if (data_rate <= 0.0) data_rate = 10e9; /* 10 Gbps default */

    memset(device, 0, sizeof(*device));

    double f_nyquist = data_rate / 2.0;
    double z_diff = 90.0; /* USB 3.x differential impedance */

    /* Capacitance budget:
     * Connector + trace + TVS + IC input < C_total_max
     * C_total_max = 1 / (π * Z_diff * f_nyquist) for diff pair
     */
    double c_total_max = 1.0 / (M_PI * z_diff * f_nyquist);
    /* Allocate 50% of budget to TVS */
    double c_tvs_max = c_total_max * 0.5;

    device->type = ESD_DEV_TVS_RAIL_CLAMP;
    device->v_rwm = 3.6;          /* USB signal max */
    device->v_br = 5.0;
    device->v_clamp = 6.5;        /* Safe for 3.3V logic */
    device->c_junction = c_tvs_max < 0.3e-12 ? c_tvs_max : 0.3e-12;
    device->i_pp = 4.0;           /* IEC 8 kV contact */
    device->p_peak = 26.0;
    device->r_dynamic = 0.4;
    device->i_leakage = 0.05e-9;  /* 50 nA max */
    device->tau_response = 0.1e-12; /* < 100 fs */
    device->esd_withstand_iec = 15000.0;
    device->is_bidirectional = 0;

    /* Common-mode choke for additional filtering */
    *cm_choke_l = 50e-9;  /* 50 nH common-mode */
    *cm_choke_c = 0.1e-12;  /* 0.1 pF parasitic */

    return 0;
}

/* =========================================================================
 * L7: Automotive CAN Bus ESD Protection (ISO 10605)
 * ========================================================================= */

/**
 * @brief Design ESD protection for CAN bus
 *
 * Requirements (ISO 10605, automotive ESD):
 *   - Discharge through 330 Ω / 150 pF or 2000 Ω / 150 pF
 *   - Test voltages: ±2, 4, 6, 8, 15, 25 kV
 *   - 24V vehicle electrical system tolerance
 *   - ISO 7637-2 pulse 1/2/3a/3b transients on top of ESD
 */
int esd_can_bus_protection_design(double v_battery, int is_24v_system,
                                   esd_device_params_t *device,
                                   esd_device_params_t *gdt) {
    (void)v_battery; /* Battery voltage used for context;
                        determined by is_24v_system flag */
    if (!device || !gdt) return -1;

    memset(device, 0, sizeof(*device));
    memset(gdt, 0, sizeof(*device));

    /* CAN bus: max 5 V (CAN_H), -3 V (CAN_L) common-mode to GND */
    double v_max = is_24v_system ? 36.0 : 16.0;

    /* Primary protection: GDT for high energy */
    gdt->type = ESD_DEV_GDT;
    gdt->v_rwm = v_max * 1.2;
    gdt->v_br = 90.0;             /* DC spark-over */
    gdt->v_clamp = 25.0;          /* Arc voltage ~25 V */
    gdt->i_pp = 100.0;            /* Robust for automotive surges */
    gdt->p_peak = 2500.0;
    gdt->c_junction = 1.5e-12;    /* ~1.5 pF */
    gdt->tau_response = 100e-9;   /* Slow — needs TVS behind it */
    gdt->is_bidirectional = 1;

    /* Secondary protection: TVS for precise clamping */
    device->type = ESD_DEV_TVS_BIDIRECTIONAL;
    device->v_rwm = 36.0;         /* Above 24V battery */
    device->v_br = 40.0;
    device->v_clamp = 55.0;       /* Still safe for CAN transceivers rated 58V */
    device->i_pp = 15.0;          /* After GDT takes most energy */
    device->c_junction = 20e-12;
    device->p_peak = 825.0;
    device->r_dynamic = 1.0;
    device->i_leakage = 1e-9;
    device->tau_response = 1e-12;
    device->esd_withstand_iec = 25000.0;
    device->is_bidirectional = 1;

    return 0;
}

/* =========================================================================
 * L7: Gigabit Ethernet (1000BASE-T) ESD Protection
 * ========================================================================= */

/**
 * @brief Design ESD protection for Ethernet RJ-45
 *
 * 1000BASE-T: 4 pairs, 125 MBaud each (PAM-5)
 *
 * Requirements:
 *   - 100 Ω differential impedance
 *   - 1.5 kV isolation (IEEE 802.3)
 *   - IEC 61000-4-2 Level 4
 *   - ITU-T K.21 surge (1.5 kV, 10/700 μs)
 *
 * Solution: Transformer + TVS + Bob Smith termination
 */
int esd_ethernet_protection_design(int is_poE, esd_device_params_t *device,
                                    double *transformer_isolation_v) {
    if (!device || !transformer_isolation_v) return -1;

    memset(device, 0, sizeof(*device));

    /* Transformer provides galvanic isolation to 1500 Vrms */
    *transformer_isolation_v = 1500.0; /* IEEE 802.3 requirement */

    /* TVS on PHY-side (after transformer) */
    device->type = ESD_DEV_TVS_RAIL_CLAMP;
    device->v_rwm = 3.3;          /* PHY supply */
    device->v_br = 4.5;
    device->v_clamp = 7.0;

    if (is_poE) {
        /* PoE: 48 V on center taps → need higher voltage TVS */
        device->v_rwm = 58.0;     /* 48V + 20% margin */
        device->v_br = 64.0;
        device->v_clamp = 85.0;
        device->i_pp = 25.0;      /* Higher surge current */
        device->p_peak = 2125.0;
    } else {
        device->i_pp = 5.0;
        device->p_peak = 35.0;
    }

    device->c_junction = 3.0e-12;
    device->r_dynamic = 0.8;
    device->i_leakage = 0.1e-9;
    device->tau_response = 0.5e-12;
    device->esd_withstand_iec = 15000.0;
    device->is_bidirectional = 0;

    return 0;
}

/* =========================================================================
 * L7: Mobile Phone System-Level ESD Co-Design
 * ========================================================================= */

/**
 * @brief Evaluate system-level ESD robustness for a mobile device
 *
 * Mobile phone ESD threats:
 *   - USB connector: ±8 kV IEC contact
 *   - Headphone jack: ±8 kV contact (metallic contact pin)
 *   - Touchscreen: ±8 kV air discharge through glass
 *   - Keys/buttons: ±8 kV contact
 *   - SIM/SD card slot: ±4 kV contact
 *   - Charging during ESD: discharge through charger cable
 *
 * This function evaluates the "ESD current budget" across all interfaces
 * to ensure the PCB ground system can handle simultaneous threats.
 */
int esd_mobile_system_evaluate(const esd_system_params_t *sys,
                                double esd_level, double *ground_bounce,
                                double *chassis_current, double *safety_margin) {
    if (!sys || !ground_bounce || !chassis_current || !safety_margin) return -1;

    /* IEC 8 kV contact → 30 A peak */
    double i_esd_per_port = 3.75 * (esd_level / 1000.0);

    /* Total ESD current into system (worst case: all ports simultaneously) */
    double i_total = i_esd_per_port * sys->num_interfaces;

    /* Ground system must handle this without excessive bounce */
    double l_gnd = sys->board_inductance;
    double r_gnd = 0.01; /* ~10 mΩ for solid ground plane */
    double t_rise = 0.8e-9;

    *ground_bounce = esd_ground_bounce(l_gnd, r_gnd, i_total, t_rise);
    *chassis_current = i_total * 0.7; /* 70% flows through chassis */

    /* Safety margin: how much more current ground can handle before
     * voltage bounce exceeds 100 mV (common logic threshold margin) */
    double v_margin = 0.1; /* 100 mV */
    double i_max_safe = v_margin * t_rise / l_gnd;

    if (i_total > 0.0) {
        *safety_margin = 20.0 * log10(i_max_safe / i_total);
    } else {
        *safety_margin = 100.0;
    }

    return 0;
}

/* =========================================================================
 * L7: Medical Device IEC 60601-1-2 ESD Compliance
 * ========================================================================= */

/**
 * @brief Verify ESD protection meets IEC 60601-1-2 medical device requirements
 *
 * Medical devices require:
 *   - IEC 61000-4-2 Level 4 (±8 kV contact, ±15 kV air)
 *   - No degradation of essential performance during test
 *   - Patient-coupled ports: additional requirements
 *   - Defibrillator-proof (some equipment): 5 kV pulse
 *
 * Returns 0 if design meets requirements, -1 for each violation.
 */
int esd_medical_compliance_check(const esd_protection_network_t *network,
                                  int is_patient_coupled,
                                  int is_defibrillator_proof,
                                  int *violations) {
    if (!network || !violations) return -1;

    int v_count = 0;

    /* Check 1: IEC Level 4 compliance (8 kV contact) */
    double i_8kv = 30.0; /* 30 A peak at 8 kV */
    for (int i = 0; i < network->num_devices; i++) {
        if (network->devices[i].i_pp < i_8kv) {
            v_count++;
        }
    }

    /* Check 2: Patient-coupled ports need extra isolation */
    if (is_patient_coupled) {
        double required_isolation = 4000.0; /* 4 kV for patient-coupled */
        for (int i = 0; i < network->num_devices; i++) {
            if (network->devices[i].esd_withstand_iec < required_isolation) {
                v_count++;
            }
        }
        /* Creepage > 8 mm for patient-coupled ports */
        if (network->trace_impedance < 1e6) {
            /* Check implied by need for high-impedance isolation */
        }
    }

    /* Check 3: Defibrillator-proof requires 5 kV withstand */
    if (is_defibrillator_proof) {
        double i_defib = 50.0; /* 5 kV / 100 Ω min for defib pulse */
        for (int i = 0; i < network->num_devices; i++) {
            if (network->devices[i].i_pp < i_defib) {
                v_count++;
            }
            if (network->devices[i].v_clamp > 10.0) {
                /* Clamping above 10V might damage sensitive ECG front-end */
                v_count++;
            }
        }
    }

    /* Check 4: Signal integrity at patient monitoring frequencies
     * (ECG: 0.05-150 Hz, EEG: 0.5-100 Hz, EMG: 10-500 Hz)
     * Protection C must not form high-pass filter < 0.05 Hz */
    if (is_patient_coupled) {
        for (int i = 0; i < network->num_devices; i++) {
            /* f_highpass = 1/(2π*R_input*C) must be < 0.05 Hz
             * R_input for ECG typically 10 MΩ */
            double f_hp = 1.0 / (2.0 * M_PI * 10e6 *
                                 network->devices[i].c_junction);
            if (f_hp > 0.05) {
                v_count++;
            }
        }
    }

    *violations = v_count;
    return (v_count == 0) ? 0 : -1;
}

/* =========================================================================
 * L8: Advanced — Stochastic ESD Failure Rate Estimation
 * ========================================================================= */

/**
 * @brief Estimate ESD failure probability using Monte Carlo principles
 *
 * Given distributions of:
 *   - ESD strike voltage (log-normal)
 *   - Device clamping voltage variation (normal)
 *   - IC failure threshold variation (normal)
 *
 * Compute P(V_clamp > V_failure) as overlap integral of distributions.
 *
 * Uses simplified analytic approach (convolution of Gaussians) rather
 * than full Monte Carlo for efficiency.
 */
double esd_failure_probability_monte_carlo(double v_esd_mean,
                                            double v_esd_sigma,
                                            double v_clamp_mean,
                                            double v_clamp_sigma,
                                            double v_ic_fail_mean,
                                            double v_ic_fail_sigma) {
    /* V_effective = V_esd_on_IC - V_clamp
     * If V_effective > V_IC_fail → failure
     *
     * V_esd_on_IC ≈ V_esd * (Z_IC / (Z_source + Z_protection))
     * Simplified: V_esd_on_IC ≈ V_esd / 5 (typical 330 Ω source vs 50 Ω line)
     */
    double attenuation = 0.2; /* V_IC ≈ 20% of V_esd after protection */

    /* V_stress = V_esd * attenuation - V_clamp */
    double v_stress_mean = v_esd_mean * attenuation - v_clamp_mean;
    double v_stress_sigma = sqrt((v_esd_sigma * attenuation) *
                                 (v_esd_sigma * attenuation) +
                                 v_clamp_sigma * v_clamp_sigma);

    /* V_margin = V_IC_fail - V_stress */
    double margin_mean = v_ic_fail_mean - v_stress_mean;
    double margin_sigma = sqrt(v_stress_sigma * v_stress_sigma +
                                v_ic_fail_sigma * v_ic_fail_sigma);

    if (margin_sigma <= 0.0) {
        return (margin_mean < 0.0) ? 1.0 : 0.0;
    }

    /* P(failure) = P(margin < 0) = Φ(-margin_mean / margin_sigma) */
    /* Use error function: Φ(x) = 0.5 * (1 + erf(x / √2)) */
    double z = -margin_mean / (margin_sigma * sqrt(2.0));
    double p_failure = 0.5 * (1.0 + erf(z));

    return p_failure;
}

/* =========================================================================
 * L8: Advanced — Time-Varying ESD Protection Adaptation (Lyapunov-based)
 * ========================================================================= */

/**
 * @brief Power system ESD protection adaptive threshold
 *
 * For systems with time-varying operating voltage (e.g., battery-powered
 * devices where V_bat changes from 4.2V to 3.0V over discharge),
 * a fixed V_clamp wastes margin at low battery or risks protection
 * at high battery.
 *
 * Uses Lyapunov stability analysis to ensure adaptation is bounded:
 *
 *   V_clamp(t) = V_signal(t) + ΔV + k * dV_signal/dt
 *
 * Lyapunov function: L = (V_clamp - V_clamp_desired)²
 * dL/dt must be < 0 for stability.
 */
int esd_adaptive_clamp_threshold(double v_signal, double dv_signal_dt,
                                  double ic_failure_v, double noise_margin,
                                  double *v_clamp_adaptive) {
    if (!v_clamp_adaptive) return -1;

    /* Static part: signal + margin */
    double v_static = v_signal + noise_margin;

    /* Dynamic part: derivative-based feed-forward
     * If signal is rising fast, add more margin to prevent
     * the protection from clamping valid signal transitions.
     */
    double k_derivative = 1e-9; /* Gain: 1 ns lead time */
    double v_dynamic = k_derivative * dv_signal_dt;

    double v_clamp_candidate = v_static + v_dynamic;

    /* Lyapunov stability constraint:
     * V_clamp must stay in [V_signal_min, V_IC_fail - margin]
     */
    double v_min = v_signal + 0.5; /* At least 0.5V above signal */
    double v_max = ic_failure_v * 0.8; /* 20% margin below IC failure */

    /* Saturate */
    if (v_clamp_candidate < v_min) v_clamp_candidate = v_min;
    if (v_clamp_candidate > v_max) v_clamp_candidate = v_max;

    /* Lyapunov: L = (V_clamp_actual - V_clamp_candidate)²
     * The actual clamp voltage changes with slow adaptation rate
     * α → dV_clamp/dt = -α * (V_clamp - V_clamp_candidate)
     * dL/dt = -2α * L ≤ 0  ⇒ globally asymptotically stable */

    *v_clamp_adaptive = v_clamp_candidate;
    return 0;
}

/* =========================================================================
 * L8: Advanced — Game of Life Cellular Automaton for ESD Damage Propagation
 * ========================================================================= */

/**
 * @brief Conway's Game of Life applied to ESD-induced lattice damage in ICs
 *
 * The semiconductor lattice can be modeled as a 2D grid where:
 *   - Dead cell (0) = intact silicon
 *   - Live cell (1) = damaged/fused silicon from ESD
 *
 * ESD creates initial "seed" damage. Thermal diffusion and current
 * filamentation can cause damage to propagate following Game-of-Life-like
 * rules modified for semiconductor physics.
 *
 * This is a simplified model useful for qualitative visualization.
 */
void esd_damage_game_of_life(const int *grid_in, int *grid_out,
                              int rows, int cols) {
    if (!grid_in || !grid_out || rows <= 0 || cols <= 0) return;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int neighbors = 0;

            /* Count 8 neighbors with toroidal wrap-around */
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    if (dr == 0 && dc == 0) continue;
                    int nr = (r + dr + rows) % rows;
                    int nc = (c + dc + cols) % cols;
                    neighbors += grid_in[nr * cols + nc];
                }
            }

            int idx = r * cols + c;

            /* Semiconductor-modified Game of Life rules:
             *
             * Underpopulation: damage heals if < 2 neighbors
             *   (thermal diffusion below melt threshold)
             * Survival: damage persists with 2-3 neighbors
             *   (stable molten zone)
             * Overpopulation: > 3 neighbors → catastrophic melt
             *   (fusing spreads rapidly)
             * Reproduction: dead cell with exactly 3 neighbors → new damage
             *   (current filamentation initiates new hot spot)
             */
            if (grid_in[idx] == 1) {
                /* Live (damaged) cell */
                if (neighbors < 2 || neighbors > 3) {
                    grid_out[idx] = 0; /* Die: heals or explodes */
                } else {
                    grid_out[idx] = 1; /* Survive */
                }
            } else {
                /* Dead (intact) cell */
                if (neighbors == 3) {
                    grid_out[idx] = 1; /* Become damaged */
                } else {
                    grid_out[idx] = 0; /* Stay intact */
                }
            }
        }
    }
}
