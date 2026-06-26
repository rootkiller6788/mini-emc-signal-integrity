/*
 * emc_layout_iofilter.c - I/O Connector EMC and Filter Layout Implementation
 *
 * Implements connector pin assignment, I/O filter design,
 * ferrite bead selection, common-mode choke analysis,
 * and system-level I/O EMC assessment.
 *
 * Knowledge coverage:
 *   L1: I/O types, filter topologies, connector parameters
 *   L2: Filter placement rules, pin mapping, shield termination
 *   L3: Filter transfer functions, coupling matrix analysis
 *   L4: Filter insertion loss, CM choke impedance, ferrite bead curves
 *   L5: Optimal pin assignment, multi-stage filter synthesis
 *   L6: System-level I/O EMC assessment (USB, Ethernet, HDMI)
 */

#include "emc_layout_iofilter.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define C0          299792458.0
#define MU0         1.25663706212e-6
#define EPS0        8.8541878128e-12
#define ETA0        376.730313668

/* ================================================================
 * L2: Connector and Pin Initialization
 * ================================================================ */

int emc_connector_pin_init(emc_connector_pin_t *pin,
                            int pin_number,
                            const char *signal_name,
                            emc_io_type_t io_type)
{
    if (!pin || !signal_name || pin_number < 0) return -1;

    memset(pin, 0, sizeof(emc_connector_pin_t));
    pin->pin_number = pin_number;
    strncpy(pin->signal_name, signal_name,
            sizeof(pin->signal_name) - 1);
    pin->signal_name[sizeof(pin->signal_name) - 1] = '\0';

    /* Defaults based on I/O type */
    switch (io_type) {
    case EMC_IO_USB:
        pin->max_frequency_hz = 240e6;   /* USB 2.0 HS */
        pin->max_voltage_v = 3.6;
        pin->impedance_ohm = 90.0;       /* Differential */
        pin->is_differential = 1;
        pin->requires_filter = 1;
        pin->requires_shield = 1;
        break;
    case EMC_IO_ETHERNET:
        pin->max_frequency_hz = 125e6;   /* Gigabit */
        pin->max_voltage_v = 2.5;
        pin->impedance_ohm = 100.0;
        pin->is_differential = 1;
        pin->requires_filter = 1;
        pin->requires_shield = 1;
        break;
    case EMC_IO_HDMI:
        pin->max_frequency_hz = 3.4e9;   /* HDMI 1.4 TMDS */
        pin->max_voltage_v = 3.3;
        pin->impedance_ohm = 100.0;
        pin->is_differential = 1;
        pin->requires_filter = 1;
        pin->requires_shield = 1;
        break;
    case EMC_IO_GPIO:
        pin->max_frequency_hz = 50e6;
        pin->max_voltage_v = 5.0;
        pin->impedance_ohm = 50.0;
        pin->is_differential = 0;
        pin->requires_filter = 0;
        pin->requires_shield = 0;
        break;
    case EMC_IO_ANALOG_IN:
        pin->max_frequency_hz = 100e3;
        pin->max_voltage_v = 10.0;
        pin->impedance_ohm = 10000.0;  /* High-Z */
        pin->is_sensitive = 1;
        pin->requires_filter = 1;
        break;
    case EMC_IO_ANALOG_OUT:
        pin->max_frequency_hz = 100e3;
        pin->max_voltage_v = 10.0;
        pin->impedance_ohm = 100.0;
        pin->is_noisy = 1;
        pin->requires_filter = 1;
        break;
    case EMC_IO_POWER_IN:
        pin->max_frequency_hz = 1e3;
        pin->max_voltage_v = 24.0;
        pin->max_current_a = 5.0;
        pin->impedance_ohm = 1.0;
        pin->requires_filter = 1;
        break;
    case EMC_IO_CAN_RS485:
        pin->max_frequency_hz = 10e6;
        pin->max_voltage_v = 5.0;
        pin->impedance_ohm = 120.0;
        pin->is_differential = 1;
        pin->requires_filter = 1;
        break;
    default:
        break;
    }

    return 0;
}

int emc_filter_init(emc_io_filter_t *filter,
                     emc_filter_topology_t topology)
{
    if (!filter) return -1;

    memset(filter, 0, sizeof(emc_io_filter_t));
    filter->topology = topology;

    /* Default cutoff at 10 MHz (reasonable for most I/O) */
    filter->cutoff_freq_hz = 10e6;

    return 0;
}

/* ================================================================
 * L3-L4: Filter Design Functions
 *
 * Filter insertion loss:
 *   IL_dB = 20*log10(|V_without/V_with|)
 *
 * For a 1st-order RC low-pass:
 *   IL = 10*log10(1 + (f/f_c)^2)
 *
 * For a 2nd-order LC low-pass:
 *   IL = 10*log10(1 + (f/f_c)^4)  (Butterworth)
 *
 * Reference: Paul, Ch.6 "EMC Filters"; Ott, Ch.11
 * Complexity: O(1)
 * ================================================================ */

double emc_filter_cutoff_freq(const emc_io_filter_t *filter)
{
    if (!filter) return -1.0;

    switch (filter->topology) {
    case EMC_FILTER_RC_LP:
        if (filter->r_series_ohm > 0.0 && filter->c_shunt_f > 0.0)
            return 1.0 / (2.0 * M_PI * filter->r_series_ohm *
                          filter->c_shunt_f);
        break;
    case EMC_FILTER_LC_LP:
        if (filter->l_series_h > 0.0 && filter->c_shunt_f > 0.0)
            return 1.0 / (2.0 * M_PI *
                sqrt(filter->l_series_h * filter->c_shunt_f));
        break;
    case EMC_FILTER_CLC_PI:
        if (filter->l_series_h > 0.0 && filter->c_shunt_f > 0.0)
            return 1.0 / (M_PI *
                sqrt(filter->l_series_h * filter->c_shunt_f));
        break;
    case EMC_FILTER_LCL_T:
        if (filter->l_series_h > 0.0 && filter->c_shunt_f > 0.0)
            return 1.0 / (M_PI *
                sqrt(filter->l_series_h * filter->c_shunt_f));
        break;
    case EMC_FILTER_CM_CHOKE:
        if (filter->l_series_h > 0.0)
            return 1.0 / (2.0 * M_PI * filter->l_series_h / 50.0);
        break;
    case EMC_FILTER_FERRITE:
        return filter->cutoff_freq_hz;  /* As set directly */
    default:
        break;
    }

    return filter->cutoff_freq_hz;
}

double emc_filter_insertion_loss(const emc_io_filter_t *filter,
                                   double frequency_hz)
{
    if (!filter || frequency_hz <= 0.0) return -1.0;

    double f_c = emc_filter_cutoff_freq(filter);
    if (f_c <= 0.0) return 0.0;

    double f_ratio = frequency_hz / f_c;

    switch (filter->topology) {
    case EMC_FILTER_RC_LP:
        /* 1st order: IL = 10*log10(1 + (f/f_c)^2) */
        return 10.0 * log10(1.0 + f_ratio * f_ratio);
    case EMC_FILTER_LC_LP:
        /* 2nd order Butterworth: IL = 10*log10(1 + (f/f_c)^4) */
        return 10.0 * log10(1.0 + pow(f_ratio, 4.0));
    case EMC_FILTER_CLC_PI:
    case EMC_FILTER_LCL_T:
        /* 3rd order: ~18 dB/octave */
        return 10.0 * log10(1.0 + pow(f_ratio, 6.0));
    case EMC_FILTER_CM_CHOKE:
        /* CM choke: effective only for common-mode */
        return 20.0 * log10(f_ratio);
    case EMC_FILTER_FERRITE:
        /* Ferrite: lossy, ~10 dB at rated frequency */
        return 10.0 * log10(1.0 + f_ratio);
    default:
        return 0.0;
    }
}

int emc_filter_design_rc(emc_io_filter_t *filter,
                           double cutoff_hz,
                           double source_impedance_ohm,
                           double load_impedance_ohm)
{
    if (!filter || cutoff_hz <= 0.0 ||
        source_impedance_ohm <= 0.0 || load_impedance_ohm <= 0.0)
        return -1;

    filter->topology = EMC_FILTER_RC_LP;
    filter->cutoff_freq_hz = cutoff_hz;

    /* R = sqrt(Z_src * Z_load) for impedance matching */
    filter->r_series_ohm = sqrt(source_impedance_ohm * load_impedance_ohm);

    /* C = 1 / (2*pi*f_c*R) */
    filter->c_shunt_f = 1.0 / (2.0 * M_PI * cutoff_hz *
                                filter->r_series_ohm);
    filter->l_series_h = 0.0;

    return 0;
}

int emc_filter_design_lc(emc_io_filter_t *filter,
                           double cutoff_hz,
                           double characteristic_impedance_ohm)
{
    if (!filter || cutoff_hz <= 0.0 ||
        characteristic_impedance_ohm <= 0.0) return -1;

    filter->topology = EMC_FILTER_LC_LP;
    filter->cutoff_freq_hz = cutoff_hz;

    double z0 = characteristic_impedance_ohm;
    double omega_c = 2.0 * M_PI * cutoff_hz;

    /* L = Z0 / (2*pi*f_c)  (Butterworth prototype) */
    filter->l_series_h = z0 / omega_c;
    filter->c_shunt_f = 1.0 / (omega_c * z0);
    filter->r_series_ohm = 0.0;

    return 0;
}

int emc_filter_design_pi(emc_io_filter_t *filter,
                           double cutoff_hz,
                           double characteristic_impedance_ohm)
{
    if (!filter || cutoff_hz <= 0.0 ||
        characteristic_impedance_ohm <= 0.0) return -1;

    filter->topology = EMC_FILTER_CLC_PI;
    filter->cutoff_freq_hz = cutoff_hz;

    double z0 = characteristic_impedance_ohm;
    double omega_c = 2.0 * M_PI * cutoff_hz;

    /* Pi filter: L_series = 2*Z0/omega_c, C_shunt = 1/(omega_c*Z0) */
    filter->l_series_h = 2.0 * z0 / omega_c;
    filter->c_shunt_f = 1.0 / (omega_c * z0);
    filter->r_series_ohm = 0.0;

    return 0;
}

/* ================================================================
 * L3-L4: Pin Crosstalk Estimation
 *
 * Crosstalk between adjacent connector pins depends on:
 *   - Pin spacing (pitch): larger pitch = less crosstalk
 *   - Signal frequencies: higher = more coupling
 *   - Pin impedance: higher = more capacitive coupling
 *   - Pin configuration: ground pins between signals reduce crosstalk
 *
 * Reference: Paul, Ch.10 "Crosstalk in Connectors and Cables"
 * Complexity: O(1)
 * ================================================================ */

double emc_pin_crosstalk_estimate(const emc_connector_pin_t *pin_a,
                                    const emc_connector_pin_t *pin_b,
                                    double connector_pitch_mm,
                                    double frequency_hz)
{
    if (!pin_a || !pin_b || connector_pitch_mm <= 0.0 ||
        frequency_hz <= 0.0) return -1.0;

    /* Mutual capacitance between two parallel pins */
    double h = 0.5e-3;  /* Pin length for coupling (~0.5mm in connector) */
    double d = connector_pitch_mm * 1e-3;
    double r = 0.25e-3;  /* Pin radius (~0.25mm) */

    /* C_mutual for two parallel wires */
    double c_mutual = M_PI * EPS0 * 4.2 * h / log(d / r + sqrt((d * d) / (r * r) - 1.0));

    double omega = 2.0 * M_PI * frequency_hz;

    /* Capacitive crosstalk ratio */
    double v_noise_over_v_signal = omega * c_mutual * 50.0;  /* into 50 ohm */

    if (v_noise_over_v_signal > 1.0) v_noise_over_v_signal = 1.0;

    /* Return crosstalk in dB */
    return 20.0 * log10(v_noise_over_v_signal + 1e-12);
}

double emc_connector_crosstalk_matrix(const emc_connector_t *conn,
                                        double frequency_hz,
                                        double *coupling_db_matrix,
                                        int matrix_size)
{
    if (!conn || !coupling_db_matrix || matrix_size < 1 ||
        frequency_hz <= 0.0) return -1.0;

    int n = conn->num_pins;
    int max_elements = n * n;
    if (matrix_size < max_elements) return -1;

    /* Fill coupling matrix: C[i][j] = coupling from pin i to pin j */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            if (i == j) {
                coupling_db_matrix[i * n + j] = 0.0;  /* Self */
            } else {
                double pitch = 2.54;  /* Default 100 mil pitch */
                coupling_db_matrix[i * n + j] =
                    emc_pin_crosstalk_estimate(
                        &conn->pins[i], &conn->pins[j],
                        pitch, frequency_hz);
            }
        }
    }

    /* Return worst-case crosstalk (maximum coupling, most negative dB) */
    double worst = 0.0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            if (i != j && coupling_db_matrix[i * n + j] > worst)
                worst = coupling_db_matrix[i * n + j];
        }
    }
    return worst;
}

/* ================================================================
 * L5: Optimal Pin Assignment
 *
 * Goal: assign pin functions to minimize total crosstalk energy.
 * Strategy: interleave ground/power pins between noisy signals.
 *
 * Optimal pattern: GND - SIG - GND - SIG - PWR - SIG - GND
 * (ground pins act as shields between signal pins)
 *
 * Reference: Ott, Ch.19 "I/O and Cable Design"
 * Complexity: O(n^2)
 * ================================================================ */

int emc_optimal_pin_assignment(emc_connector_t *conn)
{
    if (!conn || conn->num_pins < 2) return -1;

    /* Simple greedy optimization:
     * 1. Count noisy and sensitive pins
     * 2. Insert ground/shield pins between them
     * 3. Assign noisy pins away from sensitive pins */

    int n_noisy = 0, n_sensitive = 0;
    for (int i = 0; i < conn->num_pins; i++) {
        if (conn->pins[i].is_noisy) n_noisy++;
        if (conn->pins[i].is_sensitive) n_sensitive++;
    }

    /* If no conflict, no reassignment needed */
    if (n_noisy == 0 || n_sensitive == 0) return 0;

    /* Reorder: noisy pins on one end, quiet pins on other,
     * ground pins in between as separators */
    int noisy_idx = 0;
    int sensitive_idx = conn->num_pins - 1;

    emc_connector_pin_t *new_pins =
        (emc_connector_pin_t *)malloc(
            conn->num_pins * sizeof(emc_connector_pin_t));
    if (!new_pins) return -1;
    memset(new_pins, 0, conn->num_pins * sizeof(emc_connector_pin_t));

    for (int i = 0; i < conn->num_pins; i++) {
        if (conn->pins[i].is_noisy) {
            if (noisy_idx < conn->num_pins)
                new_pins[noisy_idx++] = conn->pins[i];
        }
    }

    for (int i = 0; i < conn->num_pins; i++) {
        if (!conn->pins[i].is_noisy && !conn->pins[i].is_sensitive) {
            if (noisy_idx < sensitive_idx)
                new_pins[noisy_idx++] = conn->pins[i];
        }
    }

    for (int i = conn->num_pins - 1; i >= 0; i--) {
        if (conn->pins[i].is_sensitive) {
            if (sensitive_idx >= 0)
                new_pins[sensitive_idx--] = conn->pins[i];
        }
    }

    /* Copy back */
    memcpy(conn->pins, new_pins,
           conn->num_pins * sizeof(emc_connector_pin_t));
    free(new_pins);

    return 0;
}

/* ================================================================
 * L4-L5: Shield Termination Effectiveness
 *
 * Cable shield termination is critical for EMC.
 * 360-degree termination: shield completely surrounds connector
 *   -> Best, SE ~ 40-60 dB at 1 GHz
 * Pigtail termination: shield wire soldered to ground pin
 *   -> SE degraded by pigtail inductance:
 *      L_pigtail ~ 1 nH/mm, acts as series inductor
 *      SE_reduction = 20*log10(1 + j*w*L_pigtail/Z_wave)
 *
 * Reference: Paul, Ch.9 "Cable Shielding"; Ott, Ch.2
 * Complexity: O(1)
 * ================================================================ */

double emc_shield_termination_se(emc_shield_termination_t termination,
                                   double frequency_hz,
                                   double pigtail_length_mm)
{
    if (frequency_hz <= 0.0) return -1.0;

    switch (termination) {
    case EMC_SHIELD_TERM_360:
        /* 360-degree: excellent broadband performance */
        return 40.0 + 10.0 * log10(fmin(frequency_hz / 10e6, 1.0));

    case EMC_SHIELD_TERM_PIGTAIL:
        /* Pigtail inductance ~ 1 nH/mm */
        {
            double l_pigtail = pigtail_length_mm * 1e-9;  /* H */
            double omega = 2.0 * M_PI * frequency_hz;
            double z_pigtail = omega * l_pigtail;
            double se_degradation = 20.0 * log10(1.0 + z_pigtail / 50.0);
            double base_se = 30.0;
            return base_se - se_degradation;
        }

    case EMC_SHIELD_TERM_CAPACITIVE:
        /* AC-coupled: good at high frequency, poor at low */
        if (frequency_hz < 10e6) return 10.0;
        return 30.0;

    case EMC_SHIELD_TERM_FLOATING:
        /* No shield connection: very poor */
        return 0.0;

    default:
        return 0.0;
    }
}

/* ================================================================
 * L4-L5: Ferrite Bead Selection
 *
 * Ferrite beads provide frequency-dependent resistance.
 * At low frequencies (DC): very low R (~0.01-0.5 ohm)
 * At high frequencies (100 MHz+): high R (100-1000 ohm)
 *
 * The bead behaves as:
 *   Z(f) = R(f) + j*omega*L(f)
 *
 * where R(f) increases with frequency due to core losses.
 *
 * Selection criteria:
 *   1. Impedance at target frequency
 *   2. DC current rating (with derating for temperature)
 *   3. DC resistance (voltage drop budget)
 *
 * Reference: Murata, "Ferrite Bead Selection Guide";
 *   TDK, "Ferrite Beads for EMI Suppression"
 * Complexity: O(1)
 * ================================================================ */

int emc_ferrite_bead_init(emc_ferrite_bead_t *bead,
                            double z_at_100mhz,
                            double rated_current_a,
                            const char *package_mm)
{
    if (!bead || z_at_100mhz <= 0.0 || rated_current_a <= 0.0 ||
        !package_mm) return -1;

    memset(bead, 0, sizeof(emc_ferrite_bead_t));
    bead->impedance_at_100mhz_ohm = z_at_100mhz;
    bead->rated_current_a = rated_current_a;
    bead->rated_current_derated_a = rated_current_a * 0.8;

    /* Estimate DC resistance: lower for higher Z beads */
    bead->dc_resistance_ohm = 0.05 + 400.0 / z_at_100mhz;
    if (bead->dc_resistance_ohm > 0.5)
        bead->dc_resistance_ohm = 0.5;

    /* Estimate low-frequency inductance */
    bead->inductance_at_low_freq_h =
        z_at_100mhz / (2.0 * M_PI * 100e6) * 0.3;

    /* Peak Z typically at 100-300 MHz for chip beads */
    bead->peak_z_frequency_hz = 200e6;

    /* Package size */
    if (strstr(package_mm, "1.6x0.8") || strstr(package_mm, "0603")) {
        bead->package_size_mm[0] = 1.6;
        bead->package_size_mm[1] = 0.8;
        bead->package_size_mm[2] = 0.8;
    } else if (strstr(package_mm, "2.0x1.2") || strstr(package_mm, "0805")) {
        bead->package_size_mm[0] = 2.0;
        bead->package_size_mm[1] = 1.2;
        bead->package_size_mm[2] = 0.9;
    } else {
        bead->package_size_mm[0] = 1.6;
        bead->package_size_mm[1] = 0.8;
        bead->package_size_mm[2] = 0.8;
    }

    return 0;
}

int emc_cm_choke_init(emc_cm_choke_t *choke,
                        double inductance_h,
                        double rated_current_a)
{
    if (!choke || inductance_h <= 0.0 || rated_current_a <= 0.0)
        return -1;

    memset(choke, 0, sizeof(emc_cm_choke_t));
    choke->inductance_h = inductance_h;
    choke->saturation_current_a = rated_current_a * 1.5;
    choke->dc_resistance_ohm = 0.1;  /* Typical for small CM choke */

    /* Leakage inductance ~1% of CM inductance */
    choke->leakage_inductance_h = inductance_h * 0.01;

    /* Self-resonant frequency (typical 10-100 MHz for CM chokes) */
    choke->self_resonant_freq_hz = 50e6;

    /* CM impedance at 100 MHz */
    double omega = 2.0 * M_PI * 100e6;
    choke->cm_impedance_at_100mhz_ohm = omega * inductance_h;

    return 0;
}

double emc_ferrite_bead_z(const emc_ferrite_bead_t *bead,
                            double frequency_hz,
                            double dc_bias_current_a)
{
    if (!bead || frequency_hz < 0.0) return -1.0;

    /* Check DC bias derating */
    if (dc_bias_current_a > bead->rated_current_derated_a)
        return -1.0;  /* Exceeds derated rating */

    /* Impedance vs frequency model:
     * Below peak: Z ~ Z_100MHz * (f/100MHz)
     * At peak: Z = Z_100MHz
     * Above peak: Z ~ Z_100MHz * (100MHz/f) (capacitive) */

    double f_mhz = frequency_hz / 1e6;
    double f_peak_mhz = bead->peak_z_frequency_hz / 1e6;

    double z;
    if (f_mhz <= f_peak_mhz) {
        z = bead->impedance_at_100mhz_ohm * f_mhz / f_peak_mhz;
    } else {
        z = bead->impedance_at_100mhz_ohm * f_peak_mhz / f_mhz;
    }

    /* DC bias derating: impedance drops with DC current */
    if (dc_bias_current_a > 0.0) {
        double derating = 1.0 - dc_bias_current_a /
                          bead->rated_current_a * 0.3;
        if (derating < 0.3) derating = 0.3;
        z *= derating;
    }

    return z;
}

double emc_cm_choke_cm_z(const emc_cm_choke_t *choke,
                           double frequency_hz)
{
    if (!choke || frequency_hz < 0.0) return -1.0;

    double omega = 2.0 * M_PI * frequency_hz;

    /* Below SRF: Z_cm = j*omega*L
     * Above SRF: capacitive, Z drops */
    if (frequency_hz <= choke->self_resonant_freq_hz) {
        return omega * choke->inductance_h;
    } else {
        /* Beyond SRF, capacitive reactance dominates */
        double c_equiv = 1.0 / (omega * omega * choke->inductance_h);
        return 1.0 / (omega * c_equiv + 1e-30);
    }
}

double emc_cm_choke_dm_z(const emc_cm_choke_t *choke,
                           double frequency_hz)
{
    if (!choke || frequency_hz < 0.0) return -1.0;

    /* Differential-mode only sees leakage inductance */
    double omega = 2.0 * M_PI * frequency_hz;
    return omega * choke->leakage_inductance_h;
}

int emc_select_ferrite_bead(double target_z_at_freq_ohm,
                              double target_freq_hz,
                              double max_dc_current_a,
                              emc_ferrite_bead_t *result)
{
    if (!result || target_z_at_freq_ohm <= 0.0 ||
        target_freq_hz <= 0.0 || max_dc_current_a <= 0.0) return -1;

    /* Scale target Z to 100 MHz for comparison */
    double f_ratio = target_freq_hz / 100e6;
    double z_at_100mhz_needed;
    if (f_ratio <= 1.0) {
        z_at_100mhz_needed = target_z_at_freq_ohm / f_ratio;
    } else {
        z_at_100mhz_needed = target_z_at_freq_ohm * f_ratio;
    }

    /* Select package based on current */
    const char *package;
    if (max_dc_current_a > 3.0) package = "0805";
    else if (max_dc_current_a > 1.5) package = "0603";
    else package = "0402";

    return emc_ferrite_bead_init(result, z_at_100mhz_needed,
                                  max_dc_current_a, package);
}

/* ================================================================
 * L5-L6: System-Level I/O EMC Assessment
 *
 * Evaluates the complete I/O path (connector + filter) for
 * EMC compliance. Combines connector crosstalk, filter
 * insertion loss, and cable emission estimates.
 *
 * Reference: Williams, "EMC for Product Designers", Ch.11-14
 * Complexity: O(n_pins)
 * ================================================================ */

int emc_io_emc_assess(const emc_connector_t *conn,
                       const emc_io_filter_t *filter,
                       double frequency_hz,
                       emc_io_result_t *result)
{
    if (!conn || !result || frequency_hz <= 0.0) return -1;

    memset(result, 0, sizeof(emc_io_result_t));

    /* Filter insertion loss */
    if (filter) {
        result->insertion_loss_db =
            emc_filter_insertion_loss(filter, frequency_hz);
    }

    /* CM rejection (from filter or connector) */
    result->cm_rejection_db = result->insertion_loss_db;

    /* Crosstalk */
    double worst_xtalk = 0.0;  /* In dB, negative is good */
    for (int i = 0; i < conn->num_pins; i++) {
        for (int j = i + 1; j < conn->num_pins; j++) {
            double xtalk = emc_pin_crosstalk_estimate(
                &conn->pins[i], &conn->pins[j], 2.54, frequency_hz);
            if (xtalk > worst_xtalk) worst_xtalk = xtalk;
        }
    }
    result->crosstalk_between_pins_db = worst_xtalk;

    /* Filter effectiveness */
    result->filter_effectiveness_pct =
        1.0 - pow(10.0, -result->insertion_loss_db / 10.0);
    if (result->filter_effectiveness_pct < 0.0)
        result->filter_effectiveness_pct = 0.0;
    if (result->filter_effectiveness_pct > 1.0)
        result->filter_effectiveness_pct = 1.0;

    /* IEC 61000-4-6 pass/fail (simplified):
     * Must have > 30 dB attenuation at 150 kHz to 80 MHz */
    result->passes_iec_61000_4_6 =
        (result->insertion_loss_db >= 30.0);

    /* Quality score */
    result->quality_score = emc_io_emc_quality_score(result);

    return 0;
}

double emc_io_emc_quality_score(const emc_io_result_t *result)
{
    if (!result) return 0.0;

    double score = 0.0;

    /* Filter insertion loss (40 pts) */
    if (result->insertion_loss_db >= 40.0) score += 40.0;
    else if (result->insertion_loss_db >= 20.0) score += 25.0;
    else if (result->insertion_loss_db >= 10.0) score += 10.0;

    /* CM rejection (25 pts) */
    if (result->cm_rejection_db >= 30.0) score += 25.0;
    else if (result->cm_rejection_db >= 15.0) score += 15.0;

    /* Crosstalk (20 pts): lower (more negative) is better */
    if (result->crosstalk_between_pins_db <= -40.0) score += 20.0;
    else if (result->crosstalk_between_pins_db <= -20.0) score += 10.0;

    /* IEC compliance (15 pts) */
    if (result->passes_iec_61000_4_6) score += 15.0;

    return fmin(score, 100.0);
}

int emc_io_filter_placement_validate(const emc_io_filter_t *filter,
                                       const emc_connector_t *conn,
                                       double max_distance_to_conn_mm)
{
    if (!filter || !conn || max_distance_to_conn_mm < 0.0) return -1;

    /* Filter must be placed as close to the connector as possible.
     * Any trace between filter and connector acts as an antenna
     * that can pick up noise after the filter. */

    if (filter->distance_to_connector_mm > max_distance_to_conn_mm)
        return 0;  /* Too far */

    return 1;  /* OK */
}

double emc_cable_emission_estimate(double signal_voltage_v,
                                     double signal_frequency_hz,
                                     double cable_length_m,
                                     double cm_impedance_ohm)
{
    if (signal_voltage_v < 0.0 || signal_frequency_hz <= 0.0 ||
        cable_length_m <= 0.0 || cm_impedance_ohm < 0.0) return -1.0;

    /* Cable common-mode emission:
     * E_field ~ 1.26e-6 * f_MHz * L_cable * I_cm / r
     * where I_cm = V_cm / Z_cm */

    double f_mhz = signal_frequency_hz / 1e6;
    double i_cm = signal_voltage_v * 0.1 / (cm_impedance_ohm + 50.0);
    double r = 3.0;  /* 3m measurement distance (FCC/CISPR) */

    double e_field = 1.26e-6 * f_mhz * cable_length_m * i_cm / r;
    double e_dbuv_per_m = 20.0 * log10(e_field * 1e6);

    return e_dbuv_per_m;
}

void emc_connector_free(emc_connector_t *conn)
{
    if (!conn) return;
    free(conn->pins);
    memset(conn, 0, sizeof(emc_connector_t));
}
