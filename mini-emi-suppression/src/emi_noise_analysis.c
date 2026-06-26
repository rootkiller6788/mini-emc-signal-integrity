/*
 * emi_noise_analysis.c - EMI Noise Source Analysis (L2-L5)
 */
#include "emi_noise_analysis.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define C0 299792458.0
#define MU0 1.2566370614359173e-6

static double sinc_norm(double x) {
    if (fabs(x) < 1e-8) { double x2=x*x; return 1.0-x2/6.0+x2*x2/120.0; }
    return sin(x)/x;
}

double emi_trapezoid_harmonic_amplitude(int hn,double A,double fsw,double D,double tr_s) {
    if(hn<=0||fsw<=0.0)return 0.0;
    double T=1.0/fsw,tau=D*T,tr=(tr_s>0.0)?tr_s:T/1000.0;
    double x1=(double)hn*M_PI*tr/T,x2=(double)hn*M_PI*tau/T;
    double env=2.0*A*(tau/T);
    env*=fabs(sinc_norm(x1));env*=fabs(sinc_norm(x2));
    return env;
}

emi_amplitude_dbuV_t emi_switching_noise_at_freq(double Vin,double Vout,double Iout,double fsw,double D,double tr_s,emi_freq_t fm) {
    (void)Vout;(void)Iout;
    double hd=fm/fsw;int hn=(int)(hd+0.5);if(hn<1)hn=1;
    double env_V=emi_trapezoid_harmonic_amplitude(hn,Vin,fsw,D,tr_s);
    double Vlisn=env_V*50.0/(50.0+5.0);
    return emi_volts_to_dBuV(Vlisn);
}

double emi_switching_dm_source_impedance(double Vin,double Pout,double ESR) {
    if(Pout<=0.0)return ESR;
    double Rn=(Vin*Vin)/Pout;
    if(ESR<=0.0)return Rn;
    return (ESR*Rn)/(ESR+Rn);
}

double emi_switching_cm_source_impedance(double Cp,emi_freq_t f) {
    if(Cp<=0.0||f<=0.0)return 0.0;
    return 1.0/(2.0*M_PI*f*Cp);
}

double emi_clock_spectral_envelope(const emi_clock_params_t*ck,emi_freq_t f) {
    if(!ck||ck->fundamental_freq_Hz<=0.0)return -999.0;
    double T=1.0/ck->fundamental_freq_Hz,tau=ck->duty_cycle*T;
    double tr=(ck->rise_time_s>0.0)?ck->rise_time_s:T/1000.0;
    double mag=2.0*ck->amplitude_V*(tau/T);
    mag*=fabs(sinc_norm(M_PI*f*tr));mag*=fabs(sinc_norm(M_PI*f*tau));
    if(mag<1e-15)return -999.0;
    return 20.0*log10(mag/1e-6);
}

int emi_clock_max_harmonic_above_threshold(const emi_clock_params_t*ck,double thresh) {
    if(!ck||ck->fundamental_freq_Hz<=0.0)return 0;
    double tr=(ck->rise_time_s>0.0)?ck->rise_time_s:1e-9;
    double f2=1.0/(M_PI*tr);int mh=(int)(f2/ck->fundamental_freq_Hz)+10,last=0;
    if(mh>1000)mh=1000;
    for(int n=1;n<=mh;n++)
        if(emi_clock_spectral_envelope(ck,(double)n*ck->fundamental_freq_Hz)>=thresh)last=n;
    return last;
}

double emi_trace_radiated_power(double Ia,double A_m2,emi_freq_t f) {
    if(f<=0.0)return 0.0;double lambda=C0/f;
    if(lambda<=0.0)return 0.0;
    double r=A_m2/(lambda*lambda);
    double Rrad=320.0*pow(M_PI,4.0)*r*r;
    return Ia*Ia*Rrad;
}

double emi_cable_radiation_dBuVm(double Icm,double L_m,emi_freq_t f,double d_m) {
    if(f<=0.0||d_m<=0.0)return 0.0;
    double lambda=C0/f,E;
    if(L_m<lambda/2.0)E=(60.0*fabs(Icm)*L_m)/(d_m*lambda);
    else E=(60.0*fabs(Icm))/d_m;
    return emi_volts_to_dBuV(E);
}

double emi_max_allowed_cm_current(double El_dBuV,double L_m,emi_freq_t f,double d_m) {
    double El=emi_dBuVm_to_Vm(El_dBuV),lambda=C0/f;
    if(lambda<=0.0||d_m<=0.0)return 0.0;
    if(L_m<lambda/2.0&&L_m>0.0)return(El*d_m*lambda)/(60.0*L_m);
    return(El*d_m)/60.0;
}

double emi_lisn_impedance(emi_freq_t f,const emi_lisn_params_t*l) {
    if(!l||f<=0.0)return 50.0;
    double w=2.0*M_PI*f,XL=w*l->L_lisn_H;
    double Zrl=sqrt(l->R_measure_ohm*l->R_measure_ohm+XL*XL);
    double XC=1.0/(w*l->C_coupling_F);
    if(XC<Zrl)return XC;
    double Rd=l->R_discharge_ohm;
    if(Rd>0.0)return(Zrl*Rd)/(Zrl+Rd);
    return Zrl;
}

void emi_lisn_standard_cispr(emi_lisn_params_t*l,int n) {
    if(!l)return;l->L_lisn_H=50e-6;l->C_coupling_F=0.1e-6;
    l->R_measure_ohm=50.0;l->R_discharge_ohm=1000.0;
    l->num_phase_lines=n;
}

void emi_lisn_standard_mil(emi_lisn_params_t*l,int n) {
    if(!l)return;l->L_lisn_H=5e-6;l->C_coupling_F=10e-6;
    l->R_measure_ohm=50.0;l->R_discharge_ohm=1000.0;
    l->num_phase_lines=n;
}

double emi_lisn_voltage_to_current(double Vm,emi_freq_t f,const emi_lisn_params_t*l) {
    double Z=emi_lisn_impedance(f,l);
    if(Z<1e-15)return 0.0;return Vm/Z;
}

double emi_capacitive_crosstalk_voltage(double Vs,double Cm,double L,double Rt,emi_freq_t f) {
    if(f<=0.0||Rt<=0.0)return 0.0;
    double w=2.0*M_PI*f,Zc=1.0/(w*Cm*L);
    return Vs*Rt/sqrt(Rt*Rt+Zc*Zc);
}

double emi_inductive_crosstalk_voltage(double Is,double Lm,double h,double s,emi_freq_t f) {
    if(f<=0.0)return 0.0;
    double ratio=2.0*h;if(s>0.0)ratio/=s;else ratio=100.0;
    double Mm=(MU0/(2.0*M_PI))*log(1.0+ratio*ratio)/2.0;
    return 2.0*M_PI*f*Mm*Lm*fabs(Is);
}

double emi_total_crosstalk_dB(double Vs,double Is,double Cm,double Mm,double Lm,double Rt,emi_freq_t f,int backward) {
    (void)Mm;if(Rt<=0.0||Vs<=0.0)return -999.0;
    double Vc=emi_capacitive_crosstalk_voltage(Vs,Cm,Lm,Rt,f);
    double Vi=emi_inductive_crosstalk_voltage(Is,Lm,0.001,0.001,f);
    double Vt=backward?(Vc+Vi):fabs(Vc-Vi);
    if(Vt<1e-15||Vs<1e-15)return -999.0;
    return 20.0*log10(Vt/Vs);
}
