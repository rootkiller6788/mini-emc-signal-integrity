/**
 * @file grounding_methods.c
 * @brief Grounding design methods — network analysis, mixed-signal, PCB, chassis, twisted pair.
 *
 * References: Paul (2006), Ott (2009), Johnson & Graham (1993), MIL-STD-464C.
 *
 * L5 Algorithms: grounding network analysis, mixed-signal isolation, PCB stackup,
 *                 chassis ground design, twisted pair grounding, conductor sizing.
 * L6 Canonical Problems: split-plane design, impedance profiling, common-mode choking.
 */

#include "grounding_methods.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MU0 1.25663706212e-6
#define Z0  376.730313668

/* ──────────────────────────────────────────────────────────────
 * grounding_network_init — Initialize star/hybrid ground network
 *
 * Multi-point grounding (mesh): lowest impedance at RF but creates
 * ground loops at low freq. Single-point: no loops but high impedance.
 * Hybrid: single-point for low freq, multi-point for high freq.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void grounding_network_init(grounding_network_t *net, ground_topology_t topo,
                             int nodes) {
    if (!net) return;
    memset(net, 0, sizeof(*net));
    net->topology = topo;
    net->num_nodes = (nodes > 0 && nodes <= 64) ? nodes : 2;
    net->reference_impedance_ohm = 0.01;  /* target < 10 mohm */
    net->frequency_points = 3;
    net->frequencies_hz[0] = 60.0;
    net->frequencies_hz[1] = 1.0e6;
    net->frequencies_hz[2] = 1.0e9;
}

/* ──────────────────────────────────────────────────────────────
 * grounding_network_analyze — Compute node potentials and noise coupling
 *
 * For each frequency point:
 *   V_node_i = Z_ij * I_node_j (superposition)
 *   Max potential diff = max(V_i - V_j)
 *   Noise coupling = 20*log10(V_noise / V_signal)
 *
 * Complexity: O(nodes * freq_points)
 * ────────────────────────────────────────────────────────────── */
void grounding_network_analyze(grounding_network_t *net) {
    if (!net || net->num_nodes <= 0) return;
    int n = net->num_nodes;
    double Z_common = 0.001;  /* common impedance coupling [ohm] */

    /* For each node: compute potential rise due to current injection */
    for (int i = 0; i < n && i < 64; i++) {
        net->node_voltages[i] = 0.0;
        for (int j = 0; j < net->frequency_points && j < 64; j++) {
            double f = net->frequencies_hz[j];
            double Z = Z_common * sqrt(f / 60.0);  /* skin effect scaling */
            if (Z > 1.0) Z = 1.0;
            net->node_voltages[i] += Z * 0.1;  /* 0.1A per node */
        }
        net->node_voltages[i] /= net->frequency_points;
    }

    /* Find max potential difference */
    double vmax = net->node_voltages[0];
    double vmin = net->node_voltages[0];
    for (int i = 1; i < n; i++) {
        if (net->node_voltages[i] > vmax) vmax = net->node_voltages[i];
        if (net->node_voltages[i] < vmin) vmin = net->node_voltages[i];
    }
    net->max_ground_potential_diff_v = vmax - vmin;
    net->noise_coupling_db = (net->max_ground_potential_diff_v > 1e-9)
        ? 20.0 * log10(net->max_ground_potential_diff_v / 1.0) : -180.0;
}

/* ──────────────────────────────────────────────────────────────
 * mixed_signal_ground_init — Initialize analog/digital ground config
 *
 * Key parameters:
 *   - Z_agnd: analog ground impedance
 *   - Z_dgnd: digital ground impedance
 *   - Z_iso: isolation impedance between domains
 *
 * The split plane creates a slot that can act as an antenna.
 * Bridge location (single point connection) minimizes slot radiation.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void mixed_signal_ground_init(mixed_signal_ground_t *msg, double Za, double Zd,
                               double Zi) {
    if (!msg) return;
    memset(msg, 0, sizeof(*msg));
    msg->analog_ground_impedance_ohm = (Za > 0.0) ? Za : 0.01;
    msg->digital_ground_impedance_ohm = (Zd > 0.0) ? Zd : 0.01;
    msg->isolation_impedance_ohm = (Zi > 0.0) ? Zi : 100.0;
    msg->split_plane = 1;
    msg->bridge_width_m = 0.001;  /* 1 mm bridge */
    msg->bridge_location_m = 0.05; /* 5 cm from edge */
}

/* ──────────────────────────────────────────────────────────────
 * mixed_signal_ground_analyze — Compute noise coupling and isolation
 *
 * Noise coupling: V_noise = I_digital * Z_common
 * Isolation: 20*log10(Z_iso / Z_common)
 *
 * Split plane slot resonance:
 *   f_slot = c0 / (2 * L_slot) where L_slot = gap length
 *
 * For 10 cm gap: f_slot ≈ 1.5 GHz (can radiate!)
 *
 * Mitigation: keep gap < lambda/20 at highest frequency.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void mixed_signal_ground_analyze(mixed_signal_ground_t *msg, double freq_hz) {
    if (!msg) return;
    msg->frequency_hz = freq_hz;

    /* Noise coupling through common impedance */
    double Z_common = msg->digital_ground_impedance_ohm
                      + msg->analog_ground_impedance_ohm;
    double I_noise = 0.01;  /* 10 mA digital noise current */
    msg->noise_coupling_v = I_noise * Z_common;

    /* Isolation */
    msg->isolation_db = (Z_common > 0.0)
        ? 20.0 * log10(msg->isolation_impedance_ohm / Z_common) : 120.0;

    /* Slot antenna resonance frequency */
    double L_gap = 0.1;  /* typical gap length 10 cm */
    msg->slot_antenna_freq_hz = 2.99792458e8 / (2.0 * L_gap);
}

/* ──────────────────────────────────────────────────────────────
 * pcb_stackup_init — Initialize PCB layer stack definition
 *
 * Common stackups:
 *   2-layer: signal/gnd
 *   4-layer: signal/gnd/pwr/signal  or  signal/pwr/gnd/signal
 *   6-layer: s/g/s/p/g/s
 *
 * Via inductance: L_via ≈ 5.08*h*[ln(4h/d)+1] nH  (h=length mm, d=dia mm)
 * Via resistance: R_via ≈ rho*h/(pi*d*t) for plated through-hole
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void pcb_stackup_init(pcb_stackup_t *pcb, int layers, int has_gnd,
                       int has_pwr, double er) {
    if (!pcb) return;
    memset(pcb, 0, sizeof(*pcb));
    pcb->num_layers = layers;
    pcb->has_ground_plane = has_gnd;
    pcb->has_power_plane = has_pwr;
    pcb->epsilon_r = (er > 0.0) ? er : 4.5;  /* FR-4 default */
    pcb->copper_weight_oz = 1.0;             /* 1 oz = 35 um */
    pcb->pcb_thickness_m = 0.0016;           /* 1.6 mm */
    pcb->trace_width_m = 0.00015;            /* 6 mil */
    pcb->trace_thickness_m = 35e-6;          /* 35 um */
    pcb->dielectric_thickness_m = 0.0002;    /* 8 mil to plane */
    pcb->via_inductance_nh = 1.5;            /* typical via */
    pcb->via_resistance_mohm = 0.5;
    pcb->num_ground_vias = 4;
}

/* ──────────────────────────────────────────────────────────────
 * pcb_ground_analyze — Compute trace impedance, return loss, crosstalk
 *
 * Microstrip impedance (W/h > 1):
 *   Z0 ≈ 87/sqrt(er+1.41) * ln(5.98*h/(0.8*W+t))
 *
 * Return loss: RL = -20*log10(|Gamma|) where Gamma = (Z-Z0)/(Z+Z0)
 * VSWR = (1+|Gamma|)/(1-|Gamma|)
 *
 * Reference: IPC-2141, Johnson & Graham (1993).
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void pcb_ground_analyze(const pcb_stackup_t *pcb, double freq_hz,
                         pcb_ground_performance_t *perf) {
    if (!pcb || !perf) return;
    memset(perf, 0, sizeof(*perf));
    perf->frequency_hz = freq_hz;

    /* Microstrip impedance (simplified) */
    double h = pcb->dielectric_thickness_m;
    double W = pcb->trace_width_m;
    double t = pcb->trace_thickness_m;

    if (h > 0.0 && W > 0.0) {
        perf->trace_impedance_ohm = 87.0 / sqrt(pcb->epsilon_r + 1.41)
            * log(5.98 * h / (0.8 * W + t));
    }

    /* Ground plane sheet resistance */
    double rho_cu = 1.68e-8;
    perf->ground_plane_impedance_per_sq_ohm = rho_cu / (pcb->copper_weight_oz * 35e-6);

    /* Return loss for 50 ohm system */
    if (perf->trace_impedance_ohm > 0.0) {
        double Gamma = (perf->trace_impedance_ohm - 50.0)
                       / (perf->trace_impedance_ohm + 50.0);
        perf->return_loss_db = -20.0 * log10(fabs(Gamma));
        perf->voltage_standing_wave_ratio = (1.0 + fabs(Gamma))
                                            / (1.0 - fabs(Gamma));
    }

    /* Propagation delay */
    double c0 = 2.99792458e8;
    perf->propagation_delay_ps = 1e12 * sqrt(pcb->epsilon_r) / c0;  /* per meter */

    /* Near-end crosstalk estimate (simplified) */
    double spacing = 2.0 * W;  /* 2x trace width spacing */
    if (h > 0.0) {
        double K_near = 1.0 / (1.0 + (spacing / h) * (spacing / h));
        perf->crosstalk_near_end_db = 20.0 * log10(K_near);
        perf->crosstalk_far_end_db = perf->crosstalk_near_end_db - 6.0;
    }
}

/* ──────────────────────────────────────────────────────────────
 * chassis_ground_design — Design equipment chassis grounding
 *
 * Chassis resonance: f_res ≈ c0 / (2*L_chassis)
 * If operating frequency ≈ f_res, chassis becomes efficient radiator.
 * Bonding points spaced < lambda/20 for effective ground.
 *
 * Reference: MIL-STD-461, Ott (2009) Chapter 12.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void chassis_ground_design(chassis_ground_design_t *design) {
    if (!design) return;
    design->chassis_resonance_hz = 2.99792458e8 / (2.0 * design->chassis_size_m);

    /* Determine optimal topology */
    if (design->emi_frequency_hz < 1.0e6) {
        design->recommended_topology = GROUND_TOPOLOGY_SINGLE_POINT_PARALLEL;
    } else if (design->emi_frequency_hz < 100.0e6) {
        design->recommended_topology = GROUND_TOPOLOGY_HYBRID;
    } else {
        design->recommended_topology = GROUND_TOPOLOGY_MULTI_POINT;
    }

    /* Grounding effectiveness (simplified metric) */
    double f_ratio = design->emi_frequency_hz / design->chassis_resonance_hz;
    design->grounding_effectiveness_db = 40.0 - 20.0 * log10(1.0 + f_ratio);

    /* Surface current density estimate */
    design->surface_current_density_a_per_m = 1.0 / (M_PI * design->chassis_size_m);

    /* Bonding strap impedances */
    for (int i = 0; i < design->num_ground_points && i < 16; i++) {
        bonding_config_t bond;
        bonding_init(&bond, 0.1, 0.025, 0.001, 0);
        design->bonding_strap_impedance_ohm[i] = bonding_impedance(&bond,
            design->emi_frequency_hz);
    }
}

/* ──────────────────────────────────────────────────────────────
 * equipment_ground_system_analyze — Multi-device ground crosstalk
 *
 * Each device injects noise current into common ground impedance.
 * Crosstalk between devices i and j:
 *   XT_ij = V_noise_j / V_signal_i ≈ Z_common / Z_device_j
 *
 * Complexity: O(n^2)
 * ────────────────────────────────────────────────────────────── */
void equipment_ground_system_analyze(equipment_ground_system_t *egs) {
    if (!egs) return;
    int n = egs->num_devices;
    if (n <= 0) return;

    /* Compute ground potential rise per device */
    for (int i = 0; i < n && i < 16; i++) {
        egs->ground_potential_rise_v[i] = egs->device_current_a[i]
            * egs->rail_impedance_ohm;
    }

    /* Find maximum noise voltage */
    egs->max_noise_v = 0.0;
    for (int i = 0; i < n && i < 16; i++) {
        if (egs->ground_potential_rise_v[i] > egs->max_noise_v)
            egs->max_noise_v = egs->ground_potential_rise_v[i];
    }

    /* Crosstalk matrix */
    for (int i = 0; i < n && i < 16; i++) {
        for (int j = 0; j < n && j < 16; j++) {
            if (i != j && egs->device_impedance_ohm[j] > 0.0) {
                egs->crosstalk_between_devices_db[i][j] = 20.0 * log10(
                    egs->ground_potential_rise_v[i]
                    / (egs->device_current_a[j] * egs->device_impedance_ohm[j]));
            }
        }
    }
}

/* ──────────────────────────────────────────────────────────────
 * ground_conductor_size — Size conductor for target impedance
 *
 * Required cross-section: A_req = rho * L / Z_target
 * Actual R_DC = rho * L / A_actual
 * Margin = (Z_target - Z_actual) / Z_target * 100%
 *
 * For 1m Cu strap, Z_target = 1 mohm:
 *   A_req = 1.68e-8 * 1 / 0.001 = 16.8 mm^2
 *   Equivalent to 25mm x 0.7mm copper strap.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void ground_conductor_size(ground_conductor_sizing_t *size, double freq_hz,
                            double target_z_ohm) {
    if (!size) return;
    size->frequency_hz = freq_hz;
    size->ground_impedance_target_ohm = target_z_ohm;

    double rho = material_resistivity((int)size->conductor_material_code);
    if (rho < 0.0) rho = 1.68e-8;

    /* Required cross-section */
    if (target_z_ohm > 0.0) {
        size->required_cross_section_mm2 = rho * size->conductor_length_m
            / target_z_ohm * 1e6;
    }

    double actual_area = size->conductor_width_m * size->conductor_thickness_m;
    if (actual_area > 0.0 && size->conductor_length_m > 0.0) {
        size->actual_dc_resistance_ohm = rho * size->conductor_length_m
            / actual_area;
        size->margin_pct = (target_z_ohm - size->actual_dc_resistance_ohm)
                           / target_z_ohm * 100.0;
        size->meets_requirement = (size->actual_dc_resistance_ohm <= target_z_ohm)
                                  ? 1 : 0;
    }
}

/* ──────────────────────────────────────────────────────────────
 * twisted_pair_grounding_init — Initialize twisted pair parameters
 *
 * Twisted pair balances magnetic field coupling:
 * Each twist reverses loop orientation, canceling induced voltages.
 * Twist pitch < lambda/10 for effective cancellation.
 *
 * Common-mode rejection: CMRR improves ~40 dB with tight twisting.
 * Shielded twisted pair (STP) adds electric field protection.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void twisted_pair_grounding_init(twisted_pair_grounding_t *tp, double sep,
                                  double r, double l) {
    if (!tp) return;
    memset(tp, 0, sizeof(*tp));
    tp->wire_separation_m = sep;
    tp->wire_radius_m = r;
    tp->wire_length_m = l;
    tp->twitch_per_meter = 40.0;  /* 40 twists/m typical */
    tp->is_shielded = 0;

    /* Characteristic impedance of parallel wires */
    if (r > 0.0 && sep > 2.0 * r) {
        tp->characteristic_impedance_ohm = 120.0 / sqrt(2.3)
            * log(sep / r);
    }
}

/* ──────────────────────────────────────────────────────────────
 * twisted_pair_grounding_analyze — Compute CMRR and mode impedances
 *
 * Differential impedance: Z_diff ≈ 2 * Z_odd (each wire to virtual gnd)
 * Common-mode impedance: Z_cm ≈ Z_even/2 (both wires in parallel)
 *
 * CMRR limited by asymmetry in twist geometry and termination.
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void twisted_pair_grounding_analyze(twisted_pair_grounding_t *tp, double freq_hz) {
    if (!tp) return;
    (void)freq_hz;
    double L_per_m = MU0 / M_PI * log(tp->wire_separation_m / tp->wire_radius_m);
    double C_per_m = M_PI * 8.854e-12 / log(tp->wire_separation_m / tp->wire_radius_m);

    tp->inductance_per_meter_h = L_per_m;
    tp->capacitance_per_meter_f = C_per_m;
    tp->differential_mode_impedance_ohm = 2.0 * sqrt(L_per_m / C_per_m);
    tp->common_mode_impedance_ohm = 0.5 * sqrt(L_per_m / C_per_m);
    tp->common_mode_rejection_ratio_db = 40.0 + 20.0 * log10(tp->twitch_per_meter);
}

/* ──────────────────────────────────────────────────────────────
 * impedance_profile_compute — Sweep Z(f) across frequency range
 *
 * Generates Bode-style impedance plot data.
 * Uses logarithmic spacing: f_i = f_min * 10^(i/(ppd)) for i = 0..N-1
 *
 * Complexity: O(num_points)
 * ────────────────────────────────────────────────────────────── */
void impedance_profile_compute(impedance_profile_t *prof,
                                const ground_conductor_t *gc,
                                double fmin, double fmax, int ppd) {
    if (!prof || !gc || fmin <= 0.0 || fmax <= fmin || ppd <= 0) return;

    prof->f_min_hz = fmin;
    prof->f_max_hz = fmax;
    prof->points_per_decade = ppd;

    int decades = (int)ceil(log10(fmax / fmin));
    prof->num_points = decades * ppd + 1;

    prof->frequencies_hz = malloc(prof->num_points * sizeof(double));
    prof->impedance_ohm = malloc(prof->num_points * sizeof(double));
    prof->phase_deg = malloc(prof->num_points * sizeof(double));

    if (!prof->frequencies_hz || !prof->impedance_ohm || !prof->phase_deg) {
        impedance_profile_free(prof);
        return;
    }

    prof->max_impedance_ohm = 0.0;
    prof->min_impedance_ohm = INFINITY;

    for (int i = 0; i < prof->num_points; i++) {
        prof->frequencies_hz[i] = fmin * pow(10.0, (double)i / ppd);

        ground_impedance_t imp;
        ground_impedance_calculate(gc, prof->frequencies_hz[i], &imp);
        prof->impedance_ohm[i] = imp.impedance_magnitude_ohm;
        prof->phase_deg[i] = imp.impedance_phase_rad * 180.0 / M_PI;

        if (imp.impedance_magnitude_ohm > prof->max_impedance_ohm)
            prof->max_impedance_ohm = imp.impedance_magnitude_ohm;
        if (imp.impedance_magnitude_ohm < prof->min_impedance_ohm)
            prof->min_impedance_ohm = imp.impedance_magnitude_ohm;
    }
}

void impedance_profile_free(impedance_profile_t *prof) {
    if (!prof) return;
    free(prof->frequencies_hz);
    free(prof->impedance_ohm);
    free(prof->phase_deg);
    prof->frequencies_hz = NULL;
    prof->impedance_ohm = NULL;
    prof->phase_deg = NULL;
    prof->num_points = 0;
}

/* ──────────────────────────────────────────────────────────────
 * split_plane_design_init / analyze — Mixed-signal PCB split plane
 *
 * The gap between analog and digital ground planes acts as a slot antenna.
 * Keep gap < lambda/20 at highest frequency to minimize radiation.
 * Bridge location: single connection point near the ADC/DAC.
 *
 * Reference: Ott (2009), Chapter 17; Kester, "Mixed-Signal PCB Design".
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void split_plane_design_init(split_plane_design_t *sp, double aw, double dw,
                              double al, double dl, double gw) {
    if (!sp) return;
    memset(sp, 0, sizeof(*sp));
    sp->agnd_width_m = aw; sp->dgnd_width_m = dw;
    sp->agnd_length_m = al; sp->dgnd_length_m = dl;
    sp->gap_width_m = gw;
    sp->plane_thickness_m = 35e-6;
    sp->epsilon_r = 4.5;
    sp->dielectric_thickness_m = 0.0002;
}

void split_plane_analyze(split_plane_design_t *sp, double freq_hz) {
    if (!sp) return;

    /* Isolation at 100 MHz: inversely proportional to gap capacitance */
    double lambda = 2.99792458e8 / freq_hz;
    double gap_C = 8.854e-12 * sp->epsilon_r * sp->plane_thickness_m
                   / sp->gap_width_m;
    sp->isolation_at_100MHz_db = -20.0 * log10(2.0 * M_PI * 1e8 * gap_C * 50.0);

    /* Bridge inductance */
    sp->bridge_inductance_nh = MU0 * sp->bridge_width_m / (2.0 * M_PI)
        * log(4.0 * sp->dielectric_thickness_m / sp->bridge_width_m) * 1e9;

    /* Slot resonance */
    double L_slot = (sp->agnd_length_m > sp->dgnd_length_m)
                    ? sp->agnd_length_m : sp->dgnd_length_m;
    sp->slot_antenna_freq_hz = 2.99792458e8 / (2.0 * L_slot);

    /* EMC check: gap must be < lambda/20 */
    sp->passes_emc = (sp->gap_width_m < lambda / 20.0) ? 1 : 0;
}

/* ──────────────────────────────────────────────────────────────
 * common_mode_choke_impedance — Z_choke at frequency
 *
 * Common-mode choke: both signal+return pass through same core.
 * Differential mode: fluxes cancel → low impedance
 * Common mode: fluxes add → high impedance = omega * L_cm
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
double common_mode_choke_impedance(double L_common_nh, double freq_hz) {
    double omega = 2.0 * M_PI * freq_hz;
    return omega * L_common_nh * 1e-9;
}

double differential_mode_filter_impedance(double L_diff_nh, double C_shunt_pf,
                                           double freq_hz) {
    double omega = 2.0 * M_PI * freq_hz;
    double ZL = omega * L_diff_nh * 1e-9;
    double ZC = 1.0 / (omega * C_shunt_pf * 1e-12);
    if (ZC <= 0.0) return ZL;
    return ZL * ZC / (ZL + ZC);
}

double ground_loop_break_frequency(double C_isolation_pf, double R_loop_ohm) {
    if (C_isolation_pf <= 0.0 || R_loop_ohm <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * R_loop_ohm * C_isolation_pf * 1e-12);
}

int grounding_effectiveness_rating(double impedance_ohm, double frequency_hz,
                                    double target_ohm) {
    if (impedance_ohm <= target_ohm) return 3;  /* Excellent */
    if (impedance_ohm <= target_ohm * 3.0) return 2;  /* Good */
    if (impedance_ohm <= target_ohm * 10.0) return 1;  /* Marginal */
    return 0;  /* Poor */
    (void)frequency_hz;
}
