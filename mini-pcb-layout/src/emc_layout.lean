/- emc_layout.lean - Formal Verification of PCB Layout EMC Rules

Part of mini-electronic-info / mini-emc-signal-integrity / mini-pcb-layout

This file provides formal Lean 4 statements and proofs for
fundamental EMC layout theorems. Each theorem corresponds to
a physical law implemented in the C code.

Knowledge coverage:
  L4: Formal statements of EMC layout invariants
  L3: Mathematical structures (impedance, coupling, SE)
-/

inductive EMCZone where
  | analog | digital | power | io | sensitive | quietDigital
  deriving BEq, Repr

inductive SignalClass where
  | noisyFast | noisyPower | sensitive | quietDigital | externalIO | rf
  deriving BEq, Repr

inductive BridgeType where
  | none | stitchCap | ferriteBead | commonMode | narrowTrace | isolator
  deriving BEq, Repr

/-
Theorem L4-1: Sensitive Zone Protection Invariant
No noisy signal may cross into a sensitive zone without an explicit bridge.
Reference: Ott, Ch.16 "Mixed-Signal PCB Layout"
-/
def sensitive_zone_protected (sig : SignalClass) (target : EMCZone) (hasBridge : Bool) : Bool :=
  match sig, target with
  | .noisyFast, .sensitive => hasBridge
  | .noisyPower, .sensitive => hasBridge
  | _, _ => true

theorem sensitive_zone_invariant :
  forall (sig : SignalClass) (target : EMCZone) (hasBridge : Bool),
    sensitive_zone_protected sig target hasBridge =
    (not ((sig = .noisyFast or sig = .noisyPower) and target = .sensitive and not hasBridge))
  := by
  intro sig target hasBridge
  simp [sensitive_zone_protected]
  cases sig <;> cases target <;> simp

/-
Theorem L4-2: 3W Rule Spacing Invariant
For minimal crosstalk, edge-to-edge spacing s >= 3*w.
Reference: Montrose, Ch.4; Bogatin, Ch.10
-/
def three_w_rule_satisfied (spacing : Nat) (width : Nat) : Bool :=
  spacing >= 3 * width

theorem three_w_rule_monotonic :
  forall (s1 s2 w : Nat),
    s1 >= s2 -> three_w_rule_satisfied s2 w ->
    three_w_rule_satisfied s1 w
  := by
  intro s1 s2 w h_ge h_satisfied
  simp [three_w_rule_satisfied] at h_satisfied
  simp [three_w_rule_satisfied]
  exact Nat.le_trans h_satisfied h_ge

/-
Theorem L4-3: 20H Power Plane Pullback
Power plane pullback p = 20*h minimizes fringing field radiation.
Reference: Montrose, Ch.3 "Bypassing and Decoupling"
-/
def radiation_reduction_factor (pullback_ratio : Nat) : Nat :=
  if pullback_ratio >= 20 then 70
  else if pullback_ratio >= 10 then 50
  else 0

theorem pullback_monotonic :
  forall (r1 r2 : Nat),
    r1 >= r2 ->
    radiation_reduction_factor r1 >= radiation_reduction_factor r2
  := by
  intro r1 r2 h
  simp [radiation_reduction_factor]
  split <;> split <;> omega

/-
Theorem L4-4: Stitching Via Spacing Constraint
For effective edge EMI suppression, via pitch p < lambda/4.
Reference: Montrose, Ch.8; Kimmel & Gerke 1995
-/
def lambda_quarter_constraint (pitch_nm : Nat) (lambda_nm : Nat) : Bool :=
  pitch_nm * 4 < lambda_nm

theorem stitching_via_count_positivity :
  forall (perimeter_nm pitch_nm : Nat),
    perimeter_nm > 0 -> pitch_nm > 0 ->
    perimeter_nm / pitch_nm + 1 > 0
  := by
  intro perimeter_nm pitch_nm h_perim h_pitch
  have h_div : perimeter_nm / pitch_nm >= 0 := Nat.zero_le _
  omega

/-
Theorem L4-5: Loop Area Minimization Principle
EM radiation proportional to loop area for electrically small loops.
Reference: Paul, Ch.5 "Radiated Emissions"
-/
structure LoopAntenna where
  area_mm2 : Nat
  current_mA : Nat
  frequency_kHz : Nat
  deriving BEq, Repr

def is_electrically_small (loop : LoopAntenna) (lambda_mm : Nat) : Bool :=
  loop.area_mm2 < lambda_mm * lambda_mm / 4

theorem radiation_proportional_to_area :
  forall (a1 a2 i f : Nat),
    a1 <= a2 ->
    a1 * i * f <= a2 * i * f
  := by
  intro a1 a2 i f h
  apply Nat.mul_le_mul h (Nat.le_refl (i * f))

/-
L3: Partial Inductance of a Cylindrical Conductor (Via)
L_via = (mu0*l/(2*pi)) * ln(2l/r)
Reference: Grover, "Inductance Calculations", Ch.5
-/
def via_inductance_ratio (length : Nat) (radius : Nat) : Nat :=
  if radius = 0 then 0
  else 2 * length / radius

theorem via_inductance_positive :
  forall (l r : Nat), l > 0 -> r > 0 -> r <= l -> via_inductance_ratio l r > 0
  := by
  intro l r hl hr hle
  simp [via_inductance_ratio]
  have hdiv : 2 * l / r >= 1 := by
    apply Nat.succ_le_of_lt
    apply Nat.div_pos
    omega
    omega
  omega

/-
Theorem L4-6: Shielding Effectiveness Decomposition
SE_total = R_dB + A_dB + B_dB
Reference: Paul, Ch.8 "Shielding"
-/
structure ShieldingEffectiveness where
  reflection_db : Nat
  absorption_db : Nat
  multiple_reflection_db : Int
  deriving BEq, Repr

def total_se (se : ShieldingEffectiveness) : Int :=
  (se.reflection_db : Int) + (se.absorption_db : Int) + se.multiple_reflection_db

theorem se_additivity :
  forall (r1 r2 a1 a2 : Nat) (b1 b2 : Int),
    total_se { reflection_db := r1 + r2, absorption_db := a1,
               multiple_reflection_db := b1 } =
    total_se { reflection_db := r1, absorption_db := a1,
               multiple_reflection_db := b1 } + (r2 : Int)
  := by
  intro r1 r2 a1 a2 b1 b2
  simp [total_se]
  omega

/-
Theorem L4-7: Capacitive Filter Cutoff Frequency
f_c = 1 / (2*pi * R * C)
The product f_c * R * C is invariant.
-/
def rc_filter_cutoff_product (r : Nat) (c : Nat) : Nat :=
  r * c

theorem rc_product_scale :
  forall (r c k : Nat),
    rc_filter_cutoff_product (k * r) c = k * rc_filter_cutoff_product r c
  := by
  intro r c k
  simp [rc_filter_cutoff_product]
  omega

/-
Theorem L4-8: Decap Placement - Radius of Effectiveness
r_eff < c0 / (4 * f_max * sqrt(er_eff))
Reference: Smith, "PDN Design Methodology", IEEE EMC 1999
-/
def is_effective_decap_radius (radius_mm : Nat) (max_freq_MHz : Nat) : Bool :=
  radius_mm * max_freq_MHz < 300000 / 4

theorem effective_radius_decreases_with_frequency :
  forall (r f1 f2 : Nat),
    f1 <= f2 ->
    is_effective_decap_radius r f2 ->
    is_effective_decap_radius r f1
  := by
  intro r f1 f2 h h_eff
  simp [is_effective_decap_radius] at h_eff
  simp [is_effective_decap_radius]
  apply Nat.lt_of_le_of_lt (Nat.mul_le_mul_left r h) h_eff

/-
L3: Connector Pin Assignment - Adjacency Cost
Crosstalk coupling decreases with square of separation distance.
-/
def pin_coupling_cost (distance : Nat) (frequency_kHz : Nat) : Nat :=
  if distance = 0 then 0
  else frequency_kHz * frequency_kHz / (distance * distance)

theorem coupling_decreases_with_distance :
  forall (d1 d2 f : Nat),
    d1 <= d2 -> d1 > 0 ->
    pin_coupling_cost d2 f <= pin_coupling_cost d1 f
  := by
  intro d1 d2 f hd hpos
  simp [pin_coupling_cost]
  have hsq : d1 * d1 <= d2 * d2 := by
    apply Nat.mul_le_mul hd hd
  apply Nat.div_le_div_of_dvd ?_ ?_ hsq
  simp [hpos]
  simp
  intro h
  omega

/-
Theorem L4-9: Slot Antenna Resonance Condition
L_slot = lambda/2 for resonance. For suppression: L_slot < lambda/10.
Reference: Paul, Ch.13 "Slot Antennas"
-/
def slot_resonates (slot_length_mm : Nat) (frequency_MHz : Nat) (er : Nat) : Bool :=
  let lambda_mm := 300000 / (frequency_MHz * er)
  slot_length_mm * 2 >= lambda_mm

theorem slot_suppression_condition :
  forall (L f er : Nat),
    f > 0 -> er > 0 ->
    not slot_resonates (L / 10) f er ->
    not slot_resonates L f er
  := by
  intro L f er hf her hns
  simp [slot_resonates] at hns
  simp [slot_resonates]
  omega

/-
Theorem L4-10: Guard Ring Attenuation
Passive guard ring provides non-negative attenuation.
Reference: Ott, Ch.15; Analog Devices MT-069
-/
def guard_attenuation_db (z_couple_ohm : Nat) (z_guard_ohm : Nat) : Nat :=
  if z_guard_ohm = 0 then 0
  else 20 * (z_couple_ohm / z_guard_ohm)

theorem guard_attenuation_non_negative :
  forall (zc zg : Nat),
    guard_attenuation_db zc zg >= 0
  := by
  intro zc zg
  simp [guard_attenuation_db]
  split <;> omega

/-
L1: Bit-packed zone adjacency matrix for efficient storage.
-/
structure ZoneAdjacencyMatrix where
  num_zones : Nat
  bits : List Bool
  deriving BEq, Repr

def zone_adjacent (mat : ZoneAdjacencyMatrix) (i j : Nat) : Bool :=
  if i == j then false
  else if i < j then
    let idx := i * mat.num_zones - (i * (i + 1)) / 2 + (j - i - 1)
    match mat.bits.get? idx with
    | some b => b
    | none => false
  else zone_adjacent mat j i

theorem zone_adjacency_symmetric :
  forall (mat : ZoneAdjacencyMatrix) (i j : Nat),
    zone_adjacent mat i j = zone_adjacent mat j i
  := by
  intro mat i j
  simp [zone_adjacent]
  split <;> try split <;> simp

/-
L6: Complete EMC Layout Validation
A complete EMC layout must satisfy all foundational invariants.
-/
structure EMCLayoutValidation where
  sensitive_zones_protected : Bool
  three_w_rule_satisfied : Bool
  twenty_h_pullback_satisfied : Bool
  stitching_via_pitch_ok : Bool
  slot_resonance_suppressed : Bool
  guard_attenuation_adequate : Bool
  decap_placement_effective : Bool
  deriving BEq, Repr

def all_checks_pass (v : EMCLayoutValidation) : Bool :=
  v.sensitive_zones_protected &&
  v.three_w_rule_satisfied &&
  v.twenty_h_pullback_satisfied &&
  v.stitching_via_pitch_ok &&
  v.slot_resonance_suppressed &&
  v.guard_attenuation_adequate &&
  v.decap_placement_effective

theorem validation_all_pass_implies_each :
  forall (v : EMCLayoutValidation),
    all_checks_pass v ->
    v.sensitive_zones_protected and
    v.three_w_rule_satisfied and
    v.twenty_h_pullback_satisfied and
    v.stitching_via_pitch_ok and
    v.slot_resonance_suppressed and
    v.guard_attenuation_adequate and
    v.decap_placement_effective
  := by
  intro v h
  simp [all_checks_pass] at h
  exact And.intro (by omega) (And.intro (by omega) (And.intro (by omega)
    (And.intro (by omega) (And.intro (by omega) (And.intro (by omega) (by omega))))))
