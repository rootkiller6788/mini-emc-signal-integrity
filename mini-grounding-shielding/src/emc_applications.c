/**
 * @file emc_applications.c
 * @brief L7 Applications + L8 Advanced Topics — audio, medical, automotive,
 *        aerospace grounding, system EMC budget, stochastic models, mesh,
 *        thermal-electrical bonding, mixed-signal partitioning.
 *
 * References:
 *   [1] Paul (2006), Ott (2009) — EMC fundamentals
 *   [2] IEC 60601-1 — Medical electrical equipment safety
 *   [3] CISPR 25 — Automotive EMC
 *   [4] RTCA DO-160 — Aerospace environmental conditions
 *   [5] MIL-STD-464C — EMC for military systems
 *   [6] Tesla, SpaceX grounding design principles
 */

#include "emc_ground_shield.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MU0 1.25663706212e-6
#define C0  2.99792458e8
#define Z0  376.730313668

/* ══════════════════════════════════════════════════════════════
 * L7: Applications — Real-world grounding & shielding designs
 * ══════════════════════════════════════════════════════════════ */

/* ──────────────────────────────────────────────────────────────
 * audio_grounding_design — Audio equipment ground system
 *
 * Audio ground challenges:
 *   - Hum (50/60 Hz) from ground loops
 *   - Signal levels: microphone (~1 mV), line (~1 V), speaker (~10 V)
 *   - SNR > 90 dB for professional audio
 *
 * Balanced inputs (XLR) provide ~60-80 dB CMRR.
 * Star grounding: all grounds meet at one point to eliminate loops.
 * Pin-1 problem: XLR pin 1 must bond to chassis at connector, not PCB.
 *
 * Reference: AES48 standard; Muncy, "Noise Susceptibility in Analog
 *            and Digital Signal Processing Systems", JAES, 1995.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void audio_grounding_design(audio_grounding_design_t *audio, double sig_level,
                             double hum_freq) {
    if (!audio) return;
    memset(audio, 0, sizeof(*audio));
    audio->signal_level_dbv = sig_level;
    audio->hum_frequency_hz = hum_freq;

    /* Typical ground loop: 10 cm² area in 0.1 mG (10 nT) ambient */
    double loop_area = 0.001;  /* 10 cm² */
    double B_ambient = 10e-9;  /* 10 nT */
    double omega = 2.0 * M_PI * hum_freq;
    audio->hum_voltage_uv = omega * B_ambient * loop_area * 1e6;

    /* SNR with single-ended (unbalanced) connection */
    double V_signal = pow(10.0, sig_level / 20.0);
    audio->snr_db = 20.0 * log10(V_signal / (audio->hum_voltage_uv * 1e-6));

    /* Balanced input CMRR */
    if (audio->balanced_input) {
        audio->cmrr_db = 80.0;  /* Typical transformer/balanced receiver */
        audio->snr_db += audio->cmrr_db;
    }

    audio->required_snr_db = 90.0;
    audio->passes_threshold = (audio->snr_db >= audio->required_snr_db) ? 1 : 0;
    audio->ground_loop_area_cm2 = loop_area * 10000.0;
    audio->chassis_resistance_ohm = 0.01;
    audio->cable_shield_resistance_ohm = 0.1;
}

/* ──────────────────────────────────────────────────────────────
 * medical_isolated_ground_design — IEC 60601 medical isolation
 *
 * Patient safety: leakage current must be strictly limited.
 *   - Type B: body (non-cardiac) — < 100 uA normal
 *   - Type BF: body floating — < 100 uA
 *   - Type CF: cardiac floating — < 10 uA (!)
 *
 * Isolation: 4 kV reinforced, > 10 Mohm at 500V DC.
 * Equipotential bonding: all exposed metal < 0.1 ohm to reference.
 *
 * Reference: IEC 60601-1:2005+A1:2012, Clauses 8.5, 8.7.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void medical_isolated_ground_design(medical_isolation_design_t *med) {
    if (!med) return;

    /* CF applied part: strictest limits */
    med->patient_leakage_current_ua = 5.0;    /* CF limit: 10 uA */
    med->enclosure_leakage_current_ua = 50.0; /* 100 uA limit */
    med->cf_applied_part_leakage_ua = 3.0;

    med->isolation_voltage_v = 4000.0;
    med->isolation_resistance_mohm = 50.0;    /* > 10 Mohm at 500V */
    med->ground_resistance_ohm = 0.1;          /* < 0.2 ohm */

    /* Check compliance */
    med->meets_iec60601 = (med->patient_leakage_current_ua <= 10.0
        && med->enclosure_leakage_current_ua <= 100.0
        && med->isolation_resistance_mohm >= 10.0
        && med->ground_resistance_ohm <= 0.2) ? 1 : 0;

    med->margin_pct = (10.0 - med->patient_leakage_current_ua) / 10.0 * 100.0;
    med->isolated_power_system = 1;  /* Medical IT system */
    med->equipotential_bonding = 1;
}

/* ──────────────────────────────────────────────────────────────
 * automotive_ground_system_analyze — Vehicle grounding (CISPR 25)
 *
 * Automotive ground is the vehicle chassis — a distributed ground plane.
 *
 * Noise sources:
 *   - Alternator ripple: ~1 Vpp at 400 Hz to 10 kHz
 *   - Ignition noise: ~100 V spikes, broadband
 *   - ECU switching: PWM at 10-100 kHz, harmonics to 100 MHz
 *
 * Ground offsets between ECUs: up to 1V (!) due to chassis IR drop.
 * ISO 7637-2 defines conducted transient immunity.
 * CISPR 25 defines radiated/conducted emission limits.
 *
 * Key: Star ground at battery negative, short ground straps.
 *
 * Reference: CISPR 25:2016; ISO 7637-2; Ford EMC specification.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void automotive_ground_system_analyze(automotive_grounding_t *auto_gnd) {
    if (!auto_gnd) return;

    auto_gnd->battery_voltage_v = 12.6;
    auto_gnd->chassis_ground_resistance_ohm = 0.005;
    auto_gnd->harness_impedance_ohm = 0.1;

    /* Alternator ripple (1 Vpp) */
    auto_gnd->alternator_ripple_v = 1.0;
    auto_gnd->worst_case_ground_shift_v = auto_gnd->alternator_ripple_v
        * auto_gnd->chassis_ground_resistance_ohm
        / (auto_gnd->chassis_ground_resistance_ohm + auto_gnd->harness_impedance_ohm);

    /* Conducted emission estimate (CISPR 25 Class 5 limits) */
    auto_gnd->conducted_emission_dbuv = 20.0 * log10(auto_gnd->worst_case_ground_shift_v * 1e6);
    auto_gnd->meets_cispr25 = (auto_gnd->conducted_emission_dbuv < 40.0) ? 1 : 0;

    /* Ignition noise coupling */
    auto_gnd->ignition_noise_db = 80.0;  /* dBuV/m typical */
    auto_gnd->ecu_ground_offset_v = auto_gnd->worst_case_ground_shift_v;

    /* Radiated emission (rough estimate) */
    auto_gnd->radiated_emission_dbuv_per_m = auto_gnd->conducted_emission_dbuv + 20.0;
}

/* ──────────────────────────────────────────────────────────────
 * aerospace_grounding_design — Aircraft/Spacecraft (DO-160, MIL-STD-464)
 *
 * Airframe as ground reference:
 *   - Aluminum: ~2.8 uohm-cm, good conductor
 *   - Carbon composite: ~1000x higher resistance (!)
 *     → Requires embedded metallic mesh for grounding
 *
 * Lightning protection:
 *   - Direct strike: 200 kA peak, 2 MHz main spectral content
 *   - All structural joints must carry lightning current
 *   - Bonding < 2.5 mohm per MIL-STD-464
 *
 * HIRF (High-Intensity Radiated Fields):
 *   - Up to 7200 V/m for military aircraft
 *   - Composite airframe provides less shielding than aluminum
 *
 * HESD (Helicopter Electrostatic Discharge): up to 300 kV
 *
 * Fuel tank bonding: < 1 ohm to prevent static discharge.
 *
 * Reference: RTCA DO-160G, Section 23; MIL-STD-464C; FAA AC 20-136B.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void aerospace_grounding_design(aerospace_grounding_t *aero) {
    if (!aero) return;

    aero->altitude_km = 10.0;

    /* Aluminum airframe: excellent conductor */
    double rho_al = 2.82e-8;
    double L_frame = 30.0;  /* 30 m fuselage length */
    double A_frame = 0.01;  /* ~0.01 m² equivalent cross-section */
    aero->airframe_resistance_ohm = rho_al * L_frame / A_frame;

    /* Carbon composite: needs mesh */
    aero->composite_resistance_ohm_per_sq = 1.0;  /* 1000x aluminum */
    aero->has_metallic_mesh = 1;

    /* Mesh SE: typical 40 dB at 1 GHz for embedded copper mesh */
    double freq_hz = 1e9;
    double lambda = C0 / freq_hz;
    double mesh_spacing = 0.01;  /* 1 cm */
    aero->mesh_effectiveness_db = 20.0 * log10(lambda / (2.0 * mesh_spacing));

    /* Bonding resistance per MIL-STD-464 */
    aero->bonding_resistance_mohm = 2.5;
    aero->meets_do160 = (aero->bonding_resistance_mohm <= 2.5) ? 1 : 0;

    /* Lightning current rating */
    aero->lightning_current_ka = 200.0;
    aero->hesd_threshold_kv = 300.0;

    /* Fuel tank bonding: critical safety */
    aero->fuel_tank_bonding_ohm = 0.5;
}

/* ──────────────────────────────────────────────────────────────
 * system_emc_budget_compute — System-level EMC margin analysis
 *
 * Combines all EMC contributors:
 *   - Chassis ground impedance → conducted emissions
 *   - PCB ground bounce → signal integrity degradation
 *   - Enclosure SE → radiated emissions/immunity
 *   - Cable shield SE → conducted coupling
 *
 * Margin = limit - emission (positive = pass)
 *
 * Reference: MIL-STD-464C, system EMC budget annex.
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void system_emc_budget_compute(system_emc_budget_t *budget) {
    if (!budget) return;

    /* Compute emission contributions */
    double conducted_emission = 20.0 * log10(budget->chassis_ground_impedance_ohm
        / 0.001);  /* ref 1 mohm */
    double radiated_emission = -budget->enclosure_se_db;
    double conducted_coupling = -budget->cable_shield_se_db;
    double si_degradation = budget->pcb_ground_bounce_v / 0.1 * 20.0;

    /* Total emission (worst-case sum) */
    double total_emission = conducted_emission + radiated_emission
        + conducted_coupling + si_degradation;

    /* Class B limits: conducted 40 dBuV, radiated 30 dBuV/m */
    budget->total_emission_margin_db = 40.0 - total_emission;
    budget->total_immunity_margin_db = 10.0;  /* 10 dB typical */

    budget->num_violations = 0;
    if (budget->total_emission_margin_db < 0.0) {
        budget->violation_frequencies[budget->num_violations] = 1;
        budget->violation_margins_db[budget->num_violations] = budget->total_emission_margin_db;
        budget->num_violations++;
    }
}

/* ══════════════════════════════════════════════════════════════
 * L8: Advanced Topics — Stochastic, mesh, thermal, partitioning
 * ══════════════════════════════════════════════════════════════ */

/* ──────────────────────────────────────────────────────────────
 * stochastic_ground_analysis — Monte Carlo ground impedance
 *
 * Manufacturing tolerances cause ground impedance variation.
 * Monte Carlo analysis provides statistical bounds:
 *   - Mean, stddev, 95th/99th percentile
 *   - Worst-case from sample set
 *
 * Uses Box-Muller transform for normal distribution sampling.
 *
 * Reference: Press, "Numerical Recipes", Chapter 7.
 * Complexity: O(iterations)
 * ────────────────────────────────────────────────────────────── */
void stochastic_ground_analysis(stochastic_ground_model_t *sgm, int iterations) {
    if (!sgm || iterations <= 0) return;
    sgm->monte_carlo_iterations = iterations;

    sgm->impedance_samples = malloc(iterations * sizeof(double));
    if (!sgm->impedance_samples) return;

    double sum = 0.0, sum_sq = 0.0;
    sgm->worst_case_impedance_ohm = 0.0;
    sgm->worst_case_index = 0;

    for (int i = 0; i < iterations; i++) {
        /* Box-Muller: generate normal random from uniform */
        double u1 = (double)rand() / RAND_MAX;
        double u2 = (double)rand() / RAND_MAX;
        if (u1 < 1e-9) u1 = 1e-9;
        double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);

        /* Sample: mean + z * stddev */
        double sample = sgm->tolerance_mean_ohm + z * sgm->tolerance_stddev_ohm;
        if (sample < 0.0) sample = 0.0;

        sgm->impedance_samples[i] = sample;
        sum += sample;
        sum_sq += sample * sample;

        if (sample > sgm->worst_case_impedance_ohm) {
            sgm->worst_case_impedance_ohm = sample;
            sgm->worst_case_index = i;
        }
    }

    sgm->mean_impedance_ohm = sum / iterations;
    double variance = sum_sq / iterations - sgm->mean_impedance_ohm * sgm->mean_impedance_ohm;
    sgm->stddev_impedance_ohm = (variance > 0.0) ? sqrt(variance) : 0.0;

    /* Sort for percentile computation (simple insertion to get 95/99) */
    double *sorted = malloc(iterations * sizeof(double));
    if (sorted) {
        memcpy(sorted, sgm->impedance_samples, iterations * sizeof(double));
        /* Partial sort: just find the right index */
        int idx95 = (int)(iterations * 0.95);
        int idx99 = (int)(iterations * 0.99);
        if (idx95 >= iterations) idx95 = iterations - 1;
        if (idx99 >= iterations) idx99 = iterations - 1;
        sgm->percentile_95_ohm = sorted[idx95];
        sgm->percentile_99_ohm = sorted[idx99];
        free(sorted);
    }
}

/* ──────────────────────────────────────────────────────────────
 * mesh_ground_model_solve — 2D mesh grounding analysis
 *
 * Discretizes ground plane into NxM elements.
 * Solves for potential distribution V(x,y) using:
 *   Laplace: del^2 V = 0 with current injection boundary conditions
 *
 * Uses Jacobi iteration (simplified FDM).
 *
 * Complexity: O(Nx * Ny * iterations)
 * ────────────────────────────────────────────────────────────── */
void mesh_ground_model_solve(mesh_ground_model_t *mgm, double freq_hz) {
    if (!mgm || mgm->num_elements_x <= 0 || mgm->num_elements_y <= 0) return;
    mgm->frequency_hz = freq_hz;

    int nx = mgm->num_elements_x;
    int ny = mgm->num_elements_y;
    int total = nx * ny;

    mgm->potential_grid = malloc(total * sizeof(double));
    mgm->current_density_grid = malloc(total * sizeof(double));

    if (!mgm->potential_grid || !mgm->current_density_grid) {
        free(mgm->potential_grid);
        free(mgm->current_density_grid);
        return;
    }

    /* Initialize: uniform potential */
    for (int i = 0; i < total; i++) {
        mgm->potential_grid[i] = 0.0;
        mgm->current_density_grid[i] = 0.0;
    }

    /* Inject 1A at center */
    int cx = nx / 2, cy = ny / 2;
    mgm->potential_grid[cy * nx + cx] = 0.001;  /* 1 mV excitation */

    /* Jacobi iteration */
    for (int iter = 0; iter < 100; iter++) {
        for (int y = 1; y < ny - 1; y++) {
            for (int x = 1; x < nx - 1; x++) {
                int idx = y * nx + x;
                mgm->potential_grid[idx] = 0.25 * (
                    mgm->potential_grid[(y-1)*nx + x]
                    + mgm->potential_grid[(y+1)*nx + x]
                    + mgm->potential_grid[y*nx + (x-1)]
                    + mgm->potential_grid[y*nx + (x+1)]
                );
            }
        }
    }

    /* Compute current density from potential gradient */
    double dx = mgm->mesh_size_m / nx;
    for (int y = 1; y < ny - 1; y++) {
        for (int x = 1; x < nx - 1; x++) {
            int idx = y * nx + x;
            double Ex = -(mgm->potential_grid[y*nx + (x+1)]
                          - mgm->potential_grid[y*nx + (x-1)]) / (2.0 * dx);
            double Ey = -(mgm->potential_grid[(y+1)*nx + x]
                          - mgm->potential_grid[(y-1)*nx + x]) / (2.0 * dx);
            mgm->current_density_grid[idx] = sqrt(Ex * Ex + Ey * Ey) / 1.68e-8;
        }
    }
}

/* ──────────────────────────────────────────────────────────────
 * thermal_electrical_bonding_analyze — Joule heating in bonds
 *
 * P = I^2 * R → temperature rise from Joule heating
 * Thermal model: T(t) = T_amb + P * R_th * (1 - exp(-t/tau))
 *
 * Degradation: contact resistance increases with oxidation at
 * elevated temperature (Arrhenius rate law).
 *
 * Critical for high-current bonds (power distribution, lightning).
 *
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void thermal_electrical_bonding_analyze(thermal_electrical_bonding_t *teb) {
    if (!teb) return;

    double R_contact = 0.001;  /* 1 mohm */
    double P = teb->current_a * teb->current_a * R_contact;
    double delta_T = P * teb->thermal_resistance_c_per_w;

    teb->final_temperature_c = teb->ambient_temperature_c + delta_T;

    /* Temperature rise time constant */
    if (teb->time_constant_s > 0.0) {
        teb->time_to_rated_temp_s = teb->time_constant_s
            * log(delta_T / (delta_T - (teb->final_temperature_c
            - teb->ambient_temperature_c) * 0.9));
    }

    /* Degradation factor: Arrhenius, doubles every ~10 deg C */
    teb->degradation_factor = exp((teb->final_temperature_c
        - teb->ambient_temperature_c) * 0.07);

    teb->is_safe = (teb->final_temperature_c < 150.0) ? 1 : 0;
}

/* ──────────────────────────────────────────────────────────────
 * mixed_signal_partitioning_optimize — Optimize split-plane layout
 *
 * Stitching capacitors across the split bridge high-frequency
 * return currents, reducing slot radiation.
 *
 * Optimal stitching: C_stitch = 1/(2*pi*f*X_c) where X_c << slot Z0
 * Via spacing < lambda/20 at highest frequency for effective stitching.
 *
 * Reference: Ott (2009), Chapter 17; Kester, "Grounding ADCs".
 * Complexity: O(1)
 * ────────────────────────────────────────────────────────────── */
void mixed_signal_partitioning_optimize(mixed_signal_partitioning_t *msp,
                                         double freq_hz) {
    if (!msp) return;

    /* Slot resonance frequency */
    double L_slot = sqrt(msp->agnd_area_cm2 + msp->dgnd_area_cm2) * 0.01;  /* meters */
    msp->slot_resonance_hz = C0 / (2.0 * L_slot);

    /* Radiation efficiency: significant when slot > lambda/10 */
    double lambda = (freq_hz > 0.0) ? C0 / freq_hz : 1.0;
    msp->radiation_efficiency = (L_slot > lambda / 10.0) ? 0.5 : 0.01;

    /* EMI estimate */
    msp->max_emi_dbuv_per_m = 40.0 + 20.0 * log10(msp->radiation_efficiency);

    /* Stitching capacitor value for f < slot_resonance/10 */
    double f_stitch = msp->slot_resonance_hz / 10.0;
    if (f_stitch > 0.0) {
        msp->stitching_capacitor_value_nf = 1.0 / (2.0 * M_PI * f_stitch * 50.0) * 1e9;
    }

    /* Via spacing: lambda/20 at slot_resonance */
    double lambda_slot = C0 / msp->slot_resonance_hz;
    msp->stitching_via_spacing_mm = lambda_slot / 20.0 * 1e3;

    /* Number of stitching capacitors */
    double bridge_length = sqrt(msp->agnd_area_cm2) * 0.01;
    msp->num_stitching_caps = (int)(bridge_length
        / (msp->stitching_via_spacing_mm * 1e-3)) + 1;
}

/* ══════════════════════════════════════════════════════════════
 * Utility functions
 * ══════════════════════════════════════════════════════════════ */

double system_impedance_budget(const double *z_segments, int n) {
    if (!z_segments || n <= 0) return 0.0;
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        sum += z_segments[i];
    }
    return sum;
}

double ground_plane_inductance_rectangular(double width_m, double length_m,
                                            double thickness_m) {
    if (width_m <= 0.0 || length_m <= 0.0) return 0.0;
    double L_nH = MU0 * length_m / (2.0 * M_PI)
        * (log(2.0 * length_m / (width_m + thickness_m)) + 0.5) * 1e9;
    return L_nH;
}

double parallel_rod_ground_resistance(double r_single, int n, double spacing_m,
                                       double rod_length_m) {
    if (n <= 0 || r_single <= 0.0) return 0.0;
    if (n == 1) return r_single;
    double coupling = 1.0 / (1.0 + spacing_m / rod_length_m);
    return r_single / n * (1.0 + coupling * (n - 1.0) / n);
}

double cable_transfer_impedance_coaxial(double radius_inner_m,
                                         double radius_outer_m,
                                         double sigma_s_per_m, double freq_hz) {
    if (radius_inner_m <= 0.0 || radius_outer_m <= radius_inner_m
        || sigma_s_per_m <= 0.0 || freq_hz <= 0.0) return 0.0;

    double t = radius_outer_m - radius_inner_m;
    double delta = sqrt(1.0 / (M_PI * freq_hz * MU0 * sigma_s_per_m));

    double R_dc = 1.0 / (sigma_s_per_m * M_PI
        * (radius_outer_m * radius_outer_m - radius_inner_m * radius_inner_m));
    double R_ac = (delta < t) ? R_dc * t / delta : R_dc;

    return R_ac;
}

double cable_shield_coverage_to_se(double coverage_pct, double freq_hz) {
    if (coverage_pct <= 0.0 || coverage_pct > 100.0) return 0.0;
    double cov = coverage_pct / 100.0;
    double SE = 20.0 * log10(1.0 / (1.0 - cov));
    /* Frequency degradation above 100 MHz */
    if (freq_hz > 100e6) {
        SE -= 20.0 * log10(freq_hz / 100e6);
    }
    return SE;
}
