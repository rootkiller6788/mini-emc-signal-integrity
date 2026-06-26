/*
 * emc_shielding.h - EMC Shielding Theory and Design (L3-L5)
 *
 * Shielding effectiveness (SE) analysis and enclosure design:
 *   - Plane-wave shielding theory: SE = R + A + B (dB)
 *   - Reflection loss (R) at air-material interfaces
 *   - Absorption loss (A) through material thickness
 *   - Multiple-reflection correction factor (B)
 *   - Aperture/seam leakage analysis
 *   - Enclosure resonance and cavity effects
 *   - Cable shielding and transfer impedance
 *   - Gasket selection and contact impedance
 *
 * Course: MIT 6.630 / Stanford EE247 / TU Munich High-Frequency Eng.
 * Textbook: Paul (2006) Ch.6; Ott (2009) Ch.6-7, 15
 */
#ifndef EMC_SHIELDING_H
#define EMC_SHIELDING_H

#include "emc_basics.h"

/* ===================================================================
 * L1: Material Constants (conductivity relative to copper)
 * =================================================================== */

#define EMC_SIGMA_COPPER    5.80e7   /* S/m */
#define EMC_SIGMA_ALUMINUM  3.54e7   /* S/m */
#define EMC_SIGMA_STEEL     1.00e7   /* S/m (typical low-carbon) */
#define EMC_SIGMA_MU_METAL  0.0166e7 /* S/m (approx for 80% Ni-Fe) */
#define EMC_SIGMA_TIN       0.87e7   /* S/m */

#define EMC_MUR_COPPER      1.0
#define EMC_MUR_ALUMINUM    1.0
#define EMC_MUR_STEEL       1000.0  /* Typical low-carbon, varies with field */
#define EMC_MUR_MU_METAL    20000.0 /* 80% Ni-Fe, high-permeability */
#define EMC_MUR_TIN         1.0

/**
 * Get conductivity and permeability for a given material type.
 * @param type           material type enum
 * @param sigma          output: conductivity (S/m), NULL to skip
 * @param mur            output: relative permeability, NULL to skip
 */
void emc_material_get_properties(emc_shielding_material_t type,
                                  double *sigma, double *mur);

/* ===================================================================
 * L3: Skin Depth
 * =================================================================== */

/**
 * Compute skin depth: delta = sqrt(2 / (omega * mu * sigma))
 *                         = 1 / sqrt(pi * f * mu * sigma)
 *
 * For copper at 1 MHz: delta ? 66 ?m
 * For copper at 100 MHz: delta ? 6.6 ?m
 *
 * Paul (2006) ?6.2.1
 *
 * @param freq         frequency (Hz)
 * @param sigma        conductivity (S/m)
 * @param mur          relative permeability
 * @return  skin depth (m)
 */
double emc_skin_depth(emc_frequency_t freq, double sigma, double mur);

/**
 * Number of skin depths in a given thickness.
 * Useful for determining if shield is "electrically thick" (t/delta > 3).
 */
double emc_skin_depth_ratio(double thickness, emc_frequency_t freq,
                             double sigma, double mur);

/* ===================================================================
 * L3-L4: Plane-Wave Shielding Effectiveness
 * =================================================================== */

/**
 * Compute reflection loss at an air-material interface for plane wave.
 *
 * For far-field plane wave (eta0 = 377 Ohm):
 *   R_dB = 20*log10(eta0 / (4 * Zs))
 *
 * where Zs = sqrt(j*omega*mu / (sigma + j*omega*epsilon))
 * For good conductors: Zs ? sqrt(omega*mu / (2*sigma)) * (1 + j)
 *   |Zs| ? sqrt(omega*mu / sigma)
 *   R_dB ? 20*log10(eta0 / (4 * |Zs|))
 *
 * Simplified for good conductors (sigma >> omega*epsilon):
 *   R_dB ? 168 + 10*log10(sigma_r / (mur * f_MHz))
 *
 * Paul (2006) ?6.3.1
 *
 * @param freq         frequency (Hz)
 * @param sigma        conductivity (S/m)
 * @param mur          relative permeability
 * @return  reflection loss (dB)
 */
emc_db_t emc_shielding_reflection_loss(emc_frequency_t freq,
                                         double sigma, double mur);

/**
 * Compute absorption loss through material.
 *
 * A_dB = 20 * log10(exp(t / delta))
 *      = 8.686 * (t / delta)
 *      = 131.4 * t_cm * sqrt(f_MHz * mur * sigma_r)
 *
 * where t_cm = thickness in cm, sigma_r = conductivity relative to copper
 *
 * Paul (2006) ?6.3.2
 *
 * @param freq         frequency (Hz)
 * @param sigma        conductivity (S/m)
 * @param mur          relative permeability
 * @param thickness    material thickness (m)
 * @return  absorption loss (dB)
 */
emc_db_t emc_shielding_absorption_loss(emc_frequency_t freq,
                                         double sigma, double mur,
                                         double thickness);

/**
 * Compute multiple-reflection correction factor B.
 *
 * B_dB = 20*log10(|1 - exp(-2*t/delta) * exp(-2*j*t/delta) * Gamma^2|)
 *
 * For electrically thick shields (t/delta > 1): B ? 0 dB
 * For electrically thin shields (t/delta < 1): B can be negative (degradation)
 *
 * Simplified for good conductors:
 *   B_dB = 20*log10(|1 - exp(-2*t/delta)|)
 *   When t/delta << 1: B_dB ? 20*log10(2*t/delta)  (negative)
 *
 * Paul (2006) ?6.3.3
 *
 * @param freq         frequency (Hz)
 * @param sigma        conductivity (S/m)
 * @param mur          relative permeability
 * @param thickness    material thickness (m)
 * @return  multiple-reflection correction (dB, negative if significant)
 */
emc_db_t emc_shielding_multiple_reflection(emc_frequency_t freq,
                                             double sigma, double mur,
                                             double thickness);

/**
 * Total plane-wave shielding effectiveness:
 * SE = R + A + B (all in dB)
 *
 * This is the fundamental shielding equation for far-field plane waves.
 *
 * Paul (2006) ?6.3; Ott (2009) ?6.1
 */
emc_db_t emc_shielding_effectiveness_plane_wave(emc_frequency_t freq,
                                                  double sigma, double mur,
                                                  double thickness);

/**
 * Shielding effectiveness for electric field (near-field, high-impedance source).
 * For an electric dipole in near field:
 *   R_e_dB ? 322 + 10*log10(sigma_r / (mur * f_MHz^3 * r_m^2))
 *
 * Paul (2006) ?6.4.1
 *
 * @param freq         frequency (Hz)
 * @param sigma        conductivity (S/m)
 * @param mur          relative permeability
 * @param thickness    material thickness (m)
 * @param distance     source-to-shield distance (m)
 * @return  electric-field SE (dB)
 */
emc_db_t emc_shielding_effectiveness_e_field(emc_frequency_t freq,
                                               double sigma, double mur,
                                               double thickness,
                                               double distance);

/**
 * Shielding effectiveness for magnetic field (near-field, low-impedance source).
 * For a magnetic loop in near field:
 *   R_h_dB ? 14.6 + 10*log10(sigma_r * f_MHz * r_m^2 / mur)
 *
 * Note: Magnetic field shielding is much harder than electric field shielding
 * in the near field. Absorption dominates at higher frequencies.
 *
 * Paul (2006) ?6.4.2
 *
 * @param freq         frequency (Hz)
 * @param sigma        conductivity (S/m)
 * @param mur          relative permeability
 * @param thickness    material thickness (m)
 * @param distance     source-to-shield distance (m)
 * @return  magnetic-field SE (dB)
 */
emc_db_t emc_shielding_effectiveness_h_field(emc_frequency_t freq,
                                               double sigma, double mur,
                                               double thickness,
                                               double distance);

/* ===================================================================
 * L5: Aperture and Seam Leakage
 * =================================================================== */

/**
 * Shielding effectiveness of a rectangular aperture (slot).
 *
 * SE_slot_dB = 20*log10(lambda / (2 * L))
 *
 * where L is the longest dimension of the slot.
 * This assumes L < lambda/2.
 *
 * Paul (2006) ?6.5.1; Ott (2009) ?15.4
 *
 * @param freq_mhz     frequency (MHz)
 * @param slot_length  longest dimension of aperture (m)
 * @return  SE of the aperture alone (dB)
 */
emc_db_t emc_aperture_se_slot(emc_frequency_t freq_mhz, double slot_length);

/**
 * Shielding effectiveness of a waveguide-below-cutoff (honeycomb vent).
 *
 * SE_wbco_dB = 27.3 * (t / d)
 *
 * where t = depth (thickness) of honeycomb, d = diameter of each cell.
 * Valid for d < lambda/2 (below cutoff).
 *
 * Paul (2006) ?6.5.3; Ott (2009) ?15.6
 *
 * @param thickness    honeycomb depth (m)
 * @param cell_diameter diameter of each hexagonal cell (m)
 * @return  SE of waveguide below cutoff (dB)
 */
emc_db_t emc_aperture_se_honeycomb(double thickness, double cell_diameter);

/**
 * Shielding effectiveness of a seam/gasket.
 *
 * SE_seam_dB = 20*log10(lambda / (2 * g)) + contact_loss
 * where g = gap width between mating surfaces
 *
 * @param freq_mhz     frequency (MHz)
 * @param gap_width    effective gap width (m)
 * @param contact_loss additional loss from poor conductivity (dB), typ 0-20
 * @return  SE of the seam (dB)
 */
emc_db_t emc_seam_se(emc_frequency_t freq_mhz, double gap_width,
                      double contact_loss);

/**
 * Combine SE of multiple leakage paths into overall enclosure SE.
 * 1/SE_total = 1/SE_wall + 1/SE_aperture1 + 1/SE_aperture2 + ...
 *
 * SE values must be in linear (not dB) before combining.
 */
double emc_combine_se_linear(const double *se_linear, int num_paths);

/**
 * Overall enclosure SE considering wall material and all apertures.
 *
 * @param se_wall_db        wall material SE (dB)
 * @param se_apertures_db   array of individual aperture SEs (dB)
 * @param num_apertures     number of apertures
 * @return  combined enclosure SE (dB)
 */
emc_db_t emc_enclosure_se_combined(emc_db_t se_wall_db,
                                    const emc_db_t *se_apertures_db,
                                    int num_apertures);

/* ===================================================================
 * L5: Enclosure Resonance (Cavity Effects)
 * =================================================================== */

/**
 * Compute the lowest resonant frequency of a rectangular cavity.
 *
 * f_mnq = (c/2) * sqrt((m/Lx)^2 + (n/Ly)^2 + (q/Lz)^2)
 * Lowest mode: TE101 or TM110 depending on dimensions.
 * For m=1,n=0,q=1 (TE101): f_101 = (c/2) * sqrt(1/Lx^2 + 1/Lz^2)
 *
 * Ott (2009) ?14.2
 *
 * @param lx   enclosure length (m)
 * @param ly   enclosure width (m)
 * @param lz   enclosure height (m)
 * @param m,n,q mode indices (usually lowest: 1,0,1 or 1,1,0)
 * @return  resonant frequency (Hz)
 */
emc_frequency_t emc_cavity_resonant_frequency(double lx, double ly, double lz,
                                               int m, int n, int q);

/**
 * Cavity Q factor (approximate).
 * Q ? 3*V / (2*delta*S) for a rectangular cavity
 * where V = volume, delta = skin depth, S = interior surface area
 *
 * Ott (2009) ?14.2.1
 *
 * @param volume      enclosure volume (m^3)
 * @param surface_area interior surface area (m^2)
 * @param skin_depth  conductor skin depth at resonance (m)
 * @return  quality factor (dimensionless)
 */
double emc_cavity_q_factor(double volume, double surface_area, double skin_depth);

/**
 * Maximum field enhancement inside a resonant cavity.
 * E_internal / E_external ? Q (worst case at resonance)
 *
 * This means SE at resonance can be significantly degraded.
 * SE_effective = SE_wall - 20*log10(Q)
 */
emc_db_t emc_cavity_se_degradation(double q_factor);

/* ===================================================================
 * L5: Cable Shielding
 * =================================================================== */

/**
 * Shielding effectiveness of a braided cable shield.
 * Composed of:
 *   SE_braid = SE_diffusion + SE_aperture + SE_porpoising
 *
 * Simplified empirical formula:
 * SE_braid_dB ? 20*log10(1/(2*k*f_MHz*sqrt(sigma_r/1000))) + coverage_loss
 *
 * @param freq_mhz          frequency (MHz)
 * @param coverage_percent  optical coverage of braid (0-100)
 * @param sigma_r           conductivity relative to copper
 * @return  braid SE (dB)
 */
emc_db_t emc_braided_shield_se(emc_frequency_t freq_mhz,
                                double coverage_percent,
                                double sigma_r);

/**
 * Cable shield grounding effectiveness.
 * For a shield grounded at one end: capacitive coupling reduction only.
 * For a shield grounded at both ends: both capacitive and magnetic reduction.
 *
 * For low-frequency magnetic fields, single-point grounding of shields
 * prevents ground loops but provides no magnetic shielding.
 * For high-frequency (>10 kHz), multi-point grounding provides magnetic shielding
 * via induced shield currents (eddy current cancellation).
 *
 * @param freq          frequency (Hz)
 * @param shield_length cable shield length (m)
 * @param grounded_both_ends 1 if both ends grounded, 0 if single-point
 * @param transfer_z    transfer impedance of shield (Ohm/m)
 * @return  effective shielding factor (0-1)
 */
double emc_cable_shield_grounding_factor(emc_frequency_t freq,
                                          double shield_length,
                                          int grounded_both_ends,
                                          double transfer_z);

#endif /* EMC_SHIELDING_H */