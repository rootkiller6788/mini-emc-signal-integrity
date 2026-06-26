/**
 * @file emc_medical.c
 * @brief Medical Device EMC — IEC 60601-1-2, Risk Management
 *
 * Implements:
 *   - L7: Medical device EMC (IEC 60601-1-2 Ed.4)
 *   - L7: Risk management integration (ISO 14971)
 *
 * References:
 *   - IEC 60601-1-2 Ed.4.1 (2020)
 *   - ISO 14971:2019
 *   - FDA Guidance: EMC of Medical Devices (2022)
 */

#include "emc_compliance.h"
#include "emc_immunity.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef enum {
    EMC_MED_PROFESSIONAL_HC = 0,
    EMC_MED_HOME_HC         = 1,
    EMC_MED_SPECIAL         = 2,
    EMC_MED_LIFE_SUPPORT    = 3
} emc_med_environment_t;

typedef struct {
    double esd_contact_kv, esd_air_kv, radiated_rf_vpm, conducted_rf_v;
    double eft_kv, surge_line_line_kv, surge_line_ground_kv;
    double power_freq_magnetic_am, rfid_immunity_required, proximity_fields_vpm;
} emc_med_test_limits_t;

void emc_med_get_test_limits(emc_med_environment_t env,
                              emc_med_test_limits_t *limits)
{
    if (!limits) return;
    memset(limits, 0, sizeof(*limits));

    switch (env) {
        case EMC_MED_PROFESSIONAL_HC:
            limits->esd_contact_kv = 8.0; limits->esd_air_kv = 15.0;
            limits->radiated_rf_vpm = 10.0; limits->conducted_rf_v = 3.0;
            limits->eft_kv = 2.0; limits->surge_line_line_kv = 1.0;
            limits->surge_line_ground_kv = 2.0;
            limits->power_freq_magnetic_am = 30.0;
            limits->rfid_immunity_required = 0.0;
            limits->proximity_fields_vpm = 0.0;
            break;
        case EMC_MED_HOME_HC:
            limits->esd_contact_kv = 8.0; limits->esd_air_kv = 15.0;
            limits->radiated_rf_vpm = 10.0; limits->conducted_rf_v = 3.0;
            limits->eft_kv = 2.0; limits->surge_line_line_kv = 1.0;
            limits->surge_line_ground_kv = 2.0;
            limits->power_freq_magnetic_am = 30.0;
            limits->rfid_immunity_required = 1.0;
            limits->proximity_fields_vpm = 28.0;
            break;
        case EMC_MED_SPECIAL:
            limits->esd_contact_kv = 8.0; limits->esd_air_kv = 15.0;
            limits->radiated_rf_vpm = 10.0; limits->conducted_rf_v = 10.0;
            limits->eft_kv = 2.0; limits->surge_line_line_kv = 1.0;
            limits->surge_line_ground_kv = 2.0;
            limits->power_freq_magnetic_am = 30.0;
            limits->rfid_immunity_required = 1.0;
            limits->proximity_fields_vpm = 28.0;
            break;
        case EMC_MED_LIFE_SUPPORT:
            limits->esd_contact_kv = 8.0; limits->esd_air_kv = 15.0;
            limits->radiated_rf_vpm = 20.0; limits->conducted_rf_v = 10.0;
            limits->eft_kv = 2.0; limits->surge_line_line_kv = 2.0;
            limits->surge_line_ground_kv = 4.0;
            limits->power_freq_magnetic_am = 30.0;
            limits->rfid_immunity_required = 1.0;
            limits->proximity_fields_vpm = 28.0;
            break;
        default: break;
    }
}

int emc_med_immunity_margin(double actual, double required, double *margin_db)
{
    if (required <= 0.0) { if (margin_db) *margin_db = DBL_MAX; return 1; }
    double m = 20.0 * log10(actual / required);
    if (margin_db) *margin_db = m;
    return (m >= 0.0) ? 1 : 0;
}

double emc_med_phone_field(double erp_w, double distance_m)
{
    if (distance_m <= 0.0) return INFINITY;
    return sqrt(30.0 * erp_w) / distance_m;
}

double emc_med_min_separation(double device_immunity_vpm, double source_erp_w)
{
    if (device_immunity_vpm <= 0.0) return INFINITY;
    return sqrt(30.0 * source_erp_w) / device_immunity_vpm;
}

double emc_med_defib_induced_voltage(double coupling_cap_f,
                                      double input_resistance_ohm,
                                      double dvdt_max)
{
    return coupling_cap_f * dvdt_max * input_resistance_ohm;
}

typedef struct {
    emc_med_environment_t environment;
    int emission_pass, immunity_pass, essential_performance_maintained;
    int risk_acceptable;
    double immunity_margin_db, min_separation_m;
    char comments[256];
} emc_med_compliance_summary_t;

void emc_med_assess_compliance(emc_med_compliance_summary_t *summary,
                                emc_med_environment_t environment,
                                double measured_emission_dbuv,
                                double emission_limit_dbuv,
                                double actual_immunity_vpm,
                                double phone_erp_w)
{
    if (!summary) return;
    memset(summary, 0, sizeof(*summary));
    summary->environment = environment;
    summary->emission_pass = (measured_emission_dbuv <= emission_limit_dbuv) ? 1 : 0;
    emc_med_test_limits_t limits;
    emc_med_get_test_limits(environment, &limits);
    double margin;
    int imm_pass = emc_med_immunity_margin(actual_immunity_vpm, limits.radiated_rf_vpm, &margin);
    summary->immunity_pass = imm_pass;
    summary->immunity_margin_db = margin;
    summary->min_separation_m = emc_med_min_separation(actual_immunity_vpm, phone_erp_w);
    summary->essential_performance_maintained = imm_pass;
    summary->risk_acceptable = imm_pass && summary->emission_pass;
    snprintf(summary->comments, sizeof(summary->comments),
             "Emission: %s, Immunity: %s (margin %.1f dB), Min sep: %.2f m",
             summary->emission_pass ? "PASS" : "FAIL",
             summary->immunity_pass ? "PASS" : "FAIL",
             summary->immunity_margin_db, summary->min_separation_m);
}
