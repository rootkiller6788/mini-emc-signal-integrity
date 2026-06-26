/*
 * emc_filtering.c - EMC Filter Design and Analysis Implementations (L5-L6)
 *
 * Implements filter analysis for EMC compliance:
 *   - Transfer function and insertion loss for EMC filters
 *   - RC/LC cutoff frequency calculations
 *   - Real component impedance (including parasitics)
 *   - Ferrite bead modeling and selection
 *   - Common-mode choke design
 *   - Power line EMI filter analysis
 *   - Cascaded and impedance-mismatched filter effects
 *
 * Textbook: Paul (2006) Ch.7; Ott (2009) Ch.11-12
 */
#include "emc_filtering.h"
#include <stdlib.h>
#include <math.h>

/* ===================================================================
 * L3: Filter Transfer Functions
 * =================================================================== */

/*
 * Compute filter transfer function magnitude |H(f)|.
 *
 * For a simple RC lowpass: |H(f)| = 1 / sqrt(1 + (f/fc)^2)
 * For a simple LC lowpass: |H(f)| = 1 / |1 - (f/fc)^2|
 *
 * More complex topologies require circuit analysis.
 * This implementation handles basic LC and RC single-stage filters.
 *
 * Paul (2006) ?7.2
 */
double emc_filter_transfer_magnitude(const emc_filter_spec_t *filter,
                                      emc_frequency_t freq)
{
    double fc, rc, omega;
    if (!filter || filter->num_elements < 1) return 1.0;

    /* Simple RC filter: first element type determines behavior */
    if (filter->num_elements == 2 &&
        filter->elements[0].type == EMC_FILTER_ELEMENT_R &&
        filter->elements[1].type == EMC_FILTER_ELEMENT_C) {
        /* RC low-pass: fc = 1/(2*pi*R*C) */
        rc = filter->elements[0].value * filter->elements[1].value;
        if (rc <= 0.0) return 1.0;
        fc = 1.0 / (2.0 * M_PI * rc);
        return 1.0 / sqrt(1.0 + (freq*freq)/(fc*fc));
    }

    if (filter->num_elements == 2 &&
        filter->elements[0].type == EMC_FILTER_ELEMENT_L &&
        filter->elements[1].type == EMC_FILTER_ELEMENT_C) {
        /* LC low-pass: fc = 1/(2*pi*sqrt(L*C)) */
        double lc = filter->elements[0].value * filter->elements[1].value;
        if (lc <= 0.0) return 1.0;
        fc = 1.0 / (2.0 * M_PI * sqrt(lc));
        omega = freq / fc;
        return 1.0 / fabs(1.0 - omega*omega);
    }

    if (filter->num_elements == 2 &&
        filter->elements[0].type == EMC_FILTER_ELEMENT_R &&
        filter->elements[1].type == EMC_FILTER_ELEMENT_L) {
        /* RL low-pass: fc = R/(2*pi*L) */
        double r = filter->elements[0].value;
        double l = filter->elements[1].value;
        if (l <= 0.0) return 1.0;
        fc = r / (2.0 * M_PI * l);
        return 1.0 / sqrt(1.0 + (freq*freq)/(fc*fc));
    }

    if (filter->num_elements >= 3 &&
        filter->topology == EMC_FILTER_TOPOLOGY_PI) {
        /* Pi filter (C-L-C): product of stages */
        double c1 = 0.0, l_val = 0.0, c2 = 0.0;
        double h1, h2, h3;
        int i;
        for (i = 0; i < filter->num_elements; i++) {
            if (filter->elements[i].type == EMC_FILTER_ELEMENT_C && c1 == 0.0)
                c1 = filter->elements[i].value;
            else if (filter->elements[i].type == EMC_FILTER_ELEMENT_L && l_val == 0.0)
                l_val = filter->elements[i].value;
            else if (filter->elements[i].type == EMC_FILTER_ELEMENT_C && c2 == 0.0)
                c2 = filter->elements[i].value;
        }
        if (c1 > 0.0 && l_val > 0.0 && c2 > 0.0) {
            omega = 2.0 * M_PI * freq;
            /* Simplified: each stage provides 20 dB/decade roll-off from its fc */
            h1 = 1.0 / sqrt(1.0 + (omega*omega)/(1.0/(filter->source_impedance*c1)));
            /* LC stage */
            fc = 1.0 / (2.0 * M_PI * sqrt(l_val * c2));
            h2 = 1.0 / fabs(1.0 - (freq*freq)/(fc*fc));
            h3 = 1.0 / sqrt(1.0 + (omega*omega)/(1.0/(filter->load_impedance*c2)));
            return h1 * h2 * h3;
        }
    }

    /* Default: assume simple first-order roll-off based on largest reactive element */
    for (int i = 0; i < filter->num_elements; i++) {
        if (filter->elements[i].type == EMC_FILTER_ELEMENT_C) {
            double z_load = filter->load_impedance > 0.0 ? filter->load_impedance : 50.0;
            fc = 1.0 / (2.0 * M_PI * z_load * filter->elements[i].value);
            return 1.0 / sqrt(1.0 + (freq*freq)/(fc*fc));
        }
        if (filter->elements[i].type == EMC_FILTER_ELEMENT_L) {
            double z_source = filter->source_impedance > 0.0 ? filter->source_impedance : 50.0;
            fc = z_source / (2.0 * M_PI * filter->elements[i].value);
            return 1.0 / sqrt(1.0 + (freq*freq)/(fc*fc));
        }
    }

    return 1.0;
}

/*
 * Insertion loss: IL_dB = -20*log10(|H(f)|)
 *
 * Insertion loss is the standard EMC filter metric.
 * It represents the reduction in noise voltage at the load
 * when the filter is inserted between source and load.
 *
 * IL > 0 means the filter attenuates noise.
 * IL = 0 means no effect.
 * IL < 0 means gain (should not happen for passive filters).
 */
emc_db_t emc_filter_insertion_loss(const emc_filter_spec_t *filter,
                                    emc_frequency_t freq)
{
    double mag = emc_filter_transfer_magnitude(filter, freq);
    if (mag <= 1e-15) return 300.0;  /* Near total attenuation */
    return -20.0 * log10(mag);
}

/*
 * RC filter -3dB cutoff: fc = 1/(2*pi*R*C)
 *
 * At fc: |H(fc)| = 1/sqrt(2) ? 0.707, IL = 3 dB
 */
emc_frequency_t emc_rc_cutoff_frequency(double resistance, double capacitance)
{
    if (resistance <= 0.0 || capacitance <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * resistance * capacitance);
}

/*
 * LC filter -3dB cutoff: fc = 1/(2*pi*sqrt(L*C))
 *
 * For a second-order LC filter, the roll-off is -40 dB/decade
 * above fc (vs -20 dB/decade for RC).
 *
 * However, at fc there is a resonance peak (theoretical infinite
 * for lossless LC)! Real components have damping from ESR/DCR.
 */
emc_frequency_t emc_lc_cutoff_frequency(double inductance, double capacitance)
{
    if (inductance <= 0.0 || capacitance <= 0.0) return 0.0;
    return 1.0 / (2.0 * M_PI * sqrt(inductance * capacitance));
}

/*
 * Actual capacitor impedance including ESL.
 * |Z| = sqrt( (1/(omega*C))^2 + (omega*ESL)^2 )
 *
 * Self-resonant frequency: omega_SRF = 1/sqrt(L_ESL * C)
 * Below SRF: capacitive (|Z| decreases with f)
 * At SRF: minimum |Z| = ESR
 * Above SRF: inductive (|Z| increases with f)
 *
 * This is critical for EMC filter design! A capacitor above its SRF
 * acts as an inductor and provides no filtering.
 *
 * Typical SRF values:
 * 100 nF MLCC: ~10-20 MHz
 * 10 nF MLCC: ~50-100 MHz
 * 1 nF MLCC: ~200-500 MHz
 * 100 pF MLCC: ~1 GHz
 */
emc_impedance_t emc_capacitor_impedance(emc_frequency_t freq,
                                         double capacitance, double esl)
{
    double omega, zc, zl;
    if (capacitance <= 0.0) return 1e9;  /* Open circuit */
    omega = 2.0 * M_PI * freq;
    zc = 1.0 / (omega * capacitance);
    zl = omega * esl;
    return sqrt(zc*zc + zl*zl);
}

/*
 * Actual inductor impedance including parallel capacitance.
 *
 * Below SRF: inductive (|Z| increases with f)
 * At SRF: maximum |Z| (parallel resonance)
 * Above SRF: capacitive (|Z| decreases with f)
 *
 * The parallel resonance at SRF is useful: it provides a high-impedance
 * peak that can be tuned to a specific noise frequency.
 *
 * Typical SRF values for ferrite-core inductors:
 * 1 mH: ~1-5 MHz
 * 100 uH: ~5-20 MHz
 * 10 uH: ~20-100 MHz
 * 1 uH: ~100-500 MHz
 */
emc_impedance_t emc_inductor_impedance(emc_frequency_t freq,
                                        double inductance, double parasitic_c)
{
    double omega, zl;
    if (inductance <= 0.0) return 0.0;  /* Short circuit */
    omega = 2.0 * M_PI * freq;
    zl = omega * inductance;
    if (parasitic_c <= 0.0) return zl;  /* Ideal inductor */
    /* Parallel resonance: Z = j*omega*L / (1 - omega^2*L*C) */
    {
        double denom = 1.0 - omega*omega*inductance*parasitic_c;
        if (fabs(denom) < 1e-12) return 1e9;  /* At resonance, ideally infinite */
        return fabs(zl / denom);
    }
}

/* ===================================================================
 * L5: Ferrite Bead Analysis
 * =================================================================== */

/*
 * Ferrite bead impedance estimation.
 *
 * Ferrite materials (MnZn, NiZn) have frequency-dependent complex
 * permeability: mu(f) = mu'(f) - j*mu''(f)
 *
 * The real part mu' provides inductance (energy storage)
 * The imaginary part mu'' provides resistance (energy dissipation)
 *
 * Simplified model for a typical ferrite bead:
 * - Below ~1 MHz: primarily inductive (L ? fixed)
 * - At f_peak (~100 MHz): |Z| maximum, mostly resistive
 * - Above f_peak: capacitive parasitics dominate
 *
 * This model uses a single-pole approximation where:
 * R(f) ? R_peak * (f/f_peak)^alpha for f < f_peak
 * R(f) ? R_peak * (f_peak/f)^beta for f > f_peak
 *
 * Ott (2009) ?11.2.3
 */
void emc_ferrite_impedance(const emc_ferrite_bead_t *bead,
                            emc_frequency_t freq,
                            double *r_out, double *x_out)
{
    double f_ratio, r, x;
    if (!bead) {
        if (r_out) *r_out = 0.0;
        if (x_out) *x_out = 0.0;
        return;
    }
    if (freq <= 0.0) {
        if (r_out) *r_out = bead->dc_resistance;
        if (x_out) *x_out = 0.0;
        return;
    }

    f_ratio = freq / bead->peak_frequency;

    /* Simplified model: R peaks at peak_frequency */
    if (f_ratio <= 1.0) {
        r = bead->impedance_at_100mhz * f_ratio;
    } else {
        r = bead->impedance_at_100mhz / f_ratio;
    }

    /* X (inductive) increases then decreases */
    x = bead->impedance_at_100mhz * f_ratio * 0.3;
    if (f_ratio > 1.0) x = bead->impedance_at_100mhz * 0.3 / f_ratio;

    /* At very low frequencies, just the DCR */
    if (freq < 1e3) {
        r = bead->dc_resistance;
        x = 2.0 * M_PI * freq * bead->inductance_low_freq;
    }

    if (r_out) *r_out = r;
    if (x_out) *x_out = x;
}

/*
 * Ferrite bead insertion loss.
 *
 * The bead is a series impedance. The insertion loss depends on
 * the ratio of the bead impedance to the circuit impedance.
 *
 * IL_dB = 20*log10((Z_bead + Z_circuit) / Z_circuit)
 *
 * For maximum effectiveness, place the bead in a high-impedance
 * circuit node (where it adds significantly).
 * In a 50-ohm system, a 100-ohm bead provides:
 * IL = 20*log10((100+50)/50) = 20*log10(3) ? 9.5 dB
 *
 * Multiple turns multiply the impedance by N^2!
 */
emc_db_t emc_ferrite_insertion_loss(const emc_ferrite_bead_t *bead,
                                     emc_frequency_t freq,
                                     emc_impedance_t circuit_impedance)
{
    double r, x, z_bead, z_total;
    if (!bead || circuit_impedance <= 0.0) return 0.0;
    emc_ferrite_impedance(bead, freq, &r, &x);
    z_bead = sqrt(r*r + x*x);
    z_total = z_bead + circuit_impedance;
    return 20.0 * log10(z_total / circuit_impedance);
}

/*
 * Optimal number of turns for ferrite core.
 * Z_n = Z_1 * N^2 (ideal, no parasitic capacitance)
 *
 * In practice, parasitic winding capacitance limits the
 * high-frequency impedance improvement. Beyond N=3-5 turns,
 * the self-resonant frequency drops below the frequency of
 * interest, rendering additional turns useless or harmful.
 *
 * For VHF (>100 MHz): N = 1-2
 * For HF (3-30 MHz): N = 2-5
 * For MF (300k-3MHz): N = 3-10
 */
int emc_ferrite_optimal_turns(double desired_z, double z_one_turn)
{
    double n;
    if (z_one_turn <= 0.0 || desired_z <= 0.0) return 1;
    n = sqrt(desired_z / z_one_turn);
    /* Clamp: 1-10 turns practical range */
    if (n < 1.0) n = 1.0;
    if (n > 10.0) n = 10.0;
    return (int)(n + 0.5);
}

/* ===================================================================
 * L5: Common-Mode Choke Design
 * =================================================================== */

/*
 * CM choke inductance on a toroidal core.
 *
 * L = (mu0 * mur * N^2 * A) / l
 *
 * where A = core cross-sectional area, l = magnetic path length.
 *
 * The CM current sees the full permeability (high inductance).
 * The DM current sees only the leakage inductance (low, ~1% of L_cm).
 *
 * This is the key property: the choke presents high impedance to
 * common-mode noise while passing differential-mode signal freely.
 */
double emc_cm_choke_inductance(const emc_cm_choke_t *choke)
{
    if (!choke || choke->core_path_length <= 0.0) return 0.0;
    return (EMC_MU_0 * choke->core_material_mur * choke->num_turns *
            choke->num_turns * choke->core_cross_section) /
           choke->core_path_length;
}

/*
 * CM insertion loss of a CM choke in a differential signal line.
 *
 * In CM, both lines carry the same current in the same direction.
 * The choke appears as 2*L_cm in series with the CM path.
 *
 * IL_cm = 20*log10(|1 + Z_cm / (2*Z0)|) where Z_cm = j*omega*2*L_cm
 *
 * The factor of 2 comes from both windings contributing.
 * Z0 is the characteristic impedance of each line to ground.
 */
emc_db_t emc_cm_choke_cm_insertion_loss(const emc_cm_choke_t *choke,
                                          emc_frequency_t freq,
                                          emc_impedance_t system_z0)
{
    double omega, z_cm;
    if (!choke || system_z0 <= 0.0) return 0.0;
    omega = 2.0 * M_PI * freq;
    /* Both windings contribute: effective CM impedance = 2 * omega * L_cm */
    z_cm = 2.0 * omega * choke->inductance_cm;
    return 20.0 * log10(fabs(1.0 + z_cm / (2.0 * system_z0)));
}

/*
 * DM insertion loss of a CM choke.
 *
 * In DM, the two lines carry equal and opposite currents.
 * The magnetic flux cancels in the core, so the choke presents
 * only the leakage inductance (typically ~1% of L_cm).
 *
 * IL_dm = 20*log10(|1 + Z_leakage / (2*Z0)|)
 *
 * This should be very small (<< 1 dB) in the signal bandwidth.
 * If not, the choke is affecting the desired signal!
 */
emc_db_t emc_cm_choke_dm_insertion_loss(const emc_cm_choke_t *choke,
                                          emc_frequency_t freq,
                                          emc_impedance_t system_z0)
{
    double omega, z_leakage;
    if (!choke || system_z0 <= 0.0) return 0.0;
    omega = 2.0 * M_PI * freq;
    z_leakage = 2.0 * omega * choke->leakage_inductance;
    return 20.0 * log10(fabs(1.0 + z_leakage / (2.0 * system_z0)));
}

/* ===================================================================
 * L5: Power Line EMI Filter
 * =================================================================== */

/*
 * DM insertion loss for a power line filter.
 *
 * DM noise flows line-to-line: Line ? L_DM ? C_X ? Line
 * The X-capacitors and the leakage inductance of the CM choke
 * form the DM filter.
 *
 * Simplified: single-stage LC_LDM_CX filter.
 */
emc_db_t emc_plf_dm_insertion_loss(const emc_power_line_filter_t *plf,
                                     emc_frequency_t freq)
{
    double omega, z_l, z_c, z_total;
    if (!plf) return 0.0;
    omega = 2.0 * M_PI * freq;
    z_l = omega * plf->l_dm;
    /* Two CX capacitors in series for DM (line-to-line) */
    if (plf->cx1 > 0.0 && plf->cx2 > 0.0) {
        z_c = 1.0 / (omega * (plf->cx1 * plf->cx2 / (plf->cx1 + plf->cx2)));
    } else if (plf->cx1 > 0.0) {
        z_c = 1.0 / (omega * plf->cx1);
    } else {
        return 0.0;  /* No X-cap, no DM filtering */
    }
    /* DM sees LISN impedance from line to line = 2*50 = 100 Ohm */
    z_total = z_l + z_c + 100.0;
    return 20.0 * log10(z_total / 100.0);
}

/*
 * CM insertion loss for a power line filter.
 *
 * CM noise flows line-to-ground: Line ? L_CM ? C_Y ? Ground
 * The CM choke and Y-capacitors form the CM filter.
 *
 * Y-capacitors are limited by safety (leakage current).
 */
emc_db_t emc_plf_cm_insertion_loss(const emc_power_line_filter_t *plf,
                                     emc_frequency_t freq)
{
    double omega, z_l, z_c, z_total;
    if (!plf) return 0.0;
    omega = 2.0 * M_PI * freq;
    z_l = omega * plf->l_cm;
    /* Y-cap to ground */
    if (plf->cy1 > 0.0) {
        z_c = 1.0 / (omega * plf->cy1);
    } else {
        return 0.0;  /* No Y-cap, no CM filtering */
    }
    /* CM path impedance: LISN (50 Ohm) + Y-cap to ground */
    z_total = z_l + z_c + plf->lisn_impedance;
    return 20.0 * log10(z_total / plf->lisn_impedance);
}

/*
 * Maximum Y-capacitance based on leakage current safety limits.
 *
 * IEC 60950-1 / IEC 62368-1 safety standards:
 * - Class I (earthed): I_leak ? 3.5 mA
 * - Class II (double insulated): I_leak ? 0.25 mA
 * - Portable/handheld: I_leak ? 0.75 mA
 *
 * C_Y_max = I_leak_max / (2*pi*f_mains*V_mains)
 *
 * For 230V/50Hz, I_leak_max=0.5mA:
 * C_Y_max = 0.5e-3 / (2*pi*50*230) = 6.9 nF
 */
double emc_max_y_capacitance(double i_leakage_max,
                              emc_frequency_t freq_mains,
                              emc_voltage_t v_mains)
{
    double omega;
    if (freq_mains <= 0.0 || v_mains <= 0.0) return 0.0;
    omega = 2.0 * M_PI * freq_mains;
    return i_leakage_max / (omega * v_mains);
}

/*
 * X-capacitor discharge time constant.
 * tau = R * C
 *
 * Safety requirement (IEC 60950-1 ?2.1.1.7):
 * tau = R*C ? 1 second for pluggable Type A equipment
 * tau = R*C ? 10 seconds for permanently connected equipment
 *
 * After disconnecting mains, the voltage across X-capacitor must
 * decay to <60V within 1 second (for pluggable equipment).
 * V(t) = V_peak * exp(-t/tau)
 */
double emc_x_cap_discharge_time(double r_discharge, double c_x)
{
    return r_discharge * c_x;
}

/* ===================================================================
 * L5: Cascaded Filters
 * =================================================================== */

/*
 * Total insertion loss of cascaded filter stages.
 *
 * When stages are well isolated (impedance buffer between them),
 * the total IL is the sum in dB.
 *
 * When stages interact (no buffering), the cascade can produce
 * unexpected resonances and the simple sum is optimistic.
 */
emc_db_t emc_cascaded_il(const emc_db_t *il_stages_db, int num_stages)
{
    double total = 0.0;
    int i;
    if (!il_stages_db || num_stages <= 0) return 0.0;
    for (i = 0; i < num_stages; i++) {
        total += il_stages_db[i];
    }
    return total;
}

/*
 * Impedance mismatch loss:
 *
 * Filter insertion loss is measured/designed for specific source and
 * load impedances (typically 50 Ohm). In actual circuits, the
 * source and load impedances are often different.
 *
 * For a filter designed for 50 Ohm, used with Z=10 Ohm:
 * The capacitor sees lower impedance ? less effective shunt
 * The inductor sees higher series ratio ? more effective series
 *
 * However, overall IL typically DEGRADES with mismatch because
 * the resonance damping changes.
 *
 * Approximate correction: IL_corr = 20*log10(|Z_actual + Z_design| / (2*Z_design))
 *
 * This is a simplified worst-case estimate.
 */
emc_db_t emc_filter_impedance_mismatch_loss(emc_impedance_t z_actual,
                                              emc_impedance_t z_design)
{
    if (z_design <= 0.0) return 0.0;
    return 20.0 * log10(fabs(z_actual + z_design) / (2.0 * z_design));
}