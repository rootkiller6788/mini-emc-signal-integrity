/**
 * @file si_crosstalk.h
 * @brief Crosstalk Analysis — NEXT, FEXT, and Mitigation Strategies
 *
 * Reference: Howard Johnson, "High-Speed Signal Propagation" (2003) — Chapter 5
 * Reference: Stephen H. Hall, "Advanced Signal Integrity" (2009) — Chapter 8
 * Reference: Clayton R. Paul, "Analysis of Multiconductor Transmission Lines" (2nd Ed, 2008)
 *
 * L1: NEXT, FEXT definitions
 * L2: Mutual L/C coupling mechanisms
 * L3: Weak-coupling approximations
 * L5: Crosstalk from S-parameters
 * L6: Bus crosstalk budget, mitigation strategies
 */

#ifndef SI_CROSSTALK_H
#define SI_CROSSTALK_H

#include <complex.h>

double si_mutual_inductance_per_meter(double s, double h);
double si_mutual_capacitance_per_meter(double s, double h, double er);
double si_next_voltage_ratio(double lm, double cm, double l_self, double c_self,
                              double freq_hz, double length_m,
                              double er_eff, int homogeneous);
double si_fext_voltage_ratio(double lm, double cm, double l_self, double c_self,
                              double freq_hz, double length_m,
                              double tr_ps, int homogeneous);
void si_crosstalk_from_s_params(const double complex *s_4port,
                                 double *next_db, double *fext_db);
void si_bus_crosstalk_analysis(const double *s_spacings,
                                int num_aggressors, double h, double er,
                                double tr_ps, double length_m,
                                double l_self, double c_self,
                                double *next_total, double *fext_total);
double si_next_saturation_length(double tr_ps, double td_ns_per_m);
double si_crosstalk_required_spacing(double target_isolation_db,
                                      double h, double length_m,
                                      double tr_ps, double td_ns_per_m);
double si_fext_cancellation_coefficient(double lm, double cm,
                                         double l_self, double c_self,
                                         double length_m);

#endif /* SI_CROSSTALK_H */
