#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <assert.h>
#include "emc_layout_partition.h"
#include "emc_layout_ground.h"
#include "emc_layout_routing.h"
#include "emc_layout_placement.h"
#include "emc_layout_shielding.h"
#include "emc_layout_iofilter.h"

#define ASSERT_NEAR(a,b,tol) assert(fabs((a)-(b))<(tol))
static int tr=0,tp=0;
#define RT(n) do{tr++;printf("  %s ... ",#n);n();tp++;printf("PASS\n");}while(0)

/* Partition Tests */
static void t_zone_init(void){
  emc_zone_t z;
  assert(emc_zone_init(&z,EMC_ZONE_DIGITAL,"MCU",100.0)==0);
  assert(z.type==EMC_ZONE_DIGITAL);
  assert(z.max_signal_freq_hz>0);
  assert(emc_zone_init(NULL,EMC_ZONE_DIGITAL,"x",1.0)!=0);
}
static void t_zone_init_analog(void){
  emc_zone_t z;
  assert(emc_zone_init(&z,EMC_ZONE_SENSITIVE,"ADC",50.0)==0);
  assert(z.type==EMC_ZONE_SENSITIVE);
  assert(z.noise_floor_uv<100.0);
}
static void t_clearance(void){
  double c=emc_min_clearance(100,EMC_ISOLATION_BASIC,2,0);
  assert(c>0.5&&c<10.0);
  c=emc_min_clearance(100,EMC_ISOLATION_REINFORCED,2,0);
  assert(c>1.0);
  assert(emc_min_clearance(100,EMC_ISOLATION_BASIC,2,1)<c);
}
static void t_creepage(void){
  double c=emc_min_creepage(230,175,2);
  assert(c>1.0&&c<30.0);
  c=emc_min_creepage(230,600,2);
  assert(c<emc_min_creepage(230,175,2));
}
static void t_signal_to_zone(void){
  assert(emc_signal_to_zone(EMC_SIGNAL_NOISY_FAST)==EMC_ZONE_DIGITAL);
  assert(emc_signal_to_zone(EMC_SIGNAL_SENSITIVE)==EMC_ZONE_SENSITIVE);
  assert(emc_signal_to_zone(EMC_SIGNAL_RF)==EMC_ZONE_SENSITIVE);
}
static void t_crossing(void){
  assert(emc_signal_crossing_allowed(EMC_SIGNAL_NOISY_FAST,EMC_ZONE_DIGITAL,EMC_ZONE_DIGITAL,0)==1);
  assert(emc_signal_crossing_allowed(EMC_SIGNAL_NOISY_FAST,EMC_ZONE_DIGITAL,EMC_ZONE_SENSITIVE,0)==0);
  assert(emc_signal_crossing_allowed(EMC_SIGNAL_NOISY_FAST,EMC_ZONE_DIGITAL,EMC_ZONE_SENSITIVE,1)==1);
}
static void t_bridge_suggest(void){
  emc_bridge_type_t b=emc_suggest_bridge(0,100e6,50e6,0);
  assert(b==EMC_BRIDGE_FERRITE_BEAD||b==EMC_BRIDGE_COMMON_MODE);
}
static void t_partition_val(void){
  emc_zone_t zones[3];
  emc_zone_adjacency_t adjs[2];
  emc_partition_bridge_t bridges[4];
  emc_partition_layout_t layout={zones,3,adjs,0,bridges,0,100,80,4,8000};
  emc_zone_init(&zones[0],EMC_ZONE_DIGITAL,"MCU",3000);
  emc_zone_init(&zones[1],EMC_ZONE_SENSITIVE,"ADC",1000);
  emc_zone_init(&zones[2],EMC_ZONE_IO,"USB",500);
  assert(emc_adjacency_add(&layout,0,1,50,0.5)==0);
  assert(emc_adjacency_add(&layout,0,2,30,0)==0);
  layout.num_adjacencies=2;
  int v=emc_partition_validate(&layout,NULL,0);
  assert(v>=0);
  double q=emc_partition_quality_score(&layout);
  assert(q>=0&&q<=100);
}
static void t_max_slot(void){
  emc_zone_t zones[3];
  emc_zone_adjacency_t adjs[2];
  emc_partition_bridge_t bridges[4];
  emc_partition_layout_t layout={zones,3,adjs,0,bridges,0,100,80,4,8000};
  emc_zone_init(&zones[0],EMC_ZONE_DIGITAL,"MCU",3000);
  emc_zone_init(&zones[1],EMC_ZONE_ANALOG,"AMP",1000);
  emc_zone_init(&zones[2],EMC_ZONE_IO,"CONN",500);
  assert(emc_adjacency_add(&layout,0,1,50,1.0)==0);
  layout.num_adjacencies=1;
  double slot=emc_max_slot_length(&layout);
  assert(slot>0);
}
static void t_adj_matrix(void){
  emc_zone_t zones[3];
  emc_zone_adjacency_t adjs[2];
  emc_partition_bridge_t bridges[4];
  emc_partition_layout_t layout={zones,3,adjs,0,bridges,0,100,80,4,8000};
  emc_zone_init(&zones[0],EMC_ZONE_DIGITAL,"MCU",3000);
  emc_zone_init(&zones[1],EMC_ZONE_ANALOG,"AMP",1000);
  emc_zone_init(&zones[2],EMC_ZONE_IO,"CONN",500);
  emc_adjacency_add(&layout,0,1,50,0);
  layout.num_adjacencies=1;
  uint8_t mat[16];memset(mat,0,16);
  assert(emc_build_adjacency_matrix(&layout,mat,16)==0);
}

/* Ground Plane Tests */
static void t_plane_init(void){
  emc_ground_plane_t p;
  assert(emc_ground_plane_init(&p,EMC_GND_SOLID,0.1,0.08,4.2)==0);
  assert(p.topology==EMC_GND_SOLID);
}
static void t_dc_r(void){
  emc_ground_plane_t p;
  emc_ground_plane_init(&p,EMC_GND_SOLID,0.1,0.08,4.2);
  double r=emc_ground_dc_resistance(&p);
  assert(r>0&&r<1.0);
}
static void t_sheet_l(void){
  double l=emc_ground_sheet_inductance(0.2e-3);
  assert(l>0&&l<1e-6);
}
static void t_plane_cap(void){
  emc_ground_plane_t p;
  emc_ground_plane_init(&p,EMC_GND_SOLID,0.1,0.08,4.2);
  double c=emc_ground_plane_capacitance(&p);
  assert(c>1e-10&&c<1e-7);
}
static void t_resonance(void){
  emc_ground_plane_t p;
  emc_ground_plane_init(&p,EMC_GND_SOLID,0.1,0.08,4.2);
  double f[10];
  int n=emc_plane_resonant_frequencies(&p,2,f,10);
  assert(n>0);
  assert(f[0]>0);
}
static void t_plane_z(void){
  emc_ground_plane_t p;
  emc_ground_plane_init(&p,EMC_GND_SOLID,0.1,0.08,4.2);
  emc_ground_impedance_t imp;
  assert(emc_ground_plane_impedance(&p,100e6,&imp)==0);
  assert(imp.impedance_magnitude_ohm>0);
}
static void t_transfer_z(void){
  emc_ground_plane_t p;
  emc_ground_plane_init(&p,EMC_GND_SOLID,0.1,0.08,4.2);
  double z=emc_ground_transfer_impedance(&p,0.05,100e6);
  assert(z>0);
}
static void t_return_spread(void){
  double s=emc_return_current_spread(0.2e-3,80);
  assert(s>0&&s<2e-3);
}
static void t_loop_l(void){
  double l=emc_loop_inductance(0.3e-3,0.2e-3,4.2,100e6);
  assert(l>0&&l<1e-5);
}
static void t_return_path(void){
  emc_return_path_t rp;
  assert(emc_return_path_analyze(0.3e-3,0.2e-3,4.2,100e6,&rp)==0);
  assert(rp.total_loop_inductance_nh_per_m>0);
}
static void t_bounce(void){
  emc_ground_bounce_t gb;
  assert(emc_ground_bounce_calc(32,5.0,1.0,&gb)==0);
  assert(gb.ground_bounce_v>0&&gb.ground_bounce_v<1.0);
}
static void t_min_vias(void){
  int n=emc_min_ground_vias(32,1.0,1.0,0.1);
  assert(n>=1&&n<=32);
}
static void t_partial_l(void){
  double v=emc_partial_inductance_voltage(5.0,1.0,100e6);
  assert(v>0);
}
static void t_recommend_gnd(void){
  assert(emc_recommend_grounding(1e3)==EMC_GND_SPLIT);
  assert(emc_recommend_grounding(100e6)==EMC_GND_SOLID);
}
static void t_max_gap(void){
  double g=emc_max_ground_gap(1e9,4.2);
  assert(g>0&&g<0.05);
}
static void t_stitch_vias(void){
  int n=emc_stitching_via_count(0.1,1e9,4.2);
  assert(n>=2);
}
static void t_hatched(void){
  emc_ground_plane_t p;
  emc_ground_plane_init(&p,EMC_GND_HATCHED,0.1,0.08,4.2);
  double z=emc_hatched_plane_impedance(&p,0.05);
  assert(z>0.05);
}

/* Routing Tests */
static void t_routing_geo(void){
  emc_routing_geometry_t geo;
  assert(emc_routing_geometry_init(&geo,0.3e-3,0.2e-3,4.2,EMC_ROUTE_SINGLE_ENDED)==0);
}
static void t_routing_analyze(void){
  emc_routing_geometry_t geo;
  emc_routing_result_t res;
  emc_routing_geometry_init(&geo,0.3e-3,0.2e-3,4.2,EMC_ROUTE_SINGLE_ENDED);
  assert(emc_routing_analyze(&geo,&res)==0);
  assert(res.single_ended_z0_ohm>20&&res.single_ended_z0_ohm<120);
}
static void t_3w(void){
  double s=emc_three_w_spacing(0.15e-3);
  ASSERT_NEAR(s,0.45e-3,1e-6);
}
static void t_xtalk_space(void){
  double s=emc_crosstalk_spacing(0.15e-3,0.2e-3,-30,0.05,200e-12,0);
  assert(s>0);
}
static void t_20h(void){
  double p=emc_20h_pullback(0.2e-3,20);
  ASSERT_NEAR(p,4e-3,1e-6);
}
static void t_20h_red(void){
  double r=emc_20h_radiation_reduction_db(20);
  assert(r>5&&r<30);
}
static void t_stub(void){
  double s=emc_max_via_stub(5e9,4.2);
  assert(s>0&&s<0.01);
}
static void t_bend(void){
  emc_bend_t b;
  assert(emc_bend_init(&b,90,EMC_BEND_90_MITERED,0.3e-3)==0);
  double c=emc_bend_excess_capacitance(&b,4.2);
  assert(c>0);
  double r=emc_bend_reflection_coefficient(&b,1e9,4.2);
  assert(r>=0&&r<1);
}
static void t_optimal_miter(void){
  double m=emc_optimal_miter_fraction(90);
  ASSERT_NEAR(m,0.535,0.01);
}
static void t_length_match(void){
  emc_length_match_t lm;
  assert(emc_length_match_init(&lm,100,6.67,10)==0);
  assert(lm.target_length_mm==100);
}
static void t_serpentine(void){
  emc_length_match_t lm;
  emc_length_match_init(&lm,100,6.67,10);
  lm.length_mismatch_mm=20;
  assert(emc_serpentine_design(&lm,50,0.15,0.3)==0);
  assert(lm.num_serpentine_segments>0);
}
static void t_len_delay(void){
  double d=emc_length_to_delay(100,4.2);
  assert(d>500&&d<800);
  double l=emc_delay_to_length(d,4.2);
  ASSERT_NEAR(l,100,1);
}
static void t_mismatch(void){
  double m=emc_max_length_mismatch(1000,0.1);
  assert(m>0&&m<30);
}
static void t_signal_qual(void){
  emc_signal_quality_t sq;
  assert(emc_signal_quality_assess(5.0,-10,-15,-25,2,&sq)==0);
  assert(sq.bandwidth_ghz>0);
}
static void t_route_score(void){
  emc_routing_geometry_t geo;
  emc_routing_result_t res;
  emc_routing_geometry_init(&geo,0.3e-3,0.2e-3,4.2,EMC_ROUTE_SINGLE_ENDED);
  emc_routing_analyze(&geo,&res);
  double s=emc_routing_quality_score(&geo,&res);
  assert(s>=0&&s<=100);
}

/* Placement Tests */
static void t_comp_init(void){
  emc_component_t c;
  assert(emc_component_init(&c,EMC_COMP_NOISY_DIGITAL,"U1",10,10)==0);
  assert(c.emc_class==EMC_COMP_NOISY_DIGITAL);
}
static void t_decap_init(void){
  emc_decap_t d;
  assert(emc_decap_init(&d,EMC_DECAP_CERAMIC_MLCC,0.1e-6,"0402")==0);
  assert(d.capacitance_f>0);
  assert(d.esl_nh>0);
  assert(d.self_resonant_freq_hz>0);
}
static void t_decap_srf(void){
  emc_decap_t d;
  emc_decap_init(&d,EMC_DECAP_CERAMIC_MLCC,0.1e-6,"0402");
  double f=emc_decap_self_resonant_freq(&d);
  assert(f>10e6&&f<100e6);
}
static void t_decap_radius(void){
  double r=emc_decap_effective_radius(200e6,4.2,0.1,100);
  assert(r>0&&r<100);
}
static void t_loop_area(void){
  double a=emc_loop_area_mm2(20,0.2);
  ASSERT_NEAR(a,4.0,1);
}
static void t_radiation(void){
  double e=emc_radiation_from_loop(4e-6,0.01,100e6,3);
  assert(isfinite(e)); /* Field can be very low (negative dBuV/m) for small loops */
}
static void t_min_sens_spacing(void){
  double s=emc_min_sensitive_spacing(EMC_COMP_NOISY_DIGITAL,EMC_COMP_SENSITIVE_ANALOG,100e6);
  assert(s>5);
}
static void t_crystal_keepout(void){
  double r=emc_crystal_keepout_radius(25e6,10);
  assert(r>0);
}
static void t_conn_iso(void){
  double z=emc_connector_isolation_zone(12,2);
  assert(z>0);
}
static void t_power_stage(void){
  double emi;
  assert(emc_power_stage_loop_area(20,10,&emi)==0);
}
static void t_thermal_emc(void){
  double t=emc_thermal_emc_tradeoff(2.0,85,50);
  assert(t>0&&t<=100);
}
static void t_optimal_decap_count(void){
  int n=emc_optimal_decap_count(0.1,10,100e6);
  assert(n>=1);
}
static void t_decap_dist_penalty(void){
  double p=emc_decap_distance_penalty_db(30,20);
  assert(p>0);
}

/* Shielding Tests */
static void t_shield_can_init(void){
  emc_shield_can_t can;
  assert(emc_shield_can_init(&can,20,15,0.5,5.8e7)==0);
  assert(can.conductivity_s_per_m==5.8e7);
}
static void t_reflection_loss(void){
  double r=emc_shielding_reflection_loss(5.8e7,1,100e6,1);
  assert(r>0);
}
static void t_absorption_loss(void){
  double a=emc_shielding_absorption_loss(0.5e-3,5.8e7,1,100e6);
  assert(a>0);
}
static void t_shielding_se(void){
  emc_shield_can_t can;
  emc_shield_can_init(&can,20,15,0.5,5.8e7);
  emc_shielding_result_t res;
  double se=emc_shielding_effectiveness(&can,100e6,1,&res);
  assert(se>0);
  assert(res.total_se_db==se);
}
static void t_via_fence_se(void){
  emc_via_fence_t fence;
  memset(&fence,0,sizeof(fence));
  fence.via_pitch_mm=2.0;
  fence.via_diameter_mm=0.3;
  fence.fence_length_mm=20;
  fence.num_vias=10;
  fence.er_eff=4.2;
  double se=emc_via_fence_se(&fence,1e9);
  assert(se>0);
}
static void t_via_fence_design(void){
  emc_via_fence_t fence;
  assert(emc_via_fence_design(&fence,50,5e9,4.2)==0);
  assert(fence.via_pitch_mm>0);
  assert(fence.num_vias>0);
}
static void t_bandgap(void){
  emc_via_fence_t fence;
  emc_via_fence_design(&fence,50,5e9,4.2);
  double f=emc_via_fence_bandgap_start(&fence);
  assert(f>0);
}
static void t_cavity_res(void){
  emc_cavity_t cav;
  memset(&cav,0,sizeof(cav));
  cav.board_width_mm=100;
  cav.board_height_mm=80;
  cav.er_substrate=4.2;
  cav.plane_separation_mm=0.25;
  double f[10];
  int n=emc_cavity_resonance_frequencies(&cav,2,f,10);
  assert(n>0);
}
static void t_cavity_q(void){
  emc_cavity_t cav;
  memset(&cav,0,sizeof(cav));
  cav.board_width_mm=100;
  cav.board_height_mm=80;
  cav.er_substrate=4.2;
  cav.plane_separation_mm=0.25;
  double q=emc_cavity_q_factor(&cav,1,0,1e9);
  assert(q>0);
}
static void t_cavity_suppress(void){
  emc_cavity_t cav;
  memset(&cav,0,sizeof(cav));
  cav.board_width_mm=100;
  cav.board_height_mm=80;
  cav.er_substrate=4.2;
  cav.plane_separation_mm=0.25;
  double pos[10];
  int n=emc_cavity_suppress_resonance(&cav,1e9,pos,10);
  assert(n>0);
}
static void t_aperture_se(void){
  double se=emc_aperture_se(0.01,1e9);
  assert(se>0);
}
static void t_max_aperture(void){
  double a=emc_max_aperture_for_se(20,1e9);
  assert(a>0&&a<0.05);
}
static void t_slot_res(void){
  double f=emc_slot_antenna_resonance(0.05,4.2);
  assert(f>0);
}
static void t_guard_init(void){
  emc_guard_ring_t ring;
  assert(emc_guard_ring_init(&ring,EMC_GUARD_PASSIVE,5,2)==0);
  assert(ring.ring_outer_radius_mm==7);
}
static void t_guard_eff(void){
  emc_guard_ring_t ring;
  emc_guard_ring_init(&ring,EMC_GUARD_PASSIVE,5,2);
  double att=emc_guard_ring_effectiveness(&ring,100e6,1);
  assert(att>=0);
}
static void t_driven_guard_bw(void){
  double bw=emc_driven_guard_bandwidth(10e6,10);
  assert(bw>0);
}
static void t_edge_pitch(void){
  double p=emc_edge_stitching_pitch(1e9,4.2);
  assert(p>0&&p<20);
}
static void t_edge_vias(void){
  int n=emc_edge_stitching_via_count(360,1e9,4.2);
  assert(n>=4);
}
static void t_edge_plate(void){
  double se=emc_edge_plating_se(1.6,5.8e7,1e9);
  assert(se>0);
}
static void t_shield_score(void){
  emc_shielding_result_t res;
  memset(&res,0,sizeof(res));
  res.total_se_db=50;
  res.passes_class_a=1;
  res.passes_class_b=1;
  res.absorption_loss_db=25;
  res.reflection_loss_db=20;
  double s=emc_shielding_quality_score(&res);
  assert(s>=0&&s<=100);
}

/* I/O Filter Tests */
static void t_pin_init(void){
  emc_connector_pin_t pin;
  assert(emc_connector_pin_init(&pin,1,"D+",EMC_IO_USB)==0);
  assert(pin.is_differential==1);
}
static void t_filter_init(void){
  emc_io_filter_t f;
  assert(emc_filter_init(&f,EMC_FILTER_RC_LP)==0);
  assert(f.topology==EMC_FILTER_RC_LP);
}
static void t_filter_cutoff(void){
  emc_io_filter_t f;
  emc_filter_init(&f,EMC_FILTER_RC_LP);
  f.r_series_ohm=100;
  f.c_shunt_f=159e-12;
  double fc=emc_filter_cutoff_freq(&f);
  ASSERT_NEAR(fc,10e6,1e6);
}
static void t_filter_il(void){
  emc_io_filter_t f;
  emc_filter_init(&f,EMC_FILTER_RC_LP);
  f.r_series_ohm=100;
  f.c_shunt_f=159e-12;
  double il=emc_filter_insertion_loss(&f,100e6);
  assert(il>10);
}
static void t_design_rc(void){
  emc_io_filter_t f;
  assert(emc_filter_design_rc(&f,10e6,50,50)==0);
  assert(f.r_series_ohm>0);
  assert(f.c_shunt_f>0);
}
static void t_design_lc(void){
  emc_io_filter_t f;
  assert(emc_filter_design_lc(&f,10e6,50)==0);
  assert(f.l_series_h>0);
  assert(f.c_shunt_f>0);
}
static void t_design_pi(void){
  emc_io_filter_t f;
  assert(emc_filter_design_pi(&f,10e6,50)==0);
  assert(f.l_series_h>0);
}
static void t_pin_xtalk(void){
  emc_connector_pin_t p1,p2;
  emc_connector_pin_init(&p1,1,"SIG1",EMC_IO_GPIO);
  emc_connector_pin_init(&p2,2,"SIG2",EMC_IO_GPIO);
  double xt=emc_pin_crosstalk_estimate(&p1,&p2,2.54,100e6);
  assert(xt<0);
}
static void t_conn_xtalk_matrix(void){
  emc_connector_t conn;
  memset(&conn,0,sizeof(conn));
  emc_connector_pin_t pins[3];
  conn.pins=pins;conn.num_pins=3;
  emc_connector_pin_init(&pins[0],1,"SIG1",EMC_IO_GPIO);
  emc_connector_pin_init(&pins[1],2,"GND",EMC_IO_GPIO);
  emc_connector_pin_init(&pins[2],3,"SIG2",EMC_IO_GPIO);
  double mat[9];
  double w=emc_connector_crosstalk_matrix(&conn,100e6,mat,9);
  assert(w<=0);
}
static void t_shield_term(void){
  double se360=emc_shield_termination_se(EMC_SHIELD_TERM_360,100e6,0);
  double seFloat=emc_shield_termination_se(EMC_SHIELD_TERM_FLOATING,100e6,0);
  assert(se360>seFloat);
}
static void t_ferrite_init(void){
  emc_ferrite_bead_t bead;
  assert(emc_ferrite_bead_init(&bead,600,1.0,"0603")==0);
  assert(bead.impedance_at_100mhz_ohm==600);
}
static void t_ferrite_z(void){
  emc_ferrite_bead_t bead;
  emc_ferrite_bead_init(&bead,600,1.0,"0603");
  double z=emc_ferrite_bead_z(&bead,100e6,0);
  assert(z>0&&z<=600);
}
static void t_cm_choke_init(void){
  emc_cm_choke_t choke;
  assert(emc_cm_choke_init(&choke,100e-6,0.5)==0);
  assert(choke.inductance_h>0);
}
static void t_cm_choke_z(void){
  emc_cm_choke_t choke;
  emc_cm_choke_init(&choke,100e-6,0.5);
  double z=emc_cm_choke_cm_z(&choke,100e6);
  assert(z>0);
  double zd=emc_cm_choke_dm_z(&choke,100e6);
  assert(zd<z);
}
static void t_select_bead(void){
  emc_ferrite_bead_t bead;
  assert(emc_select_ferrite_bead(600,100e6,0.5,&bead)==0);
  assert(bead.rated_current_a>=0.5);
}
static void t_io_assess(void){
  emc_connector_t conn;
  memset(&conn,0,sizeof(conn));
  emc_connector_pin_t pins[2];
  conn.pins=pins;conn.num_pins=2;
  emc_connector_pin_init(&pins[0],1,"D+",EMC_IO_USB);
  emc_connector_pin_init(&pins[1],2,"D-",EMC_IO_USB);
  emc_io_filter_t filt;
  emc_filter_design_rc(&filt,100e6,90,90);
  emc_io_result_t res;
  assert(emc_io_emc_assess(&conn,&filt,100e6,&res)==0);
  assert(res.quality_score>=0);
}
static void t_io_score(void){
  emc_io_result_t res;
  memset(&res,0,sizeof(res));
  res.insertion_loss_db=30;
  res.cm_rejection_db=25;
  res.crosstalk_between_pins_db=-30;
  res.passes_iec_61000_4_6=1;
  double s=emc_io_emc_quality_score(&res);
  assert(s>50);
}
static void t_cable_emi(void){
  double e=emc_cable_emission_estimate(3.3,100e6,1.0,150);
  assert(isfinite(e)); /* Field can be very low (negative dBuV/m) for small loops */
}
static void t_filter_place(void){
  emc_io_filter_t f;
  emc_filter_init(&f,EMC_FILTER_RC_LP);
  f.distance_to_connector_mm=5;
  emc_connector_t c;memset(&c,0,sizeof(c));
  c.num_pins=0;
  assert(emc_io_filter_placement_validate(&f,&c,10)==1);
  f.distance_to_connector_mm=20;
  assert(emc_io_filter_placement_validate(&f,&c,10)==0);
}

int main(void){
  printf("=== mini-pcb-layout Test Suite ===\n\n");
  printf("[Partition]\n");
  RT(t_zone_init);RT(t_zone_init_analog);RT(t_clearance);RT(t_creepage);
  RT(t_signal_to_zone);RT(t_crossing);RT(t_bridge_suggest);
  RT(t_partition_val);RT(t_max_slot);RT(t_adj_matrix);
  printf("\n[Ground Plane]\n");
  RT(t_plane_init);RT(t_dc_r);RT(t_sheet_l);RT(t_plane_cap);
  RT(t_resonance);RT(t_plane_z);RT(t_transfer_z);RT(t_return_spread);
  RT(t_loop_l);RT(t_return_path);RT(t_bounce);RT(t_min_vias);
  RT(t_partial_l);RT(t_recommend_gnd);RT(t_max_gap);
  RT(t_stitch_vias);RT(t_hatched);
  printf("\n[Routing]\n");
  RT(t_routing_geo);RT(t_routing_analyze);RT(t_3w);RT(t_xtalk_space);
  RT(t_20h);RT(t_20h_red);RT(t_stub);RT(t_bend);RT(t_optimal_miter);
  RT(t_length_match);RT(t_serpentine);RT(t_len_delay);RT(t_mismatch);
  RT(t_signal_qual);RT(t_route_score);
  printf("\n[Placement]\n");
  RT(t_comp_init);RT(t_decap_init);RT(t_decap_srf);RT(t_decap_radius);
  RT(t_loop_area);RT(t_radiation);RT(t_min_sens_spacing);
  RT(t_crystal_keepout);RT(t_conn_iso);RT(t_power_stage);
  RT(t_thermal_emc);RT(t_optimal_decap_count);RT(t_decap_dist_penalty);
  printf("\n[Shielding]\n");
  RT(t_shield_can_init);RT(t_reflection_loss);RT(t_absorption_loss);
  RT(t_shielding_se);RT(t_via_fence_se);RT(t_via_fence_design);
  RT(t_bandgap);RT(t_cavity_res);RT(t_cavity_q);RT(t_cavity_suppress);
  RT(t_aperture_se);RT(t_max_aperture);RT(t_slot_res);
  RT(t_guard_init);RT(t_guard_eff);RT(t_driven_guard_bw);
  RT(t_edge_pitch);RT(t_edge_vias);RT(t_edge_plate);RT(t_shield_score);
  printf("\n[I/O Filter]\n");
  RT(t_pin_init);RT(t_filter_init);RT(t_filter_cutoff);RT(t_filter_il);
  RT(t_design_rc);RT(t_design_lc);RT(t_design_pi);
  RT(t_pin_xtalk);RT(t_conn_xtalk_matrix);RT(t_shield_term);
  RT(t_ferrite_init);RT(t_ferrite_z);RT(t_cm_choke_init);RT(t_cm_choke_z);
  RT(t_select_bead);RT(t_io_assess);RT(t_io_score);
  RT(t_cable_emi);RT(t_filter_place);
  printf("\n=== Results: %d/%d PASSED ===\n",tp,tr);
  return tp==tr?0:1;
}
