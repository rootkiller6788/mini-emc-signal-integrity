/*
 * emc_layout_placement.c - Component Placement for EMC Implementation
 *
 * Implements component classification, decoupling optimization,
 * loop area analysis, and EMC-aware placement validation.
 *
 * Knowledge coverage:
 *   L1: Component EMC classes, decap parameters
 *   L2: Decap placement rules, crystal keepout zones
 *   L3: 2D placement cost function with EMC weights
 *   L4: Loop area minimization, Faraday shielding
 *   L5: Decap selection and placement optimization
 *   L6: Power stage layout, thermal-EMC tradeoff
 */

#include "emc_layout_placement.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define C0          299792458.0
#define MU0         1.25663706212e-6
#define EPS0        8.8541878128e-12
#define ETA0        376.730313668

/* ================================================================
 * L2: Component Initialization
 * ================================================================ */

int emc_component_init(emc_component_t *comp,
                        emc_component_emc_class_t emc_class,
                        const char *designator,
                        double width_mm, double height_mm)
{
    if (!comp || !designator || width_mm <= 0.0 || height_mm <= 0.0)
        return -1;

    memset(comp, 0, sizeof(emc_component_t));
    comp->emc_class = emc_class;
    strncpy(comp->designator, designator, sizeof(comp->designator) - 1);
    comp->designator[sizeof(comp->designator) - 1] = '\0';
    comp->width_mm = width_mm;
    comp->height_mm = height_mm;

    /* Default parameters based on class */
    switch (emc_class) {
    case EMC_COMP_NOISY_DIGITAL:
        comp->max_frequency_hz = 500e6;
        comp->noise_emission_dbuv = 80.0;
        comp->noise_susceptibility_dbuv = 40.0;
        break;
    case EMC_COMP_NOISY_POWER:
        comp->max_frequency_hz = 2e6;
        comp->noise_emission_dbuv = 90.0;
        comp->noise_susceptibility_dbuv = 30.0;
        comp->power_dissipation_w = 1.0;
        break;
    case EMC_COMP_SENSITIVE_ANALOG:
        comp->max_frequency_hz = 100e3;
        comp->noise_emission_dbuv = 10.0;
        comp->noise_susceptibility_dbuv = 80.0;
        break;
    case EMC_COMP_SENSITIVE_RF:
        comp->max_frequency_hz = 6e9;
        comp->noise_emission_dbuv = 5.0;
        comp->noise_susceptibility_dbuv = 90.0;
        break;
    case EMC_COMP_PASSIVE_RC:
        comp->max_frequency_hz = 1e6;
        comp->noise_emission_dbuv = 20.0;
        comp->noise_susceptibility_dbuv = 40.0;
        break;
    case EMC_COMP_CONNECTOR_IO:
        comp->max_frequency_hz = 100e6;
        comp->noise_emission_dbuv = 70.0;
        comp->noise_susceptibility_dbuv = 70.0;
        break;
    case EMC_COMP_MECHANICAL:
        comp->max_frequency_hz = 0.0;
        comp->noise_emission_dbuv = 0.0;
        comp->noise_susceptibility_dbuv = 0.0;
        break;
    default:
        return -1;
    }

    return 0;
}

int emc_decap_init(emc_decap_t *decap,
                    emc_decap_type_t type,
                    double capacitance_f,
                    const char *package_code)
{
    if (!decap || capacitance_f <= 0.0 || !package_code) return -1;

    memset(decap, 0, sizeof(emc_decap_t));
    decap->type = type;
    decap->capacitance_f = capacitance_f;
    strncpy(decap->package_code, package_code,
            sizeof(decap->package_code) - 1);
    decap->package_code[sizeof(decap->package_code) - 1] = '\0';

    /* Typical ESL values per package size (nH) */
    if (strcmp(package_code, "0201") == 0)      decap->esl_nh = 0.15;
    else if (strcmp(package_code, "0402") == 0) decap->esl_nh = 0.25;
    else if (strcmp(package_code, "0603") == 0) decap->esl_nh = 0.45;
    else if (strcmp(package_code, "0805") == 0) decap->esl_nh = 0.70;
    else if (strcmp(package_code, "1206") == 0) decap->esl_nh = 1.00;
    else if (strcmp(package_code, "1210") == 0) decap->esl_nh = 1.20;
    else decap->esl_nh = 0.50;

    /* Typical ESR values */
    decap->esr_ohm = 0.01;  /* MLCC typical */
    decap->voltage_rating_v = 6.3;

    /* Self-resonant frequency */
    decap->self_resonant_freq_hz = emc_decap_self_resonant_freq(decap);

    return 0;
}

double emc_decap_self_resonant_freq(const emc_decap_t *decap)
{
    if (!decap || decap->capacitance_f <= 0.0 || decap->esl_nh <= 0.0)
        return -1.0;

    /* f_srf = 1 / (2*pi*sqrt(L*C)) */
    double l = decap->esl_nh * 1e-9;
    double c = decap->capacitance_f;
    return 1.0 / (2.0 * M_PI * sqrt(l * c));
}

/* ================================================================
 * L3-L4: Decap Effectiveness Radius
 *
 * A decoupling capacitor can effectively supply transient current
 * only within a limited radius of the IC. Beyond this distance,
 * the plane spreading inductance makes the decap ineffective.
 *
 * r_eff = lambda / (pi * 4) = c0 / (4*pi * f_max * sqrt(er_eff))
 *
 * For f_max = 200 MHz (decoupling target):
 *   r_eff ~ 300e6 / (4*pi * 2e8 * 2) ~ 60 mm
 *
 * Practical limits include ESL of mounting inductance.
 *
 * Reference: Smith, "PDN Design Methodology", IEEE EMC 1999
 * Complexity: O(1)
 * ================================================================ */

double emc_decap_effective_radius(double max_freq_hz, double er_eff,
                                    double target_impedance_ohm,
                                    double plane_inductance_ph_per_sq)
{
    if (max_freq_hz <= 0.0 || er_eff < 1.0 ||
        target_impedance_ohm <= 0.0) return -1.0;

    /* Wavelength in dielectric */
    double lambda = C0 / (max_freq_hz * sqrt(er_eff));

    /* Theoretical max based on lambda/4 */
    double r_theoretical = lambda / (4.0 * M_PI);
    double r_theoretical_mm = r_theoretical * 1000.0;

    /* Practical limit based on plane spreading inductance */
    double r_practical_mm = 100.0;  /* default */
    if (plane_inductance_ph_per_sq > 0.0) {
        double l_per_mm = plane_inductance_ph_per_sq * 1e-12 * 1e3;
        r_practical_mm = target_impedance_ohm /
            (2.0 * M_PI * max_freq_hz * l_per_mm);
    }

    return fmin(r_theoretical_mm, r_practical_mm);
}

/* ================================================================
 * L3-L4: Loop Area and Radiation
 *
 * The magnetic field radiation from a current loop is proportional
 * to loop area. This is a direct consequence of the Biot-Savart law
 * and Faraday's law of induction.
 *
 * For a small loop (r < lambda/2pi):
 *   E_field = ETA0 * pi * I * A / (lambda^2 * r)  [V/m]
 *
 * Minimizing loop area is the single most effective PCB layout
 * technique for reducing radiated EMI.
 *
 * Reference: Paul, Ch.5 "Radiated Emissions"; Ott, Ch.15
 * Complexity: O(1)
 * ================================================================ */

double emc_loop_area_mm2(double trace_length_mm,
                           double height_above_plane_mm)
{
    if (trace_length_mm <= 0.0 || height_above_plane_mm <= 0.0) return -1.0;

    /* The signal-return loop area is approximately:
     * A = trace_length * height_above_plane (rectangular approximation) */
    return trace_length_mm * height_above_plane_mm;
}

double emc_radiation_from_loop(double loop_area_m2,
                                 double current_a,
                                 double frequency_hz,
                                 double distance_m)
{
    if (loop_area_m2 <= 0.0 || current_a < 0.0 ||
        frequency_hz <= 0.0 || distance_m <= 0.0) return -1.0;

    double lambda = C0 / frequency_hz;

    /* Small loop approximation (loop circumference < lambda/2pi) */
    double circumference = sqrt(loop_area_m2) * 4.0;  /* rough estimate */
    if (circumference > lambda / (2.0 * M_PI)) {
        /* Loop is electrically large; use full-wave estimate */
        double e_field = ETA0 * M_PI * current_a * loop_area_m2 /
                         (lambda * lambda * distance_m);
        return e_field;
    }

    /* Small loop: E = eta0 * pi * I * A / (lambda^2 * r) */
    double e_field = ETA0 * M_PI * current_a * loop_area_m2 /
                     (lambda * lambda * distance_m);

    return e_field;  /* V/m */
}

/* ================================================================
 * L3-L4: Minimum Spacing Between Components
 *
 * Different component classes require different minimum spacing
 * based on their emission/susceptibility profiles.
 *
 * Reference: IPC-7351; Montrose, Ch.7
 * Complexity: O(1)
 * ================================================================ */

double emc_min_sensitive_spacing(emc_component_emc_class_t noisy_class,
                                   emc_component_emc_class_t sensitive_class,
                                   double noisy_freq_hz)
{
    if (noisy_freq_hz < 0.0) return -1.0;

    /* Base spacing in mm depends on class combination */
    double base_mm;

    if ((noisy_class == EMC_COMP_NOISY_DIGITAL &&
         sensitive_class == EMC_COMP_SENSITIVE_ANALOG) ||
        (noisy_class == EMC_COMP_NOISY_POWER &&
         sensitive_class == EMC_COMP_SENSITIVE_RF)) {
        base_mm = 10.0;  /* Worst case: keep far apart */
    } else if (noisy_class == EMC_COMP_NOISY_DIGITAL &&
               sensitive_class == EMC_COMP_SENSITIVE_RF) {
        base_mm = 15.0;  /* Digital noise vs RF sensitivity */
    } else if (noisy_class == EMC_COMP_NOISY_POWER ||
               sensitive_class == EMC_COMP_NOISY_POWER) {
        base_mm = 5.0;  /* Power components: moderate spacing */
    } else {
        base_mm = 2.0;  /* Default: IPC-7351 minimum */
    }

    /* Frequency scaling: higher freq = need more spacing */
    double freq_factor = 1.0;
    if (noisy_freq_hz > 100e6) freq_factor = 2.0;
    else if (noisy_freq_hz > 10e6) freq_factor = 1.5;
    else if (noisy_freq_hz > 1e6) freq_factor = 1.0;

    return base_mm * freq_factor;
}

/* ================================================================
 * L4-L5: Placement Quality Scoring
 *
 * Evaluates the overall EMC quality of a component placement.
 * Weights: decap effectiveness (30%), loop area control (25%),
 * component segregation (25%), power stage layout (20%).
 * ================================================================ */

double emc_placement_score(const emc_placement_layout_t *layout,
                            emc_placement_result_t *result)
{
    if (!layout || !result || layout->num_components < 1) return 0.0;

    memset(result, 0, sizeof(emc_placement_result_t));
    double score = 0.0;

    /* 1. Decap adequacy (30 pts) */
    if (layout->num_decaps > 0) {
        int noisy_count = 0;
        int decaps_nearby = 0;
        for (int i = 0; i < layout->num_components; i++) {
            if (layout->components[i].emc_class == EMC_COMP_NOISY_DIGITAL ||
                layout->components[i].emc_class == EMC_COMP_NOISY_POWER) {
                noisy_count++;
                /* Check if any decap is within 20mm */
                for (int j = 0; j < layout->num_decaps; j++) {
                    double dx = layout->components[i].pos_x_mm -
                                layout->decaps[j].pos_x_mm;
                    double dy = layout->components[i].pos_y_mm -
                                layout->decaps[j].pos_y_mm;
                    double dist = sqrt(dx * dx + dy * dy);
                    if (dist < 20.0) decaps_nearby++;
                }
            }
        }
        if (noisy_count > 0) {
            double ratio = (double)decaps_nearby / noisy_count;
            score += ratio * 30.0;
        } else {
            score += 30.0;
        }
        result->decap_count_adequate =
            (decaps_nearby >= noisy_count) ? 1 : 0;
    }

    /* 2. Component segregation (25 pts) */
    int violations = emc_placement_validate(layout, NULL, 0);
    double seg_score = 1.0 / (1.0 + violations * 0.3);
    score += seg_score * 25.0;

    /* 3. Noise emission/susceptibility margin (25 pts) */
    double worst_margin_db = 100.0;
    for (int i = 0; i < layout->num_components; i++) {
        for (int j = i + 1; j < layout->num_components; j++) {
            double dx = layout->components[i].pos_x_mm -
                        layout->components[j].pos_x_mm;
            double dy = layout->components[i].pos_y_mm -
                        layout->components[j].pos_y_mm;
            double dist = sqrt(dx * dx + dy * dy);
            if (dist < 1.0) continue;

            double emission_i = layout->components[i].noise_emission_dbuv;
            double suscept_j = layout->components[j].noise_susceptibility_dbuv;
            double margin = suscept_j - emission_i + 20.0 * log10(dist / 1.0);
            if (margin < worst_margin_db) worst_margin_db = margin;
        }
    }
    if (worst_margin_db > 20.0) score += 25.0;
    else if (worst_margin_db > 10.0) score += 15.0;
    else if (worst_margin_db > 0.0) score += 5.0;

    /* 4. Loop area estimation (20 pts) */
    double avg_loop_mm2 = 0.0;
    int loop_count = 0;
    for (int i = 0; i < layout->num_components; i++) {
        if (layout->components[i].emc_class == EMC_COMP_NOISY_POWER) {
            /* Estimate loop area for power stages */
            double loop = emc_loop_area_mm2(20.0, 0.2);
            avg_loop_mm2 += loop;
            loop_count++;
        }
    }
    if (loop_count > 0) {
        avg_loop_mm2 /= loop_count;
        result->loop_area_mm2 = avg_loop_mm2;
        if (avg_loop_mm2 < 10.0) score += 20.0;
        else if (avg_loop_mm2 < 50.0) score += 10.0;
    } else {
        score += 20.0;
    }

    result->placement_quality_score = fmin(score, 100.0);
    return result->placement_quality_score;
}

/* ================================================================
 * L5: Decap Placement Check
 *
 * Checks whether all decoupling capacitors are placed within
 * their effective radius of their target components.
 * ================================================================ */

int emc_decap_placement_check(const emc_placement_layout_t *layout,
                               int component_id,
                               char *warnings[], int max_warnings)
{
    if (!layout || component_id < 0 ||
        component_id >= layout->num_components) return -1;

    int wcount = 0;
    emc_component_t *comp = &layout->components[component_id];

    /* Only noisy components need decap check */
    if (comp->emc_class != EMC_COMP_NOISY_DIGITAL &&
        comp->emc_class != EMC_COMP_NOISY_POWER)
        return 0;

    double max_freq = comp->max_frequency_hz;
    double er_eff = 4.2;
    double z_target = 0.1;
    double l_plane = 100.0;

    double r_eff = emc_decap_effective_radius(max_freq, er_eff,
                                               z_target, l_plane);

    int has_nearby_decap = 0;
    for (int i = 0; i < layout->num_decaps; i++) {
        double dx = comp->pos_x_mm - layout->decaps[i].pos_x_mm;
        double dy = comp->pos_y_mm - layout->decaps[i].pos_y_mm;
        double dist = sqrt(dx * dx + dy * dy);
        if (dist <= r_eff) {
            has_nearby_decap = 1;
            break;
        }
    }

    if (!has_nearby_decap && wcount < max_warnings && warnings) {
        char buf[128];
        snprintf(buf, sizeof(buf),
                 "Component %s: no decap within %.1f mm radius",
                 comp->designator, r_eff);
        warnings[wcount] = strdup(buf);
        wcount++;
    }

    return wcount;
}

int emc_optimal_decap_count(double target_impedance_ohm,
                              double pdn_inductance_nh,
                              double max_freq_hz)
{
    if (target_impedance_ohm <= 0.0 || pdn_inductance_nh < 0.0 ||
        max_freq_hz <= 0.0) return -1;

    /* Each parallel decap reduces effective inductance */
    double l_total = pdn_inductance_nh * 1e-9;
    double z_min = l_total / (2.0 * M_PI * max_freq_hz * 1e-9);

    /* Number needed to achieve target impedance */
    int n = (int)ceil(z_min / target_impedance_ohm);
    if (n < 1) n = 1;
    return n;
}

double emc_decap_distance_penalty_db(double distance_mm,
                                       double effective_radius_mm)
{
    if (distance_mm < 0.0 || effective_radius_mm <= 0.0) return -1.0;

    if (distance_mm <= effective_radius_mm) return 0.0;

    /* Penalty: 20*log10(distance/radius) dB degradation */
    double penalty = 20.0 * log10(distance_mm / effective_radius_mm);
    return penalty;  /* Positive = worse performance */
}

/* ================================================================
 * L6: Special Component Rules
 * ================================================================ */

double emc_crystal_keepout_radius(double crystal_freq_hz,
                                    double board_edge_mm)
{
    if (crystal_freq_hz <= 0.0) return -1.0;

    /* Crystal oscillators radiate harmonic energy.
     * Keepout zone prevents coupling to other circuits.
     * Rule: radius > 3 * lambda(crystal_harmonic) / 100 */

    double lambda = C0 / (crystal_freq_hz * 10.0);  /* 10th harmonic */

    /* Keepout = max(5mm, lambda/30) */
    double keepout = lambda / 30.0 * 1000.0;
    if (keepout < 5.0) keepout = 5.0;

    /* Additional edge keepout: minimum 5mm from board edge */
    if (board_edge_mm < keepout + 5.0)
        keepout = board_edge_mm - 5.0;

    return keepout;
}

double emc_connector_isolation_zone(double connector_voltage_v,
                                      double max_current_a)
{
    if (connector_voltage_v < 0.0 || max_current_a < 0.0) return -1.0;

    /* Isolation zone around connectors based on voltage and current.
     * Higher voltage/current = larger clearance needed. */
    double base_mm = 2.0;

    /* Voltage-based spacing: ~0.5mm per 10V */
    double v_spacing = connector_voltage_v * 0.05;

    /* Current-based spacing: ~0.2mm per A */
    double i_spacing = max_current_a * 0.2;

    double zone = base_mm + fmax(v_spacing, i_spacing);
    return fmin(zone, 20.0);  /* Cap at 20mm */
}

int emc_power_stage_loop_area(double switch_node_length_mm,
                                double gnd_return_length_mm,
                                double *estimated_emi_dbuv_per_m)
{
    if (!estimated_emi_dbuv_per_m ||
        switch_node_length_mm <= 0.0 || gnd_return_length_mm <= 0.0)
        return -1;

    /* DC-DC hot loop: switch node to input cap to ground */
    double loop_area_mm2 = switch_node_length_mm * gnd_return_length_mm;
    double loop_area_m2 = loop_area_mm2 * 1e-6;

    /* Estimate radiated field at 3m (FCC/CISPR measurement distance)
     * using common-mode current estimate of 1% of switch current */
    double i_switch = 1.0;  /* 1A typical */
    double i_cm = i_switch * 0.01;  /* 1% CM conversion */

    /* Use 100 MHz as reference frequency (typical for DC-DC harmonics) */
    double f_ref = 100e6;
    double e_field = emc_radiation_from_loop(loop_area_m2, i_cm,
                                              f_ref, 3.0);

    if (e_field > 0.0) {
        *estimated_emi_dbuv_per_m = 20.0 * log10(e_field * 1e6);
    } else {
        *estimated_emi_dbuv_per_m = 0.0;
    }

    return 0;
}

double emc_thermal_emc_tradeoff(double power_dissipation_w,
                                  double max_allowed_temp_c,
                                  double emc_sensitivity_penalty)
{
    (void)max_allowed_temp_c;
    if (power_dissipation_w < 0.0 || emc_sensitivity_penalty < 0.0)
        return -1.0;

    /* Thermal-EMC tradeoff:
     * Clustering hot components = better for thermal (shared heatsink)
     * but worse for EMC (noise sources close together).
     *
     * Spreading components = better for EMC (less coupling)
     * but worse for thermal (no shared cooling).
     *
     * Tradeoff score: 0 = purely thermal optimal, 100 = purely EMC optimal
     */

    double thermal_benefit = power_dissipation_w * 10.0;
    if (thermal_benefit > 50.0) thermal_benefit = 50.0;

    double emc_benefit = emc_sensitivity_penalty;

    /* Weighted tradeoff */
    double tradeoff = (emc_benefit * 0.6 + thermal_benefit * 0.4);
    return fmin(tradeoff, 100.0);
}

/* ================================================================
 * L5-L6: Placement Validation
 * ================================================================ */

int emc_placement_validate(const emc_placement_layout_t *layout,
                            char *violations[], int max_violations)
{
    if (!layout) return -1;

    int vcount = 0;

    /* Check 1: Noisy and sensitive components are separated */
    for (int i = 0; i < layout->num_components && vcount < max_violations; i++) {
        emc_component_t *ci = &layout->components[i];
        int ci_is_noisy = (ci->emc_class == EMC_COMP_NOISY_DIGITAL ||
                           ci->emc_class == EMC_COMP_NOISY_POWER);
        int ci_is_sens = (ci->emc_class == EMC_COMP_SENSITIVE_ANALOG ||
                          ci->emc_class == EMC_COMP_SENSITIVE_RF);

        for (int j = i + 1; j < layout->num_components &&
             vcount < max_violations; j++) {
            emc_component_t *cj = &layout->components[j];
            int cj_is_noisy = (cj->emc_class == EMC_COMP_NOISY_DIGITAL ||
                               cj->emc_class == EMC_COMP_NOISY_POWER);
            int cj_is_sens = (cj->emc_class == EMC_COMP_SENSITIVE_ANALOG ||
                              cj->emc_class == EMC_COMP_SENSITIVE_RF);

            if ((ci_is_noisy && cj_is_sens) || (ci_is_sens && cj_is_noisy)) {
                double dx = ci->pos_x_mm - cj->pos_x_mm;
                double dy = ci->pos_y_mm - cj->pos_y_mm;
                double dist = sqrt(dx * dx + dy * dy);
                double min_spacing = emc_min_sensitive_spacing(
                    ci_is_noisy ? ci->emc_class : cj->emc_class,
                    ci_is_sens ? ci->emc_class : cj->emc_class,
                    ci_is_noisy ? ci->max_frequency_hz
                                : cj->max_frequency_hz);

                if (dist < min_spacing && violations) {
                    char buf[128];
                    snprintf(buf, sizeof(buf),
                             "Components %s and %s too close: %.1f mm < %.1f mm",
                             ci->designator, cj->designator,
                             dist, min_spacing);
                    violations[vcount] = strdup(buf);
                }
                if (dist < min_spacing) vcount++;
            }
        }
    }

    return vcount;
}

void emc_placement_layout_free(emc_placement_layout_t *layout)
{
    if (!layout) return;
    free(layout->components);
    free(layout->decaps);
    memset(layout, 0, sizeof(emc_placement_layout_t));
}
