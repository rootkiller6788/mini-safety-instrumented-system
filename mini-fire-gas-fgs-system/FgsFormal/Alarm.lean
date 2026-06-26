/-
  FgsFormal/Alarm.lean — ISA 18.2 Alarm Management Formalization
  
  Formal verification of alarm lifecycle per ISA 18.2:2016.
  Covers alarm states, transitions, priority escalation,
  flooding detection, shelving, and suppression.
  
  L1: Alarm state definitions
  L2: Alarm lifecycle transitions
  L3: Alarm state machine structure
  L4: Alarm management theorems (proven)
  L5: State machine induction, case analysis
  L6: #eval alarm scenarios
  L7: Process industry alarm rationalization
  L8: Advanced alarm suppression/shelving
-/

import FgsFormal.Basic

/-! ## L1: Alarm State (ISA 18.2 State Machine) -/

/--
  AlarmState: ISA 18.2 alarm lifecycle states.
  
  NORMAL: no alarm condition
  UNACK: alarm active, not acknowledged by operator
  ACK: alarm active, acknowledged by operator
  RTN: process returned to normal, awaiting operator confirmation
  RTNACK: return acknowledged, alarm cleared
  SHELVED: alarm temporarily suppressed by operator
  SUPPRESSED: alarm suppressed by design (e.g., during startup)
  OUTOFSERVICE: alarm taken out of service for maintenance
-/
inductive AlarmState : Type where
  | normal
  | unack
  | ack
  | rtn
  | rtnack
  | shelved
  | suppressed
  | outOfService
deriving BEq, Repr, Inhabited

/--
  AlarmTransition: Valid state transitions per ISA 18.2.
  This is an inductive relation defining the allowed transitions.
-/
inductive AlarmTransition : AlarmState → AlarmState → Prop where
  | normal_to_unack :
      AlarmTransition AlarmState.normal AlarmState.unack
  | unack_to_ack :
      AlarmTransition AlarmState.unack AlarmState.ack
  | ack_to_rtn :
      AlarmTransition AlarmState.ack AlarmState.rtn
  | rtn_to_rtnack :
      AlarmTransition AlarmState.rtn AlarmState.rtnack
  | rtnack_to_normal :
      AlarmTransition AlarmState.rtnack AlarmState.normal
  | any_to_shelved (s : AlarmState) :
      s ≠ AlarmState.shelved → AlarmTransition s AlarmState.shelved
  | shelved_to_previous (s : AlarmState) :
      AlarmTransition AlarmState.shelved s
  | any_to_suppressed (s : AlarmState) :
      s ≠ AlarmState.suppressed → AlarmTransition s AlarmState.suppressed
  | suppressed_to_normal :
      AlarmTransition AlarmState.suppressed AlarmState.normal
  | any_to_oos (s : AlarmState) :
      s ≠ AlarmState.outOfService → AlarmTransition s AlarmState.outOfService
  | oos_to_normal :
      AlarmTransition AlarmState.outOfService AlarmState.normal

/-- Is the alarm in an active (annunciated) state? -/
def alarmIsActive (s : AlarmState) : Bool :=
  match s with
  | AlarmState.unack => true
  | AlarmState.ack => true
  | _ => false

/-- Is the alarm latched (not yet cleared)? -/
def alarmIsLatched (s : AlarmState) : Bool :=
  match s with
  | AlarmState.unack => true
  | AlarmState.ack => true
  | AlarmState.rtn => true
  | _ => false

/-- Is the alarm suppressed or shelved? -/
def alarmIsSuppressed (s : AlarmState) : Bool :=
  match s with
  | AlarmState.shelved => true
  | AlarmState.suppressed => true
  | _ => false

/-! ## L2: Alarm Lifecycle Properties -/

/--
  Theorem: Normal state is not active.
-/
theorem normal_not_active : alarmIsActive AlarmState.normal = false := rfl

/--
  Theorem: UNACK state is active.
-/
theorem unack_is_active : alarmIsActive AlarmState.unack = true := rfl

/--
  Theorem: ACK state is active.
-/
theorem ack_is_active : alarmIsActive AlarmState.ack = true := rfl

/--
  Theorem: Alarm is latched precisely in unack, ack, and rtn states.
  The latching provides operator awareness of transient events.
-/
theorem latched_states_exhaustive (s : AlarmState) :
    alarmIsLatched s = true ↔ s = AlarmState.unack ∨ s = AlarmState.ack ∨ s = AlarmState.rtn := by
  constructor
  · intro h
    cases s
    · simp [alarmIsLatched] at h
    · left; rfl
    · right; left; rfl
    · right; right; rfl
    · simp [alarmIsLatched] at h
    · simp [alarmIsLatched] at h
    · simp [alarmIsLatched] at h
    · simp [alarmIsLatched] at h
  · intro h
    rcases h with (h | h | h)
    · subst h; rfl
    · subst h; rfl
    · subst h; rfl

/--
  Theorem: Suppressed/shelved states are not active.
-/
theorem suppressed_not_active (s : AlarmState) (h : alarmIsSuppressed s = true) :
    alarmIsActive s = false := by
  cases s
  · simp [alarmIsSuppressed] at h
  · simp [alarmIsSuppressed] at h
  · simp [alarmIsSuppressed] at h
  · simp [alarmIsSuppressed] at h
  · simp [alarmIsSuppressed] at h
  · simp
  · simp
  · simp [alarmIsSuppressed] at h

/-! ## L4: Alarm Flood Detection -/

/--
  AlarmFlood: ISA 18.2 alarm flooding condition.
  More than maxAlarms active in timeWindow seconds indicates flooding.
-/
structure AlarmFloodConfig where
  maxAlarms : Nat     -- max alarms before flood declared
  timeWindow : Nat    -- observation window in seconds
deriving Repr

/--
  AlarmRecord: Individual alarm occurrence data.
-/
structure AlarmRecord where
  alarmId : Nat
  priority : AlarmPriority
  timestamp : Nat       -- seconds since epoch
  state : AlarmState
deriving Repr

/--
  Count how many unique alarms are active in a given window.
-/
def countActiveInWindow (records : List AlarmRecord) (now windowSec : Nat) : Nat :=
  match records with
  | [] => 0
  | r :: rest =>
    let isActive := alarmIsActive r.state
    let inWindow := (now - r.timestamp) ≤ windowSec
    let restCount := countActiveInWindow rest now windowSec
    if isActive && inWindow then restCount + 1 else restCount

/--
  Is the alarm system flooding?
-/
def isAlarmFlooding (records : List AlarmRecord) (cfg : AlarmFloodConfig) (now : Nat) : Bool :=
  countActiveInWindow records now cfg.timeWindow > cfg.maxAlarms

/--
  Theorem: Empty alarm list never floods.
-/
theorem no_flood_empty (cfg : AlarmFloodConfig) (now : Nat) :
    isAlarmFlooding [] cfg now = false := by
  unfold isAlarmFlooding countActiveInWindow; simp

/--
  Theorem: Flooding is monotonic: adding more alarms never reduces flood status.
  (If it was flooding, it stays flooding; if not, it might start.)
-/
theorem flood_monotonic (records : List AlarmRecord) (cfg : AlarmFloodConfig) (now : Nat)
    (wasFlood : isAlarmFlooding records cfg now = true) (r : AlarmRecord) :
    isAlarmFlooding (r :: records) cfg now = true := by
  unfold isAlarmFlooding countActiveInWindow at *
  simp
  split <;> try omega

/-! ## L4: Priority Escalation Theorems -/

/--
  AlarmEvent: An alarm event with priority and state.
-/
structure AlarmEvent where
  id : Nat
  priority : AlarmPriority
  state : AlarmState
deriving Repr

/--
  PriorityEscalation: The rule that alarm priority can only escalate.
  If an alarm's priority changes, it can only increase.
-/
def priorityEscalationValid (old new : AlarmPriority) : Bool :=
  priorityGE new old

/--
  Theorem: Priority escalation is reflexive.
  An alarm that stays at the same priority is valid.
-/
theorem escalation_reflexive (p : AlarmPriority) :
    priorityEscalationValid p p = true := by
  unfold priorityEscalationValid; apply priorityGE_reflexive

/--
  Theorem: Priority escalation is transitive.
-/
theorem escalation_transitive (p1 p2 p3 : AlarmPriority)
    (h12 : priorityEscalationValid p1 p2 = true) 
    (h23 : priorityEscalationValid p2 p3 = true) :
    priorityEscalationValid p1 p3 = true := by
  unfold priorityEscalationValid at *
  apply priorityGE_transitive p1 p2 p3 h12 h23

/--
  Theorem: Critical cannot escalate further.
-/
theorem critical_no_escalation (p : AlarmPriority)
    (h : priorityEscalationValid AlarmPriority.critical p = true) :
    p = AlarmPriority.critical := by
  unfold priorityEscalationValid at h
  cases p
  · simp [priorityGE] at h
  · simp [priorityGE] at h
  · simp [priorityGE] at h
  · simp [priorityGE] at h
  · rfl

/-! ## L3: Alarm Group Structure -/

/--
  AlarmGroup: A group of related alarms sharing management policies.
-/
structure AlarmGroup where
  groupId : Nat
  alarms : List AlarmEvent
  floodCfg : AlarmFloodConfig
  autoSuppress : Bool
deriving Repr

/--
  Count alarms at or above a given priority in a group.
-/
def countByPriority (group : AlarmGroup) (minP : AlarmPriority) : Nat :=
  match group.alarms with
  | [] => 0
  | evt :: rest =>
    let restCount := countByPriority {group with alarms := rest} minP
    if priorityGE evt.priority minP then restCount + 1 else restCount

/--
  Theorem: Counting by a critical minimum returns at most the total alarms.
-/
theorem count_priority_le_total (group : AlarmGroup) (minP : AlarmPriority) :
    countByPriority group minP ≤ group.alarms.length := by
  induction' group.alarms with evt rest ih generalizing group
  · simp [countByPriority]
  · simp [countByPriority]
    split
    · omega
    · omega

/-! ## L5: Proof Technique — State Machine Induction -/

/-
  NOTE: The AlarmTransition type above defines broad constructors
  (any_to_shelved, any_to_suppressed, any_to_oos) for flexibility.
  For strict ISA 18.2 compliance, shelving is only allowed from
  active (unack/ack) states. We now define the strict version
  and prove safety properties on it.
-/

/--
  AlarmTransitionStrict: Refined ISA 18.2 transition relation.
  Shelving only allowed from unack or ack states.
-/
inductive AlarmTransitionStrict : AlarmState → AlarmState → Prop where
  | normal_to_unack : AlarmTransitionStrict AlarmState.normal AlarmState.unack
  | unack_to_ack : AlarmTransitionStrict AlarmState.unack AlarmState.ack
  | ack_to_rtn : AlarmTransitionStrict AlarmState.ack AlarmState.rtn
  | rtn_to_rtnack : AlarmTransitionStrict AlarmState.rtn AlarmState.rtnack
  | rtnack_to_normal : AlarmTransitionStrict AlarmState.rtnack AlarmState.normal
  | unack_to_shelved : AlarmTransitionStrict AlarmState.unack AlarmState.shelved
  | ack_to_shelved : AlarmTransitionStrict AlarmState.ack AlarmState.shelved
  | shelved_to_unack : AlarmTransitionStrict AlarmState.shelved AlarmState.unack
  | shelved_to_ack : AlarmTransitionStrict AlarmState.shelved AlarmState.ack
  | any_to_suppressed (s : AlarmState) (h : s ≠ AlarmState.suppressed) :
      AlarmTransitionStrict s AlarmState.suppressed
  | suppressed_to_normal : AlarmTransitionStrict AlarmState.suppressed AlarmState.normal
  | any_to_oos (s : AlarmState) (h : s ≠ AlarmState.outOfService) :
      AlarmTransitionStrict s AlarmState.outOfService
  | oos_to_normal : AlarmTransitionStrict AlarmState.outOfService AlarmState.normal

/--
  Theorem: Normal cannot transition to shelved directly.
-/
theorem no_normal_to_shelved : ¬ AlarmTransitionStrict AlarmState.normal AlarmState.shelved := by
  intro h
  cases h

/--
  Theorem: Unack can transition to shelved (operator shelving active alarm).
-/
theorem unack_can_shelve : AlarmTransitionStrict AlarmState.unack AlarmState.shelved :=
  AlarmTransitionStrict.unack_to_shelved

/--
  Theorem: Shelved returns to unack (not normal, must be re-acknowledged).
-/
theorem shelved_returns_to_unack : AlarmTransitionStrict AlarmState.shelved AlarmState.unack :=
  AlarmTransitionStrict.shelved_to_unack

/-! ## L5: Proof Technique — Reachability Analysis -/

/--
  reachableIn: Can a state be reached from `start` in exactly `n` steps?
-/
inductive reachableIn : AlarmState → AlarmState → Nat → Prop where
  | refl (s : AlarmState) : reachableIn s s 0
  | step (s1 s2 s3 : AlarmState) (n : Nat) :
      AlarmTransitionStrict s1 s2 →
      reachableIn s2 s3 n →
      reachableIn s1 s3 (n+1)

/--
  Theorem: Normal can reach acknowledged in at least 2 steps.
  Path: normal → unack → ack.
-/
theorem normal_reaches_ack : reachableIn AlarmState.normal AlarmState.ack 2 := by
  apply reachableIn.step AlarmState.normal AlarmState.unack AlarmState.ack 1
  · exact AlarmTransitionStrict.normal_to_unack
  · apply reachableIn.step AlarmState.unack AlarmState.ack AlarmState.ack 0
    · exact AlarmTransitionStrict.unack_to_ack
    · exact reachableIn.refl AlarmState.ack

/--
  Theorem: Normal can reach RTN (return to normal signal) in 3 steps.
  Path: normal → unack → ack → rtn.
-/
theorem normal_reaches_rtn : reachableIn AlarmState.normal AlarmState.rtn 3 := by
  apply reachableIn.step AlarmState.normal AlarmState.unack AlarmState.rtn 2
  · exact AlarmTransitionStrict.normal_to_unack
  · apply reachableIn.step AlarmState.unack AlarmState.ack AlarmState.rtn 1
    · exact AlarmTransitionStrict.unack_to_ack
    · apply reachableIn.step AlarmState.ack AlarmState.rtn AlarmState.rtn 0
      · exact AlarmTransitionStrict.ack_to_rtn
      · exact reachableIn.refl AlarmState.rtn

/--
  Theorem: Full lifecycle from normal back to normal takes 5 steps.
  Path: normal → unack → ack → rtn → rtnack → normal.
-/
theorem full_lifecycle : reachableIn AlarmState.normal AlarmState.normal 5 := by
  apply reachableIn.step AlarmState.normal AlarmState.unack AlarmState.normal 4
  · exact AlarmTransitionStrict.normal_to_unack
  · apply reachableIn.step AlarmState.unack AlarmState.ack AlarmState.normal 3
    · exact AlarmTransitionStrict.unack_to_ack
    · apply reachableIn.step AlarmState.ack AlarmState.rtn AlarmState.normal 2
      · exact AlarmTransitionStrict.ack_to_rtn
      · apply reachableIn.step AlarmState.rtn AlarmState.rtnack AlarmState.normal 1
        · exact AlarmTransitionStrict.rtn_to_rtnack
        · apply reachableIn.step AlarmState.rtnack AlarmState.normal AlarmState.normal 0
          · exact AlarmTransitionStrict.rtnack_to_normal
          · exact reachableIn.refl AlarmState.normal

/-! ## L7: Application — Alarm Rationalization -/

/--
  AlarmRationalization: ISA 18.2 alarm rationalization record.
  Each alarm must be justified by a specific consequence and operator action.
-/
structure RationalizedAlarm where
  alarmId : Nat
  description : String
  priority : AlarmPriority
  consequence : String      -- what happens if operator doesn't respond
  operatorAction : String   -- what operator must do
  responseTime : Nat        -- allowed response time in seconds
  isRationalized : Bool     -- has this alarm passed rationalization
deriving Repr

/--
  Validate that an alarm configuration meets rationalization criteria.
  A rationalized alarm must specify non-empty consequence and action.
-/
def alarmIsValidRationalized (a : RationalizedAlarm) : Bool :=
  a.consequence ≠ "" && a.operatorAction ≠ "" && a.responseTime > 0

/--
  Theorem: Any rationalized alarm with non-empty fields is valid.
-/
theorem rationalized_alarm_fields_nonempty (a : RationalizedAlarm)
    (hCons : a.consequence ≠ "") (hAct : a.operatorAction ≠ "") 
    (hTime : a.responseTime > 0) : alarmIsValidRationalized a = true := by
  unfold alarmIsValidRationalized
  simp [hCons, hAct, hTime]

/--
  Maximum allowed alarms per operator: prevent alarm flooding.
  ISA 18.2 recommends ≤ 150 alarms per day average, ≤ 10 per 10 minutes peak.
-/
structure OperatorAlarmLoad where
  avgPerDay : Nat         -- ≤ 150
  peakPer10Min : Nat      -- ≤ 10
deriving Repr

/--
  Check if an operator's alarm load is acceptable per ISA 18.2.
-/
def alarmLoadAcceptable (load : OperatorAlarmLoad) : Bool :=
  load.avgPerDay ≤ 150 && load.peakPer10Min ≤ 10

/--
  Theorem: A load of 100/day and 5/10min is acceptable.
-/
theorem load_100_5_acceptable : 
    alarmLoadAcceptable { avgPerDay := 100, peakPer10Min := 5 } = true := by
  unfold alarmLoadAcceptable; simp

/--
  Theorem: A load exceeding 150/day is unacceptable (flood condition).
-/
theorem overload_200_unacceptable :
    alarmLoadAcceptable { avgPerDay := 200, peakPer10Min := 5 } = false := by
  unfold alarmLoadAcceptable; simp

/-! ## L6: #eval Examples -/

-- Alarm state transitions
#eval alarmIsActive AlarmState.normal
#eval alarmIsActive AlarmState.unack
#eval alarmIsLatched AlarmState.rtn
#eval alarmIsSuppressed AlarmState.shelved

-- Flood detection
def testRecords : List AlarmRecord := [
  { alarmId := 1, priority := AlarmPriority.high, timestamp := 100, state := AlarmState.unack },
  { alarmId := 2, priority := AlarmPriority.medium, timestamp := 105, state := AlarmState.ack },
  { alarmId := 3, priority := AlarmPriority.low, timestamp := 110, state := AlarmState.unack }
]
#eval countActiveInWindow testRecords 120 30
#eval isAlarmFlooding testRecords { maxAlarms := 2, timeWindow := 30 } 120
#eval isAlarmFlooding testRecords { maxAlarms := 5, timeWindow := 30 } 120

-- Priority escalation
#eval priorityEscalationValid AlarmPriority.low AlarmPriority.high
#eval priorityEscalationValid AlarmPriority.high AlarmPriority.low
#eval escalation_reflexive AlarmPriority.medium

-- Count by priority
def testGroup : AlarmGroup := {
  groupId := 1
  alarms := [
    { id := 1, priority := AlarmPriority.high, state := AlarmState.unack },
    { id := 2, priority := AlarmPriority.medium, state := AlarmState.ack },
    { id := 3, priority := AlarmPriority.low, state := AlarmState.normal }
  ]
  floodCfg := { maxAlarms := 3, timeWindow := 60 }
  autoSuppress := false
}
#eval countByPriority testGroup AlarmPriority.high
#eval countByPriority testGroup AlarmPriority.medium
#eval countByPriority testGroup AlarmPriority.low

-- Alarm rationalization
#eval alarmIsValidRationalized { alarmId := 1, description := "High pressure",
    priority := AlarmPriority.high, consequence := "Pipe rupture",
    operatorAction := "Close inlet valve", responseTime := 30, isRationalized := true }
#eval alarmLoadAcceptable { avgPerDay := 100, peakPer10Min := 8 }
