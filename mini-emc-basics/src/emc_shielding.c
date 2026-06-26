/*
 * emc_shielding.c - EMC Shielding Effectiveness Implementations (L3-L5)
 *
 * Implements plane-wave and near-field shielding calculations:
 *   - Skin depth and skin depth ratio
 *   - Reflection, absorption, and multiple-reflection losses
 *   - Total shielding effectiveness (SE = R + A + B)
 *   - Near-field E-field and H-field SE
 *   - Aperture and seam leakage analysis
 *   - Enclosure resonance and cavity effects
 *   - Cable shielding models
 *
 * Textbook: Paul (2006) Ch.6; Ott (2009) Ch.6-7, 14-15
 */
#include "emc_shielding.h"
#include <stdlib.h>
#include <math.h>

/* ===================================================================
 * L1: Material Property Lookup
 * =================================================================== */

void emc_material_get_properties(emc_shielding_material_t type,
                                  double *sigma, double *mur)
{
    switch (type) {
    case EMC_MATERIAL_COPPER:
        if (sigma) *sigma = EMC_SIGMA_COPPER;
        if (mur)   *mur   = EMC_MUR_COPPER;
        break;
    case EMC_MATERIAL_ALUMINUM:
        if (sigma) *sigma = EMC_SIGMA_ALUMINUM;
        if (mur)   *mur   = EMC_MUR_ALUMINUM;
        break;
    case EMC_MATERIAL_STEEL:
        if (sigma) *sigma = EMC_SIGMA_STEEL;
        if (mur)   *mur   = EMC_MUR_STEEL;
        break;
    case EMC_MATERIAL_MU_METAL:
        if (sigma) *sigma = EMC_SIGMA_MU_METAL;
        if (mur)   *mur   = EMC_MUR_MU_METAL;
        break;
    case EMC_MATERIAL_CONDUCTIVE_PLASTIC:
        if (sigma) *sigma = 100.0;   /* Approximate, much lower than metals */
        if (mur)   *mur   = 1.0;
        break;
    default:
        if (sigma) *sigma = 0.0;
        if (mur)   *mur   = 1.0;
        break;
    }
}

/* ===================================================================
 * L3: Skin Depth
 * =================================================================== */

/*
 * Skin depth: delta = sqrt(1 / (pi * f * mu * sigma)) = sqrt(2 / (omega * mu * sigma))
 *
 * For a good conductor (sigma >> omega*epsilon), the wave attenuates
 * to 1/e (37%) of its surface value at one skin depth.
 * At 5 skin depths, attenuation is ~99.3%.
 *
 * Copper at 60 Hz:    delta ? 8.5 mm
 * Copper at 1 kHz:    delta ? 2.1 mm
 * Copper at 1 MHz:    delta ? 66 um
 * Copper at 100 MHz:  delta ? 6.6 um
 * Copper at 1 GHz:    delta ? 2.1 um
 *
 * Paul (2006) ?6.2.1 Eq.(6.3)
 */
double emc_skin_depth(emc_frequency_t freq, double sigma, double mur)
{
    if (freq <= 0.0 || sigma <= 0.0 || mur <= 0.0) return 0.0;
    return 1.0 / sqrt(M_PI * freq * EMC_MU_0 * mur * sigma);
}

double emc_skin_depth_ratio(double thickness, emc_frequency_t freq,
                             double sigma, double mur)
{
    double delta = emc_skin_depth(freq, sigma, mur);
    if (delta <= 0.0) return 1e9;  /* Very thick relative to zero skin depth */
    return thickness / delta;
}

/* ===================================================================
 * L3-L4: Shielding Effectiveness Components
 * =================================================================== */

/*
 * Reflection loss for plane wave at air-material interface.
 *
 * Far-field plane wave incident on a good conductor:
 * R_dB = 20*log10(eta0 / (4*|Zs|))
 *
 * where |Zs| = sqrt(omega*mu/sigma) for good conductors.
 *
 * Substituting:
 * R_dB = 20*log10(eta0 / (4*sqrt(omega*mu/sigma)))
 *      = 20*log10(eta0) - 20*log10(4) - 20*log10(sqrt(omega*mu/sigma))
 *      = 51.52 - 12.04 - 20*log10(sqrt(2*pi*f*mu0*mur/sigma))
 *      = 39.48 - 10*log10(2*pi*f*mu0*mur/sigma)
 *      = 39.48 - 10*log10(2*pi*mu0) - 10*log10(f*mur/sigma)
 *      = 39.48 - 10*log10(7.896e-6) - 10*log10(f*mur/sigma)
 *      = 39.48 - (-51.02) - 10*log10(f*mur/sigma)
 *      = 90.5 - 10*log10(f*mur/sigma) ... not matching textbook
 *
 * The commonly used simplified formula:
 * R_dB ? 168 - 10*log10(mur * f_MHz / sigma_r)
 *
 * where sigma_r = sigma / sigma_copper
 *
 * Let me verify: For copper at 1 MHz, sigma_r=1, mur=1:
 * R = 168 - 10*log10(1*1/1) = 168 dB
 * This seems high - but for a plane wave, reflection at a
 * highly conductive surface IS nearly perfect.
 *
 * Actually the proper formula from Paul (2006) ?6.3.1:
 * R_dB = 20*log10(eta0 / (4*sqrt(pi*f*mu/sigma)))
 *
 * Let me compute directly for accuracy.
 *
 * Paul (2006) ?6.3.1 Eq.(6.13)
 */
emc_db_t emc_shielding_reflection_loss(emc_frequency_t freq,
                                         double sigma, double mur)
{
    double zs_mag;
    if (freq <= 0.0 || sigma <= 0.0 || mur <= 0.0) return 0.0;
    zs_mag = sqrt(2.0 * M_PI * freq * EMC_MU_0 * mur / sigma);
    if (zs_mag <= 0.0) return 200.0;  /* Approaching perfect conductor */
    return 20.0 * log10(EMC_ETA_0 / (4.0 * zs_mag));
}

/*
 * Absorption loss: A_dB = 20*log10(exp(t/delta)) = 8.686 * t/delta
 *
 * Each skin depth provides 8.686 dB of absorption loss.
 * At t = delta: A ? 8.7 dB
 * At t = 3*delta: A ? 26 dB (electrically thick)
 * At t = 5*delta: A ? 43 dB
 *
 * Paul (2006) ?6.3.2 Eq.(6.16)
 */
emc_db_t emc_shielding_absorption_loss(emc_frequency_t freq,
                                         double sigma, double mur,
                                         double thickness)
{
    double delta, ratio;
    delta = emc_skin_depth(freq, sigma, mur);
    if (delta <= 0.0) return 200.0;  /* Infinite absorption for perfect conductor */
    ratio = thickness / delta;
    return 20.0 * log10(exp(ratio));
    /* Equivalent: return 8.685889638065035 * ratio; */
}

/*
 * Multiple-reflection correction factor B.
 *
 * B_dB = 20*log10(|1 - exp(-2*t/delta) * exp(-2*j*t/delta) * ((Zs-eta0)/(Zs+eta0))^2|)
 *
 * For good conductors, |(Zs-eta0)/(Zs+eta0)| ? 1 (near-perfect reflection
 * at inner surface). This simplifies to:
 *
 * B_dB = 20*log10(|1 - exp(-2*t/delta)|)
 *      = 20*log10(|1 - exp(-2*t/delta)|)  [phase shift inside exp cancels in magnitude]
 *
 * For t/delta >> 1: B_dB ? 0
 * For t/delta << 1: B_dB ? 20*log10(2*t/delta)  ? negative!
 *
 * B < 0 means the shield performs WORSE than predicted by R+A alone.
 * This is because internal reflections add constructively, reducing SE.
 *
 * Paul (2006) ?6.3.3 Eq.(6.18)
 */
emc_db_t emc_shielding_multiple_reflection(emc_frequency_t freq,
                                             double sigma, double mur,
                                             double thickness)
{
    double delta, t_over_delta, exp_factor, mag;
    delta = emc_skin_depth(freq, sigma, mur);
    if (delta <= 0.0) return 0.0;  /* Perfect conductor, no internal reflections */
    t_over_delta = thickness / delta;
    /* For electrically thick shields (t/delta > 1): B ? 0 */
    if (t_over_delta > 3.0) return 0.0;

    /* |Gamma_interior| ? 1 for good conductor facing air/plastic */
    exp_factor = exp(-2.0 * t_over_delta);
    mag = fabs(1.0 - exp_factor);
    if (mag < 1e-12) return -200.0;
    return 20.0 * log10(mag);
}

/*
 * Total plane-wave shielding effectiveness:
 * SE_dB = R_dB + A_dB + B_dB
 *
 * This is valid when:
 * 1. The shield is a planar, infinite sheet (good approximation for most enclosures)
 * 2. The source is in the far field (plane wave)
 * 3. The shield material is homogeneous
 *
 * Paul (2006) ?6.3 Eq.(6.21)
 */
emc_db_t emc_shielding_effectiveness_plane_wave(emc_frequency_t freq,
                                                  double sigma, double mur,
                                                  double thickness)
{
    return emc_shielding_reflection_loss(freq, sigma, mur)
         + emc_shielding_absorption_loss(freq, sigma, mur, thickness)
         + emc_shielding_multiple_reflection(freq, sigma, mur, thickness);
}

/*
 * Electric-field (high-impedance) SE in the near field.
 *
 * For an electric dipole source in the near field, the wave impedance
 * is much higher than 377 Ohm. This means the reflection loss is
 * ENHANCED compared to plane-wave SE.
 *
 * R_e_dB ? 322 + 10*log10(sigma_r / (mur * f_MHz^3 * r_m^2))
 *
 * Key insight: E-field is EASIER to shield than plane wave
 * in the near field because the high impedance mismatch at the
 * shield surface increases reflection.
 *
 * Paul (2006) ?6.4.1 Eq.(6.25)
 */
emc_db_t emc_shielding_effectiveness_e_field(emc_frequency_t freq,
                                               double sigma, double mur,
                                               double thickness,
                                               double distance)
{
    double a_db, b_db, r_db;
    double sigma_r, f_mhz;
    if (freq <= 0.0 || sigma <= 0.0 || mur <= 0.0) return 0.0;
    sigma_r = sigma / EMC_SIGMA_COPPER;
    f_mhz = freq / 1e6;
    /* Near-field E-field reflection loss (high-Z source) */
    if (sigma_r > 0.0 && f_mhz > 0.0 && distance > 0.0) {
        r_db = 322.0 + 10.0 * log10(sigma_r / (mur * f_mhz * f_mhz * f_mhz * distance * distance));
    } else {
        r_db = 0.0;
    }
    a_db = emc_shielding_absorption_loss(freq, sigma, mur, thickness);
    b_db = emc_shielding_multiple_reflection(freq, sigma, mur, thickness);
    return r_db + a_db + b_db;
}

/*
 * Magnetic-field (low-impedance) SE in the near field.
 *
 * For a magnetic loop source in the near field, the wave impedance
 * is much LOWER than 377 Ohm. This means the reflection loss is
 * REDUCED compared to plane-wave SE.
 *
 * R_h_dB ? 14.6 + 10*log10(sigma_r * f_MHz * r_m^2 / mur)
 *
 * Key insight: Magnetic field is MUCH HARDER to shield in the
 * near field! This is why low-frequency magnetic shielding requires
 * high-permeability materials (mu-metal, steel) rather than copper.
 *
 * At 60 Hz with 1mm distance: R_h can be NEGATIVE!
 * At 1 MHz with 1cm distance: R_h ? 20-30 dB
 *
 * Paul (2006) ?6.4.2 Eq.(6.28)
 */
emc_db_t emc_shielding_effectiveness_h_field(emc_frequency_t freq,
                                               double sigma, double mur,
                                               double thickness,
                                               double distance)
{
    double a_db, b_db, r_db;
    double sigma_r, f_mhz;
    if (freq <= 0.0 || sigma <= 0.0 || mur <= 0.0) return 0.0;
    sigma_r = sigma / EMC_SIGMA_COPPER;
    f_mhz = freq / 1e6;
    /* Near-field H-field reflection loss (low-Z source) */
    if (sigma_r > 0.0 && mur > 0.0) {
        r_db = 14.6 + 10.0 * log10(sigma_r * f_mhz * distance * distance / mur);
    } else {
        r_db = 0.0;
    }
    a_db = emc_shielding_absorption_loss(freq, sigma, mur, thickness);
    b_db = emc_shielding_multiple_reflection(freq, sigma, mur, thickness);
    return r_db + a_db + b_db;
}

/* ===================================================================
 * L5: Aperture and Seam Leakage
 * =================================================================== */

/*
 * Slot/aperture SE.
 * SE_slot_dB = 20*log10(lambda / (2*L))
 *
 * An aperture acts as a slot antenna. The SE degrades as the
 * aperture length approaches half-wavelength.
 *
 * For L = lambda/2: SE = 0 dB (perfect antenna! All energy passes through)
 * For L = lambda/10: SE ? 14 dB
 * For L = lambda/100: SE ? 34 dB
 *
 * This is why seams and slots are often the dominant leakage path
 * in practical enclosures, NOT the bulk material.
 *
 * Paul (2006) ?6.5.1; Ott (2009) ?15.4
 */
emc_db_t emc_aperture_se_slot(emc_frequency_t freq, double slot_length)
{
    double lambda;
    if (freq <= 0.0 || slot_length <= 0.0) return 0.0;
    lambda = EMC_SPEED_OF_LIGHT / freq;
    if (slot_length >= lambda / 2.0) return 0.0;  /* At or above cutoff */
    return 20.0 * log10(lambda / (2.0 * slot_length));
}

/*
 * Waveguide-below-cutoff attenuation for honeycomb vents.
 *
 * For a circular waveguide of diameter d, below cutoff (d < lambda/2):
 * SE_dB = 27.3 * t / d   (for TE11 mode, circular guide)
 *
 * Honeycomb vents provide excellent airflow with high SE because
 * each cell acts as a waveguide below cutoff.
 *
 * Example: d=3.2mm, t=13mm ? SE = 27.3*13/3.2 = 111 dB at low frequencies
 * (this degrades as frequency approaches cutoff)
 *
 * Cutoff frequency for circular guide: f_c = 17.6 / d_cm (GHz)
 * So d=3.2mm ? f_c ? 55 GHz ? well above GHz EMC range!
 *
 * Paul (2006) ?6.5.3; Ott (2009) ?15.6
 */
emc_db_t emc_aperture_se_honeycomb(double thickness, double cell_diameter)
{
    if (cell_diameter <= 0.0) return 0.0;
    return 27.3 * thickness / cell_diameter;
}

/*
 * Seam/gasket SE.
 * SE_seam_dB = 20*log10(lambda/(2*g)) + contact_loss
 *
 * Gap width g is the effective electrical gap. A gasket that provides
 * conductive contact every L_gasket reduces the effective gap to
 * the spacing between contact points.
 *
 * Contact_loss accounts for:
 * - Oxidation/corrosion at contact points (0-10 dB)
 * - Gasket compression variation (0-5 dB)
 * - Mating surface roughness (0-3 dB)
 *
 * Total contact_loss typically 3-20 dB for practical gaskets.
 */
emc_db_t emc_seam_se(emc_frequency_t freq, double gap_width,
                      double contact_loss)
{
    double slot_se;
    slot_se = emc_aperture_se_slot(freq, gap_width);
    return slot_se - contact_loss;  /* contact_loss reduces effective SE */
}

/*
 * Combine SE of multiple leakage paths.
 *
 * In linear domain: 1/SE_total = SUM(1/SE_i)
 * Conversion: SE_linear = 10^(SE_dB/10) for power SE
 *            or SE_linear = 10^(SE_dB/20) for field SE
 *
 * We use field SE convention.
 */
double emc_combine_se_linear(const double *se_linear, int num_paths)
{
    double inv_sum = 0.0;
    int i;
    if (!se_linear || num_paths <= 0) return 0.0;
    for (i = 0; i < num_paths; i++) {
        if (se_linear[i] > 0.0) {
            inv_sum += 1.0 / se_linear[i];
        }
    }
    if (inv_sum <= 0.0) return 1e9;  /* No leakage paths ? infinite SE */
    return 1.0 / inv_sum;
}

/*
 * Overall enclosure SE combining wall material and all apertures.
 */
emc_db_t emc_enclosure_se_combined(emc_db_t se_wall_db,
                                    const emc_db_t *se_apertures_db,
                                    int num_apertures)
{
    double se_wall_lin, combined_lin, inv_sum;
    int i;
    if (num_apertures <= 0 || !se_apertures_db) return se_wall_db;

    se_wall_lin = pow(10.0, se_wall_db / 20.0);
    inv_sum = 1.0 / se_wall_lin;
    for (i = 0; i < num_apertures; i++) {
        double se_lin_i = pow(10.0, se_apertures_db[i] / 20.0);
        if (se_lin_i > 0.0) inv_sum += 1.0 / se_lin_i;
    }
    if (inv_sum <= 0.0) return 200.0;  /* Effectively infinite */
    combined_lin = 1.0 / inv_sum;
    return 20.0 * log10(combined_lin);
}

/* ===================================================================
 * L5: Enclosure Resonance
 * =================================================================== */

/*
 * Rectangular cavity resonant frequencies.
 *
 * TE_{mnq} or TM_{mnq} modes in a rectangular cavity of dimensions Lx, Ly, Lz:
 *
 * f_{mnq} = (c/2) * sqrt((m/Lx)^2 + (n/Ly)^2 + (q/Lz)^2)
 *
 * Lowest modes:
 * TE101: f = (c/2) * sqrt(1/Lx^2 + 1/Lz^2)  (m=1, n=0, q=1)
 * TM110: f = (c/2) * sqrt(1/Lx^2 + 1/Ly^2)  (m=1, n=1, q=0)
 *
 * At resonance, the internal field can be enhanced by the Q factor,
 * dramatically reducing effective SE.
 *
 * Typical enclosure example: Lx=0.3m, Ly=0.2m, Lz=0.1m
 * TE101: f = 150e6 * sqrt(1/0.09 + 1/0.01) = 150e6 * sqrt(11.11+100)
 *          = 150e6 * 10.54 = 1581 MHz
 *
 * Ott (2009) ?14.2 Eq.(14.1)
 */
emc_frequency_t emc_cavity_resonant_frequency(double lx, double ly, double lz,
                                               int m, int n, int q)
{
    double term;
    if (lx <= 0.0 || ly <= 0.0 || lz <= 0.0) return 0.0;
    term = (m*m)/(lx*lx) + (n*n)/(ly*ly) + (q*q)/(lz*lz);
    return (EMC_SPEED_OF_LIGHT / 2.0) * sqrt(term);
}

/*
 * Cavity Q factor (approximate).
 *
 * Q ? 3 * V / (2 * delta * S)
 *
 * where V = cavity volume, S = interior surface area,
 * delta = skin depth at resonant frequency.
 *
 * Typical Q for aluminum enclosure at 1 GHz: Q ? 100-500
 * This means SE can be degraded by 20-27 dB at resonance!
 *
 * Mitigation: add absorber material inside enclosure to reduce Q.
 */
double emc_cavity_q_factor(double volume, double surface_area, double skin_depth)
{
    if (surface_area <= 0.0 || skin_depth <= 0.0) return 1.0;
    return 3.0 * volume / (2.0 * skin_depth * surface_area);
}

/*
 * SE degradation at resonance.
 * SE_effective = SE_wall - 20*log10(Q)
 *
 * This is a worst-case estimate. Actual degradation depends on
 * source and observation point locations within the cavity.
 */
emc_db_t emc_cavity_se_degradation(double q_factor)
{
    if (q_factor <= 1.0) return 0.0;
    return 20.0 * log10(q_factor);
}

/* ===================================================================
 * L5: Cable Shielding
 * =================================================================== */

/*
 * Braided shield SE (simplified empirical model).
 *
 * Braid SE is frequency-dependent and limited by:
 * 1. Diffusion through individual strands (dominant < 100 kHz)
 * 2. Aperture leakage between strands (dominant > 1 MHz)
 * 3. Porpoising effect (periodic contact impedance variation)
 *
 * Coverage_percent is the key parameter:
 * - 60% coverage: poor, SE ? 20-30 dB at 100 MHz
 * - 85% coverage: good, SE ? 40-50 dB at 100 MHz
 * - 95% coverage: excellent, SE ? 60+ dB at 100 MHz
 *
 * Paul (2006) ?8.3
 */
emc_db_t emc_braided_shield_se(emc_frequency_t freq_mhz,
                                double coverage_percent,
                                double sigma_r)
{
    double uncovered, aperture_loss;
    if (coverage_percent >= 100.0) return 200.0;  /* Solid shield */
    if (coverage_percent <= 0.0) return 0.0;      /* No shield */

    uncovered = (100.0 - coverage_percent) / 100.0;
    /* Aperture leakage is proportional to uncovered area fraction */
    if (uncovered <= 1e-6) return 100.0;  /* Nearly perfect braid */
    /* Simple model: SE ? 20*log10(1/uncovered) adjusted for sigma */
    aperture_loss = 20.0 * log10(1.0 / uncovered);
    /* Add a frequency-dependent term for diffusion through strands
     * (lower for poor conductors) */
    if (freq_mhz > 0.0 && sigma_r > 0.0) {
        double diffusion = 20.0 * log10(1.0 + sigma_r * sqrt(freq_mhz) * 0.001);
        return aperture_loss + diffusion;
    }
    return aperture_loss;
}

/*
 * Cable shield grounding factor.
 *
 * Shield grounding strategy dramatically affects shielding
 * effectiveness, especially at low frequencies.
 *
 * Single-point grounding (one end):
 * - Provides electric field (capacitive) shielding only
 * - No magnetic field shielding (no loop for eddy currents)
 * - No ground loop risk
 * - Best for low-frequency circuits (<100 kHz)
 *
 * Multi-point grounding (both ends):
 * - Provides magnetic field shielding via induced shield current
 * - Electric field shielding maintained
 * - Ground loop risk if ground potential difference exists
 * - Required for high-frequency shielding (>100 kHz)
 *
 * Hybrid: single-point ground for low-frequency cable with
 * capacitor-coupled ground at high frequency.
 *
 * Paul (2006) ?8.4
 */
double emc_cable_shield_grounding_factor(emc_frequency_t freq,
                                          double shield_length,
                                          int grounded_both_ends,
                                          double transfer_z)
{
    double lambda, factor;
    if (freq <= 0.0) return 1.0;  /* DC: no magnetic coupling */
    lambda = EMC_SPEED_OF_LIGHT / freq;

    if (!grounded_both_ends) {
        /* Single-point: no magnetic shielding */
        return 1.0;  /* Factor = 1 means no magnetic reduction */
    }

    /* Both ends grounded: magnetic shielding via shield current */
    /* Shielding factor depends on shield electrical length */
    if (shield_length < lambda / 10.0) {
        /* Electrically short: good magnetic shielding */
        /* The induced shield current cancels the source magnetic field */
        factor = 0.01;  /* Approximate 40 dB reduction */
    } else if (shield_length < lambda / 2.0) {
        /* Moderate length: partial cancellation */
        factor = 0.1;
    } else {
        /* Long cable: standing waves reduce effectiveness */
        factor = 0.5;
    }

    (void)transfer_z;  /* Transfer impedance affects absolute level, not grounding factor */

    return factor;
}